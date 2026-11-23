// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// main precompiled header for server files


import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.memalloc;
import ks.core.platform;
import ks.core.random;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vplane;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.exprevaluator;
import ks.tier1.fixed_pool;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.netadr;
import ks.tier1.ns_address;
import ks.tier1.playerid;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
#include "common.h"
#include "quakedef.h"
#include "decal.h"
#include "host_cmd.h"
#include "cmodel_engine.h"
#include "sv_log.h"
#include "zone.h"
#include "sound.h"
#include "vox.h"
#include "EngineSoundInternal.h"
#include "checksum_engine.h"
#include "host.h"
#include "keys.h"
#include "vengineserver_impl.h"
#include "server.h"
#include "eiface.h"
#include "filesystem.h"
#include "console.h"
#include "edict.h"
#include "server_class.h"
import std;
#include "vengineserver_impl.h"
#include "vox.h"
#include "sound.h"
#include "gl_model_private.h"
#include "world.h"
#include "l_studio.h"
#include "decal.h"
#include "sv_log.h"
#include "sv_main.h"
#include "collisionutils.h"
#include "EngineSoundInternal.h"
#include "dt_send_eng.h"
#include "PlayerState.h"
#include "irecipientfilter.h"
#include "server_class.h"
#include "cdll_engine_int.h"
#include "enginesingleuserfilter.h"
#include "ispatialpartitioninternal.h"
#include "con_nprint.h"
#include "tmessage.h"
#include "pr_edict.h"
#include "networkstringtable.h"
#include "LocalNetworkBackdoor.h"
#include "sv_plugin.h"
#include "singleplayersharedmemory.h"
#include "MapReslistGenerator.h"
#include "LoadScreenUpdate.h"
#include "paint.h"
#include "matchmaking/imatchframework.h"
#include "r_decal.h"
#include "igame.h"
#include "sv_packedentities.h"
#include "hltvserver.h"
#include "modelloader.h"

constexpr auto MAX_MESSAGE_SIZE = 2500;
constexpr auto MAX_TOTAL_ENT_LEAFS = 128;

void SV_DetermineMulticastRecipients( bool usepas, const Vector& origin, CPlayerBitVec& playerbits );

void DecalRemove( const model_t *model, const Vector& origin, float radius );

extern INetworkStringTableContainer *networkStringTableContainerServer;

extern ConVar host_timescale;

CSharedEdictChangeInfo g_SharedEdictChangeInfo;
CSharedEdictChangeInfo *g_pSharedChangeInfo = &g_SharedEdictChangeInfo;
void *g_pGamestatsData = nullptr;

static ConVar sv_show_usermessage( "sv_show_usermessage", "0", 0, "Shows the user messages that the server is sending to clients. Setting this to 2 will show the contents of the message");

void InvalidateSharedEdictChangeInfos()
{
	if ( g_SharedEdictChangeInfo.m_iSerialNumber == 0xFFFF )
	{
		// Reset all edicts to 0.
		g_SharedEdictChangeInfo.m_iSerialNumber = 1;
		for ( int i=0; i < sv.num_edicts; i++ )
		{
			//if the edict has any changes, force a full state change (which will release the change info)
			if( sv.edicts[i].HasStateChanged() )
				sv.edicts[i].StateChanged();
		}
	}
	else
	{
		g_SharedEdictChangeInfo.m_iSerialNumber++;
	}

	g_SharedEdictChangeInfo.m_nChangeInfos = 0;
}


// ---------------------------------------------------------------------- //
// Globals.
// ---------------------------------------------------------------------- //

struct MsgData
{
	MsgData()
	{
		Reset();

		// link buffers to messages
		m_DataOut.StartWriting( entitydata, sizeof(entitydata) );
		m_DataOut.SetDebugName( "s_MsgData.entityMsg.m_DataOut" );
	}

	void Reset()
	{
		filter			= nullptr;
		reliable		= false;
		started			= false;
		entityMsg.Clear();
	}

	byte				entitydata[ PAD_NUMBER( MAX_ENTITY_MSG_DATA, 4 ) ]; // buffer for outgoing entity messages

	IRecipientFilter	*filter;		// clients who get this message
	bool				reliable;

	bool				started;			// IS THERE A MESSAGE IN THE PROCESS OF BEING SENT?

	CSVCMsg_EntityMsg_t entityMsg;
	bf_write			m_DataOut;


};

static MsgData s_MsgData;

void SeedRandomNumberGenerator( bool random_invariant )
{
	if (!random_invariant)
	{
		int iSeed = -(long)Plat_FloatTime();
		if (1000 < iSeed)
		{
			iSeed = -iSeed;
		}
		else if (-1000 < iSeed)
		{
			iSeed -= 22261048;
		}
		RandomSeed( iSeed );
	}
	else
	{
		// Make those random numbers the same every time!
		RandomSeed( 0 );
	}
}

// ---------------------------------------------------------------------- //
// Static helpers.
// ---------------------------------------------------------------------- //

static void PR_CheckEmptyString (const char *s)
{
	if (s[0] <= ' ')
		Host_Error ("Bad string: %s", s);
}

// Average a list a vertices to find an approximate "center"
static void CenterVerts( Vector verts[], int vertCount, Vector& center )
{
	int i;
	float scale;

	if ( vertCount )
	{
		Vector edge0, edge1, normal;

		VectorCopy( vec3_origin, center );
		// sum up verts
		for ( i = 0; i < vertCount; i++ )
		{
			VectorAdd( center, verts[i], center );
		}
		scale = 1.0f / (float)vertCount;
		VectorScale( center, scale, center );	// divide by vertCount

		// Compute 2 poly edges
		VectorSubtract( verts[1], verts[0], edge0 );
		VectorSubtract( verts[vertCount-1], verts[0], edge1 );
		// cross for normal
		CrossProduct( edge0, edge1, normal );
		// Find the component of center that is outside of the plane
		scale = DotProduct( center, normal ) - DotProduct( verts[0], normal );
		// subtract it off
		VectorMA( center, scale, normal, center );
		// center is in the plane now
	}
}


// Copy the list of verts from an msurface_t int a linear array
static void SurfaceToVerts( model_t *model, SurfaceHandle_t surfID, Vector verts[], int *vertCount )
{
	if ( *vertCount > MSurf_VertCount( surfID ) )
		*vertCount = MSurf_VertCount( surfID );

	// Build the list of verts from 0 to n
	for ( int i = 0; i < *vertCount; i++ )
	{
		int vertIndex = model->brush.pShared->vertindices[ MSurf_FirstVertIndex( surfID ) + i ];
		Vector& vert = model->brush.pShared->vertexes[ vertIndex ].position;
		VectorCopy( vert, verts[i] );
	}
	// vert[0] is the first and last vert, there is no copy
}


// Calculate the surface area of an arbitrary msurface_t polygon (convex with collinear verts)
static float SurfaceArea( model_t *model, SurfaceHandle_t surfID )
{
	Vector	center, verts[32];
	int		vertCount = 32;
	float	area;
	int		i;

	// Compute a "center" point and fan
	SurfaceToVerts( model, surfID, verts, &vertCount );
	CenterVerts( verts, vertCount, center );

	area = 0;
	// For a triangle of the center and each edge
	for ( i = 0; i < vertCount; i++ )
	{
		Vector edge0, edge1, out;
		int next;

		next = (i+1)%vertCount;
		VectorSubtract( verts[i], center, edge0 );			// 0.5 * edge cross edge (0.5 is done once at the end)
		VectorSubtract( verts[next], center, edge1 );
		CrossProduct( edge0, edge1, out );
		area += VectorLength( out );
	}
	return area * 0.5;										// 0.5 here
}


// Average the list of vertices to find an approximate "center"
static void SurfaceCenter( model_t *model, SurfaceHandle_t surfID, Vector& center )
{
	Vector	verts[32];		// We limit faces to 32 verts elsewhere in the engine
	int		vertCount = 32;

	SurfaceToVerts( model, surfID, verts, &vertCount );
	CenterVerts( verts, vertCount, center );
}


static bool ValidCmd( const char *pCmd )
{
	int len;

	len = std::strlen(pCmd);

	// Valid commands all have a ';' or newline '\n' as their last character
	if ( len && (pCmd[len-1] == '\n' || pCmd[len-1] == ';') )
		return true;

	return false;
}

//
// HLTV relay proxy whitelist
//
struct HltvRelayProxyWhitelistMask_t
{
	uint32 a, b, c, d;
	uint32 numbits;

	bool operator==( HltvRelayProxyWhitelistMask_t const &other ) const
	{
		return 0 == V_memcmp( this, &other, sizeof( *this ) );
	}
};
static std::vector< HltvRelayProxyWhitelistMask_t > s_arrHltvRelayProxyWhitelist;

bool IsHltvRelayProxyWhitelisted( ns_address const &adr )
{
	if ( !adr.IsType<netadr_t>() )
		return false;

	uint32 uiServerIP = adr.AsType<netadr_t>().GetIPHostByteOrder();
#define MAKE_IP_MASK( a, b, c, d, numbits ) ( uint32( ( (uint32(a)&0xFF) << 24 ) | ( (uint32(b)&0xFF) << 16 ) | ( (uint32(c)&0xFF) << 8 ) | ( (uint32(d)&0xFF) ) ) & ( (~0u) << (32-numbits) ) )
#define IPRANGEENTRY( a, b, c, d, numbits ) if ( ( uiServerIP & ( (~0u) << (32-numbits) ) ) == MAKE_IP_MASK( a, b, c, d, numbits ) ) return true;
	for ( HltvRelayProxyWhitelistMask_t const &e : s_arrHltvRelayProxyWhitelist )
	{
		IPRANGEENTRY( e.a, e.b, e.c, e.d, e.numbits );
	}
#undef IPRANGEENTRY
#undef MAKE_IP_MASK
	return false;
}

// ---------------------------------------------------------------------- //
// IVEngineServer
// ---------------------------------------------------------------------- //
void IVEngineServer::ChangeLevel( const char* s1, const char* s2)
{
	static	int	last_spawncount;

	// make sure we don't issue two changelevels
	if (sv.GetSpawnCount() == last_spawncount)
		return;

	last_spawncount = sv.GetSpawnCount();

	if ( !s1 )
	{
		Sys_Error( "IVEngineServer::Changelevel with NULL s1\n" );
	}

	char cmd[ 256 ];

	if ( !s2 ) // no indication of where they are coming from;  so just do a standard old changelevel
	{
		V_snprintf( cmd, sizeof( cmd ), "changelevel %s\n", s1 );
	}
	else
	{
		V_snprintf( cmd, sizeof( cmd ), "changelevel2 %s %s\n", s1, s2 );
	}

	Cbuf_AddText( CBUF_SERVER, cmd );
}

int IVEngineServer::IsMapValid( const char *filename )
{
	return modelloader->Map_IsValid( filename );
}

bool IVEngineServer::IsDedicatedServer( void )
{
	return sv.IsDedicated();
}

int IVEngineServer::GetLocalClientIndex( void )
{
#ifndef DEDICATED
	if ( sv.IsDedicated() )
	{
		return 0; // this query really makes no sense on a dedicated server, but we can agree that "local client" means "the person typing at the text console"
	}
	else
 	{
		// return splitscreen->IsLocalPlayerResolvable() ? GetLocalClient().m_nPlayerSlot : GetBaseLocalClient().m_nPlayerSlot; // this is the same check as in Cmd_ExecuteCommand()
		return GetBaseLocalClient().m_nPlayerSlot + 1; // Conver 0-based slot to 1-based client index. Look at UTIL_GetCommandClientIndex() usage for reference.
	}
#else
	return 0;
#endif
}

int IVEngineServer::IsInEditMode( void )
{
#ifdef DEDICATED
	return false;
#else
	return g_bInEditMode;
#endif
}

KeyValues* IVEngineServer::GetLaunchOptions( void )
{
	return g_pLaunchOptions;
}

bool IVEngineServer::IsLevelMainMenuBackground( void )
{
	return sv.IsLevelMainMenuBackground();
}

void IVEngineServer::NotifyEdictFlagsChange( int iEdict )
{
	if ( g_pLocalNetworkBackdoor )
		g_pLocalNetworkBackdoor->NotifyEdictFlagsChange( iEdict );
}

const CCheckTransmitInfo* IVEngineServer::GetPrevCheckTransmitInfo( edict_t *pPlayerEdict )
{
	int entnum = NUM_FOR_EDICT( pPlayerEdict );
	if ( entnum < 1 || entnum > sv.GetClientCount() )
	{
		Error( "Invalid client specified in GetPrevCheckTransmitInfo\n" );
		return nullptr;
	}

	CBaseClient *client = sv.Client( entnum-1 );
	return client->GetPrevPackInfo();
}

int IVEngineServer::PrecacheDecal( const char *name, bool preload )
{
	PR_CheckEmptyString( name );
	int i = SV_FindOrAddDecal( name, preload );
	if ( i >= 0 )
	{
		return i;
	}

	Host_Error( "IVEngineServer::PrecacheDecal: '%s' overflow, too many decals", name );
	return 0;
}

int IVEngineServer::PrecacheModel( const char *s, bool preload )
{
	PR_CheckEmptyString (s);
	int i = SV_FindOrAddModel( s, preload );
	if ( i >= 0 )
	{
		return i;
	}

	Host_Error( "IVEngineServer::PrecacheModel: '%s' overflow, too many models", s );
	return 0;
}

int IVEngineServer::PrecacheGeneric(const char *s, bool preload )
{
	int		i;

	PR_CheckEmptyString (s);
	i = SV_FindOrAddGeneric( s, preload );
	if (i >= 0)
	{
		return i;
	}

	Host_Error ("IVEngineServer::PrecacheGeneric: '%s' overflow", s);
	return 0;
}

bool IVEngineServer::IsModelPrecached( char const *s ) const
{
	int idx = SV_ModelIndex( s );
	return idx != -1 ? true : false;
}

bool IVEngineServer::IsDecalPrecached( char const *s ) const
{
	int idx = SV_DecalIndex( s );
	return idx != -1 ? true : false;
}

bool IVEngineServer::IsGenericPrecached( char const *s ) const
{
	int idx = SV_GenericIndex( s );
	return idx != -1 ? true : false;
}

void IVEngineServer::ForceExactFile( const char *s )
{
	PR_CheckEmptyString( s );
	SV_ForceExactFile( s );
}

void IVEngineServer::ForceModelBounds( const char *s, const Vector &mins, const Vector &maxs )
{
	PR_CheckEmptyString( s );
	SV_ForceModelBounds( s, mins, maxs );
}

void IVEngineServer::ForceSimpleMaterial( const char *s )
{
	PR_CheckEmptyString( s );
	SV_ForceSimpleMaterial( s );
}

bool IVEngineServer::IsInternalBuild( void )
{
	if ( CommandLine()->FindParm("-phonehome") )
		return true;
	else
		return false;
}

int IVEngineServer::PrecacheSentenceFile( const char *s, bool preload )
{
	// UNDONE:  Set up preload flag

	// UNDONE: Send this data to the client to support multiple sentence files
	VOX_ReadSentenceFile( s );

	return 0;
}

int IVEngineServer::GetClusterForOrigin( const Vector& org )
{
	return CM_LeafCluster( CM_PointLeafnum( org ) );
}

int IVEngineServer::GetPVSForCluster( int clusterIndex, int outputpvslength, unsigned char *outputpvs )
{
	int length = (CM_NumClusters()+7)>>3;

	if ( outputpvs )
	{
		if ( outputpvslength < length )
		{
			Sys_Error( "GetPVSForOrigin called with inusfficient sized pvs array, need %i bytes!", length );
			return length;
		}

		CM_Vis( outputpvs, outputpvslength, clusterIndex, DVIS_PVS );
	}

	return length;
}

bool IVEngineServer::CheckOriginInPVS( const Vector& org, const unsigned char *checkpvs, int checkpvssize )
{
	int clusterIndex = CM_LeafCluster( CM_PointLeafnum( org ) );

	if ( clusterIndex < 0 )
		return false;

	int offset = clusterIndex>>3;
	if ( offset > checkpvssize )
	{
		Sys_Error( "CheckOriginInPVS:  cluster would read past end of pvs data (%i:%i)\n",
			offset, checkpvssize );
		return false;
	}

	if ( !(checkpvs[offset] & (1<<(clusterIndex&7)) ) )
	{
		return false;
	}

	return true;
}

bool IVEngineServer::CheckBoxInPVS( const Vector& mins, const Vector& maxs, const unsigned char *checkpvs, int checkpvssize )
{
	if ( !CM_BoxVisible( mins, maxs, checkpvs, checkpvssize ) )
	{
		return false;
	}

	return true;
}

int IVEngineServer::GetPlayerUserId( const edict_t *e )
{
	if ( !sv.IsActive() || !e)
		return -1;

	for ( int i = 0; i < sv.GetClientCount(); i++ )
	{
		CBaseClient *cl = sv.Client(i);

		if ( cl->edict == e )
		{
			return cl->m_UserID;
		}
	}

	// Couldn't find it
	return -1;
}

const char *IVEngineServer::GetPlayerNetworkIDString( const edict_t *e )
{
	if ( !sv.IsActive() || !e)
		return nullptr;

	for ( int i = 0; i < sv.GetClientCount(); i++ )
	{
		CBaseClient *cl = sv.Client(i);

		if ( cl->edict == e )
		{
			return cl->GetNetworkIDString();
		}
	}

	// Couldn't find it
	return nullptr;

}

bool IVEngineServer::IsUserIDInUse( int userID )
{
	if ( !sv.IsActive() )
		return false;

	for ( int i = 0; i < sv.GetClientCount(); i++ )
	{
		CBaseClient *cl = sv.Client(i);

		if ( cl->GetUserID() == userID )
		{
			return true;
		}
	}

	// Couldn't find it
	return false;
}

int IVEngineServer::GetLoadingProgressForUserID( int userID )
{
	if ( !sv.IsActive() )
		return false;

	for ( int i = 0; i < sv.GetClientCount(); i++ )
	{
		CBaseClient *cl = sv.Client(i);

		if ( cl->GetUserID() == userID )
		{
			return cl->m_nLoadingProgress;
		}
	}

	// Couldn't find it
	return -1;
}

int IVEngineServer::GetEntityCount( void )
{
	return sv.num_edicts;
}

INetChannel* IVEngineServer::GetPlayerNetInfo( int playerIndex )
{
	if ( playerIndex < 1 || playerIndex > sv.GetClientCount() )
		return nullptr;

	CBaseClient *client = sv.Client( playerIndex - 1 );

	return client->m_NetChannel;
}

edict_t* IVEngineServer::CreateEdict( int iForceEdictIndex )
{
	edict_t	*pedict = ED_Alloc( iForceEdictIndex );
	if ( g_pServerPluginHandler )
	{
		g_pServerPluginHandler->OnEdictAllocated( pedict );
	}
	return pedict;
}

void IVEngineServer::RemoveEdict(edict_t* ed)
{
	if ( g_pServerPluginHandler )
	{
		g_pServerPluginHandler->OnEdictFreed( ed );
	}
	ED_Free(ed);
}

void *IVEngineServer::PvAllocEntPrivateData( long cb )
{
	return MemAlloc_Calloc( 1, cb );
}

void IVEngineServer::FreeEntPrivateData( void *pEntity )
{

	if ( pEntity )
	{
		g_pMemAlloc->Free( pEntity );
	}
}

void IVEngineServer::EmitAmbientSound( int entindex, const Vector& pos, const char *samp, float vol,
		soundlevel_t soundlevel, int fFlags, int pitch, float soundtime )
{
	SoundInfo_t sound;
	sound.SetDefault();

	sound.nEntityIndex = entindex;
	sound.fVolume = vol;
	sound.Soundlevel = soundlevel;
	sound.nFlags = fFlags;
	sound.nPitch = pitch;
	sound.nChannel = CHAN_STATIC;
	sound.vOrigin = pos;
	sound.bIsAmbient = true;

	ASSERT_COORD( sound.vOrigin );

	// set sound delay

	if ( soundtime != 0.0f )
	{
		sound.fDelay = soundtime - sv.GetTime();
		sound.nFlags |= SND_DELAY;
	}

	// if this is a sentence, get sentence number
	if ( TestSoundChar(samp, CHAR_SENTENCE) )
	{
		sound.bIsSentence = true;
		sound.nSoundNum = V_atoi( PSkipSoundChars(samp) );
		if ( sound.nSoundNum >= (unsigned int)VOX_SentenceCount() )
		{
			ConMsg("EmitAmbientSound: invalid sentence number: %s", PSkipSoundChars(samp));
			return;
		}
	}
	else
	{
		// check to see if samp was properly precached
		sound.bIsSentence = false;
		sound.nSoundNum = SV_SoundIndex( samp );
		if (sound.nSoundNum <= 0)
		{
			ConMsg ("EmitAmbientSound:  sound not precached: %s\n", samp);
			return;
		}
	}

	if ( (fFlags & SND_SPAWNING) && sv.allowsignonwrites )
	{
		CSVCMsg_Sounds_t sndmsg;

		sndmsg.reliable_sound = true;
		sound.WriteDelta( nullptr, sndmsg, sv.GetFinalTickTime() );

		 // write into signon buffer
		if ( !sndmsg.WriteToBuffer( sv.m_Signon ) )
		{
			Sys_Error( "EmitAmbientSound: Init message would overflow signon buffer!\n" );
			return;
		}
	}
	else
	{
		if ( fFlags & SND_SPAWNING )
		{
			DevMsg("EmitAmbientSound: warning, broadcasting sound labled as SND_SPAWNING.\n" );
		}

		// send sound to all active players
		CEngineRecipientFilter filter;
		filter.AddAllPlayers();
		filter.MakeReliable();
		sv.BroadcastSound( sound, filter );
	}
}

void IVEngineServer::FadeClientVolume(const edict_t *clientent,
		float fadePercent, float fadeOutSeconds, float holdTime, float fadeInSeconds)
{
	int entnum = NUM_FOR_EDICT(clientent);

	if (entnum < 1 || entnum > sv.GetClientCount() )
	{
		ConMsg ("tried to DLL_FadeClientVolume a non-client\n");
		return;
	}

	CBaseClient	*client = sv.Client(entnum-1);

	CNETMsg_StringCmd_t sndMsg( va("soundfade	%.1f %.1f %.1f %.1f", fadePercent, holdTime, fadeOutSeconds, fadeInSeconds ) );

	client->SendNetMsg( sndMsg );
}

int IVEngineServer::SentenceGroupPick( int groupIndex, char *name, int nameLen )
{
	if ( !name )
	{
		Sys_Error( "SentenceGroupPick with NULL name\n" );
	}

	contract_assert( nameLen > 0 );

	return VOX_GroupPick( groupIndex, name, nameLen );
}

int IVEngineServer::SentenceGroupPickSequential( int groupIndex, char *name, int nameLen, int sentenceIndex, int reset )
{
	if ( !name )
	{
		Sys_Error( "SentenceGroupPickSequential with NULL name\n" );
	}

	contract_assert( nameLen > 0 );

	return VOX_GroupPickSequential( groupIndex, name, nameLen, sentenceIndex, reset );
}

int IVEngineServer::SentenceIndexFromName( const char *pSentenceName )
{
	if ( !pSentenceName )
	{
		Sys_Error( "SentenceIndexFromName with NULL pSentenceName\n" );
	}

	int sentenceIndex = -1;

	VOX_LookupString( pSentenceName, &sentenceIndex );

	return sentenceIndex;
}

const char *IVEngineServer::SentenceNameFromIndex( int sentenceIndex )
{
	return VOX_SentenceNameFromIndex( sentenceIndex );
}

int IVEngineServer::SentenceGroupIndexFromName( const char *pGroupName )
{
	if ( !pGroupName )
	{
		Sys_Error( "SentenceGroupIndexFromName with NULL pGroupName\n" );
	}

	return VOX_GroupIndexFromName( pGroupName );
}

const char *IVEngineServer::SentenceGroupNameFromIndex( int groupIndex )
{
	return VOX_GroupNameFromIndex( groupIndex );
}

float IVEngineServer::SentenceLength( int sentenceIndex )
{
	return VOX_SentenceLength( sentenceIndex );
}

int IVEngineServer::CheckHeadnodeVisible( int nodenum, const byte *visbits, int vissize )
{
	return CM_HeadnodeVisible(nodenum, visbits, vissize );
}

void IVEngineServer::ServerCommand( const char *str )
{
	if ( !str )
	{
		Sys_Error( "ServerCommand with NULL string\n" );
	}
	if ( ValidCmd( str ) )
	{
		Cbuf_AddText( CBUF_SERVER, str );
	}
	else
	{
		ConMsg( "Error, bad server command %s\n", str );
	}
}

void IVEngineServer::ServerExecute( void )
{
	Cbuf_Execute();
}

void IVEngineServer::ClientCommandV(edict_t* pEdict, const char* szFmt, std::va_list argptr)
{
	static char	szOut[1024];

	V_vsnprintf(szOut, sizeof( szOut ), szFmt, argptr);

	if ( szOut[0] == 0 )
	{
		Warning( "ClientCommand, 0 length string supplied.\n" );
		return;
	}

	int entnum = NUM_FOR_EDICT( pEdict );

	if ( ( entnum < 1 ) || ( entnum >  sv.GetClientCount() ) )
	{
		ConMsg("\n!!!\n\nStuffCmd:  Some entity tried to stuff '%s' to console buffer of entity %i when maxclients was set to %i, ignoring\n\n",
			szOut, entnum, sv.GetMaxClients() );
		return;
	}

	CNETMsg_StringCmd_t string( szOut );
	sv.GetClient(entnum-1)->SendNetMsg( string );

}

void IVEngineServer::ClientCommandKeyValues( edict_t *pEdict, KeyValues *pCommand )
{
	if ( !pCommand )
		return;

	// Ensure the contract of deleting the key values here
	KeyValues::AutoDelete autodelete_pCommand( pCommand );

	int entnum = NUM_FOR_EDICT( pEdict );

	if ( ( entnum < 1 ) || ( entnum >  sv.GetClientCount() ) )
	{
		ConMsg("\n!!!\n\nClientCommandKeyValues:  Some entity tried to stuff '%s' to console buffer of entity %i when maxclients was set to %i, ignoring\n\n",
			pCommand->GetName(), entnum, sv.GetMaxClients() );
		return;
	}

	CSVCMsg_CmdKeyValues_t cmd;
	CmdKeyValuesHelper::SVCMsg_SetKeyValues( cmd, pCommand );
	sv.GetClient(entnum-1)->SendNetMsg( cmd );
}

void IVEngineServer::LightStyle(int style, const char* val)
{
	if ( !val )
	{
		Sys_Error( "LightStyle with NULL value!\n" );
	}

	// change the string in string table

	INetworkStringTable *stringTable = sv.GetLightStyleTable();

	stringTable->SetStringUserData( style, V_strlen(val)+1, val );
}

void IVEngineServer::StaticDecal( const Vector& origin, int decalIndex, int entityIndex, int modelIndex, bool lowpriority )
{
	CSVCMsg_BSPDecal_t decal;

	decal.pos.mut().x = origin.x;
	decal.pos.mut().y = origin.y;
	decal.pos.mut().z = origin.z;
	decal.decal_texture_index = decalIndex;
	decal.entity_index = entityIndex;
	decal.model_index = modelIndex;
	decal.low_priority = lowpriority;

	if ( sv.allowsignonwrites )
	{
		decal.WriteToBuffer( sv.m_Signon );
	}
	else
	{
		sv.BroadcastMessage( decal, false, true );
	}
}

void IVEngineServer::Message_DetermineMulticastRecipients( bool usepas, const Vector& origin, CPlayerBitVec& playerbits )
{
	SV_DetermineMulticastRecipients( usepas, origin, playerbits );
}

bf_write *IVEngineServer::EntityMessageBegin( int ent_index, ServerClass * ent_class, bool reliable )
{
	if ( s_MsgData.started )
	{
		Sys_Error( "EntityMessageBegin:  New message started before matching call to EndMessage.\n " );
		return nullptr;
	}

	s_MsgData.Reset();

	contract_assert( ent_class );

	s_MsgData.filter = nullptr;
	s_MsgData.reliable = reliable;

	s_MsgData.started = true;

	s_MsgData.entityMsg.ent_index = ent_index;
	s_MsgData.entityMsg.class_id = ent_class->m_ClassID;
	s_MsgData.m_DataOut.Reset();

	return &s_MsgData.m_DataOut;
}

int IVEngineServer::Message_CheckMessageLength()
{
	int bytesWritten = s_MsgData.m_DataOut.GetNumBytesWritten();

	if ( bytesWritten > MAX_ENTITY_MSG_DATA )	// TODO use a define or so
	{
		Warning( "Entity Message to %i, %i bytes written (max is %d)\n",
			(int)s_MsgData.entityMsg.ent_index, bytesWritten, MAX_ENTITY_MSG_DATA );
		return -1;
	}

	return bytesWritten; // all checks passed, estimated final length
}

void IVEngineServer::MessageEnd( void )
{
	if ( !s_MsgData.started )
	{
		Sys_Error( "MESSAGE_END called with no active message\n" );
		return;
	}

	int length = Message_CheckMessageLength();

	// check to see if it's a valid message
	if ( length < 0 )
	{
		s_MsgData.Reset(); // clear message data
		return;
	}

	s_MsgData.entityMsg.ent_data = std::string( ( const char * ) s_MsgData.entitydata, s_MsgData.m_DataOut.GetNumBytesWritten() );

	if ( s_MsgData.filter )
	{
		// send entity/user messages only to full connected clients in filter
		sv.BroadcastMessage( s_MsgData.entityMsg, *s_MsgData.filter );
	}
	else
	{
		// send entity messages to all full connected clients
		sv.BroadcastMessage( s_MsgData.entityMsg, true, s_MsgData.reliable );
	}

	s_MsgData.Reset(); // clear message data
}

void IVEngineServer::SendUserMessage( IRecipientFilter& filter, int message, const void *data, int size )
{
	if ( sv_show_usermessage.GetBool() )
		Msg( "SendUserMessage - %d bytes: %d\n", message, size );

	CSVCMsg_UserMessage_t _userMsg;
	_userMsg.msg_type = message;
	_userMsg.msg_data = std::string( ( const char * ) data, size );

	sv.BroadcastMessage( _userMsg, filter );
}

void IVEngineServer::ClientPrintf( edict_t *pEdict, const char *szMsg )
{
	int entnum = NUM_FOR_EDICT( pEdict );

	if (entnum < 1 || entnum > sv.GetClientCount() )
	{
		ConMsg ("tried to sprint to a non-client\n");
		return;
	}

	sv.Client(entnum-1)->ClientPrintf( "%s", szMsg );
}

#ifdef DEDICATED
void IVEngineServer::Con_NPrintfV( int pos, const char *fmt, std::va_list argptr )
{
}

void IVEngineServer::Con_NXPrintfV( const struct con_nprint_s *info, const char *fmt, std::va_list argptr )
{
}

#else
void IVEngineServer::Con_NPrintfV( int pos, const char *fmt, std::va_list argptr )
{
	if ( IsDedicatedServer() )
		return;

	char		text[4096];
	V_vsnprintf(text, sizeof( text ), fmt, argptr);

	::Con_NPrintf( pos, "%s", text );
}

void IVEngineServer::Con_NXPrintfV( const struct con_nprint_s *info, const char *fmt, std::va_list argptr )
{
	if ( IsDedicatedServer() )
		return;

	char		text[4096];
	V_vsnprintf(text, sizeof( text ), fmt, argptr);

	::Con_NXPrintf( info, "%s", text );
}

#endif
void IVEngineServer::SetView(const edict_t *clientent, const edict_t *viewent)
{
	int clientnum = NUM_FOR_EDICT( clientent );
	if (clientnum < 1 || clientnum > sv.GetClientCount() )
		Host_Error ("DLL_SetView: not a client");

	CBaseClient *client = sv.Client(clientnum-1);

	client->m_pViewEntity = viewent;

	CSVCMsg_SetView_t view;
	view.entity_index = NUM_FOR_EDICT(viewent);

	client->SendNetMsg( view );
}

void IVEngineServer::CrosshairAngle(const edict_t *clientent, float pitch, float yaw)
{
	int clientnum = NUM_FOR_EDICT( clientent );

	if (clientnum < 1 || clientnum > sv.GetClientCount() )
		Host_Error ("DLL_Crosshairangle: not a client");

	CBaseClient *client = sv.Client(clientnum-1);

	if (pitch > 180)
		pitch -= 360;
	if (pitch < -180)
		pitch += 360;
	if (yaw > 180)
		yaw -= 360;
	if (yaw < -180)
		yaw += 360;

	CSVCMsg_CrosshairAngle_t crossHairMsg;

	crossHairMsg.angle.mut().x = pitch;
	crossHairMsg.angle.mut().y = yaw;
	crossHairMsg.angle.mut().z = 0;

	client->SendNetMsg( crossHairMsg );
}

void IVEngineServer::GetGameDir( char *szGetGameDir, int maxlength )
{
	COM_GetGameDir(szGetGameDir, maxlength );
}

int IVEngineServer::CompareFileTime( const char *filename1, const char *filename2, int *iCompare)
{
	return COM_CompareFileTime(filename1, filename2, iCompare);
}

bool IVEngineServer::LockNetworkStringTables( bool lock )
{
	return networkStringTableContainerServer->Lock( lock );
}

edict_t* IVEngineServer::CreateFakeClient( const char *netname )
{
	CBaseClient *fcl = sv.CreateFakeClient(netname);
	if ( !fcl )
	{
		// server is full
		return nullptr;
	}

	fcl->UpdateUserSettings();

	return fcl->edict;

}

const char *IVEngineServer::GetClientConVarValue( int clientIndex, const char *name )
{
	if ( clientIndex < 1 || clientIndex > sv.GetClientCount() )
	{
		DevMsg( 1, "GetClientConVarValue: player invalid index %i\n", clientIndex );
		return "";
	}

	return sv.GetClient( clientIndex - 1 )->GetUserSetting( name );
}

const char *IVEngineServer::ParseFile(const char *data, char *token, int maxlen)
{
	return ::COM_ParseFile(data, token, maxlen );
}

bool IVEngineServer::CopyFile( const char *source, const char *destination )
{
	return ::COM_CopyFile( source, destination );
}

void IVEngineServer::AddOriginToPVS( const Vector& origin )
{
	::SV_AddOriginToPVS(origin);
}

void IVEngineServer::ResetPVS( byte* pvs, int pvssize )
{
	::SV_ResetPVS( pvs, pvssize );
}

void IVEngineServer::SetAreaPortalState( int portalNumber, int isOpen )
{
	CM_SetAreaPortalState(portalNumber, isOpen);
}

void IVEngineServer::SetAreaPortalStates( const int *portalNumbers, const int *isOpen, int nPortals )
{
	CM_SetAreaPortalStates( portalNumbers, isOpen, nPortals );
}

const std::bitset<MAX_EDICTS>* IVEngineServer::GetEntityTransmitBitsForClient( int iClientIndex )
{
	if ( iClientIndex < 0 || iClientIndex >= sv.GetClientCount() )
	{
		contract_assert( false );
		return nullptr;
	}

	CBaseClient *pClient = sv.Client( iClientIndex );
	CClientFrame *deltaFrame = pClient->GetClientFrame( pClient->m_nDeltaTick );
	if ( !deltaFrame )
		return nullptr;

	return &deltaFrame->transmit_entity;
}

bool IVEngineServer::IsPaused()
{
	return sv.IsPaused();
}

float IVEngineServer::GetTimescale( void ) const
{
	extern float CL_GetHltvReplayTimeScale();
	return sv.GetTimescale() * host_timescale.GetFloat() * CL_GetHltvReplayTimeScale();
}

void IVEngineServer::SetFakeClientConVarValue( edict_t *pEntity, const char *cvar, const char *value )
{
	int clientnum = NUM_FOR_EDICT( pEntity );
	if (clientnum < 1 || clientnum > sv.GetClientCount() )
		Host_Error ("DLL_SetView: not a client");

	CBaseClient *client = sv.Client(clientnum-1);
	if ( client->IsFakeClient() )
	{
		client->SetUserCVar( cvar, value );
		client->m_bConVarsChanged = true;
	}
}

CSharedEdictChangeInfo* IVEngineServer::GetSharedEdictChangeInfo()
{
	return &g_SharedEdictChangeInfo;
}

IChangeInfoAccessor *IVEngineServer::GetChangeAccessor( const edict_t *pEdict )
{
	extern int NUM_FOR_EDICTINFO( const edict_t * e );

	int idx = NUM_FOR_EDICTINFO( pEdict );
	return &sv.edictchangeinfo[ idx ];
}

QueryCvarCookie_t IVEngineServer::StartQueryCvarValue( edict_t *pPlayerEntity, const char *pCvarName )
{
	int clientnum = NUM_FOR_EDICT( pPlayerEntity );
	if (clientnum < 1 || clientnum > sv.GetClientCount() )
		Host_Error( "StartQueryCvarValue: not a client" );

	CBaseClient *client = sv.Client( clientnum-1 );
	return SendCvarValueQueryToClient( client, pCvarName, false );
}

char const *IVEngineServer::GetMostRecentlyLoadedFileName()
{
#if !defined( DEDICATED )
	return nullptr;
#else
	return "";
#endif
}

char const *IVEngineServer::GetSaveFileName()
{
#if !defined( DEDICATED )
	return "";
#else
	return "";
#endif
}

void IVEngineServer::AllowImmediateEdictReuse( )
{
	ED_AllowImmediateReuse();
}

int IVEngineServer::GetAppID()
{
	return GetGameAppID();
}

void IVEngineServer::InsertServerCommand( const char *str )
{
	if ( !str )
	{
		Sys_Error( "InsertServerCommand with NULL string\n" );
	}
	if ( ValidCmd( str ) )
	{
		Cbuf_InsertText( CBUF_SERVER, str );
	}
	else
	{
		ConMsg( "Error, bad server command %s (InsertServerCommand)\n", str );
	}
}

bool IVEngineServer::GetPlayerInfo( int ent_num, player_info_t *pinfo )
{
	// Entity numbers are offset by 1 from the player numbers
	return sv.GetPlayerInfo( (ent_num-1), pinfo );
}

bool IVEngineServer::IsClientFullyAuthenticated( edict_t *pEdict )
{
	int entnum = NUM_FOR_EDICT( pEdict );
	if (entnum < 1 || entnum > sv.GetClientCount() )
		return false;

	// Entity numbers are offset by 1 from the player numbers
	CBaseClient *client = sv.Client(entnum-1);
	if ( client )
		return client->IsFullyAuthenticated();

	return false;
}

ISPSharedMemory *IVEngineServer::GetSinglePlayerSharedMemorySpace( const char *szName, int ent_num )
{
	return g_pSinglePlayerSharedMemoryManager->GetSharedMemory( szName, ent_num );
}

void *IVEngineServer::AllocLevelStaticData( std::size_t bytes )
{
	return Hunk_AllocName( bytes, "AllocLevelStaticData", false );
}

bool IVEngineServer::IsSplitScreenPlayer( int entnum )
{
	if (entnum < 1 || entnum > sv.GetClientCount() )
		return false;

	CBaseClient *client = sv.Client(entnum-1);
	return client->IsSplitScreenUser();
}

edict_t *IVEngineServer::GetSplitScreenPlayerAttachToEdict( int ent_num )
{
	if (ent_num < 1 || ent_num > sv.GetClientCount() )
		return nullptr;

	CBaseClient *client = sv.Client(ent_num-1);
	if ( !client->IsSplitScreenUser() )
		return nullptr;

	contract_assert( client->m_pAttachedTo );
	if ( !client->m_pAttachedTo )
		return nullptr;

	return static_cast< CBaseClient * >( client->m_pAttachedTo )->edict;
}

CrossPlayPlatform_t IVEngineServer::GetClientCrossPlayPlatform( int entnum )
{
	if (entnum < 1 || entnum > sv.GetClientCount() )
		return CROSSPLAYPLATFORM_UNKNOWN;

	CBaseClient *client = sv.Client(entnum-1);
	return client->GetClientPlatform();
}

void IVEngineServer::EnsureInstanceBaseline( int ent_num )
{
	edict_t *pEnt = EDICT_NUM( ent_num );
	contract_assert( pEnt && pEnt->GetNetworkable() );
	if ( pEnt && pEnt->GetNetworkable() )
	{
		SerializedEntityHandle_t handle = g_pSerializedEntities->AllocateSerializedEntity(__FILE__, __LINE__);
		contract_assert( handle != SERIALIZED_ENTITY_HANDLE_INVALID );
		if ( handle != SERIALIZED_ENTITY_HANDLE_INVALID )
		{
			ServerClass *pServerClass = pEnt->GetNetworkable()->GetServerClass();
			SV_EnsureInstanceBaseline( pServerClass, ent_num, handle );
		}
		g_pSerializedEntities->ReleaseSerializedEntity( handle );
	}
}

bool IVEngineServer::ReserveServerForQueuedGame( char const *szReservationPayload )
{
	bool bResult = sv.ReserveServerForQueuedGame( szReservationPayload );
	if ( bResult && szReservationPayload && ( szReservationPayload[0] != 'R' ) )
	{
		ServerCommand( "removeallids\n" );
	}
	return bResult;
}

bool IVEngineServer::GetEngineHltvInfo( CEngineHltvInfo_t &info )
{
	V_memset( &info, 0, sizeof( info ) );
	CActiveHltvServerIterator hltv;
	if ( !hltv )
		return false; // broadcast is not active, no active GOTV[] instances

	info.m_bBroadcastActive = true;
	info.m_bMasterProxy = !hltv->IsDemoPlayback() && hltv->IsMasterProxy();

	if ( info.m_bMasterProxy )
		info.m_flDelay = hltv->GetDirector()->GetDelay();

	info.m_nTvPort = hltv->GetUDPPort();
	info.m_flTime = hltv->GetTime();

	hltv->GetGlobalStats( info.m_numProxies, info.m_numSlots, info.m_numClients );
	hltv->GetLocalStats( info.m_numLocalProxies, info.m_numLocalSlots, info.m_numLocalClients );
	hltv->GetRelayStats( info.m_numRelayProxies, info.m_numRelaySlots, info.m_numRelayClients );
	hltv->GetExternalStats( info.m_numExternalTotalViewers, info.m_numExternalLinkedViewers );

	const netadr_t *pRelayAdr = info.m_bMasterProxy ? nullptr : hltv->GetRelayAddress();
	if ( pRelayAdr )
	{
		info.m_relayAddress = pRelayAdr->GetIPHostByteOrder();
		info.m_relayPort = pRelayAdr->GetPort();
	}
	else
	{
		info.m_relayAddress = 0;
		info.m_relayPort = 0;
	}

	// while ( hltv.Next() )
	// {
	// 	// ... reduce the information from multiple broadcasts here?
	// }

	return true;
}

void IVEngineServer::AddHltvRelayProxyWhitelist( uint32 a, uint32 b, uint32 c, uint32 d, uint32 numbits )
{
	HltvRelayProxyWhitelistMask_t mask;
	V_memset( &mask, 0, sizeof( mask ) );
	mask.a = a;
	mask.b = b;
	mask.c = c;
	mask.d = d;
	mask.numbits = numbits;
	// Add a mask if it hasn't been added yet
	if ( ks::find_index( s_arrHltvRelayProxyWhitelist, mask ) == -1 )
		s_arrHltvRelayProxyWhitelist.push_back( mask );
}

void IVEngineServer::UpdateHltvExternalViewers( uint32 numTotalViewers, uint32 numLinkedViewers )
{
	for ( CHltvServerIterator hltv; hltv; hltv.Next() )
	{
		hltv->UpdateHltvExternalViewers( numTotalViewers, numLinkedViewers );
	}
}

void IVEngineServer::SetDedicatedServerBenchmarkMode( bool bBenchmarkMode )
{
	g_bDedicatedServerBenchmarkMode = bBenchmarkMode;
	if ( bBenchmarkMode )
	{
		extern ConVar sv_stressbots;
		sv_stressbots.SetValue( (int)1 );
	}
}

int IVEngineServer::GetNumSplitScreenUsersAttachedToEdict( int ent_num )
{
	if (ent_num < 1 || ent_num > sv.GetClientCount() )
		return 0;

	CBaseClient *client = sv.Client(ent_num-1);
	if ( client->IsSplitScreenUser() )
		return 0;

	int c = 0;
	for ( int i = 1; i < host_state.max_splitscreen_players; ++i )
	{
		if ( client->m_SplitScreenUsers[ i ] )
			++c;
	}

	return c;
}

edict_t *IVEngineServer::GetSplitScreenPlayerForEdict( int ent_num, int nSlot )
{
	if (ent_num < 1 || ent_num > sv.GetClientCount() )
		return nullptr;

	CBaseClient *client = sv.Client(ent_num-1);
	if ( client->IsSplitScreenUser() )
		return nullptr;

	if ( nSlot <= 0 || nSlot >= host_state.max_splitscreen_players )
		return nullptr;

	CBaseClient *cl = client->m_SplitScreenUsers[ nSlot ];
	if ( !cl )
		return nullptr;

	return (( CBaseClient * )cl)->edict;
}

int IVEngineServer::GetClusterCount()
{
	CCollisionBSPData *pBSPData = GetCollisionBSPData();
	if ( pBSPData && pBSPData->map_vis )
		return pBSPData->map_vis->numclusters;
	return 0;
}

int IVEngineServer::GetAllClusterBounds( bbox_t *pBBoxList, int maxBBox )
{
	CCollisionBSPData *pBSPData = GetCollisionBSPData();
	if ( pBSPData && pBSPData->map_vis && host_state.worldbrush )
	{
		// clamp to max clusters in the map
		if ( maxBBox > pBSPData->map_vis->numclusters )
		{
			maxBBox = pBSPData->map_vis->numclusters;
		}
		// reset all of the bboxes
		for ( int i =  0; i < maxBBox; i++ )
		{
			ClearBounds( pBBoxList[i].mins, pBBoxList[i].maxs );
		}
		// add each leaf's bounds to the bounds for that cluster
		for ( int i = 0; i < host_state.worldbrush->numleafs; i++ )
		{
			mleaf_t *pLeaf = &host_state.worldbrush->leafs[i];
			// skip solid leaves and leaves with cluster < 0
			if ( !(pLeaf->contents & CONTENTS_SOLID) && pLeaf->cluster >= 0 && pLeaf->cluster < maxBBox )
			{
				Vector mins, maxs;
				mins = pLeaf->m_vecCenter - pLeaf->m_vecHalfDiagonal;
				maxs = pLeaf->m_vecCenter + pLeaf->m_vecHalfDiagonal;
				AddPointToBounds( mins, pBBoxList[pLeaf->cluster].mins, pBBoxList[pLeaf->cluster].maxs );
				AddPointToBounds( maxs, pBBoxList[pLeaf->cluster].mins, pBBoxList[pLeaf->cluster].maxs );
			}
		}

		return pBSPData->map_vis->numclusters;
	}
	return 0;
}

bool IVEngineServer::IsCreatingReslist()
{
	return MapReslistGenerator().IsEnabled();
}

void IVEngineServer::Pause( bool bPause, bool bForce )
{
	ConVarRef sv_pausable( "sv_pausable" );
	int oldValue = sv_pausable.GetInt();
	if ( bForce && !oldValue )
	{
		sv_pausable.SetValue( 1 );
	}

	sv.SetPaused( bPause );

	if ( bForce && !oldValue )
	{
		sv_pausable.SetValue( 0 );
	}
}

void IVEngineServer::SetTimescale( float flTimescale )
{
	sv.SetTimescale( flTimescale );
}

bool IVEngineServer::HasPaintmap()
{
	return g_PaintManager.m_bShouldRegister;
}

bool IVEngineServer::SpherePaintSurface( const model_t *pModel, const Vector& vPosition, BYTE colorIndex, float flSphereRadius, float flPaintCoatPercent )
{
	return ShootPaintSphere( pModel, vPosition, colorIndex, flSphereRadius, flPaintCoatPercent );
}

void IVEngineServer::SphereTracePaintSurface( const model_t *pModel, const Vector& vPosition, const Vector& vContactNormal, float flSphereRadius, std::vector< BYTE >& surfColors )
{
	TracePaintSphere( pModel, vPosition, vContactNormal, flSphereRadius, surfColors );
}

void IVEngineServer::RemoveAllPaint()
{
	g_PaintManager.RemoveAllPaint();
}

void IVEngineServer::PaintAllSurfaces( BYTE color )
{
	g_PaintManager.PaintAllSurfaces( color );
}

void IVEngineServer::GetPaintmapDataRLE( std::vector< uint32 > &data )
{
	g_PaintManager.GetPaintmapDataRLE( data );
}

void IVEngineServer::LoadPaintmapDataRLE( const std::vector< uint32 > &data )
{
	g_PaintManager.LoadPaintmapDataRLE( data );
}

void IVEngineServer::RemovePaint( const model_t* pModel )
{
	g_PaintManager.RemovePaint( pModel );
}

void IVEngineServer::SendPaintmapDataToClient( edict_t *pPlayerEdict )
{
	int entnum = NUM_FOR_EDICT( pPlayerEdict );
	if (entnum < 1 || entnum > sv.GetClientCount() )
		return;

	// Entity numbers are offset by 1 from the player numbers
	CBaseClient *client = sv.Client(entnum-1);
	if ( !client )
		return;

	std::vector< uint32 > data;
	g_PaintManager.GetPaintmapDataRLE( data );

	contract_assert( ( std::ssize( data ) < NET_MAX_PAYLOAD ) && "Sending paint data with size [%d bytes] to client, max payload is [%d bytes]\n" );

	if ( !data.empty() )
	{
		CSVCMsg_PaintmapData_t svcPaintmap;
		int nBytes = std::ssize( data ) * sizeof( data.data()[0] );
		svcPaintmap.paintmap = std::string( ( const char * ) (void*)data.data(), nBytes );

		client->SendNetMsg( svcPaintmap, true );
	}
}

const CPlayerId *IVEngineServer::GetClientPlayerID( const edict_t *pPlayerEdict, bool bRequireFullyAuthenticated )
{
	int entnum = NUM_FOR_EDICT( pPlayerEdict );
	if (entnum < 1 || entnum > sv.GetClientCount() )
		return nullptr;

	// Entity numbers are offset by 1 from the player numbers
	CBaseClient *client = sv.Client(entnum-1);
	if ( !client )
		return nullptr;

	if ( !client->m_PlayerUID.IsValid() )
		return nullptr;

	if ( bRequireFullyAuthenticated && !client->IsFullyAuthenticated() )
		return nullptr;

	return &client->m_PlayerUID;
}

XUID IVEngineServer::GetClientXUID( edict_t *pPlayerEdict )
{
	int entnum = NUM_FOR_EDICT( pPlayerEdict );
	if (entnum < 1 || entnum > sv.GetClientCount() )
		return 0ull;

	// Entity numbers are offset by 1 from the player numbers
	CBaseClient *client = sv.Client(entnum-1);
	if ( !client )
		return 0ull;

	return client->GetClientXuid();
}

void IVEngineServer::SetGamestatsData( void *pGamestatsData )
{
	g_pGamestatsData = pGamestatsData;
}

void *IVEngineServer::GetGamestatsData()
{
	return g_pGamestatsData;
}

void IVEngineServer::HostValidateSession()
{
	extern void HostValidateSessionImpl();
	HostValidateSessionImpl();
}

void IVEngineServer::RefreshScreenIfNecessary()
{
	::RefreshScreenIfNecessary();
}

int IVEngineServer::GetServerVersion() const
{
	return ::GetServerVersion();
}

bool IVEngineServer::WasShutDownRequested() const
{
	extern bool sv_ShutDown_WasRequested();
	return sv_ShutDown_WasRequested();
}

ISpatialPartition *IVEngineServer::CreateSpatialPartition( const Vector& worldmin, const Vector& worldmax )
{ return ::CreateSpatialPartition( worldmin, worldmax );	}

void IVEngineServer::DestroySpatialPartition( ISpatialPartition *pPartition )
{ ::DestroySpatialPartition( pPartition );					}

bool IVEngineServer::IsActiveApp()
{
	return game->IsActiveApp();
}

void IVEngineServer::SetNoClipEnabled( bool bEnabled )
{
	extern bool g_bNoClipEnabled;
	g_bNoClipEnabled = bEnabled;
}

bool IVEngineServer::StartClientHltvReplay( int nClientIndex, const HltvReplayParams_t &params )
{
	if ( CBaseClient *pClient = sv.GetClient( nClientIndex ) )
	{
		return pClient->StartHltvReplay( params );
	}
	return false;
}

void IVEngineServer::StopClientHltvReplay( int nClientIndex )
{
	if ( CBaseClient *pClient = sv.GetClient( nClientIndex ) )
	{
		pClient->StopHltvReplay();
	}
}

int IVEngineServer::GetClientHltvReplayDelay( int nClientIndex )
{
	if ( CBaseClient *pClient = sv.GetClient( nClientIndex ) )
	{
		return pClient->GetHltvReplayDelay();
	}
	return 0;
}

bool IVEngineServer::ClientCanStartHltvReplay( int nClientIndex )
{
	if ( CBaseClient* pClient = sv.GetClient( nClientIndex ) )
	{
		return pClient->CanStartHltvReplay();
	}
	return false;
}

bool IVEngineServer::HasHltvReplay( )
{
	CActiveHltvServerIterator hltv;

	return hltv && hltv->GetOldestTick() > 0;
}

void IVEngineServer::ClientResetReplayRequestTime( int nClientIndex )
{
	if ( CBaseClient* pClient = sv.GetClient( nClientIndex ) )
	{
		return pClient->ResetReplayRequestTime();
	}
}

bool IVEngineServer::AnyClientsInHltvReplayMode()
{
	return sv.AnyClientsInHltvReplayMode();
}



//-----------------------------------------------------------------------------
// Expose IVEngineServer to the game DLL.
//-----------------------------------------------------------------------------
static IVEngineServer	g_VEngineServer;
#include "engine_entry.h"
IVEngineServer &ks::eng::engine_server() { return g_VEngineServer; }

//-----------------------------------------------------------------------------
// Expose IVEngineServer to the engine.
//-----------------------------------------------------------------------------
IVEngineServer *g_pVEngineServer = &g_VEngineServer;


//-----------------------------------------------------------------------------
// Used to allocate pvs infos
//-----------------------------------------------------------------------------
static ks::fixed_pool s_PVSInfoAllocator( 128, 128 * 64, ks::fixed_pool::grow::slow, "pvsinfopool", 128 );

//-----------------------------------------------------------------------------
// Purpose: Sends a temp entity to the client, using the reliable data stream
// Input  : delay -
//			*pSender -
//			*pST -
//			classID -
//-----------------------------------------------------------------------------
static void WriteReliableEvent( const SendTable *pST, float delay, int classID, SerializedEntityHandle_t handle, CBaseClient *client, bf_write *buf )
{
	CSVCMsg_TempEntities_t eventMsg;

	eventMsg.reliable = true;

	// special case 0 signals single reliable event
	eventMsg.num_entries = 0;

	eventMsg.entity_data.mut().resize( CEventInfo::MAX_EVENT_DATA );
	bf_write buffer( &(eventMsg.entity_data.mut())[0], eventMsg.entity_data->size() );

	if ( delay == 0.0f )
	{
		buffer.WriteOneBit( 0 ); // no delay
	}
	else
	{
		buffer.WriteOneBit( 1 );
		buffer.WriteUBitLong( delay*100.0f, 16 );
	}

	buffer.WriteOneBit( 1 ); // full update

	buffer.WriteUBitLong( classID, sv.serverclassbits ); // classID

	// write event properties
	SendTable_WritePropList( pST, handle, &buffer, -1, nullptr );

	// write message
	if ( client )
	{
		client->SendNetMsg( eventMsg, true );
	}

	if ( buf )
	{
		eventMsg.WriteToBuffer( *buf );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Sends a temp entity to the client ( follows the format of the original MESSAGE_BEGIN stuff from HL1
// Input  : msg_dest -
//			delay -
//			*origin -
//			*recipient -
//			*pSender -
//			*pST -
//			classID -
//-----------------------------------------------------------------------------
void IVEngineServer::PlaybackTempEntity( IRecipientFilter& filter, float delay, const void *pSender, const SendTable *pST, int classID  )
{
	CVProfScope _( "PlaybackTempEntity", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	// don't add more events to a snapshot than a client can receive
	if ( std::ssize( sv.m_TempEntities ) >= ((1<<CEventInfo::EVENT_INDEX_BITS)-1) )
	{
		// remove oldest effect
		delete sv.m_TempEntities[0];
		sv.m_TempEntities.erase( sv.m_TempEntities.begin() + 0 );
	}

	// Make this start at 1
	classID = classID + 1;

	SerializedEntityHandle_t handle = g_pSerializedEntities->AllocateSerializedEntity(__FILE__, __LINE__);

	// write all properties, if init or reliable message delta against zero values
	if( !SendTable_Encode( pST, handle, pSender, classID ) )
	{
		Host_Error( "PlaybackTempEntity: SendTable_Encode returned false (ent %d), overflow?\n", classID );
		return;
	}

	bool bSendReliable = filter.IsReliable();

	// Reliable events are sent one by one to each recipient
	// Unreliable events are queued below and added to delta update packet if there is space...
	if ( bSendReliable )
	{
		int c = filter.GetRecipientCount();
		for ( int slot = 0; slot < c; slot++ )
		{
			int index = filter.GetRecipientIndex( slot );
			if ( index < 1 || index > sv.GetClientCount() )
				continue;
			CBaseClient *cl = sv.Client( index - 1 );
			if ( ( cl->IsFakeClient() && !cl->IsHLTV() ) || !cl->IsActive() )
				continue;

			WriteReliableEvent( pST, delay, classID, handle, cl, nullptr );
		}

		g_pSerializedEntities->ReleaseSerializedEntity( handle );
		return;
	}

	// create CEventInfo:
	CEventInfo *newEvent = new CEventInfo;

	//copy client filter
	newEvent->filter.AddPlayersFromFilter( &filter );

	newEvent->classID	= classID;
	newEvent->pSendTable= pST;
	newEvent->fire_delay= delay;

	newEvent->m_Packed = handle;

	// add to list
	sv.m_TempEntities.emplace_back() = newEvent;
}

int	IVEngineServer::CheckAreasConnected( int area1, int area2 )
{
	return CM_AreasConnected(area1, area2);
}


//-----------------------------------------------------------------------------
// Purpose:
// Input  : *origin -
//			*bits -
// Output : void
//-----------------------------------------------------------------------------
int IVEngineServer::GetArea( const Vector& origin )
{
	return CM_LeafArea( CM_PointLeafnum( origin ) );
}

void IVEngineServer::GetAreaBits( int area, unsigned char *bits, int buflen )
{
	CM_WriteAreaBits( bits, buflen, area );
}

bool IVEngineServer::GetAreaPortalPlane( Vector const &vViewOrigin, int portalKey, VPlane *pPlane )
{
	return CM_GetAreaPortalPlane( vViewOrigin, portalKey, pPlane );
}

client_textmessage_t *IVEngineServer::TextMessageGet( const char *pName )
{
	return ::TextMessageGet( pName );
}

void IVEngineServer::LogPrint(const char * msg)
{
	g_Log.Print( msg );
}
bool IVEngineServer::IsLogEnabled()
{
	return g_Log.IsActive();
}

// HACKHACK: Save/restore wrapper - Move this to a different interface
bool IVEngineServer::LoadGameState( char const *pMapName, bool createPlayers )
{
#ifndef DEDICATED
	return false;
#else
	return 0;
#endif
}

bool IVEngineServer::IsOverrideLoadGameEntsOn()
{
#ifndef DEDICATED
	return false;
#else
	return false;
#endif
}

void IVEngineServer::ForceFlushEntity( int iEntity )
{
	if ( g_pLocalNetworkBackdoor )
	{
		g_pLocalNetworkBackdoor->ForceFlushEntity( iEntity );
	}
}

void IVEngineServer::LoadAdjacentEnts( const char *pOldLevel, const char *pLandmarkName )
{
}

void IVEngineServer::ClearSaveDir()
{
}

void IVEngineServer::ClearSaveDirAfterClientLoad()
{
}


const char* IVEngineServer::GetMapEntitiesString()
{
	return CM_EntityString();
}

//-----------------------------------------------------------------------------
// Builds PVS information for an entity
//-----------------------------------------------------------------------------
inline bool SortClusterLessFunc( const int &left, const int &right )
{
	return left < right;
}

void IVEngineServer::BuildEntityClusterList( edict_t *pEdict, PVSInfo_t *pPVSInfo )
{
	int		i, j;
	int		topnode;
	int		leafCount;
	int		leafs[MAX_TOTAL_ENT_LEAFS], clusters[MAX_TOTAL_ENT_LEAFS];
	int		area;

	CleanUpEntityClusterList( pPVSInfo );
	pPVSInfo->m_pClusters = 0;
	pPVSInfo->m_nClusterCount = 0;
	pPVSInfo->m_nAreaNum = 0;
	pPVSInfo->m_nAreaNum2 = 0;
	if ( !pEdict )
		return;

	ICollideable *pCollideable = pEdict->GetCollideable();
	contract_assert( pCollideable );
	if ( !pCollideable )
		return;

	topnode = -1;

	//get all leafs, including solids
	Vector vecWorldMins, vecWorldMaxs;
	pCollideable->WorldSpaceSurroundingBounds( &vecWorldMins, &vecWorldMaxs );
	leafCount = CM_BoxLeafnums( vecWorldMins, vecWorldMaxs, leafs, MAX_TOTAL_ENT_LEAFS, &topnode );

	// set areas
	bool bAreaCheck = false;
	for ( i = 0; i < leafCount; i++ )
	{
		clusters[i] = CM_LeafCluster( leafs[i] );
		area = CM_LeafArea( leafs[i] );
		if ( area == 0 )
			continue;

		// doors may legally straggle two areas,
		// but nothing should ever need more than that
		if ( pPVSInfo->m_nAreaNum && pPVSInfo->m_nAreaNum != area )
		{
			if ( !bAreaCheck && pPVSInfo->m_nAreaNum2 && pPVSInfo->m_nAreaNum2 != area )
			{
				// if you are touching more than 2 areas, do a check to get the approximate best area
				bAreaCheck = true;
				if ( sv.IsLoading() )
				{
					ConDMsg ("Object touching 3 areas at %f %f %f\n", vecWorldMins[0], vecWorldMins[1], vecWorldMins[2]);
				}
			}
			pPVSInfo->m_nAreaNum2 = area;
		}
		else
		{
			pPVSInfo->m_nAreaNum = area;
		}
	}

	Vector center = (vecWorldMins+vecWorldMaxs) * 0.5f; // calc center

	if ( bAreaCheck )
	{
		// make sure the area of your center is being tested, otherwise just pick the first ones
		// in the list
		int leaf = CM_PointLeafnum( center );
		int area = CM_LeafArea(leaf);
		if ( pPVSInfo->m_nAreaNum != area && pPVSInfo->m_nAreaNum2 != area )
		{
			pPVSInfo->m_nAreaNum = area;
		}
	}
	pPVSInfo->m_nHeadNode = topnode;	// save headnode

	// save origin
	pPVSInfo->m_vCenter[0] = center[0];
	pPVSInfo->m_vCenter[1] = center[1];
	pPVSInfo->m_vCenter[2] = center[2];

	if ( leafCount >= MAX_TOTAL_ENT_LEAFS )
	{
		// assume we missed some leafs, and mark by headnode
		pPVSInfo->m_nClusterCount = -1;
		return;
	}

	pPVSInfo->m_pClusters = pPVSInfo->m_pClustersInline;
	if ( leafCount >= 16 )
	{
		std::make_heap( clusters, clusters + leafCount, SortClusterLessFunc );
		std::sort_heap( clusters, clusters + leafCount, SortClusterLessFunc );
		for ( i = 0; i < leafCount; i++ )
		{
			if ( clusters[i] == -1 )
				continue;		// not a visible leaf

			if ( ( i > 0 ) && ( clusters[i] == clusters[i-1] ) )
				continue;

			if ( pPVSInfo->m_nClusterCount == MAX_FAST_ENT_CLUSTERS )
			{
				unsigned short *pClusters = (unsigned short *)s_PVSInfoAllocator.alloc();
				std::memcpy( pClusters, pPVSInfo->m_pClusters, MAX_FAST_ENT_CLUSTERS * sizeof(unsigned short) );
				pPVSInfo->m_pClusters = pClusters;
			}
			else if ( pPVSInfo->m_nClusterCount == MAX_ENT_CLUSTERS )
			{
				// assume we missed some leafs, and mark by headnode
				s_PVSInfoAllocator.free( pPVSInfo->m_pClusters );
				pPVSInfo->m_pClusters = 0;
				pPVSInfo->m_nClusterCount = -1;
				break;
			}

			pPVSInfo->m_pClusters[pPVSInfo->m_nClusterCount++] = (short)clusters[i];
		}
		return;
	}

	for ( i = 0; i < leafCount; i++ )
	{
		if ( clusters[i] == -1 )
			continue;		// not a visible leaf

		for ( j = 0; j < i; j++ )
		{
			if ( clusters[j] == clusters[i] )
				break;
		}

		if ( j != i )
			continue;

		if ( pPVSInfo->m_nClusterCount == MAX_FAST_ENT_CLUSTERS )
		{
			unsigned short *pClusters = (unsigned short*)s_PVSInfoAllocator.alloc();
			std::memcpy( pClusters, pPVSInfo->m_pClusters, MAX_FAST_ENT_CLUSTERS * sizeof(unsigned short) );
			pPVSInfo->m_pClusters = pClusters;
		}
		else if ( pPVSInfo->m_nClusterCount == MAX_ENT_CLUSTERS )
		{
			// assume we missed some leafs, and mark by headnode
			s_PVSInfoAllocator.free( pPVSInfo->m_pClusters );
			pPVSInfo->m_pClusters = 0;
			pPVSInfo->m_nClusterCount = -1;
			break;
		}

		pPVSInfo->m_pClusters[pPVSInfo->m_nClusterCount++] = (short)clusters[i];
	}
}


//-----------------------------------------------------------------------------
// Cleans up the cluster list
//-----------------------------------------------------------------------------
void IVEngineServer::CleanUpEntityClusterList( PVSInfo_t *pPVSInfo )
{
	if ( pPVSInfo->m_nClusterCount > MAX_FAST_ENT_CLUSTERS )
	{
		s_PVSInfoAllocator.free( pPVSInfo->m_pClusters );
		pPVSInfo->m_pClusters = 0;
		pPVSInfo->m_nClusterCount = 0;
	}
}


//-----------------------------------------------------------------------------
// Adds a handle to the list of entities to update when a partition query occurs
//-----------------------------------------------------------------------------
void IVEngineServer::SolidMoved( edict_t *pSolidEnt, ICollideable *pSolidCollide, const Vector* pPrevAbsOrigin, bool accurateBboxTriggerChecks )
{
	SV_SolidMoved( pSolidEnt, pSolidCollide, pPrevAbsOrigin, accurateBboxTriggerChecks );
}

void IVEngineServer::TriggerMoved( edict_t *pTriggerEnt, bool accurateBboxTriggerChecks )
{
	SV_TriggerMoved( pTriggerEnt, accurateBboxTriggerChecks );
}


//-----------------------------------------------------------------------------
// Called by the server to determine violence settings.
//-----------------------------------------------------------------------------
bool IVEngineServer::IsLowViolence()
{
	return g_bLowViolence;
}

//-----------------------------------------------------------------------------
// Called by the (multiplayer) server to determine violence settings.
//-----------------------------------------------------------------------------
bool IVEngineServer::IsAnyClientLowViolence()
{
	for ( int i=0; i<sv.GetClientCount(); ++i )
	{
		CBaseClient *client = sv.Client(i);
		if ( client && client->IsLowViolenceClient() )
		{
			return true;
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
// Called by server to delay choreo sounds accordingly to IO latency.
//-----------------------------------------------------------------------------
float IVEngineServer::GetLatencyForChoreoSounds()
{
#ifdef DEDICATED
  return 0.0f;
#else
  return 0.0f;
#endif
}

void IVEngineServer::ClientCommand( edict_t *pEdict, const char *szFmt, ... )
{
	std::va_list args;
	__builtin_va_start( args, szFmt );
	ClientCommandV( pEdict, szFmt, args );
	__builtin_va_end( args );
}

void IVEngineServer::Con_NPrintf( int pos, const char *fmt, ... )
{
	std::va_list args;
	__builtin_va_start( args, fmt );
	Con_NPrintfV( pos, fmt, args );
	__builtin_va_end( args );
}

void IVEngineServer::Con_NXPrintf( const struct con_nprint_s *info, const char *fmt, ... )
{
	std::va_list args;
	__builtin_va_start( args, fmt );
	Con_NXPrintfV( info, fmt, args );
	__builtin_va_end( args );
}
