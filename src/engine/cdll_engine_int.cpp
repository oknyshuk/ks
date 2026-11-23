// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: 4-23-98
// JOHN:  implementation of interface between client-side DLL and game engine.
// The cdll shouldn't have to know anything about networking or file formats.
// This file is Win32-dependant

// main precompiled header for client files

import std;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.memalloc;
import ks.core.numeric;
import ks.core.platform;
import ks.core.tslist;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vmatrix;
import ks.math.vplane;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.strtools;

#include "common.h"
#include "Overlay.h"
#include "modelloader.h"
#include "qlimits.h"
#include "iprediction.h"
#include "icliententitylist.h"

#include "sysexternal.h"
#include "cmd.h"
#include "render.h"


#include "screen.h"


#include "cdll_engine_int.h"
#include "client_class.h"
#include "client.h"
#include "cl_main.h"

#include "con_nprint.h"
#include "demo.h"
#include "host_state.h"
#include "host.h"
#include "filesystem.h"
#include "filesystem_engine.h"

#ifndef DEDICATED
#include "engineui.h"
#include "localize/ilocalize.h"
#endif
#include "getintersectingsurfaces_struct.h"
#include "gl_model_private.h"
#include "surfinfo.h"
#include "cdll_int.h"
#include "cmodel_engine.h"
#include "tmessage.h"
#include "console.h"
#include "snd_audio_source.h"
#include "keys.h"
#include "con_nprint.h"
#include "sound.h"
#include "gl_rmain.h"
#include "client_class.h"
#include "gl_rsurf.h"
#include "server.h"
#include "r_local.h"
#include "lightcache.h"
#include "gl_matsysiface.h"
#include "inputsystem/iinputstacksystem.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/materialsystem_config.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/itexture.h"
#include "istudiorender.h"
#include "l_studio.h"
#include "voice.h"
#include "enginestats.h"
#include "testscriptmgr.h"
#include "r_areaportal.h"
#include "host.h"
#include "vox.h"
#include "iprediction.h"
#include "icliententitylist.h"
#include "eiface.h"
#include "engine/IClientLeafSystem.h"
#include "dt_recv_eng.h"
#include "sys_dll.h"
#include "vphysics_interface.h"
#include "materialsystem/imesh.h"
#include "IOcclusionSystem.h"
#include "filesystem_engine.h"
#include "client_textmessage.h"
#include "cl_main.h"
#include "demo.h"
#include "engineui.h"
#include "LocalNetworkBackdoor.h"
#include "lightcache.h"
#include "ivideomode.h"
#include "icolorcorrectiontools.h"
#include "game/client/iclientrendertargets.h"
#include "iachievementmgr.h"
#include "profile.h"
#include "singleplayersharedmemory.h"
#include "cl_demo.h"
#include "MapReslistGenerator.h"
#include "iclientalphaproperty.h"
#include "world.h"
#include "staticpropmgr.h"
#include "host_cmd.h"
#include "matchmaking/imatchframework.h"
#include "appframework/ilaunchermgr.h"
#include "paint.h"
#include "igame.h"
#include "sys_mainwind.h"
#include "game_entry.h"
#include "idispinfo.h"


//-----------------------------------------------------------------------------
// forward declarations
//-----------------------------------------------------------------------------
IMaterial* BrushModel_GetLightingAndMaterial( const Vector &start, 
	const Vector &end, Vector &diffuseLightColor, Vector &baseColor );
const char *Key_NameForBinding( const char *pBinding, int userId );
void CL_GetBackgroundLevelName( char *pszBackgroundName, int bufSize, bool bMapName );
extern	CGlobalVars g_ServerGlobalVariables;

extern ConVar host_timescale;



//-----------------------------------------------------------------------------
// globals
//-----------------------------------------------------------------------------
bool g_bClientGameDLLGreaterThanV13;

void AddIntersectingLeafSurfaces( mleaf_t *pLeaf, GetIntersectingSurfaces_Struct *pStruct )
{
	SurfaceHandle_t *pHandle = &host_state.worldbrush->marksurfaces[pLeaf->firstmarksurface];
	for ( int iSurf=0; iSurf < pLeaf->nummarksurfaces; iSurf++ )
	{
		SurfaceHandle_t surfID = pHandle[iSurf];
		ASSERT_SURF_VALID( surfID );
		
		if ( MSurf_Flags(surfID) & SURFDRAW_SKY )
			continue;

		// Make sure we haven't already processed this one.
		bool foundSurf = false;
		for(int iTest=0; iTest < pStruct->m_nSetInfos; iTest++)
		{
			if(pStruct->m_pInfos[iTest].m_pEngineData == (void *)surfID)
			{
				foundSurf = true;
				break;
			}
		}
		if ( foundSurf )
			continue;

		// Make sure there's output room.
		if(pStruct->m_nSetInfos >= pStruct->m_nMaxInfos)
			return;
		SurfInfo *pOut = &pStruct->m_pInfos[pStruct->m_nSetInfos];
		pOut->m_nVerts = 0;
		pOut->m_pEngineData = (void *)surfID;

		// Build vertex list and bounding box.			
		Vector vMin( 1000000.0f,  1000000.0f,  1000000.0f);
		Vector vMax(-1000000.0f, -1000000.0f, -1000000.0f);
		for(int iVert=0; iVert < MSurf_VertCount( surfID ); iVert++)
		{
			int vertIndex = pStruct->m_pModel->brush.pShared->vertindices[MSurf_FirstVertIndex( surfID ) + iVert];

			pOut->m_Verts[pOut->m_nVerts] = pStruct->m_pModel->brush.pShared->vertexes[vertIndex].position;
			vMin = vMin.Min(pOut->m_Verts[pOut->m_nVerts]);
			vMax = vMax.Max(pOut->m_Verts[pOut->m_nVerts]);

			++pOut->m_nVerts;
			if(pOut->m_nVerts >= MAX_SURFINFO_VERTS)
				break;
		}

		// See if the sphere intersects the box.
		int iDim=0;
		for(; iDim < 3; iDim++)
		{
			if(((*pStruct->m_pCenter)[iDim]+pStruct->m_Radius) < vMin[iDim] || 
				((*pStruct->m_pCenter)[iDim]-pStruct->m_Radius) > vMax[iDim])
			{
				break;
			}
		}
		
		if(iDim == 3)
		{
			// (Couldn't reject the sphere in the loop above).
			pOut->m_Plane = MSurf_GetForwardFacingPlane( surfID );
			++pStruct->m_nSetInfos;
		}
	}
}

void GetIntersectingSurfaces_R(
	GetIntersectingSurfaces_Struct *pStruct,
	mnode_t *pNode
	)
{
	if(pStruct->m_nSetInfos >= pStruct->m_nMaxInfos)
		return;

	// Ok, this is a leaf. Check its surfaces.
	if(pNode->contents >= 0)
	{
		mleaf_t *pLeaf = (mleaf_t*)pNode;

		if(pStruct->m_bOnlyVisible && pStruct->m_pCenterPVS)
		{
			if(pLeaf->cluster < 0)
				return;

			if(!(pStruct->m_pCenterPVS[pLeaf->cluster>>3] & (1 << (pLeaf->cluster&7))))
				return;
		}

		// First, add tris from displacements.
		for ( int i = 0; i < pLeaf->dispCount; i++ )
		{
			IDispInfo *pDispInfo = MLeaf_Disaplcement( pLeaf, i );
			pDispInfo->GetIntersectingSurfaces( pStruct );
		}

		// Next, add brush tris.
		AddIntersectingLeafSurfaces( pLeaf, pStruct );
		return;
	}
	
	// Recurse.
	float dot;
	cplane_t *plane = pNode->plane;
	if ( plane->type < 3 )
	{
		dot = (*pStruct->m_pCenter)[plane->type] - plane->dist;
	}
	else
	{
		dot = pStruct->m_pCenter->Dot(plane->normal) - plane->dist;
	}

	// Recurse into child nodes.
	if(dot > -pStruct->m_Radius)
		GetIntersectingSurfaces_R(pStruct, pNode->children[SIDE_FRONT]);
	
	if(dot < pStruct->m_Radius)
		GetIntersectingSurfaces_R(pStruct, pNode->children[SIDE_BACK]);
}


//-----------------------------------------------------------------------------
// slow routine to draw a physics model
// NOTE: very slow code!!! just for debugging!
//-----------------------------------------------------------------------------
void DebugDrawPhysCollide( const CPhysCollide *pCollide, IMaterial *pMaterial, const matrix3x4_t& transform, const color32 &color, bool drawAxes )
{
	if ( !pMaterial )
	{
		pMaterial = materials->FindMaterial("debug/debugwireframevertexcolor", TEXTURE_GROUP_OTHER);
	}

	CMatRenderContextPtr pRenderContext( materials );

	Vector *outVerts;
	int vertCount = physcollision->CreateDebugMesh( pCollide, &outVerts );
	if ( vertCount )
	{
		IMesh *pMesh = pRenderContext->GetDynamicMesh( true, nullptr, nullptr, pMaterial );

		CMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, vertCount/3 );

		for ( int j = 0; j < vertCount; j++ )
		{
			Vector out;
			VectorTransform( outVerts[j].Base(), transform, out.Base() );
			meshBuilder.Position3fv( out.Base() );
			meshBuilder.Color4ub( color.r, color.g, color.b, color.a );
			meshBuilder.TexCoord2f( 0, 0, 0 );
			meshBuilder.AdvanceVertex();
		}
		meshBuilder.End();
		pMesh->Draw();
	}
	physcollision->DestroyDebugMesh( vertCount, outVerts );

	// draw the axes
	if ( drawAxes )
	{
		Vector xaxis(10,0,0), yaxis(0,10,0), zaxis(0,0,10);
		Vector center;
		Vector out;

		MatrixGetColumn( transform, 3, center );
		IMesh *pMesh = pRenderContext->GetDynamicMesh( true, nullptr, nullptr, pMaterial );
		CMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_LINES, 3 );

		// X
		meshBuilder.Position3fv( center.Base() );
		meshBuilder.Color4ub( 255, 0, 0, 255 );
		meshBuilder.TexCoord2f( 0, 0, 0 );
		meshBuilder.AdvanceVertex();
		VectorTransform( xaxis.Base(), transform, out.Base() );
		meshBuilder.Position3fv( out.Base() );
		meshBuilder.Color4ub( 255, 0, 0, 255 );
		meshBuilder.TexCoord2f( 0, 0, 0 );
		meshBuilder.AdvanceVertex();

		// Y
		meshBuilder.Position3fv( center.Base() );
		meshBuilder.Color4ub( 0, 255, 0, 255 );
		meshBuilder.TexCoord2f( 0, 0, 0 );
		meshBuilder.AdvanceVertex();
		VectorTransform( yaxis.Base(), transform, out.Base() );
		meshBuilder.Position3fv( out.Base() );
		meshBuilder.Color4ub( 0, 255, 0, 255 );
		meshBuilder.TexCoord2f( 0, 0, 0 );
		meshBuilder.AdvanceVertex();

		// Z
		meshBuilder.Position3fv( center.Base() );
		meshBuilder.Color4ub( 0, 0, 255, 255 );
		meshBuilder.TexCoord2f( 0, 0, 0 );
		meshBuilder.AdvanceVertex();
		VectorTransform( zaxis.Base(), transform, out.Base() );
		meshBuilder.Position3fv( out.Base() );
		meshBuilder.Color4ub( 0, 0, 255, 255 );
		meshBuilder.TexCoord2f( 0, 0, 0 );
		meshBuilder.AdvanceVertex();
		meshBuilder.End();
		pMesh->Draw();
	}
}

//-----------------------------------------------------------------------------
//
// implementation of IVEngineHud
//
//-----------------------------------------------------------------------------

// UNDONE: Move this to hud export code, subsume previous functions
unsigned int IVEngineClient::GetEngineBuildNumber()
{ return GetHostVersion(); }

const char * IVEngineClient::GetProductVersionString()
{ return Sys_GetVersionString(); }





//-----------------------------------------------------------------------------
// Singleton
//-----------------------------------------------------------------------------
static IVEngineClient s_VEngineClient;
IVEngineClient *engineClient = &s_VEngineClient;
#include "engine_entry.h"
IVEngineClient &ks::eng::engine_client() { return s_VEngineClient; }


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
IVEngineClient::IVEngineClient()
{
}

IVEngineClient::~IVEngineClient()
{
}

int	IVEngineClient::GetIntersectingSurfaces(
	const model_t *model,
	const Vector &vCenter, 
	const float radius,
	const bool bOnlyVisible,
	SurfInfo *pInfos, 
	const int nMaxInfos)
{
	if ( !model )
		return 0;

	byte pvs[MAX_MAP_LEAFS/8];
	GetIntersectingSurfaces_Struct theStruct;
	theStruct.m_pModel = ( model_t * )model;
	theStruct.m_pCenter = &vCenter;
	theStruct.m_pCenterPVS = CM_Vis( pvs, sizeof(pvs), CM_LeafCluster( CM_PointLeafnum( vCenter ) ), DVIS_PVS );
	theStruct.m_Radius = radius;
	theStruct.m_bOnlyVisible = bOnlyVisible;
	theStruct.m_pInfos = pInfos;
	theStruct.m_nMaxInfos = nMaxInfos;
	theStruct.m_nSetInfos = 0;		

	// Go down the BSP.
	GetIntersectingSurfaces_R(
		&theStruct,
		&model->brush.pShared->nodes[ model->brush.firstnode ] );

	return theStruct.m_nSetInfos;
}

Vector	IVEngineClient::GetLightForPoint(const Vector &pos, bool bClamp)
{
	Vector vRet;
	ComputeLighting( pos, nullptr, bClamp, vRet, nullptr );
	return vRet;
}

Vector IVEngineClient::GetLightForPointFast(const Vector &pos, bool bClamp)
{
	Vector vRet;
	int leafIndex = CM_PointLeafnum(pos);
	vRet.Init();
	Vector cube[6];
	Mod_LeafAmbientColorAtPos( cube, pos, leafIndex );
	for ( int i = 0; i < 6; i++ )
	{
		vRet.x = fpmax(vRet.x, cube[i].x );
		vRet.y = fpmax(vRet.y, cube[i].y );
		vRet.z = fpmax(vRet.z, cube[i].z );
	}
	if ( bClamp )
	{
		if ( vRet.x > 1.0f )
			vRet.x = 1.0f;
		if ( vRet.y > 1.0f )
			vRet.y = 1.0f;
		if ( vRet.z > 1.0f )
			vRet.z = 1.0f;
	}
	return vRet;
}


void IVEngineClient::GetMouseDelta( float &x, float &y, bool bIgnoreNextMouseDelta )
{
	g_pLauncherMgr->GetMouseDelta( x, y, bIgnoreNextMouseDelta );
}

const char *IVEngineClient::ParseFile( const char *data, char *token, int maxlen )
{
	return ::COM_ParseFile( data, token, maxlen );
}

bool IVEngineClient::CopyLocalFile( const char *source, const char *destination )
{
	return ::COM_CopyFile( source, destination );
}

void IVEngineClient::GetScreenSize( int& w, int &h )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->GetWindowSize( w, h );
}

void IVEngineClient::ServerCmd( const char *szCmdString, bool bReliable )
{
	// info handling
	char buf[255];
	V_snprintf( buf, sizeof( buf ), "cmd %s", szCmdString );

	CCommand args;
	args.Tokenize( buf );
	Cmd_ForwardToServer( args, bReliable );
}

// NOTE: This code runs client commands *from the client*; it doesn't execute commands from the server.
//       You will want to use g_pVEngineServer->ClientCommand() for that, but that is subject to the
//       much more rigorous restriction of FCVAR_SERVER_CAN_EXECUTE since it is a remote command
//       execution path.
void IVEngineClient::ClientCmd( const char *szCmdString )
{
	cmd_source_t commandSrc = kCommandSrcClientCmd;

	// If we aren't restricting client commands, then this is just something "from code"
	if ( !GetBaseLocalClient().m_bRestrictClientCommands )
		commandSrc = kCommandSrcCode;
	
	Cbuf_AddText( Cbuf_GetCurrentPlayer(), szCmdString, commandSrc );
}

extern ConVar in_forceuser;

void IVEngineClient::ClientCmd_Unrestricted( const char *szCmdString, bool fromConsoleOrKeybind )
{
	int nSplitScreenPlayerSlot = 0;
	if ( splitscreen->IsValidSplitScreenSlot( in_forceuser.GetInt() ) )
	{
		nSplitScreenPlayerSlot = in_forceuser.GetInt();
	}

	ACTIVE_SPLITSCREEN_PLAYER_GUARD( nSplitScreenPlayerSlot );

	Cbuf_AddText( Cbuf_GetCurrentPlayer(), szCmdString, fromConsoleOrKeybind ? kCommandSrcUserInput : kCommandSrcCode );
}

void IVEngineClient::ClientCmd_Unrestricted( const char *szCmdString, bool fromConsoleOrKeybind, int nUserSlot, bool bCheckValidSlot )
{
	if ( nUserSlot < 0 || nUserSlot >= host_state.max_splitscreen_players )
	{
		return;
	}

	if ( bCheckValidSlot )
	{
		if ( !splitscreen->IsValidSplitScreenSlot( nUserSlot ) )
		{
			return;
		}
	}

	ACTIVE_SPLITSCREEN_PLAYER_GUARD( nUserSlot );

	Cbuf_AddText( Cbuf_GetCurrentPlayer(), szCmdString, fromConsoleOrKeybind ? kCommandSrcUserInput : kCommandSrcCode );
}

void IVEngineClient::SetRestrictServerCommands( bool bRestrict )
{
	GetBaseLocalClient().m_bRestrictServerCommands = bRestrict;
}

void IVEngineClient::SetRestrictClientCommands( bool bRestrict )
{
	GetBaseLocalClient().m_bRestrictClientCommands = bRestrict;
}

void IVEngineClient::ExecuteClientCmd( const char *szCmdString )
{
	Cbuf_AddText( Cbuf_GetCurrentPlayer(), szCmdString );
	Cbuf_Execute();
}

bool IVEngineClient::GetPlayerInfo( int ent_num, player_info_t *pinfo )
{
	ent_num--; // player list if offset by 1 from ents

	if ( ent_num >= GetBaseLocalClient().m_nMaxClients || ent_num < 0 )
	{
		V_memset( pinfo, 0, sizeof( player_info_t ) );
		return false;
	}

	contract_assert( GetBaseLocalClient().m_pUserInfoTable );
	if ( !GetBaseLocalClient().m_pUserInfoTable )
	{
		V_memset( pinfo, 0, sizeof( player_info_t ) );
		return false;
	}

	contract_assert( ent_num < GetBaseLocalClient().m_pUserInfoTable->GetNumStrings() );
	if ( ent_num >= GetBaseLocalClient().m_pUserInfoTable->GetNumStrings() )
	{
		V_memset( pinfo, 0, sizeof( player_info_t ) );
		return false;
	}

	player_info_t *pi = (player_info_t*) GetBaseLocalClient().m_pUserInfoTable->GetStringUserData( ent_num, nullptr );

	if ( !pi )
	{
		V_memset( pinfo, 0, sizeof( player_info_t ) );
		return false;
	}

	// Check the version of player info coming in
	uint64 iVersion = pi->version;
	if ( iVersion != CDLL_PLAYER_INFO_S_VERSION_CURRENT )
	{
		// This is "old version 1"
		player_info_t_version_1 * pi_old_version_1 = reinterpret_cast< player_info_t_version_1 * >( pi );
		pinfo->version = CDLL_PLAYER_INFO_S_VERSION_CURRENT;
		V_memcpy( &pinfo->xuid, &pi_old_version_1->xuid, sizeof( pi_old_version_1->xuid ) );
		V_memcpy( pinfo->name, pi_old_version_1->name, sizeof( pi_old_version_1->name ) );
		V_memcpy( &pinfo->userID, &pi_old_version_1->userID, sizeof( pi_old_version_1->userID ) );
		V_memcpy( pinfo->guid, pi_old_version_1->guid, sizeof( pi_old_version_1->guid ) );
		V_memcpy( &pinfo->friendsID, &pi_old_version_1->friendsID, sizeof( pi_old_version_1->friendsID ) );
		V_memcpy( pinfo->friendsName, pi_old_version_1->friendsName, sizeof( pi_old_version_1->friendsName ) );
		V_memcpy( &pinfo->fakeplayer, &pi_old_version_1->fakeplayer, sizeof( pi_old_version_1->fakeplayer ) );
		V_memcpy( &pinfo->ishltv, &pi_old_version_1->ishltv, sizeof( pi_old_version_1->ishltv ) );
		V_memcpy( pinfo->customFiles, pi_old_version_1->customFiles, sizeof( pi_old_version_1->customFiles ) );
		V_memcpy( &pinfo->filesDownloaded, &pi_old_version_1->filesDownloaded, sizeof( pi_old_version_1->filesDownloaded ) );
	}
	else
	{
		V_memcpy( pinfo, pi, sizeof( player_info_t ) );
	}

	return true;
}

client_textmessage_t *IVEngineClient::TextMessageGet( const char *pName )
{
	return ::TextMessageGet( pName );
}

bool IVEngineClient::Con_IsVisible( void )
{
	return ::Con_IsVisible();
}

int IVEngineClient::GetLocalPlayer( void )
{
	return GetLocalClient().m_nPlayerSlot + 1;
}

float IVEngineClient::GetLastTimeStamp( void )
{
	return GetBaseLocalClient().m_flLastServerTickTime;
}

int IVEngineClient::GetLastAcknowledgedCommand( void )
{
	return GetBaseLocalClient().command_ack;
}

int IVEngineClient::GetServerTick( void )
{
	return GetBaseLocalClient().GetServerTickCount();
}

bool IVEngineClient::MapHasHDRLighting( void)
{
	return modelloader->LastLoadedMapHasHDRLighting();
}

bool IVEngineClient::MapHasLightMapAlphaData( void)
{
	return modelloader->LastLoadedMapHasLightmapAlphaData();
}

const model_t *IVEngineClient::LoadModel( const char *pName, bool bProp )
{
	return modelloader->GetModelForName( pName, bProp ? IModelLoader::FMODELLOADER_DETAILPROP : IModelLoader::FMODELLOADER_CLIENTDLL );
}

CSentence *IVEngineClient::GetSentence( CAudioSource *pAudioSource )
{
	if (pAudioSource)
	{
		return pAudioSource->GetSentence();
	}
	return nullptr;
}

float IVEngineClient::GetSentenceLength( CAudioSource *pAudioSource )
{
	if (pAudioSource && pAudioSource->SampleRate() > 0 )
	{
		float length = (float)pAudioSource->SampleCount() / (float)pAudioSource->SampleRate();
		return length;
	}
	return 0.0f;
}

bool IVEngineClient::IsStreaming( CAudioSource *pAudioSource ) const
{
	if ( pAudioSource )
	{
		return pAudioSource->IsStreaming();
	}
	return false;
}

// FIXME, move entirely to client .dll
void IVEngineClient::GetViewAngles( QAngle& va )
{
	VectorCopy( GetLocalClient().viewangles, va );
}

void IVEngineClient::SetViewAngles( QAngle& va )
{
	if ( !va.IsValid() )
	{
		Warning( "CEngineClient::SetViewAngles:  rejecting invalid value [%f %f %f]\n", va.x, va.y, va.z );
		// Just zero it out
		GetLocalClient().viewangles = vec3_angle;
		return;
	}

	GetLocalClient().viewangles.x = AngleNormalize( va.x );
	GetLocalClient().viewangles.y = AngleNormalize( va.y );
	GetLocalClient().viewangles.z = AngleNormalize( va.z );
}

int IVEngineClient::GetMaxClients( void )
{
	return GetBaseLocalClient().m_nMaxClients;
}

void IVEngineClient::SetMapLoadFailed( bool bState )
{
	g_ServerGlobalVariables.bMapLoadFailed = bState;
}

bool IVEngineClient::MapLoadFailed( void )
{
	return g_ServerGlobalVariables.bMapLoadFailed;
}

void IVEngineClient::ReadConfiguration( const int iController, const bool readDefault )
{
	Host_ReadConfiguration( iController, readDefault );
}

const char *IVEngineClient::Key_LookupBinding( const char *pBinding )
{
	return ::Key_NameForBinding( pBinding );
}

const char *IVEngineClient::Key_BindingForKey( ButtonCode_t code )
{
	return ::Key_BindingForKey( code );
}

void IVEngineClient::Key_SetBinding( ButtonCode_t code, const char *pBinding )
{
	::Key_SetBinding( code, pBinding );
}

void IVEngineClient::StartKeyTrapMode( void )
{
	Key_StartTrapMode();
}

bool IVEngineClient::CheckDoneKeyTrapping( ButtonCode_t &code )
{
	return Key_CheckDoneTrapping( code );
}

bool IVEngineClient::IsInGame( void )
{
	return GetBaseLocalClient().IsActive();
}

bool IVEngineClient::IsConnected( void )
{
	return GetBaseLocalClient().IsConnected();
}

bool IVEngineClient::GameHasShutdownAndFlushedMemory( void )
{
	return HostState_GameHasShutDownAndFlushedMemory();
}

bool IVEngineClient::IsDrawingLoadingImage( void )
{
	return scr_drawloading;
}

void IVEngineClient::HideLoadingPlaque( void )
{
	// Now the client DLL should let us actually shutdown the loading plaque
	if ( !scr_drawloading )
	{
		DevWarning( "Attempted to HideLoadingPlaque when not loading...\n" );
	}
	if ( g_ClientDLL && !g_ClientDLL->ShouldHideLoadingPlaque() )
	{
		DevWarning( "Attempted to HideLoadingPlaque when client prevents hiding loading plaque...\n" );
	}

	// Shutdown the plaque
	SCR_EndLoadingPlaque();
}

void IVEngineClient::Con_NPrintfV( int pos, const char *fmt, std::va_list argptr )
{
	char		text[4096];
	V_vsnprintf(text, sizeof( text ), fmt, argptr);

	::Con_NPrintf( pos, "%s", text );
}

void IVEngineClient::Con_NXPrintfV( const struct con_nprint_s *info, const char *fmt, std::va_list argptr )
{
	char		text[4096];
	V_vsnprintf(text, sizeof( text ), fmt, argptr);

	::Con_NXPrintf( info, "%s", text );
}

IMaterial *IVEngineClient::TraceLineMaterialAndLighting( const Vector &start, const Vector &end, 
		                                 Vector &diffuseLightColor, Vector &baseColor )
{
	return BrushModel_GetLightingAndMaterial( start, end, diffuseLightColor, baseColor );
}

int	IVEngineClient::IsBoxVisible( const Vector& mins, const Vector& maxs ) 
{
	return CM_BoxVisible( mins, maxs, Map_VisCurrent(), CM_ClusterPVSSize() );
}

int	IVEngineClient::IsBoxInViewCluster( const Vector& mins, const Vector& maxs )
{
	// See comments in Map_VisCurrentCluster for why we might get a negative number.
	int curCluster = Map_VisCurrentCluster();
	if ( curCluster < 0 )
		return false;

	byte pvs[MAX_MAP_LEAFS/8];
	const byte *ppvs = CM_Vis( pvs, sizeof(pvs), curCluster, DVIS_PVS );
	return CM_BoxVisible(mins, maxs, ppvs, sizeof(pvs) );
}

void IVEngineClient::Sound_ExtraUpdate( void )
{
	// On xbox, sound is mixed on another thread, this is not necessary ever

	S_ExtraUpdate();
}


bool IVEngineClient::CullBox ( const Vector& mins, const Vector& maxs )
{
	return g_Frustum.CullBox( mins, maxs );
}

const char *IVEngineClient::GetGameDirectory( void )
{
	return com_gamedir;
}

const char *IVEngineClient::GetModDirectory( void )
{
	return COM_GetModDirectory();
}

const VMatrix& IVEngineClient::WorldToScreenMatrix()
{
	// FIXME: this is only valid if we're currently rendering.  If not, it should use the player, or it really should pass one in.
	return g_EngineRenderer->WorldToScreenMatrix();
}

const VMatrix& IVEngineClient::WorldToViewMatrix()
{
	// FIXME: this is only valid if we're currently rendering.  If not, it should use the player, or it really should pass one in.
	return g_EngineRenderer->ViewMatrix();
}

// Loads a game lump off disk
int	IVEngineClient::GameLumpVersion( int lumpId ) const
{
	return Mod_GameLumpVersion( lumpId ); 
}

int	IVEngineClient::GameLumpSize( int lumpId ) const 
{ 
	return Mod_GameLumpSize( lumpId ); 
}

bool IVEngineClient::LoadGameLump( int lumpId, void* pBuffer, int size ) 
{ 
	return Mod_LoadGameLump( lumpId, pBuffer, size ); 
}

// Returns the number of leaves in the level
int	IVEngineClient::LevelLeafCount() const
{
	return host_state.worldbrush->numleafs;
}

static void SetNodeFlagBits( mnode_t *node )
{
	if ( node->contents < 0 )								// has children
	{
		SetNodeFlagBits( node->children[0] );
		SetNodeFlagBits( node->children[1] );
		node->flags = 
			( node->flags & ( LEAF_FLAGS_SKY | LEAF_FLAGS_SKY2D | LEAF_FLAGS_RADIAL ) ) |
			node->children[0]->flags | node->children[1]->flags;
	}
}



void IVEngineClient::SetLeafFlag( int nLeafIndex, int nFlagBits )
{
	contract_assert( nLeafIndex < host_state.worldbrush->numleafs );
	host_state.worldbrush->leafs[nLeafIndex].flags |= nFlagBits;
}

void IVEngineClient::RecalculateBSPLeafFlags( void )
{
	SetNodeFlagBits( host_state.worldbrush->nodes );
}


ISpatialQuery* IVEngineClient::GetBSPTreeQuery()
{
	return g_pToolBSPTree;
}

// Convert texlight to gamma...
void IVEngineClient::LinearToGamma( float* linear, float* gamma )
{
	gamma[0] = LinearToTexture( linear[0] ) / 255.0f;
	gamma[1] = LinearToTexture( linear[1] ) / 255.0f;
	gamma[2] = LinearToTexture( linear[2] ) / 255.0f;
}

// Get the lightstyle value
float IVEngineClient::LightStyleValue( int style )
{
	return ::LightStyleValue( style );
}


void IVEngineClient::DrawPortals()
{
	R_DrawPortals();
}

// Computes light due to dynamic lighting at a point
// If the normal isn't specified, then it'll return the maximum lighting
void IVEngineClient::ComputeDynamicLighting( Vector const& pt, Vector const* pNormal, Vector& color )
{
	::ComputeDynamicLighting( pt, pNormal, color );
}

// Computes light due to dynamic lighting at a point
// If the normal isn't specified, then it'll return the maximum lighting
void IVEngineClient::ComputeLighting( const Vector& pt, const Vector* pNormal, bool bClamp, Vector& color, Vector *pBoxColors )
{
	::ComputeLighting( pt, pNormal, bClamp, false, color, pBoxColors );
}


// Computes an ambient cube that includes ALL dynamic lights
void IVEngineClient::ComputeLightingCube( const Vector& pt, bool bClamp, Vector *pBoxColors )
{
	Vector dummy;
	::ComputeLighting( pt, nullptr, bClamp, true, dummy, pBoxColors );
}

// Returns the color of the ambient light
void IVEngineClient::GetAmbientLightColor( Vector& color )
{
	dworldlight_t* pWorldLight = FindAmbientLight();
	if (!pWorldLight)
		color.Init( 0, 0, 0 );
	else
		VectorCopy( pWorldLight->intensity, color );
}

// Returns the dx support level
int	IVEngineClient::GetDXSupportLevel()
{
	return g_pMaterialSystemHardwareConfig->GetDXSupportLevel();
}

bool IVEngineClient::SupportsHDR()
{
	// deprecated.
//	Assert( 0 );
	return false;
}

void IVEngineClient::GetChapterName( char *pchBuff, int iMaxLength )
{
	if ( pchBuff && iMaxLength > 0 ) pchBuff[0] = 0;
}

char const *IVEngineClient::GetLevelName( void )
{
	if ( sv.IsDedicated() )
	{
		return "Dedicated Server";
	}
	else if ( !GetBaseLocalClient().IsConnected() )
	{
		return "";
	}

	return GetBaseLocalClient().m_szLevelName;
}

char const *IVEngineClient::GetLevelNameShort( void )
{
	if ( sv.IsDedicated() )
	{
		return "dedicated";
	}
	else if ( !GetBaseLocalClient().IsConnected() )
	{
		return "";
	}

	return GetBaseLocalClient().m_szLevelNameShort;
}

char const *IVEngineClient::GetMapGroupName( void )
{	
	if ( !GetBaseLocalClient().IsConnected() )
	{
		return "";
	}

	return GetBaseLocalClient().m_szMapGroupName;
}

bool IVEngineClient::IsLevelMainMenuBackground( void )
{
	return sv.IsLevelMainMenuBackground();
}

void IVEngineClient::GetMainMenuBackgroundName( char *dest, int destlen )
{
	CL_GetBackgroundLevelName( dest, destlen, false );
}

void IVEngineClient::GetStartupImage( char *dest, int destlen )
{
	CL_GetStartupImage( dest, destlen );
}

bool IVEngineClient::IsUsingLocalNetworkBackdoor()
{
	return ( g_pLocalNetworkBackdoor != nullptr );
}

// Occlusion system control
void IVEngineClient::SetOcclusionParameters( const OcclusionParams_t &params )
{
	OcclusionSystem()->SetOcclusionParameters( params.m_flMaxOccludeeArea, params.m_flMinOccluderArea );
}

//-----------------------------------------------------------------------------
// Purpose: Takes a trackerID and returns which player slot that user is in
//			returns 0 if no player found with that ID
//-----------------------------------------------------------------------------
int	IVEngineClient::GetPlayerForUserID(int userID)
{
	if ( !GetBaseLocalClient().m_pUserInfoTable )
		return 0;

	for ( int i = 0; i < GetBaseLocalClient().m_nMaxClients; i++ )
	{
		// [mhansen] We send the user info in big endian... so here we do what L4D did
		int iEntIndex = i + 1;
		player_info_t ent_info;

		if ( GetPlayerInfo( iEntIndex, &ent_info ) && ent_info.userID == userID )
			return iEntIndex;
	}

	return 0;
}

struct IVoiceTweak_s *IVEngineClient::GetVoiceTweakAPI( void )
{
	return &g_VoiceTweakAPI;
}
void IVEngineClient::SetVoiceCasterID( uint32 casterID )
{
	Voice_SetCaster( casterID );
}

void IVEngineClient::EngineStats_BeginFrame( void )
{
	g_EngineStats.BeginFrame();
}

void IVEngineClient::EngineStats_EndFrame( void )
{
	g_EngineStats.EndFrame();
}

void IVEngineClient::FireEvents()
{
	// Run any events queued up for this frame
	CL_FireEvents();
}

void IVEngineClient::ClearEvents()
{
	// clear any queued up events
	GetBaseLocalClient().events.clear();
}

void IVEngineClient::CheckPoint( const char *pName )
{
	GetTestScriptMgr()->CheckPoint( pName );
}

int IVEngineClient::GetLeavesArea( unsigned short *pLeaves, int nLeaves )
{
	if ( nLeaves == 0 )
		return -1;

	int iArea = host_state.worldbrush->leafs[pLeaves[0]].area;
	for ( int i=1; i < nLeaves; i++ )
	{
		int iTestArea = host_state.worldbrush->leafs[pLeaves[i]].area;
		if ( iTestArea != iArea )
			return -1;
	}

	return iArea;
}

bool IVEngineClient::DoesBoxTouchAreaFrustum( const Vector &mins, const Vector &maxs, int iArea )
{
	const Frustum_t *pFrustum = GetAreaFrustum( iArea );
	return !pFrustum->CullBox( mins, maxs );
}

int IVEngineClient::GetFrustumList( Frustum_t **pList, int listMax )
{
	pList[0] = &g_Frustum;
	int count = GetAllAreaFrustums( pList + 1, listMax-1 );
	return count+1;
}

bool IVEngineClient::ShouldUseAreaFrustum( int area )
{
	return R_ShouldUseAreaFrustum( area );
}

//-----------------------------------------------------------------------------
// Sets the hearing origin
//-----------------------------------------------------------------------------
void IVEngineClient::SetAudioState( const AudioState_t &audioState )
{
	Host_SetAudioState( audioState );
}


//-----------------------------------------------------------------------------
//
// Sentence API
//
//-----------------------------------------------------------------------------

int IVEngineClient::SentenceGroupPick( int groupIndex, char *name, int nameLen )
{
	return VOX_GroupPick( groupIndex, name, nameLen );
}


int IVEngineClient::SentenceGroupPickSequential( int groupIndex, char *name, int nameLen, int sentenceIndex, int reset )
{
	return VOX_GroupPickSequential( groupIndex, name, nameLen, sentenceIndex, reset );
}

int IVEngineClient::SentenceIndexFromName( const char *pSentenceName )
{
	int sentenceIndex = -1;
	
	VOX_LookupString( pSentenceName, &sentenceIndex );
	
	return sentenceIndex;
}

const char *IVEngineClient::SentenceNameFromIndex( int sentenceIndex )
{
	return VOX_SentenceNameFromIndex( sentenceIndex );
}


int IVEngineClient::SentenceGroupIndexFromName( const char *pGroupName )
{
	return VOX_GroupIndexFromName( pGroupName );
}

const char *IVEngineClient::SentenceGroupNameFromIndex( int groupIndex )
{
	return VOX_GroupNameFromIndex( groupIndex );
}


float IVEngineClient::SentenceLength( int sentenceIndex )
{
	return VOX_SentenceLength( sentenceIndex );
}

void IVEngineClient::DebugDrawPhysCollide( const CPhysCollide *pCollide, IMaterial *pMaterial, const matrix3x4_t& transform, const color32 &color )
{
	::DebugDrawPhysCollide( pCollide, pMaterial, transform, color, false );
}

// Activates/deactivates an occluder...
void IVEngineClient::ActivateOccluder( int nOccluderIndex, bool bActive )
{
	OcclusionSystem()->ActivateOccluder( nOccluderIndex, bActive );
}

bool IVEngineClient::IsOccluded( int occlusionViewId, const Vector &vecAbsMins, const Vector &vecAbsMaxs )
{
	return OcclusionSystem()->IsOccluded( occlusionViewId, vecAbsMins, vecAbsMaxs );
}

int	IVEngineClient::GetOcclusionViewId() const
{
	return OcclusionSystem()->GetViewId();
}



INetChannel *IVEngineClient::GetNetChannelInfo( void )
{
	return GetBaseLocalClient().m_NetChannel;
}

bool IVEngineClient::IsPlayingDemo( void )
{
	return demoplayer->IsPlayingBack();
}

bool IVEngineClient::IsRecordingDemo( void )
{
	return demorecorder->IsRecording();
}

bool IVEngineClient::IsPlayingTimeDemo( void )
{
	return demoplayer->IsPlayingTimeDemo();
}

CDemoPlaybackParameters_t const * IVEngineClient::GetDemoPlaybackParameters()
{
	return demoplayer->GetDemoPlaybackParameters();
}

bool IVEngineClient::IsDemoSkipping()
{
	return demoplayer->IsSkipping();
}

int IVEngineClient::GetConnectionDataProtocol() const
{
	return GetBaseLocalClient().m_nServerInfoMsgProtocol;
}

bool IVEngineClient::EngineGotvSyncPacket( const ks::net::CEngineGotvSyncPacket *pPkt )
{
	return false;
}


void IVEngineClient::SetDemoImportantEventData( const KeyValues *pData )
{
	demoplayer->SetImportantEventData( pData );
}

bool IVEngineClient::IsPaused( void )
{
	return  GetBaseLocalClient().IsPaused();
}

float  IVEngineClient::GetTimescale( void ) const
{
	extern float CL_GetHltvReplayTimeScale();
	return sv.GetTimescale() * host_timescale.GetFloat() * CL_GetHltvReplayTimeScale();
}

bool IVEngineClient::IsTakingScreenshot( void )
{
	return cl_takesnapshot;
}

extern bool cl_takesnapshot;
int IVEngineClient::GetDemoRecordingTick( void )	
{
	return demorecorder->GetRecordingTick();
}

int IVEngineClient::GetDemoPlaybackTick( void )
{
	return demoplayer->GetPlaybackTick();
}

int IVEngineClient::GetDemoPlaybackStartTick( void )
{
	return demoplayer->GetPlaybackStartTick();
}

float IVEngineClient::GetDemoPlaybackTimeScale( void )
{
	return demoplayer->GetPlaybackTimeScale();
}

int IVEngineClient::GetDemoPlaybackTotalTicks( void )
{
	return demoplayer->GetDemoStream()->GetTotalTicks();
}

bool IVEngineClient::IsHLTV( void )
{
	return GetBaseLocalClient().ishltv || GetBaseLocalClient().GetHltvReplayDelay() > 0;
}

bool IVEngineClient::IsReplay( void )
{
	return false;
}

void IVEngineClient::GetUILanguage( char *dest, int destlen )
{
	const char *pStr = cl_language.GetString();
	if ( pStr )
	{
		V_strncpy( dest, pStr, destlen );
	}
	else
	{
		dest[0] = 0;
	}
}

//-----------------------------------------------------------------------------
// Can skybox be seen from a particular point?
//-----------------------------------------------------------------------------
SkyboxVisibility_t IVEngineClient::IsSkyboxVisibleFromPoint( const Vector &vecPoint )
{
	// In the mat_fullbright 1 case, it's always visible 
	// (we may have no lighting in the level, and vrad is where LEAF_FLAGS_SKY is computed)
	if ( g_pMaterialSystemConfig->nFullbright == 1 )
		return SKYBOX_3DSKYBOX_VISIBLE;

	int nLeaf = CM_PointLeafnum( vecPoint );
	int nFlags = GetCollisionBSPData()->map_leafs[nLeaf].flags;
	if ( nFlags & LEAF_FLAGS_SKY )
		return SKYBOX_3DSKYBOX_VISIBLE;
	return ( nFlags & LEAF_FLAGS_SKY2D ) ? SKYBOX_2DSKYBOX_VISIBLE : SKYBOX_NOT_VISIBLE;
}

const char* IVEngineClient::GetMapEntitiesString()
{
	return CM_EntityString();
}

bool IVEngineClient::IsInEditMode( void )
{
	return g_bInEditMode;
}

float IVEngineClient::GetScreenAspectRatio( int viewportWidth, int viewportHeight )
{
	return GetScreenAspect( viewportWidth, viewportHeight );
}

int IVEngineClient::GetAppID()
{
	return GetGameAppID();
}

void IVEngineClient::SetOverlayBindProxy( int iOverlayID, void *pBindProxy )
{
	OverlayMgr()->SetOverlayBindProxy( iOverlayID, pBindProxy );
}

//-----------------------------------------------------------------------------
// Returns true if copy occured
//-----------------------------------------------------------------------------
bool IVEngineClient::CopyFrameBufferToMaterial( const char *pMaterialName )
{
	// not for PC
	contract_assert( 0 );
	return false;
}


//-----------------------------------------------------------------------------
// Used by the color correction UI
//-----------------------------------------------------------------------------
void IVEngineClient::GrabPreColorCorrectedFrame( int x, int y, int width, int height )
{
	colorcorrectiontools->GrabPreColorCorrectedFrame( x, y, width, height );
}

//-----------------------------------------------------------------------------
// Is hammer running?
//-----------------------------------------------------------------------------
bool IVEngineClient::IsHammerRunning( ) const
{
	return InEditMode();
}



//-----------------------------------------------------------------------------
// Called by the client to determine violence settings for things like ragdoll
// fading.
//-----------------------------------------------------------------------------
bool IVEngineClient::IsLowViolence()
{
	return g_bLowViolence;
}

//-----------------------------------------------------------------------------
// Called by gameui to hint the engine that an exiting process has started.
// The Engine needs to stabilize to a safe quiet state. More frames are going
// to and have to run, but the true exit will occur.
//-----------------------------------------------------------------------------
void IVEngineClient::StartXboxExitingProcess()
{
	// not for PC
	return;
}


//-----------------------------------------------------------------------------
// Purpose: Xbox storage device stubs (not used on PC/Linux)
//-----------------------------------------------------------------------------
uint IVEngineClient::OnStorageDeviceAttached( int iController )
{
	return 0;
}

void IVEngineClient::OnStorageDeviceDetached( int iController )
{
}

void IVEngineClient::FinishContainerWrites( int iController )
{
}

void IVEngineClient::ResetDemoInterpolation( void )
{
	if( demorecorder->IsRecording() )
		demorecorder->ResetDemoInterpolation();
	if (demoplayer->IsPlayingBack() )
		demoplayer->ResetDemoInterpolation();
}

// For non-split screen games this will always be zero
int IVEngineClient::GetActiveSplitScreenPlayerSlot()
{
	return GET_ACTIVE_SPLITSCREEN_SLOT();
}

int IVEngineClient::SetActiveSplitScreenPlayerSlot( int slot )
{
	return splitscreen->SetActiveSplitScreenPlayerSlot( slot );
}

int IVEngineClient::GetSplitScreenPlayer( int nSlot )
{
	return splitscreen->GetSplitScreenPlayerEntity( nSlot );
}

bool IVEngineClient::SetLocalPlayerIsResolvable( char const *pchContext, int nLine, bool bResolvable )
{
	return splitscreen->SetLocalPlayerIsResolvable( pchContext, nLine, bResolvable );
}

bool IVEngineClient::IsLocalPlayerResolvable()
{
	return splitscreen->IsLocalPlayerResolvable();
}

bool IVEngineClient::IsSplitScreenActive()
{
	// Need a smarter way of doing this
	for ( int i = 1; i < splitscreen->GetNumSplitScreenPlayers(); i++ )
	{
		if ( splitscreen->IsValidSplitScreenSlot( i ) )
		{
			return true;
		}
	}

	return false;
}

bool IVEngineClient::IsValidSplitScreenSlot( int nSlot )
{
	return splitscreen->IsValidSplitScreenSlot( nSlot );
}

int IVEngineClient::FirstValidSplitScreenSlot()
{
	return splitscreen->FirstValidSplitScreenSlot();
}

int	IVEngineClient::NextValidSplitScreenSlot( int nPreviousSlot )
{
	return splitscreen->NextValidSplitScreenSlot( nPreviousSlot );
}

ISPSharedMemory *IVEngineClient::GetSinglePlayerSharedMemorySpace( const char *szName, int ent_num )
{
	return g_pSinglePlayerSharedMemoryManager->GetSharedMemory( szName, ent_num );
}


void IVEngineClient::RegisterDemoCustomDataCallback( string_t szCallbackSaveID, pfnDemoCustomDataCallback pCallback )
{
	if( demorecorder->IsRecording() )
	{
		Warning( "Late registration of demo custom data callback.\n" );
		contract_assert( false && "Late registration of demo custom data callback." );
	}

	//binary search for the callback address. Couldn't directly use UtlSortVector because of the need to pair data and sort by only the callback
	int start = 0, end = std::ssize( g_RegisteredDemoCustomDataCallbacks ) - 1;
	RegisteredDemoCustomDataCallbackPair_t *pEntries = g_RegisteredDemoCustomDataCallbacks.data();
	while (start <= end)
	{
		int mid = (start + end) >> 1;
		if ( pEntries[mid].pCallback < pCallback )
		{
			start = mid + 1;
		}
		else if ( pCallback < pEntries[mid].pCallback )
		{
			end = mid - 1;
		}
		else
		{
			//found the entry already
			Warning( "Double registration of demo custom data callback.\n" );
			contract_assert( false && "Double registration of demo custom data callback." );
			return;
		}
	}

	RegisteredDemoCustomDataCallbackPair_t addPair;
	addPair.pCallback = pCallback;
	addPair.szSaveID = szCallbackSaveID;
	g_RegisteredDemoCustomDataCallbacks.insert( g_RegisteredDemoCustomDataCallbacks.begin() + start, addPair );
}


void IVEngineClient::RecordDemoCustomData( pfnDemoCustomDataCallback pCallback, const void *pData, std::size_t iDataLength )
{
	contract_assert( demorecorder->IsRecording() );
	if( !demorecorder->IsRecording() )
	{
		Warning( "IEngineClient::RecordDemoCustomData(): Not recording a demo.\n" );
		contract_assert( false && "IEngineClient::RecordDemoCustomData(): Not recording a demo." );
	}

	//binary search for the callback address. Couldn't directly use UtlSortVector because of the need to pair data and sort by only the callback
	int start = 0, end = std::ssize( g_RegisteredDemoCustomDataCallbacks ) - 1;
	RegisteredDemoCustomDataCallbackPair_t *pEntries = g_RegisteredDemoCustomDataCallbacks.data();
	while (start <= end)
	{
		int mid = (start + end) >> 1;
		if ( pEntries[mid].pCallback < pCallback )
		{
			start = mid + 1;
		}
		else if ( pCallback < pEntries[mid].pCallback )
		{
			end = mid - 1;
		}
		else
		{
			//record the data
			demorecorder->RecordCustomData( mid, pData, iDataLength );
			return;
		}
	}

	Warning( "Demo recording custom data for unregistered callback.\n" );
	contract_assert( false && "Demo recording custom data for unregistered callback." );
}

void IVEngineClient::SetTimescale( float flTimescale )
{
	sv.SetTimescale( flTimescale );
}

extern void *g_pGamestatsData;
void IVEngineClient::SetGamestatsData( void *pGamestatsData )
{
	g_pGamestatsData = pGamestatsData;
}

void *IVEngineClient::GetGamestatsData()
{
	return g_pGamestatsData;
}

const char *IVEngineClient::Key_LookupBindingEx( const char *pBinding, int iUserId, int iStartCount, BindingLookupOption_t nFlags )
{
	return ::Key_NameForBinding( pBinding, iUserId, iStartCount, nFlags );
}

int	IVEngineClient::Key_CodeForBinding( const char *pBinding, int iUserId, int iStartCount, BindingLookupOption_t nFlags )
{
	return ::Key_CodeForBinding( pBinding, iUserId, iStartCount, nFlags );
}


// --------------------------------------------------------------------
// ADSP
// --------------------------------------------------------------------
bool IVEngineClient::DSPGetCurrentDASRoomNew(void)
{
	return S_DSPGetCurrentDASRoomNew();
}
bool IVEngineClient::DSPGetCurrentDASRoomChanged(void)
{
	return S_DSPGetCurrentDASRoomChanged();
}
bool IVEngineClient::DSPGetCurrentDASRoomSkyAbove(void)
{
	return S_DSPGetCurrentDASRoomSkyAbove();
}
float IVEngineClient::DSPGetCurrentDASRoomSkyPercent(void)
{
	return S_DSPGetCurrentDASRoomSkyPercent();
}

// --------------------------------------------------------------------
// soundmixer
// --------------------------------------------------------------------
void IVEngineClient::SetMixGroupOfCurrentMixer( const char *szgroupname, const char *szparam, float val, int setMixerType )
{
	S_SetMixGroupOfCurrentMixer (szgroupname, szparam, val, setMixerType );
}

int IVEngineClient::GetMixGroupIndex( const char *szmixgroupname )
{
	return  S_GetMixGroupIndex( szmixgroupname );
}
int IVEngineClient::GetMixLayerIndex( const char *szmixlayername )
{
	return  S_GetMixLayerIndex( szmixlayername );
}

void IVEngineClient::SetMixLayerLevel( int index, float level )
{
	S_SetMixLayerLevel( index, level );
}

void IVEngineClient::SetMixLayerTriggerFactor( const char *pLayerName, const char *pMixGroupName, float flFactor )
{
	S_SetMixLayerTriggerFactor( pLayerName, pMixGroupName, flFactor );
}

void IVEngineClient::SetMixLayerTriggerFactor( int nLayerIndex, int nMixGroupIndex, float flFactor )
{
	S_SetMixLayerTriggerFactor( nLayerIndex, nMixGroupIndex, flFactor );
}

bool IVEngineClient::SOSSetOpvarFloat( const char *pOpVarName, float flValue )
{
	return S_SOSSetOpvarFloat( pOpVarName, flValue );
}
bool IVEngineClient::SOSGetOpvarFloat( const char *pOpVarName, float &flValue )
{
	return S_SOSGetOpvarFloat( pOpVarName, flValue );
}

// --------------------------------------------------------------------
// 
// --------------------------------------------------------------------

bool IVEngineClient::IsCreatingReslist()
{
	return MapReslistGenerator().IsEnabled();
}

void IVEngineClient::UpdateDAndELights( void )
{
	CL_UpdateDAndELights( false );
}

int IVEngineClient::GetBugSubmissionCount( void ) const
{
	return 0;
}

void IVEngineClient::ClearBugSubmissionCount( void )
{
}

bool IVEngineClient::DoesLevelContainWater()	const
{
	return host_state.worldbrush->numleafwaterdata != 0;
}

float Host_GetServerSimulationFrameTime();
float IVEngineClient::GetServerSimulationFrameTime() const
{
	return Host_GetServerSimulationFrameTime();
}

//-----------------------------------------------------------------------------
// Adds a handle to the list of entities to update when a partition query occurs
//-----------------------------------------------------------------------------
void IVEngineClient::SolidMoved( IClientEntity *pSolidEnt, ICollideable *pSolidCollide, const Vector* pPrevAbsOrigin, bool accurateBboxTriggerChecks )
{
	CL_SolidMoved( pSolidEnt, pSolidCollide, pPrevAbsOrigin, accurateBboxTriggerChecks );
}

void IVEngineClient::TriggerMoved( IClientEntity *pTriggerEnt, bool accurateBboxTriggerChecks )
{
	CL_TriggerMoved( pTriggerEnt, accurateBboxTriggerChecks );
}

void IVEngineClient::ComputeLeavesConnected( const Vector &vecOrigin, int nCount, const int *pLeaves, bool *pIsConnected )
{
	CM_LeavesConnected( vecOrigin, nCount, pLeaves, pIsConnected );
}

void IVEngineClient::SetBlurFade( float scale )
{
	g_ClientDLL->SetBlurFade( scale );
}

bool IVEngineClient::IsTransitioningToLoad( void )
{
	return HostState_IsTransitioningToLoad();
}

void IVEngineClient::SearchPathsChangedAfterInstall( void )
{
	// close caption system needs to re-establish
	g_ClientDLL->ResetHudCloseCaption();
}

void IVEngineClient::ConfigureSystemLevel( int nCPULevel, int nGPULevel )
{
	StaticPropMgr()->ConfigureSystemLevel( nCPULevel, nGPULevel );
	OverlayMgr()->UpdateOverlayRenderLevels( nCPULevel, nGPULevel );
}

void IVEngineClient::SetConnectionPassword( char const *pchCurrentPW )
{
	GetBaseLocalClient().SetConnectionPassword( pchCurrentPW );
}

void IVEngineClient::ServerCmdKeyValues( KeyValues *pKeyValues )
{
	GetLocalClient().SendServerCmdKeyValues( pKeyValues );
}

void IVEngineClient::SendMessageToServer( INetMessage *pMessage, bool bForceReliable, bool bVoice )
{
	GetLocalClient().SendNetMsg( *pMessage, bForceReliable, bVoice );
}


void IVEngineClient::SetPitchScale( float flPitchScale )
{
	S_SoundSetPitchScale( flPitchScale );
}

float IVEngineClient::GetPitchScale( void )
{
	return S_SoundGetPitchScale();
}
bool IVEngineClient::LoadFilmmaker()
{
	return false;
}

void IVEngineClient::UnloadFilmmaker()
{
}

bool IVEngineClient::SpherePaintSurface( const model_t *pModel, const Vector& vPosition, BYTE colorIndex, float flSphereRadius, float flPaintCoatPercent )
{
	return ShootPaintSphere( pModel, vPosition, colorIndex, flSphereRadius, flPaintCoatPercent );
}

bool IVEngineClient::HasPaintmap()
{
	return g_PaintManager.m_bShouldRegister;
}


void IVEngineClient::PaintAllSurfaces( BYTE color )
{
	g_PaintManager.PaintAllSurfaces( color );
}


void IVEngineClient::EnablePaintmapRender()
{
	ConVar *cv = g_pCVar->FindVar("mat_paint_enabled");
	if (cv)
	{
		cv->SetValue("1");
	}
}

void IVEngineClient::SphereTracePaintSurface( const model_t *pModel, const Vector& vPosition, const Vector& vContactNormal, float flSphereRadius, std::vector< BYTE >& surfColors )
{
	TracePaintSphere( pModel, vPosition, vContactNormal, flSphereRadius, surfColors );
}


void IVEngineClient::RemoveAllPaint()
{
	g_PaintManager.RemoveAllPaint();
}


void IVEngineClient::RemovePaint( const model_t *pModel )
{
	g_PaintManager.RemovePaint( pModel );
}


bool IVEngineClient::IsClientLocalToActiveServer()
{
	return sv.IsActive() || sv.IsLoading();
}

bool IVEngineClient::IsActiveApp( void )
{
	return game->IsActiveApp();
}

// Callback for LevelInit to tick the progress bar during time consuming operations
void IVEngineClient::TickProgressBar()
{
	EngineUI()->UpdateProgressBar( PROGRESS_DEFAULT );
}

// Returns the requested input context
InputContextHandle_t IVEngineClient::GetInputContext( EngineInputContextId_t id )
{
	switch( id )
	{
	case ENGINE_INPUT_CONTEXT_GAME:
		return GetGameInputContext();

	case ENGINE_INPUT_CONTEXT_GAMEUI:
		return EngineUI()->GetGameUIInputContext();
	}

	return INPUT_CONTEXT_HANDLE_INVALID;
}

constexpr auto MAX_GENERIC_MEMORY_STATS = 64;
GenericMemoryStat_t g_EngineMemStats[MAX_GENERIC_MEMORY_STATS];
int g_nEngineMemStats = 0;
static inline int AddGenericMemoryStat( const char *name, int value )
{
	contract_assert( g_nEngineMemStats < MAX_GENERIC_MEMORY_STATS );
	if ( g_nEngineMemStats < MAX_GENERIC_MEMORY_STATS )
	{
		g_EngineMemStats[ g_nEngineMemStats ].name  = name;
		g_EngineMemStats[ g_nEngineMemStats ].value = value;
		g_nEngineMemStats++;
	}
	return g_nEngineMemStats;
}

int IVEngineClient::GetGenericMemoryStats( GenericMemoryStat_t **ppMemoryStats )
{
	if ( !ppMemoryStats )
		return 0;
	g_nEngineMemStats = 0;

	AddGenericMemoryStat( "Hunk", Hunk_Size() );


	*ppMemoryStats = &g_EngineMemStats[0];
	return g_nEngineMemStats;
}

void IVEngineClient::AudioLanguageChanged()
{
	S_PurgeSoundsDueToLanguageChange();
}

void IVEngineClient::StartLoadingScreenForCommand( const char* command )
{
	EngineUI()->StartLoadingScreenForCommand( command );
}

void IVEngineClient::StartLoadingScreenForKeyValues( KeyValues* keyValues )
{
	EngineUI()->StartLoadingScreenForKeyValues( keyValues );
}


int	IVEngineClient::GetClientVersion() const
{
	return ::GetClientVersion();
}

float IVEngineClient::GetSafeZoneXMin( void ) const
{
	float flMin = 0.85f;

	int nHeight = videomode->GetModeHeight();
	int nWidth = videomode->GetModeWidth();
	if ( (float)nHeight / (float)nWidth < 0.26f )
		flMin = 0.28f;
	else if ( (float)nHeight / (float)nWidth < 0.56f )
		flMin = 0.475f;

	return flMin;
}

bool IVEngineClient::IsVoiceRecording() const
{
	return Voice_IsRecording();
}

void IVEngineClient::ForceVoiceRecordOn() const
{
	if ( GetBaseLocalClient().IsActive() && Voice_IsRecording() == false )
	{
		const char *pUncompressedFile = nullptr;
		const char *pDecompressedFile = nullptr;
		const char *pInputFile = nullptr;

		//if (voice_recordtofile.GetInt())
		//{
		//	pUncompressedFile = "voice_micdata.wav";
		//	pDecompressedFile = "voice_decompressed.wav";
		//}

		//if (voice_inputfromfile.GetInt())
		//{
		//	pInputFile = "voice_input.wav";
		//}

		Voice_RecordStart( pUncompressedFile, pDecompressedFile, pInputFile );
	}
}

const char* IVEngineClient::AliasToCommandString( const char* szAliasName )
{
	return Cmd_AliasToCommandString( szAliasName );
}

//-----------------------------------------------------------------------------
// The client DLL serves out this interface
//-----------------------------------------------------------------------------
IBaseClientDLL *g_ClientDLL = nullptr;
IPrediction	*g_pClientSidePrediction = nullptr;
IClientRenderTargets *g_pClientRenderTargets = nullptr;
IClientEntityList *entitylist = nullptr;
IClientLeafSystemEngine *clientleafsystem = nullptr;
ClientClass *g_pClientClassHead = nullptr;

ClientClass *ClientDLL_GetAllClasses( void )
{
	if ( g_ClientDLL )
		return g_ClientDLL->GetAllClasses();
	else
		return g_pClientClassHead;
}

static void ClientDLL_InitRecvTableMgr()
{
	// Register all the receive tables.
	RecvTable *pRecvTables[kMaxDatatables];
	int nRecvTables = 0;
	for ( ClientClass *pCur = ClientDLL_GetAllClasses(); pCur; pCur=pCur->m_pNext )
	{
		if ( !( nRecvTables < std::size( pRecvTables ) ) ) Error("ClientDLL_InitRecvTableMgr: overflowed kMaxDatatables");
		
		pRecvTables[nRecvTables] = pCur->m_pRecvTable;
		++nRecvTables;
	}

	RecvTable_Init( pRecvTables, nRecvTables );
}


static void ClientDLL_ShutdownRecvTableMgr()
{
	RecvTable_Term();
}

//-----------------------------------------------------------------------------
// Purpose: Loads the client DLL. Must return false if failed on PS3, to let the game output error screen before quitting to XMB
// Input  :  - 
//-----------------------------------------------------------------------------
bool ClientDLL_Load()
{
	if ( ks::client::linked() )
	{
		g_ClientDLL = &BaseClientDLLEntry;
		// this is to ensure the old format of the string table is used for clients version 13 and older.
		// when the client version gets revved, there will need to be an else that sets this bool to true
		// TERROR: g_bClientGameDLLGreaterThanV13 is true, so we get better stringtables
		g_bClientGameDLLGreaterThanV13 = true;
		if ( !g_ClientDLL )
		{
			Sys_Error( "Could not get client interface from the game client" );
		}
	}
	else
	{
		Sys_Error( "No game client in this executable" );
	}

	g_pClientRenderTargets = &ks::client::render_targets();
	return true;
}

void ClientDLL_GameInit()
{
	if ( g_ClientDLL )
	{
//		g_ClientDLL->GameInit();
	}
}

void ClientDLL_GameShutdown()
{
	if ( g_ClientDLL )
	{
//		g_ClientDLL->GameShutdown();
	}
}

void ClientDLL_Connect( void )
{
	if ( g_ClientDLL )
	{
		g_ClientDLL->Connect( g_AppSystemFactory, &g_ClientGlobalVariables );
	}
}

void ClientDLL_Disconnect()
{
	if( g_ClientDLL )
	{
		g_ClientDLL->Disconnect();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Inits the client .dll
//-----------------------------------------------------------------------------
void ClientDLL_Init( void )
{
	extern void CL_SetCrashComment();

	// Assert ClientDLL_Load successfully created these interfaces, as we need them to init properly
	contract_assert( g_ClientDLL );

	// this will get updated after we load a map, but this gets video info if we sys_error() prior to loading a map
	CL_SetCrashComment();

	if ( g_ClientDLL )
	{
		COM_TimestampedLog( "g_ClientDLL->Init" );

		if ( !g_ClientDLL->Init( g_GameSystemFactory, &g_ClientGlobalVariables ) )
		{
			Sys_Error("Client.dll Init() in library client failed.");
		}

		{
			COM_TimestampedLog( "g_pClientSidePrediction->Init" );

			// Load the prediction interface from the client .dll
			g_pClientSidePrediction = &PredictionEntry;
			if ( !g_pClientSidePrediction )
			{
				Sys_Error( "Could not get IPrediction interface from library client" );
			}
			g_pClientSidePrediction->Init();

			entitylist = &ks::client::entity_list();
			clientleafsystem = &ks::client::leaf_system();
		}
		 		
		if ( g_pMaterialSystemHardwareConfig )
		{
			char pMessage[1024];
			pMessage[0] = '\0';
			bool bFailed = false;
		
			// We only run on hardware that supports shader model 3.0 (dxlevel 95) or later
			// @wge: HACK FIXME - Not doing this on MacOSX for now...
			if ( ( g_pMaterialSystemHardwareConfig->GetDXSupportLevel() < 95 ) )
			{
				wchar_t wcMessage[512];
				g_pLocalize->ConstructString( wcMessage, sizeof( wcMessage ), g_pLocalize->Find( "#Valve_MinShaderModel3" ), 0 );

				g_pLocalize->ConvertUnicodeToANSI( wcMessage, pMessage, sizeof( pMessage ) );
				
				bFailed = true;
			}

			
			if ( bFailed )
			{
				Sys_Error( "%s", pMessage );
			}

			// Display a warning message (purposely not an error) if the card has been marked as unsupported in dxsupport.cfg.
			// If we got this far then the card is SM3 capable and supports bilinear PCF sampling, so let them try.
			if ( !CommandLine()->CheckParm( "-nounsupportedgpuchecks" ) )
			{
				if ( ( g_pMaterialSystemConfig && g_pMaterialSystemConfig->IsUnsupported() ) || ( g_pMaterialSystemHardwareConfig && g_pMaterialSystemHardwareConfig->IsUnsupported() ) )
				{
					wchar_t wcMessage[512];
					g_pLocalize->ConstructString( wcMessage, sizeof( wcMessage ), g_pLocalize->Find( "#Valve_UnsupportedCard" ), 0 );

					g_pLocalize->ConvertUnicodeToANSI( wcMessage, pMessage, sizeof( pMessage ) );

					// Make sure the warning message is visible in full-screen mode (otherwise the game appears like it's locked up).
					const bool bIsFullScreen = (videomode && !videomode->IsWindowedMode());
					if ( bIsFullScreen )
						videomode->ReleaseVideo();
					
					Sys_MessageBox( pMessage, nullptr, false );
					
					if ( bIsFullScreen )
						videomode->RestoreVideo();
				}
			}
		}
	}

	COM_TimestampedLog( "ClientDLL_InitRecvTableMgr" );

	ClientDLL_InitRecvTableMgr();
}

//-----------------------------------------------------------------------------
// Purpose: Shuts down the client .dll
//-----------------------------------------------------------------------------
void ClientDLL_Shutdown( void )
{
	ClientDLL_ShutdownRecvTableMgr();

	{
		;
		materials->UncacheAllMaterials();
	}

	if( g_pClientSidePrediction )
	{
		g_pClientSidePrediction->Shutdown();
	}

	entitylist = nullptr;
	g_pClientSidePrediction = nullptr;

	g_ClientDLL->Shutdown();
}

//-----------------------------------------------------------------------------
// Purpose: Unloads the client .dll
// Input  :  - 
//-----------------------------------------------------------------------------
void ClientDLL_Unload()
{
	// Unfortunately, appsystem framework does not disconnect client in the order opposite 
	// of the creation, because the client is initialized and created/connected 
	// in special code path. So we disconnect it here for good measure: when
	// scenefilecache fails to load, the client is fully connected, but app framework
	// doesn't know about it.
	ClientDLL_Disconnect();

	g_ClientDLL = nullptr;
	g_pClientRenderTargets = nullptr;

}

//-----------------------------------------------------------------------------
// Purpose: Called when the game initializes and whenever the vid_mode is changed
//   so the HUD can reinitialize itself.
//-----------------------------------------------------------------------------
void ClientDLL_HudVidInit( void )
{
	g_ClientDLL->HudVidInit();
}

//-----------------------------------------------------------------------------
// Purpose: Allow client .dll to modify input data
//-----------------------------------------------------------------------------

void ClientDLL_ProcessInput( void )
{

	if ( !g_ClientDLL )
		return;

	CVProfScope _( "ClientDLL_ProcessInput", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( i )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( i );
		g_ClientDLL->HudProcessInput( GetLocalClient().IsConnected() );
	}
	
}


void ClientDLL_FrameStageNotify( ClientFrameStage_t frameStage )
{
	if ( !g_ClientDLL )
		return;

	g_ClientDLL->FrameStageNotify( frameStage );
}


//-----------------------------------------------------------------------------
// Purpose: Allow client .dll to think
//-----------------------------------------------------------------------------
void ClientDLL_Update( void )
{
	if ( sv.IsDedicated() )
		return;

	if ( g_ClientDLL )
	{
		g_ClientDLL->HudUpdate( true );
	}
}

void ClientDLL_VoiceStatus( int entindex, int iSsSlot, bool bTalking )
{
	if( g_ClientDLL )
	{
		g_ClientDLL->VoiceStatus( entindex, iSsSlot, bTalking );
	}
}

bool ClientDLL_IsPlayerAudible( int iPlayerIndex )
{
	if( g_ClientDLL )
	{
		return g_ClientDLL->PlayerAudible( iPlayerIndex );
	}
	return false;
}

void ClientDLL_OnActiveSplitscreenPlayerChanged( int slot )
{
	if( g_ClientDLL )
	{
		g_ClientDLL->OnActiveSplitscreenPlayerChanged( slot );
	}
}

void ClientDLL_OnSplitScreenStateChanged()
{
	if( g_ClientDLL )
	{
		g_ClientDLL->OnSplitScreenStateChanged();
	}
}

int  ClientDLL_GetSpectatorTarget( ClientDLLObserverMode_t *pObserverMode )
{
	if( g_ClientDLL )
	{
		return g_ClientDLL->GetSpectatorTarget( pObserverMode );
	}
	if ( pObserverMode )
	{
		*pObserverMode = CLIENT_DLL_OBSERVER_NONE;
	}
	return -1;
}

void IVEngineClient::Con_NPrintf( int pos, const char *fmt, ... )
{
	std::va_list args;
	__builtin_va_start( args, fmt );
	Con_NPrintfV( pos, fmt, args );
	__builtin_va_end( args );
}

void IVEngineClient::Con_NXPrintf( const struct con_nprint_s *info, const char *fmt, ... )
{
	std::va_list args;
	__builtin_va_start( args, fmt );
	Con_NXPrintfV( info, fmt, args );
	__builtin_va_end( args );
}
