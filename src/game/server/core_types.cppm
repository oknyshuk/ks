// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation
// Copyright (c) Valve Corporation

// Value types, enums and small classes the entity core depends on that do not depend on it.

module;
#include <stdarg.h>
#include "basehandle.h"
#include "string_t.h"
#include "renderparm.h"
#include "bspfile.h"
#include "mathlib/femodeldesc.h"
#include "filesystem.h"
#include "tier2/tier2_logging.h"
#include "declare_class.h"
#include "../../baseentity.h"
#include "edict.h"
#include "entity_mixins.h"
#include "server_class.h"
#include "activitylist.h"
#include "datamap.h"
#include "dt_recv.h"
#include "dt_send.h"
#include "eiface.h"
#include "ichoreoeventcallback.h"
#include "iclientunknown.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "model_types.h"
#include "vphysics_interface.h"
#include "predictable_entity.h"
#include "choreoactor.h"
#include "choreochannel.h"
#include "choreoscene.h"
#include "iscenetokenprocessor.h"
#include "studio.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "bittools.h"
#include "worldsize.h"
#include "shareddefs.h"
#include "engine/IEngineSound.h"
#include "engine/IEngineTrace.h"
#include "engine/IStaticPropMgr.h"
#include "engine/ivdebugoverlay.h"
#include "igameevents.h"
#include "cs_bot_manager.h"
#include "ivoiceserver.h"
#include "proto_types.h"
#include "vscript/ivscript.h"
#include "enginecallback.h"
#include "irecipientfilter.h"
#include "shake.h"
#include "util.h"
#include "vscript_game.h"
#include "ai_debug_shared.h"
#include "responserules/response_types.h"
#include "../../ai_criteria.h"
#include "scenefilecache/ISceneFileCache.h"
#include "vcollide_parse.h"
#include "videocfg/videocfg.h"
#include "ai_criteria.h"
#include "baseentity.h"
#include <stddef.h>
#include "animation.h"
#include "bone_setup.h"
#include "datacache/idatacache.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "const.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "materialsystem/imaterial.h"
#include "BaseAnimatingOverlay.h"
#include "iservernetworkable.h"
#include "baseplayer_shared.h"
#include "localflexcontroller.h"
#include "shattersurfacetypes.h"
#include "modelentities.h"
#include "cached_file_data.h"
#include "ihandleentity.h"
#include "datamodel/dmattributetypes.h"
#include "vote_controller.h"
#include "basecombatweapon_shared.h"
#include "env_debughistory.h"
#include "soundflags.h"
#include "eventlist.h"
#include "bspflags.h"
#include "networkstringtabledefs.h"
#include "ispsharedmemory.h"
#include "stringregistry.h"
#include "vphysics/vehicles.h"
#include "tier2/resourceprecacher.h"
#include "trains.h"
#include <ihltv.h>
#include <ihltvdirector.h>
#include "../../public/responserules/response_types.h"
#include "responserules/rr_speechconcept.h"
#include "ai_speech.h"
#include "baseentity_shared.h"
#include "game/server/iplayerinfo.h"
#include "input_device.h"
#include "vphysics/player_controller.h"
#include "isaverestore.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "dt_utlvector_common.h"
#include "reflect_sendtable.h"
#include "cmodel.h"
#include "ispatialpartition.h"
#include "vphysics/object_hash.h"
#include "rope_shared.h"
#include "../predictable_entity.h"
#include "usermessages_schema.h"
#include "cs_gamerules.h"
#include "csgo_limits.h"
#include "../ai_criteria.h"
#include "coordsize.h"
#include "csgo_playeranimstate.h"

module ks.server:core_types;

import ks.tier1.createinterface;
import ks.core.basetypes;
import ks.math.vector;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.platform;
import ks.core.platform;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.core.threadtools;
import ks.tier1.reflect_wirevar;
import ks.core.vprof;
import ks.game.ai_activity;
import ks.math.ssequaternion;
import ks.core.dbg;
import ks.tier1.convar;
import ks.core.random;
import ks.math.ssemath;
import ks.math.vplane;
import ks.tier1.exprevaluator;
import ks.game.shareddefs;
import ks.core.color;
import ks.math.vmatrix;
import ks.tier1.icvar;
import ks.tier1.playerid;
import ks.game.entity_cast;
import ks.tier1.strtools;
import ks.game.entitycore;
import ks.game.mapentities_shared;
import ks.tier1.datamanager;
import ks.game.igamemovement;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.map_ops;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.tier1.envelope;
import ks.core.tslist;
import ks.core.logging;
import ks.game.iplayeranimstate;
import ks.math.vector2d;
import ks.game.postprocess_shared;
import ks.game.beam_flags;
import ks.tier1.fixed_pool;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import ks.core.numeric;
import ks.tier1.registry;
import ks.tier1.memstack;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import ks.game.cstrike15.cstrike15_gcconstants;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.game.in_buttons;
import ks.game.gamemovement;
import ks.tier1.iconvar;
import ks.game.triggers_shared;
import ks.core.cmdline;
import ks.core.time;
import ks.tier1.intern_pool;

using namespace ::ks::reflect;

// Classes this module only names, defined by the engine, the client or nowhere (one declaration for the whole module).
class CAI_BaseNPC;
class CAI_Senses;
class CBasePlayerWeapon;
class CButtonTimed;
class CCycler;
class CFuncElevator;
class CGameStats;
class CGlobalEvent;
class CHudTexture;
class CInfoElevatorFloor;
class CMenu;
class CSNavNode;
class CScriptedTarget;
class CSquadNPC;
class CTFTeam;
class CVGuiScreen;
class C_BaseAnimating;
struct DecoyWeaponProfile;
class IMapData;
class INextBot;
class IPhysicsMaterial;
class IUserMessageBinder;
struct ScriptNoBase_t;
struct SensorGrenadeWeaponProfile;
struct TimedOverlay_t;
struct WeaponPaintableMaterial_t;
struct rotatingpushmove_t;

// The classes of this partition name each other through pointers and references.
class BotEventInterface;
class BotProfile;
class BotProfileManager;
class BotSpeakable;
class CBaseEntityList;
class CCSGameRules;
class CCSInventoryManager;
class CCSMatch;
class CCSPlayerInventory;
class CCSWeaponInfo;
class CCommandContext;
class CDefScriptScopeBase;
class CEconGraffitiTintDefinition;
class CEconItemAttributeDefinition;
class CEconItemDefinition;
class CEconItemSchema;
class CEconItemView;
class CEconMusicDefinition;
class CEconPersonaDataPublic;
class CEconQuestDefinition;
class CEconTauntDefinition;
class CEntInfo;
class CEventAction;
class CEventRegister;
class CGameEventListener;
class CGameString;
class CInventoryManager;
class CModAnimConfig;
class CPaintKit;
class CPlayerCmdInfo;
class CPlayerSimInfo;
class CProPlayerData;
class CSchemaAttributeDefHandle;
class CScriptCreatedItem;
class CScriptKeyValues;
class CSimpleSimTimer;
class CSoundEnvelope;
class CStickerKit;
class CStopwatch;
class CStopwatchBase;
class CTimedEventMgr;
class CUserCmd;
class FunFactEvaluator;
class IBreakableWithPropData;
class IEventRegisterCallback;
class IWatcherCallback;
class RebuyStruct;
struct AutoBuyInfoStruct;
struct BobState_t;
struct ConceptHistory_t;
struct EmitSound_t;
struct FunFact;
struct Ray;
struct ResponseContext_t;
struct WeaponInfoLookup;
struct WeaponProficiencyInfo_t;
struct aimmatrix_transition_t;
struct impactdamagetable_t;
struct impactentry_t;
struct inflictorstate_t;
struct locksound_t;
struct notify_destroy_params_t;
struct notify_system_event_params_t;
struct notify_teleport_params_t;
struct vphysics_objectstress_t;


// ==========================================================================================
// script glue (former :vscript_glue)
// ==========================================================================================

// declarations / purview macros repeated from their home partition

extern IScriptVM * g_pScriptVM;

class CDefScriptScopeBase
{
public:
	static IScriptVM *GetVM()
	{
		return g_pScriptVM;
	}
};

template <class BASE_CLASS = CDefScriptScopeBase>
class CScriptScopeT : public CDefScriptScopeBase
{
public:
	CScriptScopeT() :
		m_hScope( INVALID_HSCRIPT ),
		m_flags( 0 )
	{
	}

	~CScriptScopeT()
	{
		Term();
	}

	bool IsInitialized()
	{
		return m_hScope != INVALID_HSCRIPT;
	}

	bool Init( const char *pszName )
	{
		m_hScope = GetVM()->CreateScope( pszName );
		return ( m_hScope != nullptr );
	}

	bool Init( HSCRIPT hScope, bool bExternal = true )
	{
		if ( bExternal )
		{
			m_flags |= EXTERNAL;
		}
		m_hScope = hScope;
		return ( m_hScope != nullptr );
	}

	bool InitGlobal()
	{
		contract_assert( 0 ); // todo [3/24/2008 tom]
		m_hScope = GetVM()->CreateScope( "" );
		return ( m_hScope != nullptr );
	}

	void Term()
	{
		if ( m_hScope != INVALID_HSCRIPT )
		{
			IScriptVM *pVM = GetVM();
			if ( pVM )
			{
				for ( HSCRIPT *pFunc : m_FuncHandles )
					pVM->ReleaseFunction( *pFunc );
			}
			m_FuncHandles.clear();
			if ( m_hScope && pVM && !(m_flags & EXTERNAL) )
			{
				pVM->ReleaseScope( m_hScope );
			}
			m_hScope = INVALID_HSCRIPT;
		}
		m_flags = 0;
	}

	void InvalidateCachedValues()
	{
		IScriptVM *pVM = GetVM();
		for ( HSCRIPT *pFunc : m_FuncHandles )
		{
			if ( *pFunc )
				pVM->ReleaseFunction( *pFunc );
			*pFunc = INVALID_HSCRIPT;
		}
		m_FuncHandles.clear();
	}

	operator HSCRIPT()
	{
		return ( m_hScope != INVALID_HSCRIPT ) ? m_hScope : nullptr;
	}

	bool ValueExists( const char *pszKey )																							{ return GetVM()->ValueExists( m_hScope, pszKey ); }
	bool SetValue( const char *pszKey, const ScriptVariant_t &value )																{ return GetVM()->SetValue(m_hScope, pszKey, value ); }
	bool GetValue( const char *pszKey, ScriptVariant_t *pValue )																	{ return GetVM()->GetValue(m_hScope, pszKey, pValue ); }
	void ReleaseValue( ScriptVariant_t &value )																						{ GetVM()->ReleaseValue( value ); }
	bool ClearValue( const char *pszKey)																							{ return GetVM()->ClearValue( m_hScope, pszKey ); }

	ScriptStatus_t Run( HSCRIPT hScript )
	{
		InvalidateCachedValues();
		return GetVM()->Run( hScript, m_hScope );
	}

	ScriptStatus_t Run( const char *pszScriptText, const char *pszScriptName = nullptr )
	{
		InvalidateCachedValues();
		HSCRIPT hScript = GetVM()->CompileScript( pszScriptText, pszScriptName );
		if ( hScript )
		{
			ScriptStatus_t result = GetVM()->Run( hScript, m_hScope );
			GetVM()->ReleaseScript( hScript );
			return result; 
		}
		return SCRIPT_ERROR;
	}

	ScriptStatus_t Run( const unsigned char *pszScriptText, const char *pszScriptName = nullptr )
	{
		return Run( (const char *)pszScriptText, pszScriptName);
	}

	HSCRIPT LookupFunction( const char *pszFunction )
	{
		return GetVM()->LookupFunction( pszFunction, m_hScope );
	}

	void ReleaseFunction( HSCRIPT hScript )
	{
		GetVM()->ReleaseFunction( hScript );
	}

	bool FunctionExists( const char *pszFunction )
	{
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		GetVM()->ReleaseFunction( hFunction );
		return ( hFunction != nullptr ) ;
	}

	//-----------------------------------------------------

	enum Flags_t
	{
		EXTERNAL = 0x01,
	};

	//-----------------------------------------------------

	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn = nullptr )
	{
		return GetVM()->ExecuteFunction( hFunction, nullptr, 0, pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1 )
	{
		ScriptVariant_t args[1]; args[0] = arg1;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2 )
	{
		ScriptVariant_t args[2]; args[0] = arg1; args[1] = arg2;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3 )
	{
		ScriptVariant_t args[3]; args[0] = arg1; args[1] = arg2; args[2] = arg3;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4 )
	{
		ScriptVariant_t args[4]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5 )
	{
		ScriptVariant_t args[5]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6 )
	{
		ScriptVariant_t args[6]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7 )
	{
		ScriptVariant_t args[7]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8 )
	{
		ScriptVariant_t args[8]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9 )
	{
		ScriptVariant_t args[9]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9, typename ARG_TYPE_10>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9, ARG_TYPE_10 arg10 )
	{
		ScriptVariant_t args[10]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9; args[9] = arg10;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9, typename ARG_TYPE_10, typename ARG_TYPE_11>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9, ARG_TYPE_10 arg10, ARG_TYPE_11 arg11 )
	{
		ScriptVariant_t args[11]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9; args[9] = arg10; args[10] = arg11;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9, typename ARG_TYPE_10, typename ARG_TYPE_11, typename ARG_TYPE_12>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9, ARG_TYPE_10 arg10, ARG_TYPE_11 arg11, ARG_TYPE_12 arg12 )
	{
		ScriptVariant_t args[12]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9; args[9] = arg10; args[10] = arg11; args[11] = arg12;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9, typename ARG_TYPE_10, typename ARG_TYPE_11, typename ARG_TYPE_12, typename ARG_TYPE_13>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9, ARG_TYPE_10 arg10, ARG_TYPE_11 arg11, ARG_TYPE_12 arg12, ARG_TYPE_13 arg13 )
	{
		ScriptVariant_t args[13]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9; args[9] = arg10; args[10] = arg11; args[11] = arg12; args[12] = arg13;
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9, typename ARG_TYPE_10, typename ARG_TYPE_11, typename ARG_TYPE_12, typename ARG_TYPE_13, typename ARG_TYPE_14>
	ScriptStatus_t Call( HSCRIPT hFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9, ARG_TYPE_10 arg10, ARG_TYPE_11 arg11, ARG_TYPE_12 arg12, ARG_TYPE_13 arg13, ARG_TYPE_14 arg14 )
	{
		ScriptVariant_t args[14]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9; args[9] = arg10; args[10] = arg11; args[11] = arg12; args[12] = arg13; args[13] = arg14; 
		return GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
	}

	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn = nullptr )
	{
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, nullptr, 0, pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1 )
	{
		ScriptVariant_t args[1]; args[0] = arg1;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2 )
	{
		ScriptVariant_t args[2]; args[0] = arg1; args[1] = arg2;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3 )
	{
		ScriptVariant_t args[3]; args[0] = arg1; args[1] = arg2; args[2] = arg3;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4 )
	{
		ScriptVariant_t args[4]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5 )
	{
		ScriptVariant_t args[5]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6 )
	{
		ScriptVariant_t args[6]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7 )
	{
		ScriptVariant_t args[7]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8 )
	{
		ScriptVariant_t args[8]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9 )
	{
		ScriptVariant_t args[9]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9, typename ARG_TYPE_10>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9, ARG_TYPE_10 arg10 )
	{
		ScriptVariant_t args[10]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9; args[9] = arg10;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9, typename ARG_TYPE_10, typename ARG_TYPE_11>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9, ARG_TYPE_10 arg10, ARG_TYPE_11 arg11 )
	{
		ScriptVariant_t args[11]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9; args[9] = arg10; args[10] = arg11;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9, typename ARG_TYPE_10, typename ARG_TYPE_11, typename ARG_TYPE_12>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9, ARG_TYPE_10 arg10, ARG_TYPE_11 arg11, ARG_TYPE_12 arg12 )
	{
		ScriptVariant_t args[12]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9; args[9] = arg10; args[10] = arg11; args[11] = arg12;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9, typename ARG_TYPE_10, typename ARG_TYPE_11, typename ARG_TYPE_12, typename ARG_TYPE_13>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9, ARG_TYPE_10 arg10, ARG_TYPE_11 arg11, ARG_TYPE_12 arg12, ARG_TYPE_13 arg13 )
	{
		ScriptVariant_t args[13]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9; args[9] = arg10; args[10] = arg11; args[11] = arg12; args[12] = arg13;
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

	template <typename ARG_TYPE_1, typename ARG_TYPE_2, typename	ARG_TYPE_3,	typename ARG_TYPE_4, typename ARG_TYPE_5, typename ARG_TYPE_6, typename ARG_TYPE_7, typename ARG_TYPE_8, typename ARG_TYPE_9, typename ARG_TYPE_10, typename ARG_TYPE_11, typename ARG_TYPE_12, typename ARG_TYPE_13, typename ARG_TYPE_14>
	ScriptStatus_t Call( const char *pszFunction, ScriptVariant_t *pReturn, ARG_TYPE_1 arg1, ARG_TYPE_2 arg2, ARG_TYPE_3 arg3, ARG_TYPE_4 arg4, ARG_TYPE_5 arg5, ARG_TYPE_6 arg6, ARG_TYPE_7 arg7, ARG_TYPE_8 arg8, ARG_TYPE_9 arg9, ARG_TYPE_10 arg10, ARG_TYPE_11 arg11, ARG_TYPE_12 arg12, ARG_TYPE_13 arg13, ARG_TYPE_14 arg14 )
	{
		ScriptVariant_t args[14]; args[0] = arg1; args[1] = arg2; args[2] = arg3; args[3] = arg4; args[4] = arg5; args[5] = arg6; args[6] = arg7; args[7] = arg8; args[8] = arg9; args[9] = arg10; args[10] = arg11; args[11] = arg12; args[12] = arg13; args[13] = arg14; 
		HSCRIPT hFunction = GetVM()->LookupFunction( pszFunction, m_hScope );
		if ( !hFunction )
			return SCRIPT_ERROR;
		ScriptStatus_t status = GetVM()->ExecuteFunction( hFunction, args, std::size( args ), pReturn, m_hScope, true );
		GetVM()->ReleaseFunction( hFunction );
		return status;
	}

protected:
	HSCRIPT m_hScope;
	int m_flags;
	std::vector<HSCRIPT *> m_FuncHandles;
};

typedef CScriptScopeT<> CScriptScope;







inline constexpr auto TEAMNUM_NUM_BITS = 6;

// CPU_LEVEL_BIT_COUNT / GPU_LEVEL_BIT_COUNT, named by the Net annotations on the four
// m_n{Min,Max}{CPU,GPU}Level members.

// Named by the Net annotation on m_iParentAttachment. The definition lives in
// game/shared/baseentity_shared.h, which includes *this* header, so it is not visible from
// there; an identical redefinition is well-formed.

// Named by the Net annotations on m_vecOrigin and m_angRotation, so they have to be constant
// expressions here rather than const ints in baseentity.cpp beside the table.
constexpr int SENDPROP_ANGROTATION_DEFAULT_BITS = 13;

constexpr int SENDPROP_VECORIGIN_FLAGS = SPROP_CELL_COORD|SPROP_CHANGES_OFTEN;

namespace DT_AnimTimeMustBeFirst { extern SendTable g_SendTable; }

void SendProxy_AnimTime( const SendProp *pProp, const void *pStruct,
    const void *pData, DVariant *pOut, int iElement, int objectID );

void SendProxy_SimulationTime( const SendProp *pProp, const void *pStruct,
    const void *pVarData, DVariant *pOut, int iElement, int objectID );

// Defined in baseentity.cpp; named by the Net annotation on m_angRotation.
void SendProxy_Angles( const SendProp *pProp, const void *pStruct,
    const void *pData, DVariant *pOut, int iElement, int objectID );

// Defined in baseentity.cpp; named by the SubTable annotation on CBaseEntity, and declared again
// beside CBaseAnimating, which sends the same proxy for its own serveranimdata sub-table.
void *SendProxy_ClientSideAnimation( const SendProp *pProp, const void *pStruct,
    const void *pVarData, CSendProxyRecipients *pRecipients,
    int objectID );

// ----------------------------------------------------------------------------
// KeyValues access
// ----------------------------------------------------------------------------
class CScriptKeyValues
{
public:
	CScriptKeyValues( KeyValues *pKeyValues = nullptr );
	~CScriptKeyValues( );

	HSCRIPT ScriptFindKey( const char *pszName );
	HSCRIPT ScriptGetFirstSubKey( void );
	HSCRIPT ScriptGetNextKey( void );
	int ScriptGetKeyValueInt( const char *pszName );
	float ScriptGetKeyValueFloat( const char *pszName );
	const char *ScriptGetKeyValueString( const char *pszName );
	bool ScriptIsKeyValueEmpty( const char *pszName );
	bool ScriptGetKeyValueBool( const char *pszName );
	void ScriptReleaseKeyValues( );

	KeyValues *m_pKeyValues;	// actual KeyValue entity
};

// ==========================================================================================
// entity handles (former :entity_handle)
// ==========================================================================================


// declarations / purview macros repeated from their home partition

class CEntInfo
{
public:
	IHandleEntity	*m_pEntity;
	int				m_SerialNumber;
	CEntInfo		*m_pPrev;
	CEntInfo		*m_pNext;
	string_t		m_iName;
	string_t		m_iClassName;

	void			ClearLinks();
};

class CBaseEntityList
{
public:
	CBaseEntityList();
	~CBaseEntityList();
	
	// Add and remove entities. iForcedSerialNum should only be used on the client. The server
	// gets to dictate what the networkable serial numbers are on the client so it can send
	// ehandles over and they work.
	CBaseHandle AddNetworkableEntity( IHandleEntity *pEnt, int index, int iForcedSerialNum = -1 );
	CBaseHandle AddNonNetworkableEntity( IHandleEntity *pEnt );
	void RemoveEntity( CBaseHandle handle );

	// Get an ehandle from a networkable entity's index (note: if there is no entity in that slot,
	// then the ehandle will be invalid and produce NULL).
	CBaseHandle GetNetworkableHandle( int iEntity ) const;

	// ehandles use this in their Get() function to produce a pointer to the entity.
	IHandleEntity* LookupEntity( const CBaseHandle &handle ) const;
	IHandleEntity* LookupEntityByNetworkIndex( int edictIndex ) const;

	// Use these to iterate over all the entities.
	CBaseHandle FirstHandle() const;
	CBaseHandle NextHandle( CBaseHandle hEnt ) const;
	static CBaseHandle InvalidHandle();

	const CEntInfo *FirstEntInfo() const;
	const CEntInfo *NextEntInfo( const CEntInfo *pInfo ) const;
	const CEntInfo *GetEntInfoPtr( const CBaseHandle &hEnt ) const;
	const CEntInfo *GetEntInfoPtrByIndex( int index ) const;

	// Used by Foundry when an entity is respawned/edited.
	// We force the new entity's ehandle to be the same so anyone pointing at it still gets a valid CBaseEntity out of their ehandle.
	void ForceEntSerialNumber( int iEntIndex, int iSerialNumber );

private:

	CBaseHandle AddEntityAtSlot( IHandleEntity *pEnt, int iSlot, int iForcedSerialNum );
	// notify: tell CGlobalEntityList. Not from ~CBaseEntityList, where the derived class is already destroyed.
	void RemoveEntityAtSlot( int iSlot, bool notify = true );

private:
	
	class CEntInfoList
	{
	public:
		CEntInfoList();

		const CEntInfo	*Head() const { return m_pHead; }
		const CEntInfo	*Tail() const { return m_pTail; }
		CEntInfo		*Head() { return m_pHead; }
		CEntInfo		*Tail() { return m_pTail; }
		void			AddToHead( CEntInfo *pElement ) { LinkAfter( nullptr, pElement ); }
		void			AddToTail( CEntInfo *pElement ) { LinkBefore( nullptr, pElement ); }

		void LinkBefore( CEntInfo *pBefore, CEntInfo *pElement );
		void LinkAfter( CEntInfo *pBefore, CEntInfo *pElement );
		void Unlink( CEntInfo *pElement );
		bool IsInList( CEntInfo *pElement );
	
	private:
		CEntInfo		*m_pHead;
		CEntInfo		*m_pTail;
	};

	int GetEntInfoIndex( const CEntInfo *pEntInfo ) const;

	// The first MAX_EDICTS entities are networkable. The rest are client-only or server-only.
	CEntInfo m_EntPtrArray[NUM_ENT_ENTRIES];
	CEntInfoList	m_activeList;
	CEntInfoList	m_freeNonNetworkableList;
};

// ------------------------------------------------------------------------------------ //
// Inlines.
// ------------------------------------------------------------------------------------ //

	

extern CBaseEntityList *g_pEntityList;


// -------------------------------------------------------------------------------------------------- //
// Game-code CBaseHandle implementation.
// -------------------------------------------------------------------------------------------------- //


inline IHandleEntity* EntityFromHandle( const CBaseHandle &handle )
{
	return g_pEntityList->LookupEntity( handle );
}

inline bool operator !=( const CBaseHandle &handle, const IHandleEntity *pEnt )
{
	return EntityFromHandle( handle ) != pEnt;
}

// -------------------------------------------------------------------------------------------------- //
// CHandle.
//
// Only safe to use in cases where you can statically verify that T* can safely be reinterpret-casted
// to IHandleEntity*; that is, that it's derived from IHandleEntity and IHandleEntity is the
// first base class.
//
// Unfortunately some classes are forward-declared and the compiler can't determine at compile time
// how to static_cast<> them to IHandleEntity.
// -------------------------------------------------------------------------------------------------- //
template< class T >
class CHandle : public CBaseHandle
{
public:

			CHandle();
			CHandle( int iEntry, int iSerialNumber );
	/*implicit*/ CHandle( T *pVal );
	/*implicit*/ CHandle( INVALID_EHANDLE_tag );
	// Declared, not implicit: GCC 17 crashes declaring the implicit members of a specialisation
	// that another partition instantiated.
	CHandle( const CHandle & ) noexcept = default;
	CHandle &operator=( const CHandle & ) noexcept = default;
	~CHandle() noexcept = default;

	// NOTE: The following two constructor functions are not type-safe, and can allow creating a
	// CHandle<T> that doesn't actually point to an object of type T.
	//
	// It is your responsibility to ensure that the target of the handle actually points to the
	// correct type of object before calling these functions.

	static CHandle<T> UnsafeFromBaseHandle( const CBaseHandle& handle );

	// The index should have come from a call to CBaseHandle::ToInt(). If it hasn't, you're in trouble.
	static CHandle<T> UnsafeFromIndex( int index );

	T*		Get() const;
	void	Set( const T* pVal )
	{
		CBaseHandle::Set( reinterpret_cast<const IHandleEntity*>( pVal ) );
	}

	/*implicit*/ operator T*();
	/*implicit*/ operator T*() const;

	bool	operator !() const;
	bool	operator==( T *val ) const;
	bool	operator!=( T *val ) const;
	CHandle& operator=( const T *val )
	{
		Set( val );
		return *this;
	}

	T*		operator->() const;
};

template<class T>
inline CHandle<T>::CHandle( INVALID_EHANDLE_tag )
	: CBaseHandle( INVALID_EHANDLE )
{
}

template<class T>
inline CHandle<T>::CHandle( T *pObj )
	: CBaseHandle( INVALID_EHANDLE )
{
	Set( pObj );
}

// ==========================================================================================
// econ items (former :econ.econ_item_schema_minimal)
// ==========================================================================================


// Purpose: Minimal econ item schema for CS:GO weapon system
//         Provides essential item definitions for weapon creation and lookups

// Forward declarations

// Include cs_shareddefs.h for loadout_positions_t enum and team constants
// This avoids duplicate definitions

// Number of team slots for loadout arrays (noteam, undefined, terrorists, counter-terrorists)
// This matches the team indexing used in the original econ code
inline constexpr auto LOADOUT_COUNT = 4;

//-----------------------------------------------------------------------------
// CEconItemDefinition - Minimal item definition
// Contains only the essential fields needed for weapon creation
//-----------------------------------------------------------------------------
class CEconItemDefinition
{
public:
	CEconItemDefinition();
	~CEconItemDefinition();

	// Initialize from KeyValues with prefab inheritance
	bool BInitFromKV( KeyValues *pKV, KeyValues *pPrefabs, CEconItemSchema *pSchema );

	// Accessors
	uint16 GetDefinitionIndex() const { return m_nDefIndex; }
	const char *GetDefinitionName() const { return m_szDefinitionName; }
	const char *GetItemClass() const { return m_szItemClass; }
	const char *GetItemBaseName() const { return m_szItemBaseName; }
	int GetDefaultLoadoutSlot() const { return m_iDefaultLoadoutSlot; }
	int GetLoadoutSlot( int iTeam ) const;
	int GetUsedByTeam() const;
	bool CanBeUsedByTeam( int iTeam ) const;
	int GetPrimaryReserveAmmoMax() const { return m_iPrimaryReserveAmmoMax; }
	int GetPrimaryClipSize() const { return m_iPrimaryClipSize; }
	bool IsHidden() const { return m_bHidden; }
	bool IsBaseItem() const { return m_bBaseItem; }
	bool IsDefaultSlotItem() const { return m_bDefaultSlotItem; }
	KeyValues *GetRawDefinition() const { return m_pKVItem; }

	// Model accessors
	const char *GetBasePlayerDisplayModel() const { return m_szModelPlayer; }
	const char *GetWorldDisplayModel() const { return m_szModelWorld; }
	// Returns NULL (not "") when unset, matching the original econ schema contract:
	// the NULL-check callers (CCSWeaponInfo::GetWorldDroppedModel /
	// CBaseCombatWeapon::GetWorldDroppedModel) depend on it so they can fall back to
	// the world model instead of setting an empty (invisible) model on dropped weapons.
	const char *GetWorldDroppedModel() const { return m_szWorldDroppedModel[0] ? m_szWorldDroppedModel : nullptr; }

	// Stub accessors for compatibility (return NULL/defaults)
	const char *GetPrimaryAmmo() const { return nullptr; }
	const char *GetEntityOverrideModel() const { return nullptr; }
	const char *GetViewOverrideModel() const { return nullptr; }
	const char *GetWeaponReplacementSound( int iIndex ) const { return nullptr; }
	bool AreSlotsConsideredIdentical( int slot1, int slot2 ) const { return slot1 == slot2; }

private:
	// Core identification
	uint16 m_nDefIndex;
	char m_szDefinitionName[64];    // "weapon_knife_t"
	char m_szItemClass[64];         // "weapon_knife" (entity class)
	char m_szItemBaseName[64];      // Display name token

	// Loadout
	int m_iDefaultLoadoutSlot;      // LOADOUT_POSITION_MELEE etc
	int m_iLoadoutSlots[LOADOUT_COUNT];
	bool m_bClassUsability[LOADOUT_COUNT]; // Which teams can use

	// Weapon stats from attributes
	int m_iPrimaryReserveAmmoMax;
	int m_iPrimaryClipSize;

	// Flags
	bool m_bHidden;
	bool m_bBaseItem;
	bool m_bDefaultSlotItem;

	// Models
	char m_szModelPlayer[260];
	char m_szModelWorld[260];
	char m_szWorldDroppedModel[260];

	// Raw KV for any additional lookups
	KeyValues *m_pKVItem;
};

//-----------------------------------------------------------------------------
// CEconItemSchema - Minimal schema manager
// Parses items_game.txt and provides item definition lookups
//-----------------------------------------------------------------------------
class CEconItemSchema
{
public:
	CEconItemSchema();
	~CEconItemSchema();

	// Initialize the schema from items_game.txt
	bool BInit( const char *pszFilename );

	// Item definition lookups
	CEconItemDefinition *GetItemDefinition( uint16 nDefIndex ) const;
	CEconItemDefinition *GetItemDefinitionByName( const char *pszName ) const;
	CEconItemDefinition *GetItemDefinitionByMapIndex( int index ) const;

	// Iteration
	int GetItemDefinitionCount() const { return ( int )m_vecItems.size(); }

	// Precache all models referenced by item definitions (call during map load)
	void PrecacheItemDefinitionModels() const;

	// Stub accessors for compatibility (return NULL)
	class CEconItemAttributeDefinition *GetAttributeDefinitionByName( const char * ) const { return nullptr; }
	class CEconMusicDefinition *GetMusicDefinition( uint32 ) const { return nullptr; }
	class CEconQuestDefinition *GetQuestDefinition( uint32 ) const { return nullptr; }
	class CEconTauntDefinition *GetTauntDefinition( uint32 ) const { return nullptr; }
	class CPaintKit *GetPaintKitDefinition( uint32 ) const { return nullptr; }
	class CProPlayerData *GetProPlayerDataByAccountID( uint64 ) const { return nullptr; }
	class CStickerKit *GetStickerKitDefinition( uint32 ) const { return nullptr; }
	class CEconGraffitiTintDefinition *GetGraffitiTintDefinitionByID( uint8 ) const { return nullptr; }

private:
	// Parse prefabs section
	bool BInitPrefabs( KeyValues *pKVPrefabs );

	// Parse items section
	bool BInitItems( KeyValues *pKVItems );

	// Merge prefab values into an item's KeyValues
	KeyValues *MergeWithPrefab( KeyValues *pKVItem, const char *pszPrefab );

	// Helper to resolve nested prefab inheritance
	KeyValues *GetMergedPrefab( const char *pszPrefabName );

	// Storage
	std::vector<std::unique_ptr<CEconItemDefinition>> m_vecItems; // Load order; GetItemDefinitionByMapIndex order
	std::unordered_map<int, int> m_mapItems;                       // Def index -> m_vecItems slot
	ks::idict<CEconItemDefinition*> m_dictItemsByName;             // By name
	ks::idict<std::unique_ptr<KeyValues>> m_dictPrefabs;           // Prefab definitions
	ks::idict<std::unique_ptr<KeyValues>> m_dictMergedPrefabs;     // Cached merged prefabs

	bool m_bInitialized;
};

// ==========================================================================================
// shared definitions (former :shared_defs)
// ==========================================================================================
extern CGlobalVars *gpGlobals;

// Teams tracked by nav areas (danger, blocking); lives here because :props sizes arrays with it.
// BOTPORT: Clean up relationship between team index and danger storage in nav areas
enum { MAX_NAV_TEAMS = 2 };

struct EmitSound_t
{
	EmitSound_t() :
		m_nChannel( 0 ),
		m_pSoundName( 0 ),
		m_flVolume( VOL_NORM ),
		m_SoundLevel( SNDLVL_NONE ),
		m_nFlags( 0 ),
		m_nPitch( PITCH_NORM ),
		m_pOrigin( 0 ),
		m_flSoundTime( 0.0f ),
		m_pflSoundDuration( 0 ),
		m_bEmitCloseCaption( true ),
		m_bWarnOnMissingCloseCaption( false ),
		m_bWarnOnDirectWaveReference( false ),
		m_nSpeakerEntity( -1 ),
		m_UtlVecSoundOrigin(),
		m_hSoundScriptHash( SOUNDEMITTER_INVALID_HASH ),
		m_nSoundEntryVersion( 1 )
	{
	}

	EmitSound_t( const CSoundParameters &src );

	int							m_nChannel;
	char const					*m_pSoundName;
	float						m_flVolume;
	soundlevel_t				m_SoundLevel;
	int							m_nFlags;
	int							m_nPitch;
	const Vector				*m_pOrigin;
	float						m_flSoundTime; ///< NOT DURATION, but rather, some absolute time in the future until which this sound should be delayed
	float						*m_pflSoundDuration;
	bool						m_bEmitCloseCaption;
	bool						m_bWarnOnMissingCloseCaption;
	bool						m_bWarnOnDirectWaveReference;
	int							m_nSpeakerEntity;
	mutable std::vector< Vector >	m_UtlVecSoundOrigin;  ///< Actual sound origin(s) (can be multiple if sound routed through speaker entity(ies) )
	mutable HSOUNDSCRIPTHASH	m_hSoundScriptHash;
	int							m_nSoundEntryVersion;
};

extern CUniformRandomStream		*random_valve;

														// interface are in TF2, should probably move
														// to TF2/HL2 neutral territory


extern IVEngineServer			*engine;

extern IGameEventManager2		*gameeventmanager;

int ExtractBbox( CStudioHdr *pstudiohdr, int sequence, Vector& mins, Vector& maxs );

void ResetActivityIndexes( CStudioHdr *pstudiohdr );

int SelectWeightedSequence( CStudioHdr *pstudiohdr, int activity, int curSequence = -1 );

// Picks the sequence with the most matching modifiers.
int SelectWeightedSequenceFromModifiers( CStudioHdr *pstudiohdr, int activity, const ActivityModifierSym_t *pActivityModifiers, int iModifierCount );

int SelectHeaviestSequence( CStudioHdr *pstudiohdr, int activity );

void ResetEventIndexes( CStudioHdr *pstudiohdr );

int LookupActivity( CStudioHdr *pstudiohdr, const char *label );

int LookupSequence( CStudioHdr *pstudiohdr, const char *label );

void GetSequenceLinearMotion( CStudioHdr *pstudiohdr, int iSequence, const float poseParameter[], Vector *pVec );

const char *GetSequenceName( CStudioHdr *pstudiohdr, int sequence );

const char *GetSequenceActivityName( CStudioHdr *pstudiohdr, int iSequence );

int FindTransitionSequence( CStudioHdr *pstudiohdr, int iCurrentSequence, int iGoalSequence, int *piDir );

bool GotoSequence( CStudioHdr *pstudiohdr, int iCurrentSequence, float flCurrentCycle, float flCurrentRate, int iGoalSequence, int &nNextSequence, float &flNextCycle, int &iNextDir );

void SetBodygroup( CStudioHdr *pstudiohdr, int& body, int iGroup, int iValue );

int GetBodygroup( CStudioHdr *pstudiohdr, int body, int iGroup );

void SetBodygroupPreset( CStudioHdr *pstudiohdr, int& body, char const *szName );

const char *GetBodygroupName( CStudioHdr *pstudiohdr, int iGroup );

int FindBodygroupByName( CStudioHdr *pstudiohdr, const char *name );

const char *GetBodygroupPartName( CStudioHdr *pstudiohdr, int iGroup, int iPart );

int GetBodygroupCount( CStudioHdr *pstudiohdr, int iGroup );

int GetNumBodyGroups( CStudioHdr *pstudiohdr );

int GetSequenceActivity( CStudioHdr *pstudiohdr, int sequence, int *pweight = nullptr );

const char *GetHitboxSetName( CStudioHdr *pstudiohdr, int setnumber );

int GetHitboxSetCount( CStudioHdr *pstudiohdr );

float GetFirstSequenceAnimTag( CStudioHdr *pstudiohdr, int sequence, int nDesiredTag, float flStart = 0, float flEnd = 1 );

float GetAnySequenceAnimTag( CStudioHdr *pstudiohdr, int sequence, int nDesiredTag, float flDefault );

namespace DT_ServerAnimationData { extern SendTable g_SendTable; }


// Purpose: Color correction entity.

// Spawn Flags
inline constexpr auto SF_COLORCORRECTION_MASTER = 0x0001;

inline constexpr auto SF_COLORCORRECTION_CLIENTSIDE = 0x0002;

// Purpose: Pool of all per-level strings. Allocates memory for strings,
//			consolodating duplicates. The memory is freed on behalf of clients
//			at level transition. Strings are of type string_t.


//-----------------------------------------------------------------------------
// String allocation
//-----------------------------------------------------------------------------
string_t AllocPooledString( const char *pszValue );

struct WeaponProficiencyInfo_t
{
	float	spreadscale;
	float	bias;
};

enum WeaponProficiency_t
{
	WEAPON_PROFICIENCY_POOR = 0,
	WEAPON_PROFICIENCY_AVERAGE,
	WEAPON_PROFICIENCY_GOOD,
	WEAPON_PROFICIENCY_VERY_GOOD,
	WEAPON_PROFICIENCY_PERFECT,
};

// Loadout slot positions
enum loadout_positions_t
{
	LOADOUT_POSITION_INVALID = -1,
	LOADOUT_POSITION_MELEE = 0,
	LOADOUT_POSITION_C4,
	LOADOUT_POSITION_SECONDARY0,
	LOADOUT_POSITION_SECONDARY1,
	LOADOUT_POSITION_SECONDARY2,
	LOADOUT_POSITION_SECONDARY3,
	LOADOUT_POSITION_SECONDARY4,
	LOADOUT_POSITION_SMG0,
	LOADOUT_POSITION_SMG1,
	LOADOUT_POSITION_SMG2,
	LOADOUT_POSITION_SMG3,
	LOADOUT_POSITION_SMG4,
	LOADOUT_POSITION_RIFLE0,
	LOADOUT_POSITION_RIFLE1,
	LOADOUT_POSITION_RIFLE2,
	LOADOUT_POSITION_RIFLE3,
	LOADOUT_POSITION_RIFLE4,
	LOADOUT_POSITION_RIFLE5,
	LOADOUT_POSITION_HEAVY0,
	LOADOUT_POSITION_HEAVY1,
	LOADOUT_POSITION_HEAVY2,
	LOADOUT_POSITION_HEAVY3,
	LOADOUT_POSITION_HEAVY4,
	LOADOUT_POSITION_HEAVY5,
	LOADOUT_POSITION_GRENADE0,
	LOADOUT_POSITION_GRENADE1,
	LOADOUT_POSITION_GRENADE2,
	LOADOUT_POSITION_GRENADE3,
	LOADOUT_POSITION_GRENADE4,
	LOADOUT_POSITION_GRENADE5,
	LOADOUT_POSITION_EQUIPMENT0,
	LOADOUT_POSITION_EQUIPMENT1,
	LOADOUT_POSITION_EQUIPMENT2,
	LOADOUT_POSITION_EQUIPMENT3,
	LOADOUT_POSITION_EQUIPMENT4,
	LOADOUT_POSITION_CLOTHING_HANDS,
	LOADOUT_POSITION_MUSICKIT,
	LOADOUT_POSITION_FLAIR0,
	LOADOUT_POSITION_SPRAY0,
	LOADOUT_POSITION_COUNT,

	// Cosmetic aliases (point to clothing_hands for now)
	LOADOUT_POSITION_FIRST_COSMETIC = LOADOUT_POSITION_CLOTHING_HANDS,
	LOADOUT_POSITION_LAST_COSMETIC = LOADOUT_POSITION_SPRAY0
};

typedef uint64 itemid_t;

typedef uint32 attrib_value_t;

inline constexpr auto MAX_HOSTAGES = 12;

inline constexpr auto MAX_MATCH_STATS_ROUNDS = 30;

inline constexpr auto NUM_ADDON_BITS = 13;

// CS Team IDs.
inline constexpr auto TEAM_TERRORIST = 2;

inline constexpr auto TEAM_CT = 3;

inline constexpr auto TEAM_MAXCOUNT = 4; // update this if we ever add teams (unlikely)

// The various states the player can be in during the join game process.
enum CSPlayerState
{
	// Happily running around in the game.
	// You can't move though if CSGameRules()->IsFreezePeriod() returns true.
	// This state can jump to a bunch of other states like STATE_PICKINGCLASS or STATE_DEATH_ANIM.
	STATE_ACTIVE=0,
	
	// This is the state you're in when you first enter the server.
	// It's switching between intro cameras every few seconds, and there's a level info 
	// screen up.
	STATE_WELCOME,			// Show the level intro screen.
	
	// During these states, you can either be a new player waiting to join, or
	// you can be a live player in the game who wants to change teams.
	// Either way, you can't move while choosing team or class (or while any menu is up).
	STATE_PICKINGTEAM,			// Choosing team.
	STATE_PICKINGCLASS,			// Choosing class.
	
	STATE_DEATH_ANIM,			// Playing death anim, waiting for that to finish.
	STATE_DEATH_WAIT_FOR_KEY,	// Done playing death anim. Waiting for keypress to go into observer mode.
	STATE_OBSERVER_MODE,		// Noclipping around, watching players, etc.

	STATE_GUNGAME_RESPAWN,		// Respawning the player in a gun game
	STATE_DORMANT,				// No thinking, client updates, etc

	NUM_PLAYER_STATES
};

enum e_RoundEndReason
{
	/*
	NOTE/WARNING: these enum values are stored in demo files,
	they are explicitly numbered for consistency and editing,
	do not renumber existing elements, always add new elements
	with different numeric values!
	*/
	Invalid_Round_End_Reason			= -1,
	RoundEndReason_StillInProgress		= 0,
	Target_Bombed						= 1,
	VIP_Escaped							= 2,
	VIP_Assassinated					= 3,
	Terrorists_Escaped					= 4,
	CTs_PreventEscape					= 5,
	Escaping_Terrorists_Neutralized		= 6,
	Bomb_Defused						= 7,
	CTs_Win								= 8,
	Terrorists_Win						= 9,
	Round_Draw							= 10,
	All_Hostages_Rescued				= 11,
	Target_Saved						= 12,
	Hostages_Not_Rescued				= 13,
	Terrorists_Not_Escaped				= 14,
	VIP_Not_Escaped						= 15,
	Game_Commencing						= 16,
	Terrorists_Surrender				= 17,
	CTs_Surrender						= 18,
	Terrorists_Planted					= 19,
	CTs_ReachedHostage					= 20,
	RoundEndReason_Count				= 21,
};

enum GamePhase
{
	GAMEPHASE_WARMUP_ROUND,
	GAMEPHASE_PLAYING_STANDARD,	
	GAMEPHASE_PLAYING_FIRST_HALF,
	GAMEPHASE_PLAYING_SECOND_HALF,
	GAMEPHASE_HALFTIME,
	GAMEPHASE_MATCH_ENDED,    
	GAMEPHASE_MAX
};

enum GrenadeType_t
{
	GRENADE_TYPE_EXPLOSIVE,
	GRENADE_TYPE_FLASH,
	GRENADE_TYPE_FIRE,
	GRENADE_TYPE_DECOY,
	GRENADE_TYPE_SMOKE,
	GRENADE_TYPE_SENSOR,

	GRENADE_TYPE_TOTAL,
};

inline constexpr auto MAX_MODEL_STRING_SIZE = 256;

inline constexpr auto MAX_ENDMATCH_VOTE_PANELS = 10;

// MVP reasons
enum CSMvpReason_t
{
	CSMVP_UNDEFINED = 0,
	CSMVP_ELIMINATION,
	CSMVP_BOMBPLANT,
	CSMVP_BOMBDEFUSE,
	CSMVP_HOSTAGERESCUE,

	CSMVP_GUNGAMEWINNER,
};

// Possible results for CSPlayer::CanAcquire
namespace AcquireResult
{
	enum Type
	{
		Allowed,
		InvalidItem,
		AlreadyOwned,
		AlreadyPurchased,
		ReachedGrenadeTypeLimit,
		ReachedGrenadeTotalLimit,
		NotAllowedByTeam,
		NotAllowedByMap,
		NotAllowedByMode,
		NotAllowedForPurchase,
		NotAllowedByProhibition,
	};
}

// Possible results for CSPlayer::CanAcquire
namespace AcquireMethod
{
	enum Type
	{
		PickUp,
		Buy,
	};
}

// Results for CSPlayer::CanProgressQuest()
namespace QuestProgress
{
	enum Reason
	{
		// Default value: not initialized yet (game rules or inventory data not yet retrieved)
		QUEST_NONINITIALIZED,

		// Quest can make progression
		QUEST_OK,

		// Quest can make progression if more humans connect to server
		QUEST_NOT_ENOUGH_PLAYERS,

		// Quest can make progression once warmup is ended.
		// This is only verified on client, and could be mismatched between client and server.
		QUEST_WARMUP,

		// Playing on community server, quests only enabled on Valve servers
		QUEST_NONOFFICIAL_SERVER,

		// Don't have the challenge coin 
		QUEST_NO_ENTITLEMENT,

		// User has no active quest
		QUEST_NO_QUEST,

		// User isn't human
		QUEST_PLAYER_IS_BOT,

		// Doesn't match state required by quest
		QUEST_WRONG_MAP,
		QUEST_WRONG_MODE,

		// Client thinks it has quest, but the server doesn't know about it
		QUEST_NOT_SYNCED_WITH_SERVER,

		// Sentinel entry, never used except for maximum size verification
		QUEST_REASON_MAX,
	};

	const int QuestReasonBits = 4;
	static_assert( QUEST_REASON_MAX <= ( 1 << QuestReasonBits ) );

	const char* ReasonString(Reason reason); // for use by UI code, so that values stay consistent if enum changes
}






// #include "BaseAnimating.h"

inline constexpr auto ORDER_BITS = 4;

inline constexpr auto WEIGHT_BITS = 8;

enum stepsoundtimes_t
{
	STEPSOUNDTIME_NORMAL = 0,
	STEPSOUNDTIME_ON_LADDER,
	STEPSOUNDTIME_WATER_KNEE,
	STEPSOUNDTIME_WATER_FOOT,
};

//
// Player PHYSICS FLAGS bits
//
enum PlayerPhysFlag_e
{
	PFLAG_DIROVERRIDE	= ( 1<<0 ),		// override the player's directional control (trains, physics gun, etc.)
	PFLAG_DUCKING		= ( 1<<1 ),		// In the process of ducking, but totally squatted yet
	PFLAG_USING			= ( 1<<2 ),		// Using a continuous entity
	PFLAG_OBSERVER		= ( 1<<3 ),		// player is locked in stationary cam mode. Spectators can move, observers can't.
	PFLAG_VPHYSICS_MOTIONCONTROLLER = ( 1<<4 ),	// player is physically attached to a motion controller
	PFLAG_GAMEPHYSICS_ROTPUSH = (1<<5), // game physics did a rotating push that we may want to override with vphysics

	// If you add another flag here check that you aren't 
	// overwriting phys flags in the HL2 of TF2 player classes
};

inline constexpr auto NUM_AUDIO_LOCAL_SOUNDS = 8;



// Purpose: Server side view model object








void RecvProxy_EffectFlags( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_Viewmodel( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_ViewmodelSequenceNum( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_Weapon( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_Owner( const CRecvProxyData *pData, void *pStruct, void *pOut );

inline constexpr auto VIEWMODEL_INDEX_BITS = 1;

// The two exclusive sub-tables are named as props of DT_BaseCombatWeapon rather than derived from a
// member, so both the tables and the proxies that gate them have to be visible where the annotation
// sits.
namespace DT_LocalWeaponData { extern SendTable g_SendTable; }

namespace DT_LocalActiveWeaponData { extern SendTable g_SendTable; }

typedef struct
{
	int			baseAct;
	int			weaponAct;
	bool		required;
} acttable_t;

inline constexpr auto AE_TYPE_NEWEVENTSYSTEM = ( 1 << 10 ); //Temporary flag.


inline constexpr auto ST_EPS = 0.001;

//#define KEEP_COMMAND_REPREDICTION_COUNT //define to keep a count of how many times we've predicted each command (for debugging)

class CUserCmd
{
public:
	CUserCmd()
	{
		Reset();
	}

	~CUserCmd() { };

	void Reset();

	CUserCmd& operator =( const CUserCmd& src )
	{
		if ( this == &src )
			return *this;

		command_number		= src.command_number;
		tick_count			= src.tick_count;
		viewangles			= src.viewangles;
		aimdirection		= src.aimdirection;
		forwardmove			= src.forwardmove;
		sidemove			= src.sidemove;
		upmove				= src.upmove;
		buttons				= src.buttons;
		impulse				= src.impulse;
		weaponselect		= src.weaponselect;
		weaponsubtype		= src.weaponsubtype;
		random_seed			= src.random_seed;
		server_random_seed	= src.server_random_seed;
		mousedx				= src.mousedx;
		mousedy				= src.mousedy;

		hasbeenpredicted	= src.hasbeenpredicted;

		// TrackIR
		headangles			= src.headangles;
		headoffset			= src.headoffset;
		// TrackIR

		return *this;
	}

	CUserCmd( const CUserCmd& src )
	{
		*this = src;
	}

	CRC32_t GetChecksum( void ) const;

	// For matching server and client commands for debugging
	int		command_number;
	
	// the tick the client created this command
	int		tick_count;
	
	// Player instantaneous view angles.
	QAngle	viewangles;
	Vector	aimdirection;	// For pointing devices. 
	// Intended velocities
	//	forward velocity.
	float	forwardmove;   
	//  sideways velocity.
	float	sidemove;      
	//  upward velocity.
	float	upmove;         
	// Attack button states
	int		buttons;		
	// Impulse command issued.
	byte    impulse;        
	// Current weapon id
	int		weaponselect;	
	int		weaponsubtype;

	int		random_seed;	// For shared random functions

	int		server_random_seed; // Only the server populates this seed

	short	mousedx;		// mouse accum in x from create move
	short	mousedy;		// mouse accum in y from create move

	// Client only, tracks whether we've predicted this command at least once
	bool	hasbeenpredicted;

	// Back channel to communicate IK state

	// TrackIR
	QAngle headangles;
	Vector headoffset;
	// TrackIR

};

typedef ResponseRules::CRR_Response		AI_Response;

// ==========================================================================================
// entity I/O (former :entity_io)
// ==========================================================================================


//-----------------------------------------------------------------------------
// Purpose: A COutputEvent consists of an array of these CEventActions. 
//			Each CEventAction holds the information to fire a single input in 
//			a target entity, after a specific delay.
//-----------------------------------------------------------------------------
class CEventAction
{
public:
	CEventAction( const char *ActionData = nullptr );
	CEventAction( const CEventAction &p_EventAction );

	string_t m_iTarget; // name of the entity(s) to cause the action in
	string_t m_iTargetInput; // the name of the action to fire
	string_t m_iParameter; // parameter to send, 0 if none
	float m_flDelay; // the number of seconds to wait before firing the action
	int m_nTimesToFire; // The number of times to fire this event, or EVENT_FIRE_ALWAYS.

	int m_iIDStamp;	// unique identifier stamp

	static int s_iNextIDStamp;

	CEventAction *m_pNext; 

	// allocates memory from engine.MPool/g_EntityListPool
	static void *operator new( std::size_t stAllocateBlock );
	static void *operator new( std::size_t stAllocateBlock, int nBlockUse, const char *pFileName, int nLine );
	static void operator delete( void *pMem );
	static void operator delete( void *pMem , int nBlockUse, const char *pFileName, int nLine ) { operator delete(pMem); }

	DECLARE_SIMPLE_DATADESC();
};

// ==========================================================================================
// game systems (former :game_system)
// ==========================================================================================

//
//
// These classes provide fast timed event callbacks. To use them, make a CTimedEventMgr
// and put CEventRegister objects in your objects that want the timed events.
//
//


class IEventRegisterCallback
{
public:
	void FireEvent(  );
	void FireEvent_Impl() = delete;
};

class CEventRegister
{
friend bool TimedEventMgr_LessFunc( CEventRegister* const &a, CEventRegister* const &b );
friend class CTimedEventMgr;

public:
	CEventRegister();
	~CEventRegister();

	// Call this before ever calling SetUpdateInterval().
	void Init( CTimedEventMgr *pMgr, IEventRegisterCallback *pCallback );
	
	// Use these to start and stop getting updates.
	void SetUpdateInterval( float interval );
	void StopUpdates();

	inline bool IsRegistered() const { return m_bRegistered; }

private:

	void Reregister();	// After having an event processed, this is called to have it register for the next one.
	void Term();

private:
	
	CTimedEventMgr *m_pEventMgr;
	float m_flNextEventTime;
	float m_flUpdateInterval;
	IEventRegisterCallback *m_pCallback;
	bool m_bRegistered;
};

class CTimedEventMgr
{
friend class CEventRegister;

public:
	CTimedEventMgr();

	// Call this each frame to fire events.
	void FireEvents();

private:

	// Things used by CEventRegister.
	void RegisterForNextEvent( CEventRegister *pEvent );
	void RemoveEvent( CEventRegister *pEvent );	
	
private:	
	
	// Events, heap-ordered by the time at which they will fire (ks::heap_*).
	std::vector<CEventRegister*> m_Events;
};


// A safer method than registering with the event manager directly.
// Avoids requiring the user to remove themselves as listeners in 
// their deconstructor, and sets the serverside variable based on
// our dll location.
//
// Events go to the FireGameEvent( IGameEvent * ) of the type ListenForGameEvent() is called on.
// A class that registers through a base must call SetGameEventHandler( this ) in its constructor first.
class CGameEventListener
{
public:
	CGameEventListener() : m_bRegisteredForEvents(false)
	{
	}

	~CGameEventListener()
	{
		StopListeningForAllEvents();
	}

	// Bind T::FireGameEvent as the function the event manager calls for this listener.
	template< class T >
	void SetGameEventHandler( T *self )
	{
		m_Handler.emplace( std::cw<&T::FireGameEvent>, self );
	}

	void ListenForGameEvent( this auto &self, const char *name )
	{
		CGameEventListener &listener = self;

		if ( !listener.m_Handler )
			listener.SetGameEventHandler( &self );

		listener.m_bRegisteredForEvents = true;

		bool bServerSide = true;

		gameeventmanager->AddListener( &listener, *listener.m_Handler, name, bServerSide );
	}

	void ListenForAllGameEvents( this auto &self )
	{
		CGameEventListener &listener = self;

		if ( !listener.m_Handler )
			listener.SetGameEventHandler( &self );

	bool bServerSide = true;

		gameeventmanager->AddListenerGlobal( &listener, *listener.m_Handler, bServerSide );
	}

	void StopListeningForAllEvents()
	{
		// remove me from list
		if ( m_bRegisteredForEvents )
		{
			if ( gameeventmanager )
				gameeventmanager->RemoveListener( this );

			m_bRegisteredForEvents = false;
		}
	}

private:

	// What the event manager calls
	std::optional< GameEventCallback_t > m_Handler;

	// Have we registered for any events?
	bool m_bRegisteredForEvents;
};

//-----------------------------------------------------------------------------
class CGameString
{
public:
	CGameString() : 
		m_iszString( NULL_STRING ), m_pszString( nullptr ), m_iSerial( 0 ) 
	{

	} 

	CGameString( const char *pszString, bool bCopy = false )  : 
		m_iszString( NULL_STRING ), m_pszString( nullptr ), m_iSerial( 0 ) 
	{ 
		Set( pszString, bCopy ); 
	}

	~CGameString();

	void Set( const char *pszString, bool bCopy = false )
	{
		if ( m_bCopy && m_pszString )
			std::free( (void *)m_pszString );
		m_iszString = NULL_STRING;
		m_pszString = ( !bCopy ) ? pszString : __builtin_strdup( pszString );
	}

	// This is only for temp variables!
	// If the global string pool changes this has no way to realloc the string!
	void SetFastNoCopy( string_t iszString )
	{
		m_iszString = iszString;
		m_iSerial = gm_iSerialNumber;
	}

	bool IsSerialNumberOutOfDate( void ) const
	{
		return m_iSerial != gm_iSerialNumber;
	}

	string_t Get() const
	{
		if ( m_iszString == NULL_STRING || IsSerialNumberOutOfDate() )
		{
			if ( !m_pszString )
				return NULL_STRING;

			m_iszString = AllocPooledString( m_pszString );
			m_iSerial = gm_iSerialNumber;
		}

		return m_iszString;
	}

	operator const char *() const
	{
		return ( m_pszString ) ? m_pszString : "";
	}

	operator string_t() const
	{
		return Get();
	}

	static void IncrementSerialNumber()
	{
		gm_iSerialNumber++;
	}

private:
	mutable string_t m_iszString;
	const char *m_pszString;
	mutable int m_iSerial;
	bool m_bCopy;

	static int gm_iSerialNumber;

};

extern ConVar mp_friendlyfire;

inline constexpr auto MAX_CHOREO_SCENES_STRING_BITS = 13;

// save/load


//-----------------------------------------------------------------------------

class CSimpleSimTimer
{
public:
	CSimpleSimTimer()
	 : m_next( -1 )
	{ 
	}

	void Force()
	{
		m_next = -1;
	}

	bool Expired() const
	{
		return ( gpGlobals->curtime - m_next > -ST_EPS );
	}

	float Delay( float delayTime )
	{
		return (m_next += delayTime);
	}
	
	float GetNext() const
	{
		return m_next;
	}

	void Set( float interval )
	{
		m_next = gpGlobals->curtime + interval;
	}

	void Set( float minInterval, float maxInterval )
	{ 
		if ( maxInterval > 0.0 )
			m_next = gpGlobals->curtime + random_valve->RandomFloat( minInterval, maxInterval );
		else
			m_next = gpGlobals->curtime + minInterval;
	}

	float GetRemaining() const;

	DECLARE_SIMPLE_DATADESC();
	
protected:
	float m_next;
};

//-----------------------------------------------------------------------------

class CStopwatchBase  : public CSimpleSimTimer
{
public:
	CStopwatchBase()	
	{ 
		m_fIsRunning = false;
	}

	bool IsRunning() const
	{
		return m_fIsRunning;
	}
	
	void Stop()
	{
		m_fIsRunning = false;
	}

	bool Expired() const
	{
		return ( m_fIsRunning && CSimpleSimTimer::Expired() );
	}
	
	DECLARE_SIMPLE_DATADESC();
	
protected:
	bool m_fIsRunning;
	
};

//-------------------------------------

class CStopwatch : public CStopwatchBase
{
public:
	CStopwatch ( float interval = 0.0 )
	{ 
		Set( interval );
	}
	
	void Set( float interval )
	{ 
		m_interval = interval;
	}

	void Start( float intervalOverride );

	void Start()
	{
		Start( m_interval );
	}
	
	float GetInterval() const
	{
		return m_interval;
	}

	DECLARE_SIMPLE_DATADESC();
	
private:
	float m_interval;
};

// ==========================================================================================
// entities (former :entity)
// ==========================================================================================

// declarations / purview macros repeated from their home partition
extern char token[ 1204 ];
void SendProxy_IntAddOne( const SendProp *pProp, const void *pStruct, const void *pVarData, DVariant *pOut, int iElement, int objectID );



//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
void SendProxy_Solid( const SendProp *pProp, const void *pStruct,
    const void *pData, DVariant *pOut, int iElement, int objectID );

void SendProxy_SolidFlags( const SendProp *pProp, const void *pStruct,
    const void *pData, DVariant *pOut, int iElement, int objectID );

void RecvProxy_IntDirtySurround( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_OBBMaxs( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_OBBMins( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_VectorDirtySurround( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_Solid( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_SolidFlags( const CRecvProxyData *pData, void *pStruct, void *pOut );

//-----------------------------------------------------------------------------
// Specifies how to compute the surrounding box
//-----------------------------------------------------------------------------
enum SurroundingBoundsType_t
{
	USE_OBB_COLLISION_BOUNDS = 0,
	USE_BEST_COLLISION_BOUNDS,		// Always use the best bounds (most expensive)
	USE_HITBOXES,
	USE_SPECIFIED_BOUNDS,
	USE_GAME_CODE,
	USE_ROTATION_EXPANDED_BOUNDS,
	USE_COLLISION_BOUNDS_NEVER_VPHYSICS,
	USE_ROTATION_EXPANDED_SEQUENCE_BOUNDS,

	SURROUNDING_TYPE_BIT_COUNT = 3
};

enum notify_system_event_t
{
	NOTIFY_EVENT_TELEPORT = 0,
	NOTIFY_EVENT_DESTROY,
};

struct notify_teleport_params_t
{
	Vector prevOrigin;
	QAngle prevAngles;
	bool physicsRotate;
};

struct notify_destroy_params_t
{
};

struct notify_system_event_params_t
{
	union
	{
		const notify_teleport_params_t *pTeleport;
		const notify_destroy_params_t *pDestroy;
	};
	notify_system_event_params_t( const notify_teleport_params_t *pInTeleport ) { pTeleport = pInTeleport; }
	notify_system_event_params_t( const notify_destroy_params_t *pInDestroy ) { pDestroy = pInDestroy; }
};

struct impactentry_t
{
	float	impulse;
	float	damage;
};

// UNDONE: Add a flag to turn off aggregation of mass in object systems (e.g. ragdolls, vehicles)?
struct impactdamagetable_t
{
	impactentry_t	*linearTable;
	impactentry_t	*angularTable;
	int			linearCount;	// array size of linearTable
	int			angularCount;	// array size of angularTable

	float		minSpeedSqr;	// minimum squared impact speed for damage
	float		minRotSpeedSqr;
	float		minMass;		// minimum mass to do damage

	// filter out reall small objects, set all to zero to disable
	float		smallMassMax;
	float		smallMassCap;
	float		smallMassMinSpeedSqr;

	// exaggerate the effects of really large objects, set all to 1 to disable
	float		largeMassMin;
	float		largeMassScale;
	float		largeMassFallingScale;	// emphasize downward impacts so that this will kill instead of stress (we have more information here than there)
	float		myMinVelocity;			// filter out any energy lost by me unless my velocity is greater than this
};

struct vphysics_objectstress_t
{
	float		exertedStress;
	float		receivedStress;
	bool		hasNonStaticStress;
	bool		hasLargeObjectContact;
};

inline constexpr auto SENDPROP_SIMULATION_TIME_PRIORITY = 0;

inline constexpr auto SENDPROP_TICKBASE_PRIORITY = 1;

inline constexpr auto SENDPROP_LOCALPLAYER_ORIGINXY_PRIORITY = 2;

inline constexpr auto SENDPROP_LOCALPLAYER_ORIGINZ_PRIORITY = 4;

inline constexpr auto SENDPROP_PLAYER_VELOCITY_XY_PRIORITY = 5;

inline constexpr auto SENDPROP_PLAYER_VELOCITY_Z_PRIORITY = 6;

// Nonlocal players exclude local player origin X and Y, not vice-versa,
// so our props should come after the most frequent local player props
// so we don't eat up their prop index bits.
inline constexpr auto SENDPROP_NONLOCALPLAYER_ORIGINXY_PRIORITY = 7;

inline constexpr auto SENDPROP_NONLOCALPLAYER_ORIGINZ_PRIORITY = 8;

inline constexpr auto SENDPROP_CELL_INFO_PRIORITY = 32; // SendProp priority for cell bits and x/y/z.

// Set these to a low priority so that they don't push other
// props up -- this saves us from scanning across these 330
// props.
inline constexpr auto SENDPROP_MATCHSTATS_PRIORITY = 140;

// Defined in player.cpp and used by several tables, which previously forward-declared it in
// each .cpp. A Proxy<> annotation needs it visible where the class is declared, so it belongs
// here with the other shared proxies.
void SendProxy_CropFlagsToPlayerFlagBitsLength( const SendProp *pProp, const void *pStruct, const void *pVarData, DVariant *pOut, int iElement, int objectID );

//
// Conversion among the three types of "entity", including identity-conversions.
//

inline int ENTINDEX( edict_t *pEdict )
{ 
	if ( !pEdict ) 
		return 0;
	int edictIndex = pEdict - gpGlobals->pEdicts; 
	contract_assert( edictIndex < MAX_EDICTS && edictIndex >= 0 );
	return edictIndex;
}

// marks the entity for deletion so it will get removed next frame
void UTIL_Remove( IServerNetworkable *oldObj );

// used by suit voice to indicate damage sustained and repaired type to player

enum
{
	itbd_Paralyze = 0,
	itbd_NerveGas,
	itbd_PoisonRecover,
	itbd_Radiation,
	itbd_DrownRecover,
	itbd_Acid,
	itbd_SlowBurn,
	itbd_SlowFreeze,

	// Must be last!
	CDMG_TIMEBASED
};

// A root class has no base helper: the global GetScriptInstanceHelper_ScriptNoBase_t is not
// redeclared, which a module could not do.

template <typename T> ScriptClassDesc_t *GetScriptDesc(T *);

//-----------------------------------------------------------------------------
// Script scope helper class
//-----------------------------------------------------------------------------


// Serializable list of context as set by entity i/o and used for deducing proper
//  speech state, et al.
struct ResponseContext_t
{
	DECLARE_SIMPLE_DATADESC();

	string_t		m_iszName;
	string_t		m_iszValue;
	float			m_fExpirationTime;		// when to expire context (0 == never)
};

//-----------------------------------------------------------------------------
// Entity events... targetted to a particular entity
// Each event has a well defined structure to use for parameters
//-----------------------------------------------------------------------------
enum EntityEvent_t
{
	ENTITY_EVENT_WATER_TOUCH = 0,		// No data needed
	ENTITY_EVENT_WATER_UNTOUCH,			// No data needed
	ENTITY_EVENT_PARENT_CHANGED,		// No data needed
};

// Things that toggle (buttons/triggers/doors) need this
enum TOGGLE_STATE
{
	TS_AT_TOP,
	TS_AT_BOTTOM,
	TS_GOING_UP,
	TS_GOING_DOWN
};

// Network proxy functions

void SendProxy_Origin( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );

void SendProxy_OriginXY( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );

void SendProxy_OriginZ( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );

// ==========================================================================================
// physics (former :physics)
// ==========================================================================================

// Purpose: APIs for player pickup of physics objects

// Reasons behind a pickup
enum PhysGunPickup_t
{
	PICKED_UP_BY_CANNON,
	PUNTED_BY_CANNON,
	PICKED_UP_BY_PLAYER, // Picked up by +USE, not physgun.
};

// Reasons behind a drop
enum PhysGunDrop_t
{
	DROPPED_BY_PLAYER,
	THROWN_BY_PLAYER,
	DROPPED_BY_CANNON,
	LAUNCHED_BY_CANNON,
};

enum PhysGunForce_t
{
	PHYSGUN_FORCE_DROPPED,	// Dropped by +USE
	PHYSGUN_FORCE_THROWN,	// Thrown from +USE
	PHYSGUN_FORCE_PUNTED,	// Punted by cannon
	PHYSGUN_FORCE_LAUNCHED,	// Launched by cannon
};

Vector Pickup_DefaultPhysGunLaunchVelocity( const Vector &vecForward, float flMass );

struct inflictorstate_t
{
	Vector			savedVelocity;
	AngularImpulse	savedAngularVelocity;
	IPhysicsObject	*pInflictorPhysics;
	float			otherMassMax;
	short			nextIndex;
	short			restored;
};

// ==========================================================================================
// weapon info (former :weapon_info)
// ==========================================================================================


// declarations / purview macros repeated from their home partition

// Purpose: Weapon data file parsing, shared by game & client dlls.

//=============================================================================
// Econ item system stubs (econ system removed)
//=============================================================================

// CEconPersonaDataPublic stub
class CEconPersonaDataPublic
{
public:
	struct Commendation_t {
		int cmd_leader() const { return 0; }
		int cmd_teaching() const { return 0; }
		int cmd_friendly() const { return 0; }
	};
	struct Data_t {
		int player_level() const { return 0; }
		Commendation_t commendation() const { return Commendation_t(); }
	};
	~CEconPersonaDataPublic() {}
	const Data_t& Obj() const { static Data_t s; return s; }
};

// Schema attribute handle stub
class CSchemaAttributeDefHandle
{
public:
	CSchemaAttributeDefHandle( const char* ) {}
	operator bool() const { return false; }
	bool operator!() const { return true; }
};

// Attribute definition stub
class CEconItemAttributeDefinition
{
public:
	const char *GetDefinitionName() const { return ""; }
	uint16 GetDefinitionIndex() const { return 0; }
};

// Music definition stub
class CEconMusicDefinition
{
public:
	const char *GetName() const { return ""; }
};

// Forward declaration

// Quest definition stub
class CEconQuestDefinition
{
public:
	uint32 GetQuestID() const { return 0; }
	const char* GetQuestExpression() const { return ""; }
	const char* GetQuestConVars() const { return ""; }
	const char* GetGameMode() const { return ""; }
	const char* GetMapGroup() const { return ""; }
	const char* GetMap() const { return ""; }
	int GetTargetTeam() const { return 0; }
	KeyValues* GetStringTokens() const { return nullptr; }
	const char* GetShortNameLocToken() const { return ""; }
	const std::vector< int >& GetQuestPoints() const { static std::vector< int > empty; return empty; }
};

// Taunt definition stub
class CEconTauntDefinition
{
public:
	const char* GetName() const { return ""; }
	const char* GetSequenceName() const { return ""; }
};

// Paint kit stub
class CPaintKit
{
public:
	const char* GetName() const { return ""; }
	int nID;
};

// Sticker kit stub
class CStickerKit
{
public:
	std::string sMaterialPath;
	std::string sMaterialPathNoDrips;
	int nRarity;
};

// Graffiti tint definition stub
class CEconGraffitiTintDefinition
{
public:
	uint32 GetHexColorRGB() const { return 0xFFFFFF; }
};

// Pro player data stub
class CProPlayerData
{
public:
	const char* GetName() const { return ""; }
};

// GetItemSchema() is defined in cs_shareddefs.cpp
CEconItemSchema *GetItemSchema();

// CEconItemView - Wrapper for item data with pointer to real definition
class CEconItemView
{
public:
	CEconItemView() : m_pItemDef( nullptr ), m_nItemDefIndex( 0 ) {}

	// Initialize from a definition name (looks up in schema)
	void Init( const char *pszDefName )
	{
		m_pItemDef = GetItemSchema()->GetItemDefinitionByName( pszDefName );
		if ( m_pItemDef )
			m_nItemDefIndex = m_pItemDef->GetDefinitionIndex();
	}

	// Initialize from a definition index
	void Init( uint16 nDefIndex )
	{
		m_nItemDefIndex = nDefIndex;
		m_pItemDef = GetItemSchema()->GetItemDefinition( nDefIndex );
	}

	// Initialize from an existing definition pointer
	void Init( CEconItemDefinition *pDef )
	{
		m_pItemDef = pDef;
		if ( pDef )
			m_nItemDefIndex = pDef->GetDefinitionIndex();
	}

	uint16 GetItemIndex() const { return m_nItemDefIndex; }
	uint64 GetItemID() const { return m_nItemDefIndex; }
	// Always returns non-NULL (fallback to static default for backwards compatibility with stubs)
	CEconItemDefinition *GetItemDefinition() const;
	CEconItemDefinition *GetStaticData() const;
	const char *GetCustomDesc() const { return nullptr; }
	bool IsValid() const { return m_pItemDef != nullptr; }
	uint32 GetTauntID() const { return 0; }
	const CPaintKit *GetCustomPaintKit() const { return nullptr; }
	int GetCustomPaintKitIndex() const { return 0; }
	int GetRarity() const { return 0; }
	const wchar_t *GetItemName() const { return L""; }
	uint32 GetStickerAttributeBySlotIndexInt( int, int, uint32 defVal ) const { return defVal; }
	const char *GetMagazineModel() const { return nullptr; }
	const char *GetScopeLensMaskModel() const { return nullptr; }
	const char *GetUidModel() const { return nullptr; }
	const char *GetStatTrakModelByType( int ) const { return nullptr; }
	const char *GetCustomName() const { return nullptr; }
	void GetKillEaterTypes( std::flat_multiset<uint32>& ) const {}
	int GetKillEaterValueByType( int ) const { return -1; }
	uint32 GetAccountID() const { return 0; }
	int GetNumSupportedStickerSlots() const { return 0; }
	bool ItemHasAnyStickersApplied() const { return false; }
	IMaterial *GetStickerIMaterialBySlotIndex( int, bool ) const { return nullptr; }
	const char *GetStickerWorldModelBoneParentNameBySlotIndex( int ) const { return nullptr; }
	Vector GetStickerSlotWorldProjectionStartBySlotIndex( int ) const { return vec3_origin; }
	Vector GetStickerSlotWorldProjectionEndBySlotIndex( int ) const { return vec3_origin; }
	uint64 GetFauxItemIDFromDefinitionIndex() const { return m_nItemDefIndex; }
	template<typename T>
	bool FindAttribute( const CSchemaAttributeDefHandle&, T* ) const { return false; }
	template<typename T>
	bool FindAttribute( const CEconItemAttributeDefinition*, T* ) const { return false; }
	// Single-argument FindAttribute (for existence check)
	bool FindAttribute( const CSchemaAttributeDefHandle& ) const { return false; }
	bool FindAttribute( const CEconItemAttributeDefinition* ) const { return false; }
	// Update networked attributes stub
	void UpdateNetworkedDynamicAttributesForDemos( uint16, float ) {}

private:
	CEconItemDefinition *m_pItemDef;
	uint16 m_nItemDefIndex;
};

typedef unsigned short WEAPON_FILE_INFO_HANDLE;

// -----------------------------------------------------------
// Weapon sound types
// Used to play sounds defined in the weapon's classname.txt file
// This needs to match pWeaponSoundCategories in weapon_parse.cpp
// ------------------------------------------------------------
enum WeaponSound_t {
	EMPTY,
	SINGLE,
	SINGLE_ACCURATE,
	SINGLE_NPC,
	WPN_DOUBLE, // Can't be "DOUBLE" because windows.h uses it.
	DOUBLE_NPC,
	BURST,
	RELOAD,
	RELOAD_NPC,
	MELEE_MISS,
	MELEE_HIT,
	MELEE_HIT_WORLD,
	SPECIAL1,
	SPECIAL2,
	SPECIAL3,
	TAUNT,
	NEARLYEMPTY,
	FAST_RELOAD,

	// Add new shoot sound types here

	NUM_SHOOT_SOUND_TYPES,
}; 

inline constexpr auto MAX_WEAPON_STRING = 80;

inline constexpr auto MAX_WEAPON_PREFIX = 16;

inline constexpr auto MAX_WEAPON_AMMO_NAME = 32;

struct WeaponInfoLookup
{
	std::size_t m_nWeaponParseDataOffset;
	_fieldtypes m_fieldType;
	CGameString m_iszAttribClassName;

	WeaponInfoLookup( void ) {}
	WeaponInfoLookup( size_t offset, _fieldtypes p_fieldType, const char* szAttribClassName );
	WeaponInfoLookup( const WeaponInfoLookup &WepInfoLookup );
};

//-----------------------------------------------------------------------------
// Purpose: Contains the data read from the weapon's script file (made by CreateWeaponInfo).
// It's cached so we only read each weapon's script file once.
//-----------------------------------------------------------------------------


// Purpose: Shared CS definitions.

//=============================================================================
// Econ system type stubs (econ system removed)
//=============================================================================
typedef uint16 item_definition_index_t;

//--------------------------------------------------------------------------------------------------------
enum CSWeaponType
{
	WEAPONTYPE_KNIFE=0,	
	WEAPONTYPE_PISTOL,
	WEAPONTYPE_SUBMACHINEGUN,
	WEAPONTYPE_RIFLE,
	WEAPONTYPE_SHOTGUN,
	WEAPONTYPE_SNIPER_RIFLE,
	WEAPONTYPE_MACHINEGUN,
	WEAPONTYPE_C4,
	WEAPONTYPE_GRENADE,
	WEAPONTYPE_EQUIPMENT,
	WEAPONTYPE_STACKABLEITEM,
	WEAPONTYPE_UNKNOWN
};

//--------------------------------------------------------------------------------------------------------
enum CSWeaponID
{
	WEAPON_NONE = 0,

	WEAPON_FIRST,

	WEAPON_DEAGLE = WEAPON_FIRST,
	WEAPON_ELITE,
	WEAPON_FIVESEVEN,
	WEAPON_GLOCK,
	WEAPON_P228,
	WEAPON_USP,

	WEAPON_AK47,
	WEAPON_AUG,
	WEAPON_AWP,
	WEAPON_FAMAS,
	WEAPON_G3SG1,
	WEAPON_GALIL,
	WEAPON_GALILAR,
	WEAPON_M249,
	WEAPON_M3,
	WEAPON_M4A1,
	WEAPON_MAC10,
	WEAPON_MP5NAVY,
	WEAPON_P90,
	WEAPON_SCOUT,
	WEAPON_SG550,
	WEAPON_SG552,
	WEAPON_TMP,
	WEAPON_UMP45,
	WEAPON_XM1014,

	WEAPON_BIZON,
	WEAPON_MAG7,
	WEAPON_NEGEV,
	WEAPON_SAWEDOFF,
	WEAPON_TEC9,
	WEAPON_TASER,

	WEAPON_HKP2000,
	WEAPON_MP7,
	WEAPON_MP9,
	WEAPON_NOVA,
	WEAPON_P250,
	WEAPON_SCAR17,
	WEAPON_SCAR20,
	WEAPON_SG556,
	WEAPON_SSG08,
	WEAPON_LAST = WEAPON_SSG08,

	ITEM_FIRST,
	WEAPON_KNIFE_GG = ITEM_FIRST,
	WEAPON_KNIFE,

	WEAPON_FLASHBANG,
	WEAPON_HEGRENADE,
	WEAPON_SMOKEGRENADE,
	WEAPON_MOLOTOV,
	WEAPON_DECOY,
	WEAPON_INCGRENADE,
	WEAPON_TAGRENADE,
	WEAPON_C4,
	ITEM_MAX = WEAPON_C4,

	EQUIPMENT_FIRST,
	ITEM_KEVLAR = EQUIPMENT_FIRST,
	ITEM_ASSAULTSUIT,
	ITEM_HEAVYASSAULTSUIT,
	ITEM_NVG,
	ITEM_DEFUSER,
	ITEM_CUTTERS,
	EQUIPMENT_MAX,

	WEAPON_HEALTHSHOT,

	WEAPON_MAX = EQUIPMENT_MAX,		// number of weapons weapon index
};

class CCSWeaponInfo
{
public:

	CCSWeaponInfo();
	~CCSWeaponInfo() noexcept;
	
	// Each game can override this to get whatever values it wants from the script.
	void Parse( KeyValues *pKeyValuesData, const char *szWeaponName );
	// the generic weapon script fields, read first by Parse
	void BaseParse( KeyValues *pKeyValuesData, const char *szWeaponName );

	void RefreshDynamicParameters() { GenerateRecoilTable(); }
	
public:	
	bool					bParsedScript;
	bool					bLoadedHudElements;

// SHARED
	char					szClassName[MAX_WEAPON_STRING];
	char					szPrintName[MAX_WEAPON_STRING];			// Name for showing in HUD, etc.

	int GetIndexofAttribute( string_t iszAttribClassName ) const;
	static std::vector< WeaponInfoLookup* > ms_vecWeaponInfoLookup;	// sorted by CWeaponInfoLookupListLess

protected:
	char					szViewModel[MAX_WEAPON_STRING];			// View model of this weapon
	char					szWorldModel[MAX_WEAPON_STRING];		// Model of this weapon seen carried by the player
	char					szAmmo1[MAX_WEAPON_AMMO_NAME];			// "primary" ammo type
	char					szWorldDroppedModel[MAX_WEAPON_STRING];

	static bool				ms_bWeaponInfoLookupInitialized;

public:
	char					szAnimationPrefix[MAX_WEAPON_PREFIX];	// Prefix of the animations that should be used by the player carrying this weapon
	int						iSlot;									// inventory slot.
	int						iPosition;								// position in the inventory slot.
	int						iMaxClip1;								// max primary clip size (-1 if no clip)
	int						iMaxClip2;								// max secondary clip size (-1 if no clip)
	int						iDefaultClip1;							// amount of primary ammo in the gun when it's created
	int						iDefaultClip2;							// amount of secondary ammo in the gun when it's created
	int						iWeight;								// this value used to determine this weapon's importance in autoselection.
	int						iRumbleEffect;							// Which rumble effect to use when fired? (xbox)
	bool					bAutoSwitchTo;							// whether this weapon should be considered for autoswitching to
	bool					bAutoSwitchFrom;						// whether this weapon can be autoswitched away from when picking up another weapon or ammo
	int						iFlags;									// miscellaneous weapon flags

	char					szAmmo2[MAX_WEAPON_AMMO_NAME];			// "secondary" ammo type
	char					szAIAddOn[MAX_WEAPON_STRING];			// addon that this weapon can become

	// Sound blocks
	char					aShootSounds[NUM_SHOOT_SOUND_TYPES][MAX_WEAPON_STRING];	

private:
	int						iAmmoType;
	int						iAmmo2Type;	

public:

	bool					m_bMeleeWeapon;		// Melee weapons can always "fire" regardless of ammo.

	// This tells if the weapon was built right-handed (defaults to true).
	// This helps cl_righthand make the decision about whether to flip the model or not.
	bool					m_bBuiltRightHanded;
	bool					m_bAllowFlipping;	// False to disallow flipping the model, regardless of whether
												// it is built left or right handed.


	const char* GetWorldModel( const CEconItemView* pWepView = nullptr, int iTeam = 0 ) const;
	const char* GetViewModel( const CEconItemView* pWepView = nullptr, int iTeam = 0 ) const;
	const char* GetWorldDroppedModel( const CEconItemView* pWepView = nullptr, int iTeam = 0 ) const;
	const char* GetPrimaryAmmo( const CEconItemView* pWepView = nullptr ) const;
	
	int GetPrimaryAmmoType( const CEconItemView* pWepView = nullptr ) const;

// CLIENT DLL
	// Sprite data, read from the data file
	int						iSpriteCount;
	CHudTexture				*iconActive;
	CHudTexture	 			*iconInactive;
	CHudTexture 			*iconAmmo;
	CHudTexture 			*iconAmmo2;
	CHudTexture 			*iconCrosshair;
	CHudTexture 			*iconAutoaim;
	CHudTexture 			*iconZoomedCrosshair;
	CHudTexture 			*iconZoomedAutoaim;
	CHudTexture				*iconSmall;

// TF2 specific
	bool					bShowUsageHint;							// if true, then when you receive the weapon, show a hint about it

// SERVER DLL


// CS weapon data
public:
	
	

// recoiltable in csweaponinfo is obsolete. remove this once confirmed that the new implementation generates the same result.

	const char *GetZoomInSound( void ) const { return m_szZoomINSound; }
	const char *GetZoomOutSound( void ) const { return m_szZoomOUTSound; }

	const Vector& GetSmokeColor() const { return m_vSmokeColor; }

// recoiltable in csweaponinfo is obsolete. remove this once confirmed that the new implementation generates the same result.
	void GetRecoilOffsets( int iMode, int iIndex, float& fAngle, float &fMagnitude ) const;

protected:

	CSWeaponType m_WeaponType;
	int m_iTeam;				// Which team can have this weapon. TEAM_UNASSIGNED if both can have it.

public:

	CSWeaponID	m_weaponId;

	int		GetWeaponPrice					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	bool	IsFullAuto						( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	bool	HasSilencer						( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	int		GetBullets						( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetCycleTime					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetHeatPerShot					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetRecoveryTimeCrouch			( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetRecoveryTimeStand			( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetRecoveryTimeCrouchFinal		( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	float	GetRecoveryTimeStandFinal		( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	int		GetRecoveryTransitionStartBullet( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	int		GetRecoveryTransitionEndBullet	( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;

	int		GetRecoilSeed					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetFlinchVelocityModifierLarge	( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetFlinchVelocityModifierSmall	( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetTimeToIdleAfterFire			( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetIdleInterval					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetRange						( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetRangeModifier				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	int		GetDamage						( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetPenetration					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	int		GetCrosshairDeltaDistance		( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	int		GetCrosshairMinDistance			( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 

	float	GetInaccuracyAltSwitch			( void ) const { return m_fInaccuracyAltSwitch; };

	float	GetInaccuracyPitchShift			( void ) const { return m_fInaccuracyPitchShift;  }
	float	GetInaccuracyAltSoundThreshhold ( void ) const { return m_fInaccuracyAltSoundThreshold; }

	float	GetMaxSpeed						( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 

	float	GetSpread						( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 0.001f ) const;
	float	GetInaccuracyCrouch				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 0.001f ) const;
	float	GetInaccuracyStand				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 0.001f ) const;
	float   GetInaccuracyJumpInitial		( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 0.001f ) const;
	float	GetInaccuracyJump				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 0.001f ) const;
	float	GetInaccuracyLand				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 0.001f ) const;
	float	GetInaccuracyLadder				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 0.001f ) const;
	float	GetInaccuracyFire				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 0.001f ) const;
	float	GetInaccuracyMove				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 0.001f ) const;

	float	GetInaccuracyReload				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 0.001f ) const;

	float	GetRecoilAngle					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetRecoilAngleVariance			( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetRecoilMagnitude				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	float	GetRecoilMagnitudeVariance		( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	int		GetTracerFrequency				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 

	int		GetPrimaryClipSize				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	int		GetSecondaryClipSize			( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const; 
	int		GetDefaultPrimaryClipSize		( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	int		GetDefaultSecondaryClipSize		( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;

	int		GetKillAward					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	bool	HasBurstMode					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
    //lwss - add some more of these that are missing
    float 	GetBurstModeTimeBetweenShots	( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	float 	GetBurstModeCycleTime	        ( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
    float 	GetZoomedCycleTime	            ( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
    //lwss end
	bool	IsRevolver						( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	bool	HasAlternateFastSlowReload		( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	float	GetArmorRatio					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	bool	HasTraditionalScope				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	bool	CannotShootUnderwater			( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	bool	DoesUnzoomAfterShot				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	bool	DoesHideViewModelWhenZoomed		( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	int		GetBucketSlot					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	int		GetZoomLevels					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;

	int		GetZoomFOV1						( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	int		GetZoomFOV2						( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	float	GetZoomTime0					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	float	GetZoomTime1					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	float	GetZoomTime2					( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;

	int		GetPrimaryReserveAmmoMax				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;
	int		GetSecondaryReserveAmmoMax				( const CEconItemView* pWepView = nullptr, int nAlt = 0, float flScale = 1.0f ) const;

	CSWeaponType GetWeaponType						( const CEconItemView* pWepView = nullptr ) const;
	const char* GetAddonLocation					( const CEconItemView* pWepView = nullptr ) const;
	const char* GetEjectBrassEffectName				( const CEconItemView* pWepView = nullptr ) const;
	const char* GetTracerEffectName					( const CEconItemView* pWepView = nullptr ) const;
	const char* GetMuzzleFlashEffectName_1stPerson	( const CEconItemView* pWepView = nullptr ) const;
	const char* GetMuzzleFlashEffectName_1stPersonAlt	( const CEconItemView* pWepView = nullptr ) const;
	const char* GetMuzzleFlashEffectName_3rdPerson	( const CEconItemView* pWepView = nullptr ) const;
	const char* GetMuzzleFlashEffectName_3rdPersonAlt	( const CEconItemView* pWepView = nullptr ) const;
	const char* GetHeatEffectName					( const CEconItemView* pWepView = nullptr ) const;
	const char* GetPlayerAnimationExtension			( const CEconItemView* pWepView = nullptr ) const;
	void		SetUsedByTeam						( int nTeam )	{ m_iTeam = nTeam; }
	int			GetUsedByTeam						( const CEconItemView* pWepView = nullptr ) const;

	bool		CanBeUsedWithShield() const { return m_bCanUseWithShield; }
	float		GetBotAudibleRange() const { return m_flBotAudibleRange; }
	const char* GetWrongTeamMsg() const { return m_WrongTeamMsg; }
	const char* GetAnimExtension() const { return m_szAnimExtension; }
	const char* GetShieldViewModel() const { return m_szShieldViewModel; }
	const char* GetSilencerModel() const { return m_szSilencerModel; }
	float		GetAddonScale() const { return m_flAddonScale; }
	float		GetThrowVelocity() const { return m_fThrowVelocity; }

	const char* GetAddonModel						( const CEconItemView* pWepView = nullptr ) const;
	const std::vector< WeaponPaintableMaterial_t >* GetPaintData( const CEconItemView* pWepView = nullptr ) const;

// recoiltable in csweaponinfo is obsolete. remove this once confirmed that the new implementation generates the same result.
	void GenerateRecoilTable();

	void SetWeaponPrice( int price )	{ m_iWeaponPrice = price; };
	void SetWeaponType( CSWeaponType type )	{ m_WeaponType = type; };

private:
	static bool m_bCSWeaponInfoLookupInitialized;

	bool	m_bFullAuto;		// is this a fully automatic weapon?
	float	m_flHeatPerShot;
	int		m_iWeaponPrice;
	float	m_flArmorRatio;
	float	m_flMaxSpeed[2];	// How fast the player can run while this is his primary weapon.

	int		m_iCrosshairMinDistance;
	int		m_iCrosshairDeltaDistance;

	// Parameters for FX_FireBullets:
	float	m_flPenetration;
	int		m_iDamage;
	float	m_flRange;
	float	m_flRangeModifier;
	int		m_iBullets;
	float	m_flCycleTime;
	float	m_flCycleTimeAlt;

   	char	m_szHeatEffectName[MAX_WEAPON_STRING];

	Vector	m_vSmokeColor;

   	char	m_szMuzzleFlashEffectName_1stPerson[MAX_WEAPON_STRING];
	char	m_szMuzzleFlashEffectName_3rdPerson[MAX_WEAPON_STRING];
	char	m_szEjectBrassEffectName[MAX_WEAPON_STRING];
	char	m_szTracerEffectName[MAX_WEAPON_STRING];
	int		m_iTracerFequency;

	// variables for new accuracy model
	float m_fSpread[2];
	float m_fInaccuracyCrouch[2];
	float m_fInaccuracyStand[2];
	float m_fInaccuracyJump[2];
	float m_fInaccuracyLand[2];
	float m_fInaccuracyLadder[2];
	float m_fInaccuracyImpulseFire[2];
	float m_fInaccuracyMove[2];
	float m_fRecoveryTimeStand;
	float m_fRecoveryTimeCrouch;
	float m_fRecoveryTimeStandFinal;
	float m_fRecoveryTimeCrouchFinal;
	float m_fInaccuracyReload;
	float m_fInaccuracyAltSwitch;
	float m_fInaccuracyPitchShift;
	float m_fInaccuracyAltSoundThreshold;
	float m_fRecoilAngle[2];
	float m_fRecoilAngleVariance[2];
	float m_fRecoilMagnitude[2];
	float m_fRecoilMagnitudeVariance[2];
	int   m_iRecoilSeed;

	float m_fFlinchVelocityModifierLarge;			// velocity modifier for anyone hit by this weapon
	float m_fFlinchVelocityModifierSmall;			// velocity modifier for anyone hit by this weapon

	// Delay until the next idle animation after shooting.
	float	m_flTimeToIdleAfterFire;
	float	m_flIdleInterval;

// recoiltable in csweaponinfo is obsolete. remove this once confirmed that the new implementation generates the same result.
	struct RecoilOffset
	{
		float	fAngle;
		float	fMagnitude;
	};
	RecoilOffset	m_recoilTable[2][64];

	int		m_iZoomLevels;
	int		m_iZoomFov[ 3 ];
	float	m_fZoomTime[ 3 ];
	bool	m_bHideViewModelZoomed;
	char	m_szZoomINSound[ MAX_WEAPON_STRING ];
	char	m_szZoomOUTSound[ MAX_WEAPON_STRING ];

	float m_flBotAudibleRange;	// How far away a bot can hear this weapon.

	bool  m_bCanUseWithShield;

	char m_WrongTeamMsg[ 32 ];	// Reference to a string describing the error if someone tries to buy
	// this weapon but they're on the wrong team to have it.
	// Zero-length if no specific message for this weapon.

	char m_szAnimExtension[ 16 ];
	char m_szShieldViewModel[ 64 ];

	char m_szAddonModel[ MAX_WEAPON_STRING ];		// If this is set, it is used as the addon model. Otherwise, szWorldModel is used.
	char m_szAddonLocation[ MAX_WEAPON_STRING ];	//If this is set, the weapon will look for an attachment location with this name. Otherwize the default is used based on weapon type.
	char m_szSilencerModel[ MAX_WEAPON_STRING ];	// Alternate model with silencer attached

	float m_flAddonScale;

	// grenade throw parameters
	float	m_fThrowVelocity;

	int		m_iKillAward;

};

//--------------------------------------------------------------------------------------------------------

// ==========================================================================================
// animating (former :animating)
// ==========================================================================================

namespace DT_OverlayVars { extern SendTable g_SendTable; }

namespace DT_Animationlayer { extern SendTable g_SendTable; }

// CCSPlayerAnimState fills in this info
// to drive how the animation state is generated.
class CModAnimConfig
{
public:
	// This tells how far the upper body can rotate left and right. If he begins to rotate
	// past this, it'll turn his feet to face his upper body.
	float	m_flMaxBodyYawDegrees;

	float	m_flMaxBodyYawDegreesCorrectionAmount;
	float	m_flIdleFootPlantMaxYaw;
	float	m_flIdleFootPlantFootLiftDelta;

	// How do the legs animate?
	LegAnimType_t m_LegAnimType;

	// Use aim sequences? (CS hostages don't).
	bool m_bUseAimSequences;
};

// inherit from this interface to be able to call WatchPositionChanges. The watcher list keeps the
// IWatcherCallback subobject (the EntityMixin::Watcher mixin) and casts it to the watcher interface of
// the list, whose methods dispatch over the entity classes deriving from it (entity_kinds.cppm).
class IWatcherCallback
{
};

// ==========================================================================================
// breakables (former :breakable)
// ==========================================================================================


// declarations / purview macros repeated from their home partition

// Propdata defined interactions
enum propdata_interactions_t
{
	PROPINTER_PHYSGUN_WORLD_STICK,		// "onworldimpact"	"stick"
	PROPINTER_PHYSGUN_FIRST_BREAK,		// "onfirstimpact"	"break"
	PROPINTER_PHYSGUN_FIRST_PAINT,		// "onfirstimpact"	"paintsplat"
	PROPINTER_PHYSGUN_FIRST_IMPALE,		// "onfirstimpact"	"impale"
	PROPINTER_PHYSGUN_LAUNCH_SPIN_NONE,	// "onlaunch"		"spin_none"
	PROPINTER_PHYSGUN_LAUNCH_SPIN_Z,	// "onlaunch"		"spin_zaxis"
	PROPINTER_PHYSGUN_BREAK_EXPLODE,	// "onbreak"		"explode_fire"
	PROPINTER_PHYSGUN_BREAK_EXPLODE_ICE,	// "onbreak"	"explode_ice"
	PROPINTER_PHYSGUN_DAMAGE_NONE,		// "damage"			"none"

	PROPINTER_FIRE_FLAMMABLE,			// "flammable"			"yes"
	PROPINTER_FIRE_EXPLOSIVE_RESIST,	// "explosive_resist"	"yes"
	PROPINTER_FIRE_IGNITE_HALFHEALTH,	// "ignite"				"halfhealth"

	PROPINTER_PHYSGUN_CREATE_FLARE,		// "onpickup"		"create_flare"

	PROPINTER_PHYSGUN_ALLOW_OVERHEAD,	// "allow_overhead"	"yes"

	PROPINTER_WORLD_BLOODSPLAT,			// "onworldimpact", "bloodsplat"
	
	PROPINTER_PHYSGUN_NOTIFY_CHILDREN,	// "onfirstimpact" cause attached flechettes to explode
	PROPINTER_MELEE_IMMUNE,				// "melee_immune"	"yes"

	// If we get more than 32 of these, we'll need a different system

	PROPINTER_NUM_INTERACTIONS,
};

enum mp_break_t
{
	MULTIPLAYER_BREAK_DEFAULT,
	MULTIPLAYER_BREAK_SERVERSIDE,
	MULTIPLAYER_BREAK_CLIENTSIDE,
	MULTIPLAYER_BREAK_BOTH
};

enum PerformanceMode_t
{
	PM_NORMAL,
	PM_NO_GIBS,
	PM_FULL_GIBS,
	PM_REDUCED_GIBS,
};

//=============================================================================================================
// PROP DATA
//=============================================================================================================
//-----------------------------------------------------------------------------
// Purpose: Derive your entity from this if you want your entity to parse propdata
//-----------------------------------------------------------------------------
class IBreakableWithPropData
{
public:
	// Damage modifiers
	void SetDmgModBullet( float flDmgMod );
	void		SetDmgModBullet_Impl( float flDmgMod ) = delete;
	void SetDmgModClub( float flDmgMod );
	void		SetDmgModClub_Impl( float flDmgMod ) = delete;
	void SetDmgModExplosive( float flDmgMod );
	void		SetDmgModExplosive_Impl( float flDmgMod ) = delete;
	float GetDmgModBullet( void );
	float		GetDmgModBullet_Impl( void ) = delete;
	float GetDmgModClub( void );
	float		GetDmgModClub_Impl( void ) = delete;
	float GetDmgModExplosive( void );
	float		GetDmgModExplosive_Impl( void ) = delete;
	float GetDmgModFire( void );
	float		GetDmgModFire_Impl( void ) = delete;

	// Explosive
	void SetExplosiveRadius( float flRadius );
	void		SetExplosiveRadius_Impl( float flRadius ) = delete;
	void SetExplosiveDamage( float flDamage );
	void		SetExplosiveDamage_Impl( float flDamage ) = delete;
	float GetExplosiveRadius( void );
	float		GetExplosiveRadius_Impl( void ) = delete;
	float GetExplosiveDamage( void );
	float		GetExplosiveDamage_Impl( void ) = delete;

	// Physics damage tables
	void SetPhysicsDamageTable( string_t iszTableName );
	void		SetPhysicsDamageTable_Impl( string_t iszTableName ) = delete;
	string_t GetPhysicsDamageTable( void );
	string_t	GetPhysicsDamageTable_Impl( void ) = delete;

	// Breakable chunks
	void SetBreakableModel( string_t iszModel );
	void		SetBreakableModel_Impl( string_t iszModel ) = delete;
	string_t GetBreakableModel( void );
	string_t 	GetBreakableModel_Impl( void ) = delete;
	void SetBreakableSkin( int iSkin );
	void		SetBreakableSkin_Impl( int iSkin ) = delete;
	int GetBreakableSkin( void );
	int			GetBreakableSkin_Impl( void ) = delete;
	void SetBreakableCount( int iCount );
	void		SetBreakableCount_Impl( int iCount ) = delete;
	int GetBreakableCount( void );
	int			GetBreakableCount_Impl( void ) = delete;
	void SetMaxBreakableSize( int iSize );
	void		SetMaxBreakableSize_Impl( int iSize ) = delete;
	int GetMaxBreakableSize( void );
	int			GetMaxBreakableSize_Impl( void ) = delete;

	// LOS blocking
	void SetPropDataBlocksLOS( bool bBlocksLOS );
	void		SetPropDataBlocksLOS_Impl( bool bBlocksLOS ) = delete;
	void SetPropDataIsAIWalkable( bool bBlocksLOS );
	void		SetPropDataIsAIWalkable_Impl( bool bBlocksLOS ) = delete;

	// Interactions
	void SetInteraction( propdata_interactions_t Interaction );
	void		SetInteraction_Impl( propdata_interactions_t Interaction ) = delete;
	bool HasInteraction( propdata_interactions_t Interaction );
	bool		HasInteraction_Impl( propdata_interactions_t Interaction ) = delete;

	// Multiplayer physics mode
	void SetPhysicsMode( int iMode );
	void		SetPhysicsMode_Impl(int iMode) = delete;
	int GetPhysicsMode(  );
	int			GetPhysicsMode_Impl() = delete;

	// Multiplayer breakable spawn behavior
	void SetMultiplayerBreakMode( mp_break_t mode );
	void		SetMultiplayerBreakMode_Impl( mp_break_t mode ) = delete;
	mp_break_t GetMultiplayerBreakMode( void ) const;
	mp_break_t	GetMultiplayerBreakMode_Impl( void ) const = delete;

	// Used for debugging
	void SetBasePropData( string_t iszBase );
	void		SetBasePropData_Impl( string_t iszBase ) = delete;
	string_t GetBasePropData( void );
	string_t	GetBasePropData_Impl( void ) = delete;

public:
	// The implementing entity class (the closed set over the entity classes deriving from this,
	// entity_kinds.cppm), set when the entity is made.
	std::uint16_t m_mixinKind = 0;
};

// ==========================================================================================
// flex and speech (former :flex)
// ==========================================================================================

// Spawn Flags
inline constexpr auto SF_FOG_MASTER = 0x0001;

enum DeferredResponseTarget_t // possible targets for a deferred response
{
	kDRT_ANY, // best matching respondent within range -- except for the one in the m_hTarget handle
	kDRT_ALL, // send to everyone in range -- except for the one in the m_hTarget handle
	kDRT_SPECIFIC, // a specific entity is targeted

	kDRT_MAX, // high water mark
};

struct ConceptHistory_t
{
	DECLARE_SIMPLE_DATADESC();

	ConceptHistory_t(float timeSpoken = -1 )
	 : timeSpoken( timeSpoken ), m_response( )
	{
	}

	ConceptHistory_t( const ConceptHistory_t& src );
	ConceptHistory_t& operator = ( const ConceptHistory_t& src );

	~ConceptHistory_t();

	float		timeSpoken;
	AI_Response m_response;
};

// ==========================================================================================
// combat characters and weapons (former :combat_character)
// ==========================================================================================

// declarations / purview macros repeated from their home partition
void SendProxy_CropFlagsToPlayerFlagBitsLength( const SendProp *pProp, const void *pStruct,
    const void *pData, DVariant *pOut, int iElement, int objectID );
void *SendProxy_SendLocalWeaponDataTable( const SendProp *pProp, const void *pStruct, const void *pVarData, CSendProxyRecipients *pRecipients, int objectID );
void *SendProxy_SendActiveLocalWeaponDataTable( const SendProp *pProp, const void *pStruct, const void *pVarData, CSendProxyRecipients *pRecipients, int objectID );
void RecvProxy_EffectFlagsWeaponWorldmodel( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_WeaponWorldmodel( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_WeaponWorldmodelCosmetics( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_IntToMoveParent( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_IntSubOne( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_State( const CRecvProxyData *pData, void *pStruct, void *pOut );

inline constexpr auto BCC_DEFAULT_LOOK_TOWARDS_TOLERANCE = 0.9f;

enum Disposition_t 
{
	D_ER,		// Undefined - error
	D_HT,		// Hate
	D_FR,		// Fear
	D_LI,		// Like
	D_NU,		// Neutral

	// The following are duplicates of the above, only with friendlier names
	D_ERROR = D_ER,		// Undefined - error
	D_HATE = D_HT,		// Hate
	D_FEAR = D_FR,		// Fear
	D_LIKE = D_LI,		// Like
	D_NEUTRAL = D_NU,	// Neutral
};

//-----------------------------------------------------------------------------
// Purpose: This should contain all of the combat entry points / functionality 
// that are common between NPCs and players
//-----------------------------------------------------------------------------
// The two exclusive sub-tables are named as props of DT_BaseCombatCharacter, so both the tables
// and the proxies that gate them have to be visible where the annotation sits.
namespace DT_BCCLocalPlayerExclusive { extern SendTable g_SendTable; }

namespace DT_BCCNonLocalPlayerExclusive { extern SendTable g_SendTable; }

void *SendProxy_SendBaseCombatCharacterLocalDataTable( const SendProp *pProp, const void *pStruct,
    const void *pVarData, CSendProxyRecipients *pRecipients, int objectID );

void *SendProxy_SendBaseCombatCharacterNonLocalDataTable( const SendProp *pProp, const void *pStruct,
    const void *pVarData, CSendProxyRecipients *pRecipients, int objectID );

const char *GetGameDescription( void );

enum WeaponHoldsPlayerAnimCapability_t
{
	WEAPON_PLAYER_ANIMS_UNKNOWN = 0,
	WEAPON_PLAYER_ANIMS_AVAILABLE,
	WEAPON_PLAYER_ANIMS_NOT_AVAILABLE
};

enum WeaponModelClassification_t
{
	WEAPON_MODEL_IS_UNCLASSIFIED = 0,
	WEAPON_MODEL_IS_VIEWMODEL,
	WEAPON_MODEL_IS_WORLDMODEL,
	WEAPON_MODEL_IS_DROPPEDMODEL,
	WEAPON_MODEL_IS_UNRECOGNIZED
};

// ==========================================================================================
// props (former :props)
// ==========================================================================================

// declarations / purview macros repeated from their home partition
void SendProxy_UnmodifiedQAngles( const SendProp *pProp, const void *pStruct,
    const void *pData, DVariant *pOut, int iElement, int objectID );

// Purpose: Defines a structure common to buttons and doors for playing locked
//			and unlocked sounds.

struct locksound_t					// sounds that doors and buttons make when locked/unlocked
{

	string_t	sLockedSound;		// sound a door makes when it's locked
	string_t	sLockedSentence;	// sentence group played when door is locked
	string_t	sUnlockedSound;		// sound a door makes when it's unlocked
	string_t	sUnlockedSentence;	// sentence group played when door is unlocked

	int		iLockedSentence;		// which sentence in sentence group to play next
	int		iUnlockedSentence;		// which sentence in sentence group to play next

	float	flwaitSound;			// time delay between playing consecutive 'locked/unlocked' sounds
	float	flwaitSentence;			// time delay between playing consecutive sentences
	byte	bEOFLocked;				// true if hit end of list of locked sentences
	byte	bEOFUnlocked;			// true if hit end of list of unlocked sentences
};

// ==========================================================================================
// brush entities (former :brush)
// ==========================================================================================

// Autoaiming modes
enum
{
	AUTOAIM_NONE = 0,		// No autoaim at all.
	AUTOAIM_ON,				// Autoaim is on.
	AUTOAIM_ON_CONSOLE,		// Autoaim is on, including enhanced features for Console gaming (more assistance, etc)
};

//--------------------------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------------------------






// FunctorUtils.h
// Useful functors
// Author: Michael Booth, August 2005, Copyright 2005 Turtle Rock Studios, Inc.


enum FuncDoorSpawnPos_t
{
	FUNC_DOOR_SPAWN_CLOSED = 0,
	FUNC_DOOR_SPAWN_OPEN,
};

// ==========================================================================================
// sound (former :sound)
// ==========================================================================================





// Purpose: Spatial entity.

//------------------------------------------------------------------------------
// Purpose : Spatial entity
//------------------------------------------------------------------------------

// ==========================================================================================
// players (former :player)
// ==========================================================================================

// Included last: these pull in baseentity.h and then player.h, which needs CPlayerLocalData above.





enum EItemRequestResult
{
	k_EItemRequestResultOK = 0,
	k_EItemRequestResultPending = 1,
	k_EItemRequestResultFailed = 2,
};

//-----------------------------------------------------------------------------
// Forward declaration
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose: Stub for script-created items
//-----------------------------------------------------------------------------
class CScriptCreatedItem
{
public:
	CScriptCreatedItem() {}
	~CScriptCreatedItem() {}

	CEconItemDefinition *GetItemDefinition() const { return nullptr; }
};

//-----------------------------------------------------------------------------
// Purpose: Base class for inventory managers
//-----------------------------------------------------------------------------
class CInventoryManager
{
public:
	CInventoryManager() {}
	~CInventoryManager() {}

	void PostInit( void ) {}
};

// For queuing and processing usercmds
class CCommandContext
{
public:
	std::vector< CUserCmd > cmds;

	int				numcmds;
	int				totalcmds;
	int				dropped_packets;
	bool			paused;
};

// Info about last 20 or so updates to the
class CPlayerCmdInfo
{
public:
	CPlayerCmdInfo() : 
	  m_flTime( 0.0f ), m_nNumCmds( 0 ), m_nDroppedPackets( 0 )
	{
	}

	// realtime of sample
	float		m_flTime;
	// # of CUserCmds in this update
	int			m_nNumCmds;
	// # of dropped packets on the link
	int			m_nDroppedPackets;
};

class CPlayerSimInfo
{
public:
	CPlayerSimInfo() : 
	  m_flTime( 0.0f ), m_nNumCmds( 0 ), m_nTicksCorrected( 0 ), m_flFinalSimulationTime( 0.0f ), m_flGameSimulationTime( 0.0f ), m_flServerFrameTime( 0.0f ), m_vecAbsOrigin( 0, 0, 0 )
	{
	}

	// realtime of sample
	float		m_flTime;
	// # of CUserCmds in this update
	int			m_nNumCmds;
	// If clock needed correction, # of ticks added/removed
	int			m_nTicksCorrected; // +ve or -ve
	// player's m_flSimulationTime at end of frame
	float		m_flFinalSimulationTime;
	float		m_flGameSimulationTime;
	// estimate of server perf
	float		m_flServerFrameTime;  
	Vector		m_vecAbsOrigin;
};

//
// generic player
//
//-----------------------------------------------------
//This is Half-Life player entity
//-----------------------------------------------------
inline constexpr auto CSUITPLAYLIST = 4; // max of 4 suit sentences queued up at any time

inline constexpr auto CSUITNOREPEAT = 32;

enum PlayerConnectedState
{
	PlayerConnected,
	PlayerDisconnecting,
	PlayerDisconnected,
};

enum AimResults
{
	AIMRESULTS_NONE,
	AIMRESULTS_ONTARGET,
	AIMRESULTS_ASSISTED,
};

// DT_LocalPlayerExclusive is named as the "localdata" prop of DT_BasePlayer, and its proxy decides
// which clients receive it, so both have to be visible where CBasePlayer is declared.
namespace DT_LocalPlayerExclusive { extern SendTable g_SendTable; }

void* SendProxy_SendLocalDataTable( const SendProp *pProp, const void *pStruct, const void *pVarData,
    CSendProxyRecipients *pRecipients, int objectID );

// Used on player entities - only sends the data to the local player (objectID-1).

void* SendProxy_SendNonLocalDataTable( const SendProp *pProp, const void *pStruct, const void *pVarData, CSendProxyRecipients *pRecipients, int objectID );

enum SpeechPriorityType
{
	SPEECH_PRIORITY_LOW,
	SPEECH_PRIORITY_NORMAL,
	SPEECH_PRIORITY_MANUAL,
	SPEECH_PRIORITY_UNINTERRUPTABLE,
};

// ==========================================================================================
// effects (former :effects)
// ==========================================================================================

typedef struct
{
	// concept to speak
	int	 m_iConcept;

	// play subtitle?
	bool m_bShowSubtitle;
	bool m_bDistanceBasedSubtitle;

	char m_szGestureActivity[64];

} VoiceCommandMenuItem_t;

// ==========================================================================================
// game rules and teams (former :gamerules)
// ==========================================================================================

extern int g_iSkillLevel;

// There are 3 different definitions of StepHeight throughout the code, waiting to produce bugs if the 18.0 is ever changed.
const float StepHeight = 18.0f;					// if delta Z is greater than this, we have to jump to get up

typedef unsigned int Place;





//
// teamplay_gamerules.h
//

inline constexpr auto MAX_TEAMNAME_LENGTH = 16;

inline constexpr auto TEAMPLAY_TEAMLISTLENGTH = MAX_TEAMS*MAX_TEAMNAME_LENGTH;

// ==========================================================================================
// navigation mesh (former :nav)
// ==========================================================================================

// declarations / purview macros repeated from their home partition
	[[= ks::reflect::Key{ .name = "loopmovesound" } ]] bool		m_bLoopMoveSound;			// Move sound loops until stopped

enum NavErrorType
{
	NAV_OK,
	NAV_CANT_ACCESS_FILE,
	NAV_INVALID_FILE,
	NAV_BAD_FILE_VERSION,
	NAV_FILE_OUT_OF_DATE,
	NAV_CORRUPT_DATA,
	NAV_OUT_OF_MEMORY,
};

enum NavAttributeType
{
	NAV_MESH_INVALID		= 0,
	NAV_MESH_CROUCH			= 0x0000001,				// must crouch to use this node/area
	NAV_MESH_JUMP			= 0x0000002,				// must jump to traverse this area (only used during generation)
	NAV_MESH_PRECISE		= 0x0000004,				// do not adjust for obstacles, just move along area
	NAV_MESH_NO_JUMP		= 0x0000008,				// inhibit discontinuity jumping
	NAV_MESH_STOP			= 0x0000010,				// must stop when entering this area
	NAV_MESH_RUN			= 0x0000020,				// must run to traverse this area
	NAV_MESH_WALK			= 0x0000040,				// must walk to traverse this area
	NAV_MESH_AVOID			= 0x0000080,				// avoid this area unless alternatives are too dangerous
	NAV_MESH_TRANSIENT		= 0x0000100,				// area may become blocked, and should be periodically checked
	NAV_MESH_DONT_HIDE		= 0x0000200,				// area should not be considered for hiding spot generation
	NAV_MESH_STAND			= 0x0000400,				// bots hiding in this area should stand
	NAV_MESH_NO_HOSTAGES	= 0x0000800,				// hostages shouldn't use this area
	NAV_MESH_STAIRS			= 0x0001000,				// this area represents stairs, do not attempt to climb or jump them - just walk up
	NAV_MESH_NO_MERGE		= 0x0002000,				// don't merge this area with adjacent areas
	NAV_MESH_OBSTACLE_TOP	= 0x0004000,				// this nav area is the climb point on the tip of an obstacle
	NAV_MESH_CLIFF			= 0x0008000,				// this nav area is adjacent to a drop of at least CliffHeight

	NAV_MESH_FIRST_CUSTOM	= 0x00010000,				// apps may define custom app-specific bits starting with this value
	NAV_MESH_LAST_CUSTOM	= 0x04000000,				// apps must not define custom app-specific bits higher than with this value

	NAV_MESH_BLOCKED_PROPDOOR	= 0x10000000,				// area is blocked by prop_door_rotating 

	NAV_MESH_HAS_ELEVATOR	= 0x40000000,				// area is in an elevator's path
	NAV_MESH_NAV_BLOCKER	= 0x80000000				// area is blocked by nav blocker ( Alas, needed to hijack a bit in the attributes to get within a cache line [7/24/2008 tom])
};

enum NavDirType
{
	NORTH = 0,
	EAST = 1,
	SOUTH = 2,
	WEST = 3,

	NUM_DIRECTIONS
};

enum NavTraverseType
{
	// NOTE: First 4 directions MUST match NavDirType
	GO_NORTH = 0,
	GO_EAST,
	GO_SOUTH,
	GO_WEST,

	GO_LADDER_UP,
	GO_LADDER_DOWN,
	GO_JUMP,
	GO_ELEVATOR_UP,
	GO_ELEVATOR_DOWN,

	NUM_TRAVERSE_TYPES
};

enum NavCornerType
{
	NORTH_WEST = 0,
	NORTH_EAST = 1,
	SOUTH_EAST = 2,
	SOUTH_WEST = 3,

	NUM_CORNERS
};

enum NavRelativeDirType
{
	FORWARD = 0,
	RIGHT,
	BACKWARD,
	LEFT,
	UP,
	DOWN,

	NUM_RELATIVE_DIRECTIONS
};

struct Ray
{
	Vector from, to;
};

//--------------------------------------------------------------------------------------------------------
enum GetNavAreaFlags_t
{
	GETNAVAREA_CHECK_LOS			= 0x1,
	GETNAVAREA_ALLOW_BLOCKED_AREAS	= 0x2,
	GETNAVAREA_CHECK_GROUND			= 0x4,
};

// for debugging the A* algorithm, if nonzero, show debug display and decrement for each pathfind
extern int g_DebugPathfindCounter;




// nav_pathfind.h
// Path-finding mechanisms using the Navigation Mesh
// Author: Michael S. Booth (mike@turtlerockstudios.com), January 2003


enum RouteType
{
	DEFAULT_ROUTE,
	FASTEST_ROUTE,
	SAFEST_ROUTE,
	RETREAT_ROUTE,
};

// ==========================================================================================
// cs navigation (former :cstrike15.nav)
// ==========================================================================================

inline constexpr auto MENU_STRING_BUFFER_SIZE = 1024;

enum
{
	MIN_NAME_CHANGE_INTERVAL = 0,			// minimum number of seconds between name changes
	NAME_CHANGE_HISTORY_SIZE = 5,			// number of times a player can change names in NAME_CHANGE_HISTORY_INTERVAL
	NAME_CHANGE_HISTORY_INTERVAL = 600,		// no more than NAME_CHANGE_HISTORY_SIZE name changes can be made in this many seconds
};

// ==========================================================================================
// cs game rules (former :cstrike15.gamerules)
// ==========================================================================================

// bot input device kinds (moved down from :cstrike15.bot.bot: CCSGameRules stores the match device)
namespace BotProfileInputDevice
{
	enum Device
	{
		GAMEPAD				= 0,
		KB_MOUSE			= 1,
		PS3_MOVE			= 2,
		HYDRA				= 3,
		SHARPSHOOTER		= 4,

		COUNT,								// Auto list counter
		FORCE_INT32  = 0x7FFFFFFF			// Force the typedef to be int32
	};
};
typedef BotProfileInputDevice::Device  BotProfileDevice_t;

inline constexpr auto MAX_GIFT_GIVERS_FEATURED_COUNT = 4;

inline constexpr auto MAX_TOURNAMENT_ACTIVE_CASTER_COUNT = 4;

namespace TeamCashAward
{
	enum Type
	{
		NONE = 0,
		TERRORIST_WIN_BOMB,
		ELIMINATION_HOSTAGE_MAP_T,
		ELIMINATION_HOSTAGE_MAP_CT,
		ELIMINATION_BOMB_MAP,
		WIN_BY_TIME_RUNNING_OUT_HOSTAGE,
		WIN_BY_TIME_RUNNING_OUT_BOMB,
		WIN_BY_DEFUSING_BOMB,
		WIN_BY_HOSTAGE_RESCUE,
		LOSER_BONUS,
		LOSER_BONUS_CONSECUTIVE_ROUNDS,
		RESCUED_HOSTAGE,
		HOSTAGE_ALIVE,
		PLANTED_BOMB_BUT_DEFUSED,
		HOSTAGE_INTERACTION,
		LOSER_ZERO,
		SURVIVE_GUARDIAN_WAVE,
		CUSTOM_AWARD,
	};
};

namespace PlayerCashAward
{
	enum Type
	{
		NONE = 0,
		KILL_TEAMMATE,
		KILLED_ENEMY,
		BOMB_PLANTED,
		BOMB_DEFUSED,
		RESCUED_HOSTAGE,
		INTERACT_WITH_HOSTAGE,
		DAMAGE_HOSTAGE,
		KILL_HOSTAGE,
		RESPAWN,
		GET_KILLED,
	};
};

namespace AutobalanceStatus
{
	enum Type
	{
		NONE = 0,
		NEXT_ROUND,
		THIS_ROUND
	};
};

class CCSMatch
{		
public:
	// A member of its rules: it reaches them through this pointer, not CSGameRules(), because it is built
	// while the rules are constructed and before they are published as g_pGameRules. It does not reset
	// itself: the rules call Reset() once their members exist.
	explicit CCSMatch( CCSGameRules &rules ) : m_pRules( &rules ) {}

	void Reset( void );

	void SetPhase( GamePhase phase );
	GamePhase GetPhase( void ) const { return m_phase; }

	//These functions add to both the score and the number of rounds
	void AddTerroristWins( int numWins );
	void AddCTWins( int numWins);
	void IncrementRound( int nNumRounds );

	//These functions only adjust the score (without adding to the number of rounds played)
	void AddTerroristBonusPoints( int numWins );
	void AddCTBonusPoints( int numWins);

	int GetTerroristScore( void ) const 	{ return m_terroristScoreTotal; }
	int GetCTScore( void ) const  			{ return m_ctScoreTotal; }	

	int GetTeamScore( int nTeam ) const		{ switch( nTeam ) { case TEAM_TERRORIST: return GetTerroristScore(); case TEAM_CT: return GetCTScore(); default: contract_assert( !"unexpected value for nTeam" ); return 0; } }
	int GetRoundsPlayed( void ) const		{ return m_actualRoundsPlayed; }	
	
	//Since the teams change in halftime modes and we want to retain their scores, we swap the scores
	//between halves.
	void SwapTeamScores( void );
	
	int GetWinningTeam( void );	

	//These are the internal functions that actually mess with the scores, adjusting the appropriate phase-specific scores as well.
	void AddTerroristScore( int score );
	void AddCTScore( int score );
	void GoToOvertime( int numOvertimesToAdd );

private:
	//This is called anytime the match-internal scores are updated to reflect the changes in the team object (so the scores can be replicated)
	void UpdateTeamScores( void );

	// Called when we wish to change the full all-talk rules, based on entering a specific phase of the match
	void EnableFullAlltalk( bool bEnable );

	//This is the number of rounds that have been played, regardless of the actual score of the match (e.g. Demolition mode can give bonus points)
	short m_actualRoundsPlayed;

	// This is the index of the overtime that is being played, 0 when game has no overtime or is still in regulation time, 1 for first overtime, 2 for second, etc.
	short m_nOvertimePlaying;

	short m_ctScoreFirstHalf;
	short m_ctScoreSecondHalf;
	short m_ctScoreOvertime;
	short m_ctScoreTotal;

	short m_terroristScoreFirstHalf;
	short m_terroristScoreSecondHalf;
	short m_terroristScoreOvertime;
	short m_terroristScoreTotal;

	GamePhase m_phase;

	CCSGameRules *m_pRules;
};

// We store a bag index in the highbits of the inventory position.
// The lowbit stores the position of the item within the bag.
enum inventory_bags_t
{
	BAG_ALL_ITEMS = 0,
	BAG_BACKPACK = 1,

	BAG_TEAM_BASE = 1000,
};

//===============================================================================================================
//-----------------------------------------------------------------------------
// Purpose: A single CS player's inventory. 
//		On the client, the inventory manager contains contains an instance of this for the local player.
//		On the server, each player contains an instance of this.
//-----------------------------------------------------------------------------
class CCSPlayerInventory
{
public:
	CCSPlayerInventory();

		void				SetBag( int iBag ) { m_iBag = iBag; }
		int					GetBag( void ) { return m_iBag; }

	// Returns true if the specified item is allowed to be stored at the specified position
	// DOES NOT check to make sure the position is clear. It's just a class / slot validity check.
	bool		IsItemAllowedInPosition( CScriptCreatedItem *pItem, int iPosition ) { return true; }

	// Used to reject items on the backend for inclusion into this inventory.
	// Mostly used for division of bags into different in-game inventories.
	bool		ItemShouldBeIncluded( int iItemPosition );

	// Stub for attribute value lookup
	float				FindInventoryItemWithMaxAttributeValue( const char *szItemType, const char *szAttrClass ) { return -1.0f; }

	// Stub for inventory item lookup
	CEconItemView		*GetInventoryItemByItemID( uint64 itemID ) { return nullptr; }

	// Stub for active quest
	uint32				GetActiveQuestID() const { return 0; }

	// Stub for loadout item lookup
	CEconItemView		*GetItemInLoadout( int iTeam, int iSlot ) { return nullptr; }
	CEconItemView		*GetItemInLoadoutFilteredByProhibition( int iTeam, int iSlot ) { return nullptr; }

protected:
	// Item movement functions that are called by the inventory manager

	// Inventory updating, called by the Inventory Manager only.
	void		InventoryReceived( EItemRequestResult eResult, int iItems );

	// Debugging
	void		DumpInventoryToConsole( bool bRoot );

protected:
	// The bag position of this inventory, if any (0 == contains all items)
	// If this inventory has a bag position, items inside other bags will be ignored.
	int			m_iBag;

	friend class CCSInventoryManager;
// 	friend class CTFPlayerInventoryLoadout;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CCSInventoryManager : public CInventoryManager
{
	DECLARE_CLASS( CCSInventoryManager, CInventoryManager );
public:
	CCSInventoryManager();

	void		PostInit( void );

	// Returns the item data for the base item in the loadout slot for a given class
	CScriptCreatedItem	*GetBaseItemForClass( int iSlot );
	CEconItemView	*GetBaseItemForTeam( int iTeam, int iSlot ) { return nullptr; }
	void				GenerateBaseItems( void );

	// Gets the specified inventory for the player ID
	CCSPlayerInventory	*GetBagForPlayer( CPlayerId &playerID, inventory_bags_t iBag );

	// Returns the item in the specified loadout slot for a given class
	CScriptCreatedItem	*GetItemInLoadoutForClass( int iClass, int iSlot, CPlayerId *pID = nullptr );
	CEconItemView		*GetItemInLoadoutForTeam( int iTeam, int iSlot, CPlayerId *pID = nullptr ) { return nullptr; }

	// Stub for finding or creating reference items
	CEconItemView		*FindOrCreateReferenceEconItem( uint64 itemID ) { return nullptr; }

	// Stub for inventory lookup by player
	CCSPlayerInventory	*GetInventoryForPlayer( const CPlayerId& playerUID ) { return nullptr; }

private:
	// Base items, returned for slots that the player doesn't have anything in
	CScriptCreatedItem m_pBaseLoadoutItems[ LOADOUT_POSITION_COUNT ];

};

// ==========================================================================================
// cs weapons (former :cstrike15.weapons)
// ==========================================================================================

enum CSWeaponMode
{
	Primary_Mode = 0,
	Secondary_Mode,
	WeaponMode_MAX
};

// structure to encapsulate state of head bob
struct BobState_t
{
	BobState_t();

	float m_flBobTime;
	float m_flLastBobTime;
	float m_flLastSpeed;
	float m_flVerticalBob;
	float m_flLateralBob;
	float m_flRawVerticalBob;
	float m_flRawLateralBob;
};

// Purpose: Class to control 'aim-down-sights' aka "IronSight" weapon functionality


enum CSIronSightMode
{
	IronSight_should_approach_unsighted = 0,
	IronSight_should_approach_sighted,
	IronSight_viewmodel_is_deploying,
	IronSight_weapon_is_dropped
};

// ==========================================================================================
// cs players (former :cstrike15.player)
// ==========================================================================================




enum AutoBuyClassType
{
	AUTOBUYCLASS_PRIMARY = 1,
	AUTOBUYCLASS_SECONDARY = 2,
	AUTOBUYCLASS_AMMO = 4,
	AUTOBUYCLASS_ARMOR = 8,
	AUTOBUYCLASS_DEFUSER = 16,
	AUTOBUYCLASS_PISTOL = 32,
	AUTOBUYCLASS_SMG = 64,
	AUTOBUYCLASS_RIFLE = 128,
	AUTOBUYCLASS_SNIPERRIFLE = 256,
	AUTOBUYCLASS_SHOTGUN = 512,
	AUTOBUYCLASS_MACHINEGUN = 1024,
	AUTOBUYCLASS_GRENADE = 2048,
	AUTOBUYCLASS_NIGHTVISION = 4096,
	AUTOBUYCLASS_SHIELD = 8192,
};

struct AutoBuyInfoStruct
{
	AutoBuyClassType m_class;
	loadout_positions_t m_LoadoutPosition;
	const char *m_command;
	const char *m_classname;
};

class RebuyStruct
{

private:
	int			m_nPrimaryPos;
	int			m_nSecondaryPos;
	CSWeaponID	m_tertiaryId;				// used just for taser right now
	CSWeaponID	m_grenades[8];
	int			m_armor;					// 0, 1, or 2 (0 = none, 1 = vest, 2 = vest + helmet)
	bool		m_defuser;					// do we want a defuser
	bool		m_nightVision;				// do we want night vision
	bool		m_isNotEmpty;					

public:
	RebuyStruct()
	{
		Clear();
	}

	void Clear()
	{
		std::memset(this, 0, sizeof(RebuyStruct));
	}

	bool isEmpty( void )
	{
		return !m_isNotEmpty;
	}

	void SetPrimary( int nPrimaryPos );

	int GetPrimary( void )
	{
		return m_nPrimaryPos;
	}

	void SetSecondary( int nSecondaryPos );

	int GetSecondary( void )
	{
		return m_nSecondaryPos;
	}

	void SetTertiary( CSWeaponID tertiary );

	CSWeaponID GetTertiary( void )
	{
		return m_tertiaryId;
	}

	void SetGrenade( int index, CSWeaponID grenade );

	CSWeaponID GetGrenade( int index )
	{
		return m_grenades[index];
	}

	void SetArmor( int armor );

	int GetArmor( void )
	{
		return m_armor;
	}

	void SetDefuser( bool defuser );

	bool GetDefuser( void )
	{
		return m_defuser;
	}

	void SetNightVision( bool nv );

	bool GetNightVision( void )
	{
		return m_nightVision;
	}

	int numGrenades( void )
	{
		return std::size( m_grenades );
	}

};

// radio messages (these must be kept in sync with actual radio) -------------------------------------
enum RadioType
{
	RADIO_INVALID = 0,

	RADIO_START_1,							///< radio messages between this and RADIO_START_2 and part of Radio1()

	RADIO_GO_GO_GO,
	RADIO_TEAM_FALL_BACK,
	RADIO_STICK_TOGETHER_TEAM,
	RADIO_HOLD_THIS_POSITION,
	RADIO_FOLLOW_ME,

	RADIO_START_2,							///< radio messages between this and RADIO_START_3 are part of Radio2()

	RADIO_AFFIRMATIVE,
	RADIO_NEGATIVE,
	RADIO_CHEER,
	RADIO_COMPLIMENT,
	RADIO_THANKS,

	RADIO_START_3,							///< radio messages above this are part of Radio3()

	RADIO_ENEMY_SPOTTED,
	RADIO_NEED_BACKUP,
	RADIO_YOU_TAKE_THE_POINT,
	RADIO_SECTOR_CLEAR,
	RADIO_IN_POSITION,

	// not used
	///////////////////////////////////
	RADIO_COVER_ME,
	RADIO_REGROUP_TEAM,
	RADIO_TAKING_FIRE,
	RADIO_REPORT_IN_TEAM,
	RADIO_REPORTING_IN,
	RADIO_GET_OUT_OF_THERE,
	RADIO_ENEMY_DOWN,
	RADIO_STORM_THE_FRONT,

	RADIO_END,

	RADIO_NUM_EVENTS
};

enum BuyResult_e
{
	BUY_BOUGHT,
	BUY_ALREADY_HAVE,
	BUY_CANT_AFFORD,
	BUY_PLAYER_CANT_BUY,	// not in the buy zone, is the VIP, is past the timelimit, etc
	BUY_NOT_ALLOWED,		// weapon is restricted by VIP mode, team, etc
	BUY_INVALID_ITEM,
};

// [tj] The phases for the "Goose Chase" achievement
enum GooseChaseAchievementStep
{
	GC_NONE,    
	GC_SHOT_DURING_DEFUSE,
	GC_STOPPED_AFTER_GETTING_SHOT
};

// [tj] The phases for the "Defuse Defense" achievement
enum DefuseDefenseAchivementStep
{
	DD_NONE,
	DD_STARTED_DEFUSE,
	DD_KILLED_TERRORIST
};

//=============================================================================
// >> CounterStrike player
//=============================================================================
namespace DT_CSLocalPlayerExclusive { extern SendTable g_SendTable; }

namespace DT_CSNonLocalPlayerExclusive { extern SendTable g_SendTable; }

enum animstate_layer_t
{
	ANIMATION_LAYER_AIMMATRIX = 0,
	ANIMATION_LAYER_WEAPON_ACTION,
	ANIMATION_LAYER_WEAPON_ACTION_RECROUCH,
	ANIMATION_LAYER_ADJUST,
	ANIMATION_LAYER_MOVEMENT_JUMP_OR_FALL,
	ANIMATION_LAYER_MOVEMENT_LAND_OR_CLIMB,
	ANIMATION_LAYER_MOVEMENT_MOVE,
	ANIMATION_LAYER_MOVEMENT_STRAFECHANGE,
	ANIMATION_LAYER_WHOLE_BODY,
	ANIMATION_LAYER_FLASHED,
	ANIMATION_LAYER_FLINCH,
	ANIMATION_LAYER_ALIVELOOP,
	ANIMATION_LAYER_LEAN,
	ANIMATION_LAYER_COUNT,
};

typedef const int* animlayerpreset;

enum animstate_pose_param_idx_t
{
	PLAYER_POSE_PARAM_FIRST = 0,
	PLAYER_POSE_PARAM_LEAN_YAW = PLAYER_POSE_PARAM_FIRST,
	PLAYER_POSE_PARAM_SPEED,
	PLAYER_POSE_PARAM_LADDER_SPEED,
	PLAYER_POSE_PARAM_LADDER_YAW,
	PLAYER_POSE_PARAM_MOVE_YAW,
	PLAYER_POSE_PARAM_RUN,
	PLAYER_POSE_PARAM_BODY_YAW,
	PLAYER_POSE_PARAM_BODY_PITCH,
	PLAYER_POSE_PARAM_DEATH_YAW,
	PLAYER_POSE_PARAM_STAND,
	PLAYER_POSE_PARAM_JUMP_FALL,
	PLAYER_POSE_PARAM_AIM_BLEND_STAND_IDLE,
	PLAYER_POSE_PARAM_AIM_BLEND_CROUCH_IDLE,
	PLAYER_POSE_PARAM_STRAFE_DIR,
	PLAYER_POSE_PARAM_AIM_BLEND_STAND_WALK,
	PLAYER_POSE_PARAM_AIM_BLEND_STAND_RUN,
	PLAYER_POSE_PARAM_AIM_BLEND_CROUCH_WALK,
	PLAYER_POSE_PARAM_MOVE_BLEND_WALK,
	PLAYER_POSE_PARAM_MOVE_BLEND_RUN,
	PLAYER_POSE_PARAM_MOVE_BLEND_CROUCH_WALK,
	//PLAYER_POSE_PARAM_STRAFE_CROSS,
	PLAYER_POSE_PARAM_COUNT,
};

struct aimmatrix_transition_t
{
	float	m_flDurationStateHasBeenValid;
	float	m_flDurationStateHasBeenInValid;
	float	m_flHowLongToWaitUntilTransitionCanBlendIn;
	float	m_flHowLongToWaitUntilTransitionCanBlendOut;
	float	m_flBlendValue;

	void UpdateTransitionState( bool bStateShouldBeValid, float flTimeInterval, float flSpeed );

	void Init( void )
	{
		m_flDurationStateHasBeenValid = 0;
		m_flDurationStateHasBeenInValid = 0;
		m_flHowLongToWaitUntilTransitionCanBlendIn = 0.3f;
		m_flHowLongToWaitUntilTransitionCanBlendOut = 0.3f;
		m_flBlendValue = 0;
	}

	aimmatrix_transition_t()
	{
		Init();
	}
};

// ==========================================================================================
// temp entities (former :tempent)
// ==========================================================================================







// Purpose: Team management class. Contains all the details for a specific team


// named by the BareArray<> annotation below; both live in team.cpp
void SendProxy_PlayerList( const SendProp *pProp, const void *pStruct, const void *pData,
                           DVariant *pOut, int iElement, int objectID );

int  SendProxyArrayLength_PlayerArray( const void *pStruct, int objectID );

// ==========================================================================================
// bots (former :cstrike15.bot.bot)
// ==========================================================================================

//--------------------------------------------------------------------------------------------------------
/**
 * Difficulty levels
 */
enum BotDifficultyType
{
	BOT_EASY = 0,
	BOT_NORMAL = 1,
	BOT_HARD = 2,
	BOT_EXPERT = 3,

	NUM_DIFFICULTY_LEVELS
};


//--------------------------------------------------------------------------------------------------------------
enum PriorityType
{
	PRIORITY_LOW, PRIORITY_MEDIUM, PRIORITY_HIGH, PRIORITY_UNINTERRUPTABLE
};
extern ConVar cv_bot_difficulty;
extern ConVar cv_bot_allow_rogues;
extern ConVar cv_bot_allow_pistols;
extern ConVar cv_bot_allow_shotguns;
extern ConVar cv_bot_allow_sub_machine_guns;
extern ConVar cv_bot_allow_rifles;
extern ConVar cv_bot_allow_machine_guns;
extern ConVar cv_bot_allow_grenades;
extern ConVar cv_bot_allow_snipers;

extern bool UTIL_IsNameTaken( const char *name, bool ignoreHumans = false );		///< return true if given name is already in use by another player

// Author: Michael S. Booth (mike@turtlerockstudios.com), 2003

enum
{
	FirstCustomSkin = 100,
	NumCustomSkins = 100,
	LastCustomSkin = FirstCustomSkin + NumCustomSkins - 1,
};

//--------------------------------------------------------------------------------------------------------------
/**
 * A BotProfile describes the "personality" of a given bot
 */
class BotProfile
{
public:
	BotProfile( void );

	~BotProfile( void );

	const char *GetName( void ) const { return m_name; }		///< return bot's name
	float GetAggression() const;
	float GetSkill() const;
	float GetTeamwork() const;

	float GetAimFocusInitial() const									{ return m_aimFocusInitial; }
	float GetAimFocusDecay() const										{ return m_aimFocusDecay; }
	float GetAimFocusOffsetScale() const								{ return m_aimFocusOffsetScale; }
	float GetAimFocusInterval() const									{ return m_aimFocusInterval; }

	CSWeaponID GetWeaponPreference(int i ) const;
	const char *GetWeaponPreferenceAsString( int i ) const;
	int GetWeaponPreferenceCount() const;
	bool HasPrimaryPreference() const;				///< return true if this profile has a primary weapon preference
	bool HasPistolPreference() const;				///< return true if this profile has a pistol weapon preference

	int GetCost() const;
	int GetSkin() const;
	int GetRank() const;
	int GetMaxDifficulty() const;					///< return maximum difficulty flag value
	bool IsDifficulty( BotDifficultyType diff ) const;	///< return true if this profile can be used for the given difficulty level
	bool IsMaxDifficulty( BotDifficultyType diff ) const;	///< return true if this profile's highest difficulty matches the incoming difficulty level
	int GetVoicePitch() const;
	float GetReactionTime() const;
	float GetAttackDelay() const;
	int GetVoiceBank() const												{ return m_voiceBank; }
	unsigned char GetDifficultyFlags() const;
	int GetTeams( void ) const												{ return m_teams; }

	float GetLookAngleMaxAccelerationNormal() const;
	float GetLookAngleStiffnessNormal() const;
	float GetLookAngleDampingNormal() const;
	float GetLookAngleMaxAccelerationAttacking() const;
	float GetLookAngleStiffnessAttacking() const;
	float GetLookAngleDampingAttacking() const;

	bool IsValidForTeam( int team ) const;

	bool PrefersSilencer() const								{ return m_prefersSilencer; }

	bool InheritsFrom( const char *name ) const;

	void Clone( const BotProfile* source_profile );
	void SetName( const char* name );
	void SetVoicePitch( int pitch );
	int GetTemplatesCount( void ) const							{ return std::ssize( m_templates ); }
	const BotProfile* GetTemplate( int index ) const;

private:
	friend class BotProfileManager;						///< for loading profiles

	void Inherit( const BotProfile *parent, const BotProfile *baseline );	///< copy values from parent if they differ from baseline

	char *m_name;							// the bot's name
	float m_aggression;						// percentage: 0 = coward, 1 = berserker
	float m_skill;							// percentage: 0 = terrible, 1 = expert
	float m_teamwork;						// percentage: 0 = rogue, 1 = complete obeyance to team, lots of comm

	float m_aimFocusInitial;				// initial minimum aim error on first attack
	float m_aimFocusDecay;					// how quickly our focus error decays (scale/sec)
	float m_aimFocusOffsetScale;			// how much aim focus error we get based on maximum angle distance from our view angle
	float m_aimFocusInterval;				// how frequently we update our focus

	enum { MAX_WEAPON_PREFS = 16 };
	CSWeaponID m_weaponPreference[ MAX_WEAPON_PREFS ];	///< which weapons this bot likes to use, in order of priority
	int m_weaponPreferenceCount;

	int m_cost;								///< reputation point cost for career mode
	int m_skin;								///< "skin" index
	int m_rank;								///< skill rank, as an elo-like rating
	unsigned char m_difficultyFlags;		///< bits set correspond to difficulty levels this is valid for
	int m_voicePitch;						///< the pitch shift for bot chatter (100 = normal)
	float m_reactionTime;					///< our reaction time in seconds
	float m_attackDelay;					///< time in seconds from when we notice an enemy to when we open fire
	int m_teams;							///< teams for which this profile is valid

	bool m_prefersSilencer;					///< does the bot prefer to use silencers?

	int m_voiceBank;						///< Index of the BotChatter.db voice bank this profile uses (0 is the default)

	float m_lookAngleMaxAccelNormal;		// Acceleration of look angle spring under normal conditions
	float m_lookAngleStiffnessNormal;		// Stiffness of look angle spring under normal conditions
	float m_lookAngleDampingNormal;			// Damping of look angle spring under normal conditions

	float m_lookAngleMaxAccelAttacking;		// Acceleration of look angle spring under attack conditions
	float m_lookAngleStiffnessAttacking;	// Stiffness of look angle spring under attack conditions
	float m_lookAngleDampingAttacking;		// Damping of look angle spring under attack conditions

	std::vector< const BotProfile * > m_templates;							///< List of templates we inherit from
};
typedef std::vector<std::unique_ptr<BotProfile>> BotProfileList;

/**
 * Copy in data from parent if it differs from the baseline
 */

//--------------------------------------------------------------------------------------------------------------
/**
 * The BotProfileManager defines the interface to accessing BotProfiles
 */
class BotProfileManager
{
public:
	BotProfileManager( void );
	~BotProfileManager( void );

	void Init( const char *filename, unsigned int *checksum = nullptr );
	void Reset( void );

	/// given a name, return a profile
	const BotProfile *GetProfile( const char *name, int team ) const
	{
		for ( const auto &pProfile : m_profileList )
		{
			const BotProfile *profile = pProfile.get();
	
			if ( !stricmp( name, profile->GetName() ) && profile->IsValidForTeam( team ) )
				return profile;
		}

		return nullptr;
	}

	/// given a template name and difficulty, return a profile
	const BotProfile *GetProfileMatchingTemplate( const char *profileName, int team, BotDifficultyType difficulty, BotProfileDevice_t device, bool bAllowDupeNames = false ) const
	{
		for ( const auto &pProfile : m_profileList )
		{
			const BotProfile *profile = pProfile.get();

			if ( !profile->InheritsFrom( profileName ) )
				continue;

			if ( !profile->IsValidForTeam( team ) )
				continue;

			if ( !profile->IsDifficulty( difficulty ) )
				continue;

			if ( bAllowDupeNames == false && UTIL_IsNameTaken( profile->GetName() ) )
				continue;

			return profile;
		}

		return nullptr;
	}

	const BotProfileList *GetProfileList( void ) const		{ return &m_profileList; }		///< return list of all profiles

	const BotProfile *GetRandomProfile( BotDifficultyType difficulty, int team, CSWeaponType weaponType, bool forceMatchHighestDifficulty = false ) const;			///< return random unused profile that matches the given difficulty level

	const char * GetCustomSkin( int index );				///< Returns custom skin name at a particular index
	const char * GetCustomSkinModelname( int index );		///< Returns custom skin modelname at a particular index
	const char * GetCustomSkinFname( int index );			///< Returns custom skin filename at a particular index
	int GetCustomSkinIndex( const char *name, const char *filename = nullptr );	///< Looks up a custom skin index by name

	typedef std::vector< char * > VoiceBankList;
	const VoiceBankList *GetVoiceBanks( void ) const		{ return &m_voiceBanks; }
	int FindVoiceBankIndex( const char *filename );		///< return index of the (custom) bot phrase db, inserting it if needed

protected:
	void ParseDifficultySetting( unsigned char &difficultyFlags, char* token);
	void ParseWeaponPreference( bool &isFirstWeaponPref, int &weaponPreferenceCount, CSWeaponID* weaponPreference, char* token );

protected:
	BotProfileList m_profileList;							///< the list of all bot profiles
	BotProfileList m_templateList;							///< the list of all bot templates

	VoiceBankList m_voiceBanks;

	char *m_skins[ NumCustomSkins ];						///< Custom skin names
	char *m_skinModelnames[ NumCustomSkins ];				///< Custom skin modelnames
	char *m_skinFilenames[ NumCustomSkins ];				///< Custom skin filenames
	int m_nextSkin;											///< Next custom skin to allocate
};

// ==========================================================================================
// cs stats (former :cstrike15.stats)
// ==========================================================================================








struct FunFact
{
	FunFact() :
		id(-1),
		szLocalizationToken(nullptr),
		iPlayer(0),
		iData1(0),
		iData2(0),
		iData3(0),
		fMagnitude(0.0f)
		{}
	int id;
	const char* szLocalizationToken;
	int iPlayer;
	int iData1;
	int iData2;
	int iData3;
	float fMagnitude;
};

typedef std::vector< FunFact > FunFactVector;

class FunFactEvaluator
{
	DECLARE_CLASS_NOBASE( FunFactEvaluator );
public:
	// The evaluation is a callable bool( const FunFactEvaluator &, e_RoundEndReason, FunFactVector & ) const
	// (the evaluator kinds of funfact.cpp).
	template < class F >
	FunFactEvaluator( int id, const char* szLocalizationToken, float fCoolness, F evaluate ) :
		m_id(id),
		m_pLocalizationToken(szLocalizationToken),
		m_fCoolness(fCoolness),
		m_evaluate( std::move( evaluate ) )
	{}

	// Defined in funfact.cpp: it destroys the imported std::move_only_function specialization.
	~FunFactEvaluator();

	int GetId() const { return m_id; }
	const char* GetLocalizationToken() const { return m_pLocalizationToken; }
	float GetCoolness() const { return m_fCoolness; }

	bool Evaluate( e_RoundEndReason iRoundResult, FunFactVector& results ) const { return m_evaluate( *this, iRoundResult, results ); }

private:
	int  m_id;
	const char* m_pLocalizationToken;
	float m_fCoolness;
	std::move_only_function< bool( const FunFactEvaluator &, e_RoundEndReason, FunFactVector & ) const > m_evaluate;
};

// ==========================================================================================
// cs bots (former :cstrike15.bot.cs_bot)
// ==========================================================================================

// Author: Michael S. Booth (mike@turtlerockstudios.com), 2003

extern ConVar throttle_expensive_ai;

//--------------------------------------------------------------------------------------------------------------
class BotEventInterface
{
public:
	const char *GetEventName( void ) const		{ return m_eventName; }
	GameEventCallback_t GetCallback( void ) const	{ return m_callback; }

protected:
	BotEventInterface( const char *eventName, GameEventCallback_t callback ) : m_eventName( eventName ), m_callback( callback ) { }

private:
	const char *m_eventName;
	GameEventCallback_t m_callback;		// the event class's FireGameEvent
};

// Purpose: Bot radio chatter system

// Author: Michael S. Booth (mike@turtlerockstudios.com), 2003

inline constexpr auto MAX_PLACES_PER_MAP = 64;

typedef unsigned int PlaceCriteria;

typedef unsigned int CountCriteria;

inline constexpr auto UNDEFINED_SUBJECT = (-1);

//----------------------------------------------------------------------------------------------------
enum BotStatementType
{
	REPORT_VISIBLE_ENEMIES,
	REPORT_ENEMY_ACTION,
	REPORT_MY_CURRENT_TASK,
	REPORT_MY_INTENTION,
	REPORT_CRITICAL_EVENT,
	REPORT_REQUEST_HELP,
	REPORT_REQUEST_INFORMATION,
	REPORT_ROUND_END,
	REPORT_MY_PLAN,
	REPORT_INFORMATION,
	REPORT_EMOTE,
	REPORT_ACKNOWLEDGE,			///< affirmative or negative
	REPORT_ENEMIES_REMAINING,
	REPORT_FRIENDLY_FIRE,
	REPORT_KILLED_FRIEND,
	REPORT_ENEMY_LOST,

	NUM_BOT_STATEMENT_TYPES
};

//----------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------
/**
 * BotSpeakables are the smallest unit of bot chatter.
 * They represent a specific wav file of a phrase, and the criteria for which it is useful
 */
class BotSpeakable
{
public:
	BotSpeakable();
	~BotSpeakable();
	char *m_phrase;
	float m_duration;
	PlaceCriteria m_place;
	CountCriteria m_count;
};
typedef std::vector< BotSpeakable * > BotSpeakableVector;
typedef std::vector< BotSpeakableVector * > BotVoiceBankVector;

enum BotChatterOutputType
{
	BOT_CHATTER_RADIO,
	BOT_CHATTER_VOICE
};
typedef std::vector< BotChatterOutputType > BotOutputList;

// ==========================================================================================
// env_ents (former :env_ents)
// ==========================================================================================


// ==========================================================================================
// scene entities (former :sceneentity_ents)
// ==========================================================================================

inline constexpr auto SCENE_LIST_MANAGER_MAX_SCENES = 16;

// ==========================================================================================
// sound patches (former :soundent_ents)
// ==========================================================================================

extern ConVar soundpatch_captionlength;

// The entity classes of soundent.cpp (their members are defined there), visible to :entity_kinds.
class CSoundEnvelope
{
public:
	~CSoundEnvelope();
private:
public:
	DECLARE_SIMPLE_DATADESC();

	CSoundEnvelope()
	{
		m_current = 0.0f;
		m_target = 0.0f;
		m_rate = 0.0f;
		m_forceupdate = false;
	}

	void SetTarget( float target, float deltaTime );
	void SetValue( float value );
	bool ShouldUpdate( void );
	void Update( float time );
	inline float	Value( void ) { return m_current; }

private:
	float	m_current;
	float	m_target;
	float	m_rate;
	bool	m_forceupdate;
};



















using ResponseRules::IResponseSystem;

using ResponseRules::ResponseType_t;







using ResponseRules::AI_ResponseFollowup;

// ==========================================================================================
// Inline and template member definitions of this partition's classes (moved from the partitions that
// used to hold them: an inline definition must be reachable wherever the member is used).
// ==========================================================================================

// ----------------------------------------------------------------------- //
// Inlines.
// ----------------------------------------------------------------------- //

template<class T>
inline CHandle<T>::CHandle()
{
}

template<class T>
inline CHandle<T>::CHandle( int iEntry, int iSerialNumber )
{
	Init( iEntry, iSerialNumber );
}

template<class T>
inline CHandle<T> CHandle<T>::UnsafeFromBaseHandle( const CBaseHandle &handle )
{
	return UnsafeFromIndex( handle.ToInt() );
}

template<class T>
inline CHandle<T> CHandle<T>::UnsafeFromIndex( int index )
{
	CHandle<T> ret;
	ret.m_Index = index;
	return ret;
}

template<class T>
inline T* CHandle<T>::Get() const
{
	return (T*)EntityFromHandle( *this );
}

template<class T>
inline CHandle<T>::operator T *() 
{ 
	return Get( ); 
}

template<class T>
inline CHandle<T>::operator T *() const
{ 
	return Get( ); 
}

template<class T>
inline bool CHandle<T>::operator !() const
{
	return !Get();
}

template<class T>
inline bool CHandle<T>::operator==( T *val ) const
{
	return Get() == val;
}

template<class T>
inline bool CHandle<T>::operator!=( T *val ) const
{
	return Get() != val;
}

template<class T>
T* CHandle<T>::operator -> () const
{
	return Get();
}
