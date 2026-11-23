// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation
// Copyright (c) Valve Corporation

// Value types, enums and small classes the entity core depends on that do not depend on it.

module;
#include "isaverestore.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "reflect_predmap.h"
#include "activitylist.h"
#include <inputsystem/ButtonCode.h>
#include <wchar.h>
#include <stddef.h>
#include "cam_thirdperson.h"
#include "IGameUIFuncs.h"
#include "cdll_int.h"
#include "iclient.h"
#include "eiface.h"
#include "engine/IEngineSound.h"
#include "basehandle.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "ichoreoeventcallback.h"
#include "soundflags.h"
#include "iscenetokenprocessor.h"
#include "dt_recv.h"
#include "dt_utlvector_common.h"
#include "reflect_recvtable.h"
#include "networkvar.h"
#include "vphysics/player_controller.h"
#include "posedebugger.h"
#include "soundinfo.h"
#include "reflect_annotations.h"
#include "../predictable_entity.h"
#include "smoke_fog_overlay.h"
#include "shaderapi/ishaderapi.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "bittools.h"
#include "string_t.h"
#include "igameevents.h"
#include "inputsystem/iinputsystem.h"
#include "utils/common/filesystem_tools.h"
#include "datamap.h"
#include "worldsize.h"
#include "shareddefs.h"
#include "declare_class.h"
#include "iachievementmgr.h"
#include "matchmaking/iplayer.h"
#include "proto_types.h"
#include "user_message_register.h"
#include "engine/ivmodelinfo.h"
#include "ispsharedmemory.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "networkstringtabledefs.h"
#include "entity_mixins.h"
#include "shake.h"
#include "engine/SndInfo.h"
#include "usermessages_schema.h"
#include "filesystem.h"
#include "engine/ICollideable.h"
#include "icliententity.h"
#include "smoke_trail.h"
#include "materialsystem/custommaterialowner.h"
#include "icliententitylist.h"
#include "cliententitylist.h"
#include "engine/IClientLeafSystem.h"
#include "iclientrenderable.h"
#include "beamdraw.h"
#include "edict.h"
#include "ivrenderview.h"
#include "shaderapi/IShaderDevice.h"
#include "scenefilecache/ISceneFileCache.h"
#include "tier2/tier2_logging.h"
#include "videocfg/videocfg.h"
#include "cdll_client_int.h"
#include "client_textmessage.h"
#include "cmodel.h"
#include "istudiorender.h"
#include "imaterialproxydict.h"
#include "dt_send.h"
#include "vphysics_interface.h"
#include "baseplayer.h"
#include "beam_shared.h"
#include "baseentity.h"
#include "cdll_util.h"
#include "iclientthinkable.h"
#include "client_thinklist.h"
#include "iclientalphaproperty.h"
#include "predictable_entity.h"
#include "vscript_game.h"
#include "weapon__stubs.h"
#include "baseentity_shared.h"
#include "ihandleentity.h"
#include "ispatialpartition.h"
#include "te_effect_dispatch.h"
#include "const.h"
#include "csgo_limits.h"
#include "irendertorthelperobject.h"
#include "materialsystem/itexture.h"
#include "rope_physics.h"
#include "rope_shared.h"
#include "materialsystem/icustommaterial.h"
#include "materialsystem/imaterialsystem.h"
#include "mathlib/camera.h"
#include "effect_color_tables.h"
#include "client_class.h"
#include "hud_element_helper.h"
#include "hud_macros.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialproxy.h"
#include "bone_accessor.h"
#include "bone_setup.h"
#include "materialsystem/imaterialvar.h"
#include "toolframework/itoolentity.h"
#include "utils/common/scriplib.h"
#include "vcollide_parse.h"
#include "vphysics/object_hash.h"
#include "mathlib/softbodyenvironment.h"
#include "vscript/ivscript.h"
#include "tools/bonelist.h"
#include "view_shared.h"
#include "matchmaking/cstrike15/imatchext_cstrike15.h"
#include "matchmaking/imatchtitle.h"
#include "viewangleanim.h"
#include "engine/IEngineTrace.h"
#include "engine/IStaticPropMgr.h"
#include "engine/ivdebugoverlay.h"
#include "iclientnetworkable.h"
#include "iefx.h"
#include "iengineui.h"
#include "studio.h"
#include "csgo_playeranimstate.h"
#include "sentence.h"
#include "game/client/iclientrendertargets.h"
#include "animation.h"
#include "inputsystem/ButtonCode.h"
#include "eventlist.h"
#include "fire_smoke.h"
#include "vphysics/constraints.h"
#include "basecombatweapon_shared.h"
#include "datacache/imdlcache.h"
#include "irecipientfilter.h"
#include "cs_gamerules.h"
#include "mouthinfo.h"
#include "shattersurfacetypes.h"
#include "particles/particles.h"
#include "globalvars_base.h"
#include "iprediction.h"
#include "prediction_private.h"
#include "predictioncopy.h"
#include "materialsystem/imesh.h"

module ks.client:core_types;

import ks.tier1.createinterface;
import ks.tier1.bidirectional_set;
import ks.platform;
import ks.core.basetypes;
import ks.math.vector;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.types;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
import ks.math.ssequaternion;
import ks.game.shareddefs;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import ks.core.platform;
import ks.core.threadtools;
import ks.tier1.convar;
import ks.tier1.reflect_wirevar;
import ks.core.tslist;
import ks.tier1.slot_pool;
import ks.math.ssemath;
import ks.math.vmatrix;
import ks.math.volumeculler;
import ks.tier1.fixed_pool;
import ks.tier1.refcount;
import ks.tier1.small_vector;
import ks.math.mathlib;
import ks.core.mem;
import ks.math.vector4d;
import ks.math.vplane;
import ks.core.memalloc;
import ks.core.color;
import ks.tier1.exprevaluator;
import ks.tier1.map_ops;
import ks.game.tempentity;
import ks.tier1.interfaces;
import ks.tier1.intrusive_list;
import ks.vstdlib.jobthread;
import ks.tier1.intrusive_ptr;
import ks.tier1.tracked_ref;
import ks.game.igamemovement;
import ks.game.ai_activity;
import ks.core.vprof;
import ks.tier1.lerp_functions;
import ks.tier1.rangecheckedvar;
import ks.core.random;
import ks.game.iplayeranimstate;
import ks.math.vector2d;
import ks.core.numeric;
import ks.math.transform;
import ks.tier1.interpolatedvar;
import ks.vstdlib.callqueue;
import ks.game.entitycore;
import ks.game.mapentities_shared;
import ks.math.polyhedron;
import ks.math.vertexcolor;
import ks.tier1.convar_serverbounded;
import ks.core.dbg;
import ks.tier1.cvar;
import ks.tier1.icvar;
import ks.game.postprocess_shared;
import ks.tier1.iconvar;
import ks.tier1.playerid;
import ks.game.beam_flags;
import ks.game.precipitation_shared;
import ks.game.sun_shared;
import ks.tier1.vector_ops;
import ks.tier1.registry;
import ks.tier1.envelope;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.math.pfns;
import ks.core.logging;

using namespace ::ks::reflect;

// Classes this module only names, defined by the engine, the client or nowhere (one declaration for the whole module).
class CBaseEntityOutput;
class CChangeStorageDevice;
class CClientTools;
class CDamageModifier;
class CGameStats;
class CHostage;
struct CSGameplayHint_t;
class CSoundPatch;
struct ClientWorldListInfo_t;
struct Emphasized_Phoneme;
class IMapData;
struct RopeSegData_t;
struct ScriptNoBase_t;
class SporeSmokeEffect;
struct WeaponPaintableMaterial_t;
struct inputdata_t;
class CBaseTechnology;
class CBuyMenu;
class CCSClassMenu;
class CCSClientScoreBoard;
class CCSClientScoreBoardDialog;
class CCSSpectatorGUI;
class CCSTeamMenu;
class IGameEventManager;
class RkPauseMenuButtons;

// Defined later in this partition, named earlier through pointers and references.
class IUserMessageBinder;
class CEconItemSchema;


class CEntInfo
{
public:
	IHandleEntity	*m_pEntity;
	int				m_SerialNumber;
	CEntInfo		*m_pPrev;
	CEntInfo		*m_pNext;

	void			ClearLinks();
};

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


// ----------------------------------------------------------------------- //
// Inlines.
// ----------------------------------------------------------------------- //

template<class T>
inline CHandle<T>::CHandle()
{
}

template<class T>
inline CHandle<T>::CHandle( INVALID_EHANDLE_tag )
	: CBaseHandle( INVALID_EHANDLE )
{
}

template<class T>
inline CHandle<T>::CHandle( int iEntry, int iSerialNumber )
{
	Init( iEntry, iSerialNumber );
}

template<class T>
inline CHandle<T>::CHandle( T *pObj )
	: CBaseHandle( INVALID_EHANDLE )
{
	Set( pObj );
}

inline IHandleEntity* EntityFromHandle( const CBaseHandle &handle );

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

// eliminates a conflict with TYPE_BOOL in OSX
#ifdef TYPE_BOOL
#undef TYPE_BOOL
#endif

//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose: Interface for registering and dispatching usermessages
// Shred code creates same ordered list on client/server
//-----------------------------------------------------------------------------
class CUserMessages
{
public:

	CUserMessages();
	~CUserMessages() noexcept;

	bool DispatchUserMessage( int msg_type, int32 nPassthroughFlags, int size, const void *msg );
	void BindMessage( IUserMessageBinder *pMessageBinder );
	bool UnbindMessage( IUserMessageBinder *pMessageBinder );

private:
	typedef std::vector< IUserMessageBinder * > UserMessageBinderVec_t;
	typedef std::map< int, std::inplace_vector< UserMessageBinderVec_t, MAX_SPLITSCREEN_PLAYERS > > UserMessageHandlerMap_t;
	UserMessageHandlerMap_t m_UserMessageBinderMap;
};

extern CUserMessages *UserMessages();

//-----------------------------------------------------------------------------
// One bound handler of a user message type. The typed parts are supplied by
// CUserMessageBinder as callables. A parsed message is passed around type-erased so
// that every handler bound to the same message id shares one parse.
class IUserMessageBinder
{
public:
	IUserMessageBinder( int type, int32 nExpectedPassthroughInReplay, const char *typeName,
		std::move_only_function< std::shared_ptr< void >( const void *msg, int size ) > parse,
		std::move_only_function< bool( const void *msg ) > invoke,
		std::move_only_function< std::size_t( const void *msg ) > byteSize,
		std::move_only_function< std::string( const void *msg ) > describe )
		: m_nType( type )
		, m_nExpectedPassthroughInReplay( nExpectedPassthroughInReplay )
		, m_pszTypeName( typeName )
		, m_Parse( std::move( parse ) )
		, m_Invoke( std::move( invoke ) )
		, m_ByteSize( std::move( byteSize ) )
		, m_Describe( std::move( describe ) )
	{
		UserMessages()->BindMessage( this );
	}

	~IUserMessageBinder()
	{
		UserMessages()->UnbindMessage( this );
	}

	IUserMessageBinder( const IUserMessageBinder & ) = delete;
	IUserMessageBinder &operator=( const IUserMessageBinder & ) = delete;

	int GetType() const { return m_nType; }

	std::shared_ptr< void > Parse( int32 nPassthroughFlags, const void *msg, int size, bool &bSilentIgnore );
	bool Invoke( const void *msg ) { return msg && m_Invoke( msg ); }
	const char *TypeName() const { return m_pszTypeName; }
	std::size_t ByteSize( const void *msg ) { return m_ByteSize( msg ); }
	std::string Describe( const void *msg ) { return m_Describe( msg ); }

private:
	int m_nType;
	int32 m_nExpectedPassthroughInReplay;
	const char *m_pszTypeName;
	std::move_only_function< std::shared_ptr< void >( const void *msg, int size ) > m_Parse;
	std::move_only_function< bool( const void *msg ) > m_Invoke;
	std::move_only_function< std::size_t( const void *msg ) > m_ByteSize;
	std::move_only_function< std::string( const void *msg ) > m_Describe;
};

//-----------------------------------------------------------------------------
class CUserMessageBinder
{
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CUserMessageBinder() noexcept;
private:
public:
	CUserMessageBinder();

	template< int msgType, typename PB_OBJECT_TYPE >
	void Bind( std::move_only_function< bool ( const PB_OBJECT_TYPE & obj ) > handler )
	{
		m_pBind.reset();
		m_pBind = Create< msgType, PB_OBJECT_TYPE, 0 >( std::move( handler ) );
	}

	template< int msgType, typename PB_OBJECT_TYPE >
	void BindRealtimePassthrough( std::move_only_function< bool ( const PB_OBJECT_TYPE & obj ) > handler )
	{
		m_pBind.reset();
		m_pBind = Create< msgType, PB_OBJECT_TYPE, 1 >( std::move( handler ) );
	}

	void Unbind()
	{
		m_pBind.reset();
	}
	bool IsBound() const
	{
		return m_pBind != nullptr;
	}

private:
	template< int msgType, typename PB_OBJECT_TYPE, int32 nExpectedPassthroughInReplay >
	static std::unique_ptr< IUserMessageBinder > Create( std::move_only_function< bool ( PB_OBJECT_TYPE const &msg ) > handler )
	{
		auto parse = []( const void *msg, int size ) -> std::shared_ptr< void >
		{
			auto pMsg = std::make_shared< PB_OBJECT_TYPE >();
			if ( !ks::proto::read_bytes( *pMsg, msg, size ) )
			{
				return nullptr;
			}
			return pMsg;
		};

		auto invoke = [handler = std::move( handler )]( const void *msg ) mutable -> bool
		{
			return handler( *static_cast< const PB_OBJECT_TYPE * >( msg ) );
		};

		auto byteSize = []( const void *msg ) -> std::size_t
		{
			return ks::proto::byte_size( *static_cast< const PB_OBJECT_TYPE * >( msg ) );
		};

		auto describe = []( const void *msg ) -> std::string
		{
			return ks::proto::to_text( *static_cast< const PB_OBJECT_TYPE * >( msg ) );
		};

		return std::make_unique< IUserMessageBinder >( msgType, nExpectedPassthroughInReplay,
			ks::proto::type_name< PB_OBJECT_TYPE >(),
			std::move( parse ), std::move( invoke ), std::move( byteSize ), std::move( describe ) );
	}

	std::unique_ptr< IUserMessageBinder > m_pBind;
};

//#define KEEP_COMMAND_REPREDICTION_COUNT //define to keep a count of how many times we've predicted each command (for debugging)

class CUserCmd
{
public:
	CUserCmd()
	{
		Reset();
	}

	~CUserCmd() { };

	void Reset()
	{
		command_number = 0;
		tick_count = 0;
		viewangles.Init();
		aimdirection.Init();
		forwardmove = 0.0f;
		sidemove = 0.0f;
		upmove = 0.0f;
		buttons = 0;
		impulse = 0;
		weaponselect = 0;
		weaponsubtype = 0;
		random_seed = 0;
		mousedx = 0;
		mousedy = 0;

		hasbeenpredicted = false;

		// TrackIR
		headangles.Init();
		headoffset.Init();
		// TrackIR

	}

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

enum stepsoundtimes_t
{
	STEPSOUNDTIME_NORMAL = 0,
	STEPSOUNDTIME_ON_LADDER,
	STEPSOUNDTIME_WATER_KNEE,
	STEPSOUNDTIME_WATER_FOOT,
};

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// represents a handle used only by the client DLL
//-----------------------------------------------------------------------------

typedef CBaseHandle ClientEntityHandle_t;

//-----------------------------------------------------------------------------
// Render groups
//-----------------------------------------------------------------------------
enum RenderGroup_t
{
	RENDER_GROUP_OPAQUE = 0,
	RENDER_GROUP_TRANSLUCENT,
	RENDER_GROUP_TRANSLUCENT_IGNOREZ,
	RENDER_GROUP_COUNT, // Indicates the groups above are real and used for bucketing a scene
};

//-----------------------------------------------------------------------------
// Distance fade information
//-----------------------------------------------------------------------------
struct DistanceFadeInfo_t
{
	float m_flMaxDistSqr;		// distance at which everything is faded out
	float m_flMinDistSqr;		// distance at which everything is unfaded
	float m_flFalloffFactor;	// 1.0f / ( maxDistSqr - MinDistSqr )
								// opacity = ( maxDist - distSqr ) * falloffFactor 
};

class CClientRenderablesList : public CRefCounted<CClientRenderablesList>, public ks::pooled< CClientRenderablesList >
{
	private:
		static ks::fixed_pool s_Allocator;
		friend class ks::pooled< CClientRenderablesList >;

public:
	CClientRenderablesList();

	enum
	{
		MAX_GROUP_ENTITIES = 4096,
		MAX_BONE_SETUP_DEPENDENCY = 64,
	};

	struct CEntry
	{
		IClientRenderable	*m_pRenderable;
		unsigned short		m_iWorldListInfoLeaf; // NOTE: this indexes WorldListInfo_t's leaf list.
		RenderableInstance_t m_InstanceData;
		uint8				m_nModelType : 6;		// See RenderableModelType_t
		uint8				m_bShadowDepthNoCache : 1;	// the renderable cannot be cached in shadow depth cache
		uint8				m_TwoPass : 1;
		bool				m_bIsCombinedModel;
	};

	// The leaves for the entries are in the order of the leaves you call CollateRenderablesInLeaf in.
	DistanceFadeInfo_t	m_DetailFade;
	CEntry				m_RenderGroups[RENDER_GROUP_COUNT][MAX_GROUP_ENTITIES];
	int					m_RenderGroupCounts[RENDER_GROUP_COUNT];
	int					m_nBoneSetupDependencyCount;
	IClientRenderable	*m_pBoneSetupDependency[MAX_BONE_SETUP_DEPENDENCY];
};

struct ViewmodelRenderableInstance_t : public RenderableInstance_t
{
	uint8 m_bTwoPass;
};
//-----------------------------------------------------------------------------
// Render list for viewmodels
//-----------------------------------------------------------------------------
class CViewModelRenderablesList
{
public:
	enum
	{
		VM_GROUP_OPAQUE = 0,
		VM_GROUP_TRANSLUCENT,
		VM_GROUP_COUNT,
	};

	struct CEntry
	{
		IClientRenderable	*m_pRenderable;
		ViewmodelRenderableInstance_t m_InstanceData;
	};

	typedef ks::small_vector< CEntry, 32 > RenderGroups_t;

	// The leaves for the entries are in the order of the leaves you call CollateRenderablesInLeaf in.
	RenderGroups_t	m_RenderGroups[VM_GROUP_COUNT];
};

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

void RecvProxy_IntToMoveParent( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_InterpolationAmountChanged( const CRecvProxyData *pData, void *pStruct, void *pOut );

//------------------------------------------------------------------------------
// Purpose : Singleton manager for color correction on the client
//------------------------------------------------------------------------------
struct ClientCCHandle_t__ { int unused; };
using ClientCCHandle_t = ClientCCHandle_t__ *;

// Purpose: CHud handles the message, calculation, and drawing the HUD

// basic rectangle struct used for drawing
typedef struct wrect_s
{
	int	left;
	int right;
	int top;
	int bottom;
} wrect_t;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudTexture
{
public:
	CHudTexture();

	CHudTexture& operator =( const CHudTexture& src )
	{
		if ( this == &src )
			return *this;

		V_strncpy( szShortName, src.szShortName, sizeof( szShortName ) );
		V_strncpy( szTextureFile, src.szTextureFile, sizeof( szTextureFile ) );
		V_memcpy( texCoords, src.texCoords, sizeof( texCoords ) );
		textureId = src.textureId;
		rc = src.rc;
		bRenderUsingFont = src.bRenderUsingFont;
		cCharacterInFont = src.cCharacterInFont;

		return *this;
	}

	int Width() const
	{
		return rc.right - rc.left;
	}

	int Height() const
	{
		return rc.bottom - rc.top;
	}

	// causes the font manager to generate the glyph, prevents run time hitches on platforms that have slow font managers
	void Precache( void );

	// returns width & height of icon with scale applied (scale is ignored if font is used to render)
	int EffectiveWidth( float flScale ) const;
	int EffectiveHeight( float flScale ) const;

	void DrawSelf( int x, int y, const Color& clr, float flApparentZ = 1.0f ) const;
	void DrawSelf( int x, int y, int w, int h, const Color& clr, float flApparentZ = 1.0f ) const;
	void DrawSelfCropped( int x, int y, int cropx, int cropy, int cropw, int croph, Color clr, float flApparentZ = 1.0f ) const;
	// new version to scale the texture over a finalWidth and finalHeight passed in
	void DrawSelfCropped( int x, int y, int cropx, int cropy, int cropw, int croph, int finalWidth, int finalHeight, Color clr, float flApparentZ = 1.0f ) const;
	void DrawSelfScalableCorners( int x, int y, int w, int h, int iSrcCornerW, int iSrcCornerH, int iDrawCornerW, int iDrawCornerH, Color clr, float flApparentZ = 1.0f ) const;

	char		szShortName[ 64 ];
	char		szTextureFile[ 64 ];

	bool		bRenderUsingFont;
	bool		bPrecached;
	char		cCharacterInFont;

	// vgui texture Id assigned to this item
	int			textureId;
	// s0, t0, s1, t1
	float		texCoords[ 4 ];

	// Original bounds
	wrect_t		rc;
};

//-----------------------------------------------------------------------------
/**
 * JiggleData is the instance-specific data for a jiggle bone
 */
struct JiggleData
{
	void Init( int initBone, float currenttime, const Vector &initBasePos, const Vector &initTipPos )
	{
		bone = initBone;

		lastUpdate = currenttime;

		basePos = initBasePos;
		baseLastPos = basePos;
		baseVel.Init();
		baseAccel.Init();

		tipPos = initTipPos;
		tipVel.Init();
		tipAccel.Init();
	}

	int bone;
	int id;

	float lastUpdate;	// based on gpGlobals->realtime

	Vector basePos;		// position of the base of the jiggle bone
	Vector baseLastPos;
	Vector baseVel;
	Vector baseAccel;

	Vector tipPos;		// position of the tip of the jiggle bone
	Vector tipVel;
	Vector tipAccel;
};

class CJiggleBones
{
public:
	JiggleData * GetJiggleData( int bone, float currenttime, const Vector &initBasePos, const Vector &initTipPos );
	void BuildJiggleTransformations( int boneIndex, float currentime, const mstudiojigglebone_t *jiggleParams, const matrix3x4_t &goalMX, matrix3x4_t &boneMX, bool coordSystemIsFlipped );

	std::vector< JiggleData >	m_jiggleBoneState;
};


//-----------------------------------------------------------------------------
// Particle attachment methods
//-----------------------------------------------------------------------------
enum ParticleAttachment_t
{
	PATTACH_ABSORIGIN = 0,			// Create at absorigin, but don't follow
	PATTACH_ABSORIGIN_FOLLOW,		// Create at absorigin, and update to follow the entity
	PATTACH_CUSTOMORIGIN,			// Create at a custom origin, but don't follow
	PATTACH_CUSTOMORIGIN_FOLLOW,	// Create at a custom origin, follow relative position to specified entity
	PATTACH_POINT,					// Create on attachment point, but don't follow
	PATTACH_POINT_FOLLOW,			// Create on attachment point, and update to follow the entity
	PATTACH_EYES_FOLLOW,			// Create on eyes of the attached entity, and update to follow the entity
	PATTACH_OVERHEAD_FOLLOW,		// Create at the top of the entity's bbox
	PATTACH_WORLDORIGIN,			// Used for control points that don't attach to an entity
	PATTACH_ROOTBONE_FOLLOW,		// Create at the root bone of the entity, and update to follow

	MAX_PATTACH_TYPES,
};

class CParticleSubTextureGroup
{
public:
				CParticleSubTextureGroup();
				~CParticleSubTextureGroup() noexcept;

	// Even though each of the subtextures has its own material, they should all basically be 
	// the same exact material and just use different texture coordinates, so this is the 
	// material of the first subtexture that is bound.
	//
	// This is gotten from GetMaterialPage().
	IMaterial	*m_pPageMaterial;
};

// Precalculated data for each material used for particles.
// This allows us to put multiple subtextures into one VTF and sort them against each other.
class CParticleSubTexture
{
public:
	CParticleSubTexture();

	float m_tCoordMins[2];	// bbox in texel space that this particle material uses.
	float m_tCoordMaxs[2];	// Specified in the SubTextureMins/SubTextureMaxs parameter in the materials.

	// Which group does this subtexture belong to?
	CParticleSubTextureGroup *m_pGroup;
	CParticleSubTextureGroup m_DefaultGroup;	// This is used as the group if a particle's material
												// isn't using a group.

	IMaterial *m_pMaterial;
};

// Various stats, disabled
// extern int			g_nParticlesDrawn;
// extern CCycleCount	g_ParticleTimer;

//-----------------------------------------------------------------------------
// The basic particle description; all particles need to inherit from this.
//-----------------------------------------------------------------------------

struct Particle
{
	Particle *m_pPrev, *m_pNext;

	// Which sub texture this particle uses (so we can get at the tcoord mins and maxs).
	CParticleSubTexture *m_pSubTexture;

	// If m_Pos isn't used to store the world position, then implement IParticleEffect::GetParticlePosition()
	Vector m_Pos;			// Position of the particle in world space
};

//-----------------------------------------------------------------------------
// This is the CParticleMgr's reference to a material in the material system.
// Particles are sorted by material.
//-----------------------------------------------------------------------------

// This indexes CParticleMgr::m_SubTextures.
typedef CParticleSubTexture* PMaterialHandle;

// Each effect stores a list of particles associated with each material. The list is 
// hashed on the IMaterial pointer.
class CEffectMaterial
{
public:
	CEffectMaterial();

public:
	// This provides the material that gets bound for this material in this effect.
	// There can be multiple subtextures all within the same CEffectMaterial.
	CParticleSubTextureGroup *m_pGroup;
	
	Particle m_Particles;
	CEffectMaterial *m_pHashedNext;
};

class CParticleLightInfo
{
public:
	Vector	m_vPos;
	Vector	m_vColor;	// 0-1
	float	m_flIntensity;
};

class CNonDrawingParticleSystem
{
public:
	CNonDrawingParticleSystem *m_pNext;
	CNonDrawingParticleSystem *m_pPrev;
	CParticleCollection *m_pSystem;

	[[gnu::always_inline]] inline CParticleCollection *operator()( void ) const
	{
		return m_pSystem;
	}

	[[gnu::always_inline]] inline CParticleCollection *Get( void ) const
	{
		return m_pSystem;
	}

	~CNonDrawingParticleSystem() noexcept;
};
inline constexpr auto MAX_TOTAL_PARTICLES = 2048; // Max particles in the world


int ExtractBbox( CStudioHdr *pstudiohdr, int sequence, Vector& mins, Vector& maxs );
int SelectWeightedSequence( CStudioHdr *pstudiohdr, int activity, int curSequence = -1 );

// Picks the sequence with the most matching modifiers.
int SelectWeightedSequenceFromModifiers( CStudioHdr *pstudiohdr, int activity, const ActivityModifierSym_t *pActivityModifiers, int iModifierCount );
float GetSequenceLinearMotionAndDuration( CStudioHdr *pstudiohdr, int iSequence, const float poseParameter[], Vector *pVec );

int LookupActivity( CStudioHdr *pstudiohdr, const char *label );
int LookupSequence( CStudioHdr *pstudiohdr, const char *label );
void GetSequenceLinearMotion( CStudioHdr *pstudiohdr, int iSequence, const float poseParameter[], Vector *pVec );

const char *GetSequenceName( CStudioHdr *pstudiohdr, int sequence );
const char *GetSequenceActivityName( CStudioHdr *pstudiohdr, int iSequence );

int FindTransitionSequence( CStudioHdr *pstudiohdr, int iCurrentSequence, int iGoalSequence, int *piDir );

void SetBodygroup( CStudioHdr *pstudiohdr, int& body, int iGroup, int iValue );
int GetBodygroup( CStudioHdr *pstudiohdr, int body, int iGroup );
void SetBodygroupPreset( CStudioHdr *pstudiohdr, int& body, char const *szName );

const char *GetBodygroupName( CStudioHdr *pstudiohdr, int iGroup );
int FindBodygroupByName( CStudioHdr *pstudiohdr, const char *name );
int GetBodygroupCount( CStudioHdr *pstudiohdr, int iGroup );
int GetNumBodyGroups( CStudioHdr *pstudiohdr );

int GetSequenceActivity( CStudioHdr *pstudiohdr, int sequence, int *pweight = nullptr );
const char *GetHitboxSetName( CStudioHdr *pstudiohdr, int setnumber );
int GetHitboxSetCount( CStudioHdr *pstudiohdr );

float GetFirstSequenceAnimTag( CStudioHdr *pstudiohdr, int sequence, int nDesiredTag, float flStart = 0, float flEnd = 1 );

float GetAnySequenceAnimTag( CStudioHdr *pstudiohdr, int sequence, int nDesiredTag, float flDefault );

// The overloads below must not hide the shared ones.
using ::LoopingLerp;
using ::LoopingLerp_Hermite;
using ::Lerp;
using ::Lerp_Hermite;
using ::Lerp_Clamp;


void RecvProxy_SequenceChanged( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_WeightChanged( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_WeightDeltaRateChanged( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_CycleChanged( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_PlaybackRateChanged( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_OrderChanged( const CRecvProxyData *pData, void *pStruct, void *pOut );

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
extern void PhysicsSimulate();

// Purpose: A base class for the client-side representation of entities.
//			This class encompasses both entities that are created on the server
//			and networked to the client AND entities that are created on the
//			client.

void RecvProxy_AnimTime( const CRecvProxyData *pData, void *pStruct, void *pOut );

typedef unsigned int			AimEntsListHandle_t;

enum CollideType_t
{
	ENTITY_SHOULD_NOT_COLLIDE = 0,
	ENTITY_SHOULD_COLLIDE,
	ENTITY_SHOULD_RESPOND
};

// How many data slots to use when in multiplayer.
inline constexpr auto MULTIPLAYER_BACKUP = 150;

enum entity_list_ids_t
{
	ENTITY_LIST_INTERPOLATE = 0,
	ENTITY_LIST_TELEPORT,
	ENTITY_LIST_PRERENDER,
	ENTITY_LIST_SIMULATE,
	ENTITY_LIST_DELETE,
	
	NUM_ENTITY_LISTS
};

// Named by CBaseEntity's prediction annotation on m_vecNetworkOrigin, so it has to be a
// constant expression here rather than a const float in the .cpp.
constexpr float coordTolerance = 2.0f / (float)( 1 << COORD_FRACTIONAL_BITS );

// Defined in baseentity.cpp and named by CBaseEntity's network annotations, which have to
// be constant expressions here rather than only beside the table.
void RecvProxy_SimulationTime( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_EffectFlags( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_ClrRender( const CRecvProxyData *pData, void *pStruct, void *pOut );
// The two props named by a bare wire string: the proxy writes into the entity through
// SetMoveType/SetMoveCollide and no member is named, so there is nothing to annotate but the
// class. They were .cpp statics; a Bare<> annotation needs external linkage.
void RecvProxy_MoveType( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_MoveCollide( const CRecvProxyData *pData, void *pStruct, void *pOut );

inline constexpr auto NUM_AUDIO_LOCAL_SOUNDS = 8;

// These structs are contained in each player's local data and shared by the client & server

struct fogparams_t : public CEmbeddedNetworkVar
{
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	fogparams_t();
	~fogparams_t() noexcept;
	DECLARE_CLASS_NOBASE( fogparams_t );

	bool operator !=( const fogparams_t& other ) const;

	ks::net::vec< Vector > dirPrimary{ this };
	ks::net::color<> colorPrimary{ this };
	ks::net::color<> colorSecondary{ this };
	ks::net::color<> colorPrimaryLerpTo{ this };
	ks::net::color<> colorSecondaryLerpTo{ this };
	ks::net::var< float > start{ this };
	ks::net::var< float > end{ this };
	ks::net::var< float > farz{ this };
	ks::net::var< float > maxdensity{ this };

	ks::net::var< float > startLerpTo{ this };
	ks::net::var< float > endLerpTo{ this };
	ks::net::var< float > maxdensityLerpTo{ this };
	ks::net::var< float > lerptime{ this };
	ks::net::var< float > duration{ this };
	ks::net::var< bool > enable{ this };
	ks::net::var< bool > blend{ this };

	ks::net::var< float > ZoomFogScale{ this };

	ks::net::var< float > HDRColorScale{ this };
};

struct sky3dparams_t : public CEmbeddedNetworkVar
{
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	sky3dparams_t();
	~sky3dparams_t() noexcept;
	DECLARE_CLASS_NOBASE( sky3dparams_t );

	// 3d skybox camera data
	ks::net::var< int > scale{ this };
	ks::net::vec< Vector > origin{ this };
	ks::net::var< int > area{ this };

	// 3d skybox fog data
	ks::net::embedded< fogparams_t > fog{ this };
};

struct audioparams_t : public CEmbeddedNetworkVar
{
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	audioparams_t();
	~audioparams_t() noexcept;
	DECLARE_CLASS_NOBASE( audioparams_t );

	ks::net::array< Vector, NUM_AUDIO_LOCAL_SOUNDS > localSound{ this };
	ks::net::var< int > soundscapeIndex{ this };	// index of the current soundscape from soundscape.txt
	ks::net::var< int > localBits{ this };			// if bits 0,1,2,3 are set then position 0,1,2,3 are valid/used
	ks::net::var< int > entIndex{ this };		// the entity setting the soundscape
};

// Purpose: Defines the player specific data that is sent only to the player
//			to whom it belongs.


//-----------------------------------------------------------------------------
// Purpose: Player specific data ( sent only to local player, too )
//-----------------------------------------------------------------------------
class CPlayerLocalData : public CPlayerLocalMoveCore, public CEmbeddedNetworkVar
{
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CPlayerLocalData() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_Local", .base = false } ]]
	[[= ks::reflect::From<"m_skybox3d.scale", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_skybox3d.origin", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_skybox3d.area", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.enable", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.blend", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.dirPrimary", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.colorPrimary", ks::reflect::Net{}, RecvProxy_Int32ToColor32>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.colorSecondary", ks::reflect::Net{}, RecvProxy_Int32ToColor32>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.start", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.end", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.maxdensity", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.HDRColorScale", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[0]", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[1]", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[2]", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[3]", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[4]", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[5]", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[6]", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[7]", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.soundscapeIndex", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.localBits", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_audio.entIndex", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_nDuckTimeMsecs", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::PredFrom<"m_nDuckTimeMsecs", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::From<"m_nDuckJumpTimeMsecs", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::PredFrom<"m_nDuckJumpTimeMsecs", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::From<"m_nJumpTimeMsecs", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::PredFrom<"m_nJumpTimeMsecs", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::From<"m_flFallVelocity", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::PredFrom<"m_flFallVelocity", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.5f } >{} ]]
	[[= ks::reflect::From<"m_flStepSize", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::PredFrom<"m_flStepSize", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::From<"m_viewPunchAngle", ks::reflect::Net{ .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::PredFrom<"m_viewPunchAngle", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.125f } >{} ]]
	[[= ks::reflect::From<"m_aimPunchAngle", ks::reflect::Net{ .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::PredFrom<"m_aimPunchAngle", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.125f } >{} ]]
	[[= ks::reflect::From<"m_aimPunchAngleVel", ks::reflect::Net{ .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::PredFrom<"m_aimPunchAngleVel", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.125f } >{} ]]
	[[= ks::reflect::From<"m_bDucked", ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int }>{} ]]
	[[= ks::reflect::PredFrom<"m_bDucked", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::From<"m_bDucking", ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int }>{} ]]
	[[= ks::reflect::PredFrom<"m_bDucking", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::From<"m_flLastDuckTime", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::PredFrom<"m_flLastDuckTime", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::From<"m_bInDuckJump", ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int }>{} ]]
	[[= ks::reflect::PredFrom<"m_bInDuckJump", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::From<"m_bAllowAutoMovement", ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int }>{} ]]
	[[= ks::reflect::PredFrom<"m_bAllowAutoMovement", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_PREDICTABLE();
	DECLARE_CLASS_NOBASE( CPlayerLocalData );

	// NetworkStateChanged is the embedded var's (it reaches the player); the move core's forwards here.
	using CEmbeddedNetworkVar::NetworkStateChanged;

	CPlayerLocalData() :
		m_iv_viewPunchAngle( "CPlayerLocalData::m_iv_viewPunchAngle" ),
		m_iv_aimPunchAngle( "CPlayerLocalData::m_iv_aimPunchAngle" ),
		m_iv_aimPunchAngleVel( "CPlayerLocalData::m_iv_aimPunchAngleVel" )
	{
		// the move core's changes go to this embedded var's own NetworkStateChanged (CEmbeddedNetworkVar)
		CPlayerLocalMoveCore::m_pfnStateChanged = []( CPlayerLocalMoveCore *pCore, void *pVar ) {
			CPlayerLocalData *pThis = static_cast<CPlayerLocalData *>( pCore );
			if ( pVar ) pThis->NetworkStateChanged( pVar );
			else pThis->NetworkStateChanged();
		};
		std::memset( m_chAreaBits, 0, sizeof( m_chAreaBits ) );
		memset( m_chAreaPortalBits, 0, sizeof( m_chAreaPortalBits ) );

		m_nStepside = 0;
		m_nOldButtons = 0;
		m_flFOVRate = 0.0f;

		m_iHideHUD = 0;
		m_nDuckTimeMsecs = 0;
		m_nDuckJumpTimeMsecs = 0;
		m_nJumpTimeMsecs = 0;

		m_flFallVelocity = 0.0f;
		m_flOldFallVelocity = 0.0f;
		m_flStepSize = 0.0f;

		/* REI: How to safely init these in constructor?
		m_viewPunchAngle.Zero();
		m_aimPunchAngle.Zero();
		m_aimPunchAngleVel.Zero();
		*/

		m_bDucked = false;
		m_bDucking = false;
		m_flLastDuckTime = -1.0f;
		m_bInDuckJump = false;
		m_bDrawViewmodel = false;
		m_bWearingSuit = false;
		m_bPoisoned = false;
		m_bAllowAutoMovement = true;

		m_bInLanding = false;
		m_flLandingTime = -1.0f;

		m_vecClientBaseVelocity.Zero();

		m_iv_viewPunchAngle.Setup( &m_viewPunchAngle, LATCH_SIMULATION_VAR );
		m_iv_aimPunchAngle.Setup( &m_aimPunchAngle, LATCH_SIMULATION_VAR );
		m_iv_aimPunchAngleVel.Setup( &m_aimPunchAngleVel, LATCH_SIMULATION_VAR );

		m_bAutoAimTarget = false;

		m_bSlowMovement = false;
		m_fTBeamEndTime = 0.0f;
	}

	[[= ks::reflect::Net{} ]] unsigned char			m_chAreaBits[MAX_AREA_STATE_BYTES];				// Area visibility flags.
	[[= ks::reflect::Net{} ]] unsigned char			m_chAreaPortalBits[MAX_AREA_PORTAL_STATE_BYTES];// Area portal visibility flags.

// BEGIN PREDICTION DATA COMPACTION (these fields are together to allow for faster copying in prediction system)
	[[= ks::reflect::Net{} ]] float					m_flFOVRate;		// rate at which the FOV changes

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] int						m_iHideHUD;			// bitfields containing sections of the HUD to hide

	float					m_flOldFallVelocity;



	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] bool					m_bDrawViewmodel;
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] bool					m_bWearingSuit;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] bool					m_bPoisoned;
// END PREDICTION DATA COMPACTION

	bool					m_bInLanding;
	float					m_flLandingTime;

	// Base velocity that was passed in to server physics so 
	//  client can predict conveyors correctly.  Server zeroes it, so we need to store here, too.
	Vector					m_vecClientBaseVelocity;  
	CInterpolatedVar< QAngle >	m_iv_viewPunchAngle;
	CInterpolatedVar< QAngle >	m_iv_aimPunchAngle;
	CInterpolatedVar< QAngle >	m_iv_aimPunchAngleVel;

	// Autoaim
	bool					m_bAutoAimTarget;

	// 3d skybox
	sky3dparams_t			m_skybox3d;
	// audio environment
	audioparams_t			m_audio;

	float					m_fTBeamEndTime;

};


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
	~CEconItemDefinition() noexcept;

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
extern CGlobalVarsBase *gpGlobals;

// Purpose: Pool of all per-level strings. Allocates memory for strings,
//			consolodating duplicates. The memory is freed on behalf of clients
//			at level transition. Strings are of type string_t.


//-----------------------------------------------------------------------------
// String allocation
//-----------------------------------------------------------------------------
string_t AllocPooledString( const char *pszValue );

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

	~CGameString() noexcept;

	void Set( const char *pszString, bool bCopy = false );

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

void RecvProxy_RecomputeSprings( const CRecvProxyData *pData, void *pStruct, void *pOut );

enum rope_type
{
	ROPE_TYPE_DEFAULT = 0,
	ROPE_TYPE_DEFUSECABLES,
};

//-----------------------------------------------------------------------------
// Data specific to intro mode to control rendering.
//-----------------------------------------------------------------------------
struct IntroDataBlendPass_t
{
	int m_BlendMode;
	float m_Alpha; // in [0.0f,1.0f]  This needs to add up to 1.0 for all passes, unless you are fading out.
};

struct IntroData_t
{
	bool	m_bDrawPrimary;
	Vector	m_vecCameraView;
	QAngle	m_vecCameraViewAngles;
	float	m_playerViewFOV;
	std::vector< IntroDataBlendPass_t > m_Passes;

	// Fade overriding for the intro
	float	m_flCurrentFadeColor[4];
};

// This identifies the view for certain systems that are unique per view (e.g. pixel visibility)
// NOTE: This is identifying which logical part of the scene an entity is being redered in
// This is not identifying a particular render target necessarily.  This is mostly needed for entities that
// can be rendered more than once per frame (pixel vis queries need to be identified per-render call)
enum view_id_t
{
	VIEW_ILLEGAL = -2,
	VIEW_NONE = -1,
	VIEW_MAIN = 0,
	VIEW_3DSKY = 1,
	VIEW_MONITOR = 2,
	VIEW_REFLECTION = 3,
	VIEW_REFRACTION = 4,
	VIEW_INTRO_PLAYER = 5,
	VIEW_INTRO_CAMERA = 6,
	VIEW_SHADOW_DEPTH_TEXTURE = 7,
	VIEW_SSAO = 8,
	VIEW_ID_COUNT
};

//-----------------------------------------------------------------------------
// Purpose: Stored pitch drifting variables
//-----------------------------------------------------------------------------
class CPitchDrift
{
public:
	float		pitchvel;
	bool		nodrift;
	float		driftmove;
	double		laststop;
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
struct ViewCustomVisibility_t
{
	ViewCustomVisibility_t();

	void AddVisOrigin( const Vector& origin );

	void ForceVisOverride( VisOverrideData_t& visData )
	{
		m_VisData = visData;
	}

	void ForceViewLeaf ( int iViewLeaf )
	{
		m_iForceViewLeaf = iViewLeaf;
	}

	// Set to true if you want to use multiple origins for doing client side map vis culling
	// NOTE:  In generaly, you won't want to do this, and by default the 3d origin of the camera, as above,
	//  will be used as the origin for vis, too.
	int				m_nNumVisOrigins;
	// Array of origins
	Vector			m_rgVisOrigins[ MAX_VIS_LEAVES ];

	// The view data overrides for visibility calculations with area portals
	VisOverrideData_t m_VisData;

	// The starting leaf to determing which area to start in when performing area portal culling on the engine
	// Default behavior is to use the leaf the camera position is in.
	int				m_iForceViewLeaf;
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
struct WaterRenderInfo_t
{
	bool m_bCheapWater : 1;
	bool m_bReflect : 1;
	bool m_bRefract : 1;
	bool m_bReflectEntities : 1;
	bool m_bReflectOnlyMarkedEntities : 1;
	bool m_bDrawWaterSurface : 1;
	bool m_bOpaqueWater : 1;
	bool m_bPseudoTranslucentWater : 1;
	bool m_bReflect2DSkybox : 1;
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

//-----------------------------------------------------------------------------
// CEconItemSchema - Minimal schema manager
// Parses items_game.txt and provides item definition lookups
//-----------------------------------------------------------------------------
class CEconItemSchema
{
public:
	CEconItemSchema();
	~CEconItemSchema() noexcept;

	// Initialize the schema from items_game.txt
	bool BInit( const char *pszFilename );

	// Item definition lookups
	CEconItemDefinition *GetItemDefinition( uint16 nDefIndex ) const;
	CEconItemDefinition *GetItemDefinitionByName( const char *pszName ) const;
	CEconItemDefinition *GetItemDefinitionByMapIndex( int index ) const;

	// Iteration
	int GetItemDefinitionCount() const { return ( int )m_vecItems.size(); }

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

typedef CEconItemView CEconItemView;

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

/*
	NOTE!!!! Please try not to change the order. If you need to add something, please add it to the end.
	Anytime the order of the weaponID's change, we need to updated a bunch of tables in a couple DB's. Also,
	changing the order can invalidate saved queries and in general makes using the OGS stats difficult.
*/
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




//-----------------------------------------------------------------------------
// Purpose: Stores data about the Weapon Definitions passed to the client when
//			the client first connects to a server. 
//-----------------------------------------------------------------------------
class WeaponsResource
{
public:
	WeaponsResource( void );
	~WeaponsResource() noexcept;

	void Init( void );
	void Reset( void );

	// Sprite handling
	void LoadWeaponSprites( WEAPON_FILE_INFO_HANDLE hWeaponFileInfo );
	void LoadAllWeaponSprites( void );

	// Ammo Handling
	CHudTexture					*GetAmmoIconFromWeapon( int iAmmoId );
	const CCSWeaponInfo		*GetWeaponFromAmmo( int iAmmoId );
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

namespace TeamJoinFailedReason
{
	enum Type
	{
		CHANGED_TOO_OFTEN,
		BOTH_TEAMS_FULL,
		TERRORISTS_FULL,
		CTS_FULL,
		CANT_JOIN_SPECTATOR,
		HUMANS_CAN_ONLY_JOIN_TS,
		HUMANS_CAN_ONLY_JOIN_CTS,
		TOO_MANY_TS,
		TOO_MANY_CTS,
	};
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
inline constexpr auto NUM_HITBOX_FIRES = 10;

struct ClientModelRenderInfo_t : public ModelRenderInfo_t
{
	// Added space for lighting origin override. Just allocated space, need to set base pointer
	matrix3x4_t lightingOffset;

	// Added space for model to world matrix. Just allocated space, need to set base pointer
	matrix3x4_t modelToWorld;
};

struct RagdollInfo_t
{
	bool		m_bActive;
	float		m_flSaveTime;
	int			m_nNumBones;
	BoneVector		m_rgBonePos[MAXSTUDIOBONES];
	BoneQuaternion	m_rgBoneQuaternion[MAXSTUDIOBONES];
};

class CAttachmentData
{
public:
	matrix3x4_t	m_AttachmentToWorld;
	QAngle	m_angRotation;
	Vector	m_vOriginVelocity;
	int		m_nLastFramecount : 31;
	bool	m_bAnglesComputed : 1;
};

typedef unsigned int			ClientSideAnimationListHandle_t;
void RecvProxy_Sequence( const CRecvProxyData *pData, void *pStruct, void *pOut );
void ResizeAnimationLayerCallback( void *pStruct, int offsetToUtlVector, int len );


// named by the Proxy<> annotation below; defined in c_sceneentity.cpp
void RecvProxy_ForcedClientTime( const CRecvProxyData *pData, void *pStruct, void *pOut );

// Purpose: Defines the client-side representation of CBaseCombatCharacter.

inline constexpr auto BCC_DEFAULT_LOOK_TOWARDS_TOLERANCE = 0.9f;



void RecvProxy_Viewmodel( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_ViewmodelSequenceNum( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_Weapon( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_Owner( const CRecvProxyData *pData, void *pStruct, void *pOut );

inline constexpr auto VIEWMODEL_INDEX_BITS = 1;

void RecvProxy_EffectFlagsWeaponWorldmodel( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_WeaponWorldmodel( const CRecvProxyData *pData, void *pStruct, void *pOut );

void RecvProxy_WeaponWorldmodelCosmetics( const CRecvProxyData *pData, void *pStruct, void *pOut );


void SendProxy_IntAddOne( const SendProp *pProp, const void *pStruct, const void *pVarData, DVariant *pOut, int iElement, int objectID );
void RecvProxy_IntSubOne( const CRecvProxyData *pData, void *pStruct, void *pOut );

// DT_BaseCombatWeapon receives m_iState through this; it is defined in the client half of
// basecombatweapon_shared.cpp.
void RecvProxy_State( const CRecvProxyData *pData, void *pStruct, void *pOut );

// Put this in your derived class definition to declare it's activity table
// UNDONE: Cascade these?
#define DECLARE_ACTTABLE()		static acttable_t m_acttable[];\
	acttable_t *ActivityList( void );\
	int ActivityListCount( void );

// You also need to include the activity table itself in your class' implementation:
// e.g.
//	acttable_t	CWeaponStunstick::m_acttable[] = 
//	{
//		{ ACT_MELEE_ATTACK1, ACT_MELEE_ATTACK_SWING, true },
//	};
//
// The stunstick overrides the ACT_MELEE_ATTACK1 activity, replacing it with ACT_MELEE_ATTACK_SWING.
// This animation is required for this weapon's operation.
//

// Put this after your derived class' definition to implement the accessors for the
// activity table.
// UNDONE: Cascade these?
#define IMPLEMENT_ACTTABLE(className) \
	acttable_t *className::ActivityList( void ) { return m_acttable; } \
	int className::ActivityListCount( void ) { return std::size( m_acttable ); } \

typedef struct
{
	int			baseAct;
	int			weaponAct;
	bool		required;
} acttable_t;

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

// Only care about this stuff in game/client .dlls

class CPlayerState : public CEmbeddedNetworkVar
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CPlayerState();
private:
	[[= ks::reflect::NetTable{ .name = "DT_PlayerState", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS_NOBASE( CPlayerState );
	
	// This virtual method is necessary to generate a vtable in all cases
	// (DECLARE_PREDICTABLE will generate a vtable also)!
	~CPlayerState() {}

	// true if the player is dead
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]]
	                             [[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > deadflag{ this };	
	// Viewing angle (player only)
	QAngle		v_angle;		
	
// The client .dll only cares about deadflag
//  the game and engine .dlls need to worry about the rest of this data

// NOTE:  Only care about this stuff in game/client dlls
// Put at end in case it has any effect on size of structure

	DECLARE_PREDICTABLE();
};

// Replaces BEGIN_PREDICTION_DATA / END_PREDICTION_DATA. m_PredMap is public -- DECLARE_PREDICTABLE
// opens with `public:` -- so unlike the datamap it can be named directly. BaseClass resolves here
// because the initialiser of a static data member is in its class's scope, which is how the macro
// this replaces spelled it too.

// Emits a RecvTable for an annotated client class, from the same Net annotation the send
// emitter reads. Derives the arguments and calls the existing RecvPropXXX factories, so
// byte-identity reduces to argument derivation.
//
// RecvProp carries no bit count, range or networkvar flags -- the receive side takes those
// from the matching send prop -- so the annotation is read for its name override and flags
// only, and a client member needs no bits stated.

namespace ksr::recv
{
using namespace ::ks::reflect;

// The receive half of a string-named sub-table prop. A SubTable<>'s Table argument is `auto`,
// so the send side names &DT_X::g_SendTable and this side &DT_X::g_RecvTable; each emitter takes
// only the annotations carrying its own pointer type.
consteval std::vector<std::meta::info> recv_sub_tables( std::meta::info cls, bool at_head )
{
	std::vector<std::meta::info> out;
	for ( auto t : sub_tables( cls, at_head ) )
		if ( std::meta::remove_cv( std::meta::type_of( std::meta::template_arguments_of( t )[1] ) )
		     == ^^RecvTable * )
			out.push_back( t );
	return out;
}

enum class PropKind
{
	Int, Float, Time, Vector, VectorXY, Bool, EHandle, String,
	Table,       // RecvPropDataTable
	Array,       // RecvPropArray3, which takes its element prop by value
	ArrayInner,  // InternalRecvPropArray, whose element prop is a sibling in the table
	UtlVector,   // RecvPropUtlVector, which also takes its element prop by value
};

// Everything a RecvProp factory needs, as plain data. The table is described at compile time and
// make_prop turns one description into one engine prop at load time; RecvProp itself cannot be the
// compile-time artifact, because a reflection constant cannot hold a non-structural type.
struct PropDesc
{
	const char *name  = nullptr;
	PropKind    kind  = PropKind::Int;
	int         offset = 0;
	int         size   = 0;
	int         flags  = 0;
	int         elements = 1;
	int         stride   = 0;
	RecvVarProxyFn proxy = nullptr;   // from a Proxy<F> annotation

	// Table. Reached through a thunk because the three ways to name one differ in kind: a base
	// class's m_pClassRecvTable is read at load time, an embedded class's is &table<T>(), and a
	// SubTable<> annotation carries the pointer as a constant.
	RecvTable *(*subtable)() = nullptr;
	DataTableRecvVarProxyFn tableProxy = nullptr;

	ArrayLengthRecvProxyFn lenProxy = nullptr;   // ArrayInner
	WireVecOps             vec;                  // UtlVector
	int                    max      = 0;         // UtlVector: nMaxElements

	// Array and UtlVector take their element prop by value, so the element is one more descriptor
	// in the same array and this is its index; `nested` keeps it out of the table's own props.
	int  elem   = -1;
	bool nested = false;
};

// A prop that receives a sub-table. Unlike SendPropDataTable, the recv factory's default proxy
// carries no extra flag, so naming DataTableRecvProxy_StaticDataTable explicitly is the same as
// omitting it.
constexpr PropDesc table_prop( const char *name, int offset, int flags,
                               RecvTable *(*get)(), DataTableRecvVarProxyFn proxy )
{
	PropDesc d;
	d.kind       = PropKind::Table;
	d.name       = name;
	d.offset     = offset;
	d.flags      = flags;
	d.subtable   = get;
	d.tableProxy = proxy;
	return d;
}

template <std::meta::info St>
consteval PropDesc sub_table_prop()
{
	constexpr auto sa = std::define_static_array( std::meta::template_arguments_of( St ) );
	constexpr RecvTable *pTable = std::meta::extract<RecvTable *>( sa[1] );
	return table_prop( intern( std::meta::extract<name_t>( sa[0] ) ), 0, 0,
	                   +[]() -> RecvTable * { return pTable; },
	                   extract_fn<DataTableRecvVarProxyFn>( sa[2] ) );
}

consteval PropKind kind_of_tag( fieldtype_t tag, std::meta::info payload, std::meta::info where )
{
	switch ( tag )
	{
	case FIELD_FLOAT:            return PropKind::Float;
	case FIELD_TIME:             return PropKind::Time;
	case FIELD_BOOLEAN:          return PropKind::Bool;
	case FIELD_EHANDLE:          return PropKind::EHandle;
	case FIELD_EMBEDDED:         return PropKind::Table;
	// RecvPropQAngles is a #define for RecvPropVector, so both land here.
	case FIELD_VECTOR:
	case FIELD_POSITION_VECTOR:  return PropKind::Vector;
	case FIELD_INTEGER:
	case FIELD_SHORT:
	case FIELD_CHARACTER:
	case FIELD_INTEGER64:
	case FIELD_COLOR32:
	case FIELD_MODELINDEX:
	case FIELD_TICK:             return PropKind::Int;
	default:
		throw std::meta::exception( "no recv-prop kind for this field tag", where );
	}
}

consteval PropKind element_kind_of( std::meta::info m )
{
	// The encoding overrides the element type as well: CTimeline receives its int array
	// m_nValueCounts with RecvPropFloat, one element at a time.
	if ( get<Net>( m ).enc == WireEnc::Float ) return PropKind::Float;
	if ( get<Net>( m ).enc == WireEnc::Int ) return PropKind::Int;
	if ( get<Net>( m ).enc == WireEnc::String ) return PropKind::String;
	const std::meta::info elem = std::meta::remove_extent( unwrap( std::meta::type_of( m ) ) );
	return kind_of_tag( tag_of_type( elem ), elem, m );
}

consteval PropKind kind_of_member( std::meta::info m, const Net &n )
{
	const std::meta::info t = std::meta::type_of( m );

	if ( n.index >= 0 )
	{
		if ( n.enc == WireEnc::Int ) return PropKind::Int;
		if ( n.enc == WireEnc::Float ) return PropKind::Float;
		// A real array's element follows the element's own type -- m_uchFrontColor[i] is one byte,
		// PropKind::Int, not a float lane. A Vector or QAngle component is not addressable as a real C
		// array, and the receive side has no angle kind, so that case is simply PropKind::Float.
		if ( is_array_member( t ) ) return element_kind_of( m );
		return PropKind::Float;
	}
	if ( is_string_member( t ) ) return PropKind::String;
	// One element of an array member is a scalar prop of the element type.
	if ( n.elem >= 0 && is_array_member( t ) ) return element_kind_of( m );
	if ( is_array_member( t ) )  return PropKind::Array;
	// WireEnc::Int does matter: DT_AnimTimeMustBeFirst receives the float m_flAnimTime with RecvPropInt,
	// and a float prop would decode a different type off the wire. And the reverse, WireEnc::Float.
	if ( n.enc == WireEnc::Int ) return PropKind::Int;
	if ( n.enc == WireEnc::Float ) return PropKind::Float;
	if ( n.enc == WireEnc::VectorXY ) return PropKind::VectorXY;
	return kind_of_tag( tag_of( m ), unwrap( t ), m );
}

// A shared class carries one Net annotation for both directions, and the send side fills in the
// wire encoding. Those flags describe how a value is packed, which is the sender's business: the
// legacy RecvProp for such a member passes no flags at all, so applying them here made every
// DT_EnvWindShared int come out 0x1 against a legacy 0x0. Flags about receive-side behaviour
// (SPROP_PROXY_ALWAYS_YES, SPROP_CHANGES_OFTEN, ...) are kept.
constexpr int SEND_ONLY_FLAGS =
	SPROP_UNSIGNED | SPROP_COORD | SPROP_NOSCALE | SPROP_ROUNDDOWN | SPROP_ROUNDUP |
	SPROP_NORMAL | SPROP_COORD_MP | SPROP_COORD_MP_LOWPRECISION | SPROP_COORD_MP_INTEGRAL |
	SPROP_CELL_COORD | SPROP_CELL_COORD_LOWPRECISION | SPROP_CELL_COORD_INTEGRAL | SPROP_VARINT |
	// A send-side ordering hint: 53 legacy send props set it and no recv prop does.
	SPROP_CHANGES_OFTEN;

// One entry from a member reflection plus explicit wire parameters, for a From<> entry whose
// offset is relative to the receiving class rather than the declaring one.
// One component of a Vector or QAngle, as RECVINFO( m_vecViewOffset[0] ) spells it. The recv
// compare is keyed by name, so unlike the send side the order these are emitted in does not matter.
consteval const char *indexed_name( std::meta::info m, Net n )
{
	const std::string_view id = n.wire.empty() ? std::meta::identifier_of( m )
	                                           : std::string_view( n.wire.data );
	return indexed_wire_name( m, id, n.index );
}

consteval int component_size( std::meta::info t )
{
	// A real array's stride is its own element size; a Vector or QAngle has no C array to ask, so
	// it is always three float-sized components.
	if ( is_array_member( t ) ) return (int)array_element_size( t );
	return (int)( std::meta::size_of( unwrap( t ) ) / 3 );
}

template <std::meta::info M>
consteval PropDesc desc_from( Net n, int offset, RecvVarProxyFn proxy )
{
	const std::meta::info t = std::meta::type_of( M );

	PropDesc d;
	d.kind   = kind_of_member( M, n );
	d.name   = n.index >= 0 ? indexed_name( M, n )
	         : n.wire.empty() ? intern( std::meta::identifier_of( M ) ) : intern( n.wire );
	d.offset = n.index >= 0 ? offset + n.index * component_size( t ) : offset;
	d.flags  = n.flags & ~SEND_ONLY_FLAGS;
	d.proxy  = proxy;
	if ( n.index >= 0 )
	{
		d.size = component_size( t );
	}
	// An inherited member can be an array or a string as easily as a scalar, and its extent is
	// read from the member either way. Leaving these unset is what forced From<> to refuse them.
	else if ( d.kind == PropKind::Array || d.kind == PropKind::String )
	{
		d.elements = static_cast<int>( array_extent_of( t ) );
		d.stride   = static_cast<int>( array_element_size( t ) );
		d.size     = d.kind == PropKind::String ? d.elements : d.stride;
	}
	else
	{
		// An element prop is sized by the element, not by the whole array.
		d.size = static_cast<int>( n.elem >= 0 ? array_element_size( t )
		                                       : ks::reflect::wire_size_of( t ) );
	}
	return d;
}

template <std::meta::info M, std::size_t Base = 0>
consteval PropDesc desc_of()
{
	const std::meta::info t = std::meta::type_of( M );
	constexpr Net n = get<Net>( M );

	PropDesc d;
	d.kind   = kind_of_member( M, n );
	d.name   = n.index >= 0 ? indexed_name( M, n ) : external_name<Net>( M );
	d.offset = static_cast<int>( Base + byte_offset_of( M ) );
	d.flags  = n.flags & ~SEND_ONLY_FLAGS;
	if constexpr ( has_proxy( M, WireSide::Recv ) )
		d.proxy = std::meta::extract<RecvVarProxyFn>( proxy_arg_of( M, WireSide::Recv ) );

	if ( d.kind == PropKind::Array || d.kind == PropKind::String )
	{
		d.elements = static_cast<int>( array_extent_of( t ) );
		d.stride   = static_cast<int>( array_element_size( t ) );
		d.size     = d.kind == PropKind::String ? d.elements : d.stride;
	}
	else
	{
		d.size = static_cast<int>( ks::reflect::wire_size_of( t ) );
		if ( n.index >= 0 ) d.size = component_size( t );
	}
	return d;
}

// One description to one engine prop. `all` resolves the element of an Array or a UtlVector,
// which is a descriptor in the same array rather than something owned.
RecvProp make_prop( const PropDesc &d, std::span<const PropDesc> all );

// One CUtlVector prop. Everything consteval happens in the template arguments: an ordinary call
// to a consteval function from the table lambda escalates the whole lambda to an immediate
// function (P2564) and the table then fails to build.
// One Send/RecvPropArray2 pair. Template arguments again, for the P2564 reason above.
template <name_t ElemName, name_t ArrayName, int Count, int Stride, int Size,
          Net N, auto ElemFn, auto LenFn>
constexpr void push_bare_array( std::vector<PropDesc> &out )
{
	constexpr const char *en = intern( ElemName );
	constexpr const char *an = intern( ArrayName );
	// The element prop is a prop of the table itself; the array prop follows it.
	PropDesc d;
	d.name  = en;
	d.kind  = N.enc == WireEnc::Float ? PropKind::Float : PropKind::Int;
	d.offset = 0;
	d.size  = Size;
	d.flags = N.flags & ~SEND_ONLY_FLAGS;
	d.proxy = ElemFn;
	out.push_back( d );

	PropDesc a;
	a.kind     = PropKind::ArrayInner;
	a.name     = an;
	a.elements = Count;
	a.stride   = Stride;
	a.lenProxy = LenFn;
	out.push_back( a );
}

template <class C, name_t Member, int Max, auto Table, auto Fn>
constexpr void push_utl_vec( std::vector<PropDesc> &out )
{
	constexpr auto ref = require_member( ^^C, Member );
	constexpr const char *nm = intern( Member );
	constexpr int off = (int)ref.offset;
	using Vec = typename [: std::meta::type_of( ref.member ) :];
	using WV  = WireVec<Vec>;
	// The element prop is unnamed and at offset 0 either way; a null Table means the elements are
	// scalars, whose kind comes from the vector's element type (DT_SceneEntity holds EHANDLEs).
	if constexpr ( Table == nullptr )
	{
		constexpr std::meta::info et = ^^typename WV::elem_type;
		constexpr PropKind ek = kind_of_tag( tag_of_type( et ), et, ^^C );
		PropDesc ed;
		ed.kind   = ek;
		ed.nested = true;
		out.push_back( ed );
	}
	else
	{
		PropDesc ed;
		ed.kind     = PropKind::Table;
		ed.subtable = +[]() -> RecvTable * { return Table; };
		ed.nested   = true;
		out.push_back( ed );
	}

	PropDesc d;
	d.kind     = PropKind::UtlVector;
	d.name     = nm;
	d.offset   = off;
	d.size     = (int)sizeof( typename WV::elem_type );
	d.vec      = WV::ops();
	if ( Fn != nullptr )
		d.vec.resize = (ResizeUtlVectorFn)Fn;
	d.max      = Max;
	d.elem     = (int)out.size() - 1;
	out.push_back( d );
}

template <class C> RecvTable &table();

// One member's contribution to a table. Both generators had their own copy of this and the send
// side's copies had already drifted apart, so this is shared deliberately.
template <std::meta::info M, std::size_t Base = 0>
constexpr void push_member_prop( std::vector<PropDesc> &out )
{
	if constexpr ( !indexed_nets<M>( WireSide::Recv ).empty() )
	{
		template for ( constexpr auto n : std::define_static_array( indexed_nets<M>( WireSide::Recv ) ) )
		{
			PropDesc e = desc_of<M, Base>();
			e.name   = indexed_name( M, n );
			e.offset = (int)( Base + byte_offset_of( M ) ) + n.index * component_size(
			    std::meta::type_of( M ) );
			e.size   = component_size( std::meta::type_of( M ) );
			out.push_back( e );
		}
		return;
	}
	constexpr PropDesc d = desc_of<M, Base>();
	if constexpr ( d.kind == PropKind::Table )
	{
		using Sub = typename [: embedded_class_of( std::meta::type_of( M ) ) :];
		out.push_back( table_prop( d.name, d.offset, d.flags,
		                           +[]() -> RecvTable * { return &table<Sub>(); }, nullptr ) );
	}
	else if constexpr ( d.kind == PropKind::Array && get<Net>( M ).varlen )
	{
		// RecvPropArray == RecvPropVariableLengthArray: the element template is a real prop of the
		// table. Unlike the send side it is named "m_arr[0]", which is what RECVINFO( m_arr[0] )
		// stringifies to; the engine skips it anyway via IsInsideArray().
		constexpr PropDesc elem = [] {
			PropDesc e = desc_of<M, Base>();
			e.kind = element_kind_of( M );
			e.size = e.stride;
			e.name = indexed_name( M, Net{ .index = 0 } );
			return e;
		}();
		out.push_back( elem );

		PropDesc a = d;
		a.kind     = PropKind::ArrayInner;
		a.offset   = 0;   // InternalRecvPropArray takes no offset
		a.lenProxy = nullptr;
		out.push_back( a );
	}
	else if constexpr ( d.kind == PropKind::Array )
	{
		constexpr PropDesc elem = [] {
			PropDesc e = desc_of<M, Base>();
			e.kind = element_kind_of( M );
			e.size = e.stride;
			return e;
		}();
		PropDesc a = d;
		a.elem = (int)out.size();
		PropDesc e = elem;
		e.nested = true;
		out.push_back( e );
		out.push_back( a );
	}
	else
	{
		out.push_back( d );
	}
}

// One table's descriptions become the engine's props, in order. A nested descriptor is the input
// to the prop that owns it, never a prop of the table itself.
inline std::vector<RecvProp> materialize( std::span<const PropDesc> all )
{
	std::vector<RecvProp> out;
	out.reserve( all.size() );
	for ( const PropDesc &d : all )
		if ( !d.nested ) out.push_back( make_prop( d, all ) );
	return out;
}

// A base's table pointer is private in some classes, which is why the legacy macro only reaches it
// as a friend. Reflection with unchecked access reaches it without naming it, and handing out a
// thunk keeps that out of the caller.
template <class C>
RecvTable *base_recv_table()
{
	constexpr std::meta::info m =
	    static_member_of( base_with_static_member( ^^C, "m_pClassRecvTable" ), "m_pClassRecvTable" );
	return [: m :];
}

// Every table's description, computed entirely at compile time. A class may receive several: the
// primary table is the NetTable annotation no member singles out, and every member that names
// another table belongs to that one instead. Only a primary table carries the base, the
// string-named sub-tables and the props with no member behind them.
//
// One builder serves both primary and named tables, so they cannot drift apart.
template <class C, name_t Table = name_t{}, bool Primary = false>
consteval std::vector<PropDesc> build_desc()
{
	std::vector<PropDesc> out;

	// The base is taken from bases_of, and its table pointer through reflection: DECLARE_CLIENTCLASS
	// leaves m_pClassRecvTable private in some classes.
	if constexpr ( Primary && primary_net_table<C>().base )
		out.push_back( table_prop( intern( std::string_view( "baseclass" ) ), 0, 0,
		                           &base_recv_table<C>, DataTableRecvProxy_StaticDataTable ) );

	// Sub-table props named by a wire string rather than by a member, at the head of the table.
	if constexpr ( Primary )
		template for ( constexpr auto st : std::define_static_array( recv_sub_tables( ^^C, true ) ) )
			out.push_back( sub_table_prop<st>() );

	// Send/RecvPropArray2 pairs, which have no member behind them.
	template for ( constexpr auto ba : std::define_static_array( bare_arrays( ^^C ) ) )
	{
		constexpr auto aa = std::define_static_array( std::meta::template_arguments_of( ba ) );
		push_bare_array<([: aa[0] :]), ([: aa[1] :]), ([: aa[2] :]), ([: aa[3] :]),
		                ([: aa[4] :]), ([: aa[5] :]), ([: aa[6] :]), ([: aa[7] :])>( out );
	}

	// CUtlVector props.
	template for ( constexpr auto uv : std::define_static_array( utl_vecs( ^^C, Table ) ) )
	{
		constexpr auto ua = std::define_static_array( std::meta::template_arguments_of( uv ) );
		push_utl_vec<C, ([: ua[0] :]), ([: ua[1] :]), ([: ua[2] :]), ([: ua[3] :])>( out );
	}

	// Props named by a bare wire string with no member behind them.
	if constexpr ( Primary )
		template for ( constexpr auto bp : std::define_static_array( bare_props( ^^C ) ) )
		{
			constexpr auto ba = std::define_static_array( std::meta::template_arguments_of( bp ) );
			constexpr Net  bn = std::meta::extract<Net>( ba[1] );
			PropDesc d;
			d.name   = intern( std::meta::extract<name_t>( ba[0] ) );
			d.kind   = bn.enc == WireEnc::Int ? PropKind::Int : PropKind::Float;
			d.offset = 0;
			d.size   = kSizeofIgnore;
			d.flags  = bn.flags & ~SEND_ONLY_FLAGS;
			d.proxy  = extract_fn<RecvVarProxyFn>( ba[2] );
			out.push_back( d );
		}

	// Only the members that do not single out another of the class's tables.
	template for ( constexpr auto m : std::define_static_array( members_in<Table, C>( WireSide::Recv ) ) )
		push_member_prop<m, flattened_offset( ^^C, m )>( out );

	if constexpr ( Primary )
		template for ( constexpr auto st : std::define_static_array( recv_sub_tables( ^^C, false ) ) )
			out.push_back( sub_table_prop<st>() );

	// Members declared in a base that this table receives itself. Order is not observable here --
	// the decoder resolves by name -- so these are simply appended.
	template for ( constexpr auto ann : std::define_static_array( from_annotations_in( ^^C, Table, WireSide::Recv ) ) )
	{
		constexpr FromEntry fe = from_entry( ann );
		// A dotted path is the prop's wire name, as SENDINFO/RECVINFO stringify it.
		constexpr auto ref  = require_member( ^^C, fe.name );
		// A bracketed path resolved to one element; the Net has to say so, because the kind
		// and the size are the element's, not the array's.
		constexpr Net  n    = with_elem( wire_from_path( fe.net, fe.name ), ref.elem );
		constexpr PropDesc d = desc_from<ref.member>( n, static_cast<int>( ref.offset ),
		                                              extract_fn<RecvVarProxyFn>( fe.proxy ) );
		if constexpr ( fe.table != std::meta::info{} )
		{
			// FromTable<>: use the named table rather than regenerating one.
			static_assert( d.kind == PropKind::Table, "FromTable<> on a non-embedded member" );
			constexpr RecvTable *pTable = std::meta::extract<RecvTable *>( fe.table );
			out.push_back( table_prop( d.name, d.offset, d.flags,
			                           +[]() -> RecvTable * { return pTable; }, nullptr ) );
		}
		else if constexpr ( d.kind == PropKind::Table )
		{
			// The embedded type must be migrated; an empty table is the one outcome worth refusing.
			constexpr std::meta::info sub = embedded_class_of( std::meta::type_of( ref.member ) );
			static_assert( has<NetTable>( sub ),
			    "embedded member is neither migrated nor given its legacy sub-table" );
			out.push_back( table_prop( d.name, d.offset, d.flags,
			                           +[]() -> RecvTable * { return &table<typename [: sub :]>(); },
			                           nullptr ) );
		}
		else if constexpr ( d.kind == PropKind::Array )
		{
			constexpr PropDesc elem = [&fe] {
				PropDesc e = desc_from<ref.member>( n, static_cast<int>( ref.offset ),
				                                    extract_fn<RecvVarProxyFn>( fe.proxy ) );
				e.kind = element_kind_of( ref.member );
				e.size = e.stride;
				return e;
			}();
			PropDesc a = d;
			a.elem = (int)out.size();
			PropDesc e = elem;
			e.nested = true;
			out.push_back( e );
			out.push_back( a );
		}
		else
		{
			out.push_back( d );
		}
	}
	return out;
}

template <class C>
inline constexpr std::span<const PropDesc> table_desc =
    std::define_static_array( build_desc<C, name_t{}, true>() );

template <class C, name_t Table = name_t{}>
inline constexpr std::span<const PropDesc> table_desc_in =
    std::define_static_array( build_desc<C, Table>() );

template <class C>
std::vector<RecvProp> &table_props()
{
	static std::vector<RecvProp> props = materialize( table_desc<C> );
	return props;
}

template <class C, name_t Table = name_t{}>
std::vector<RecvProp> &table_props_in()
{
	static std::vector<RecvProp> props = materialize( table_desc_in<C, Table> );
	return props;
}

template <class C, name_t Table>
RecvTable &table_in()
{
	static RecvTable t = [] {
		auto &p = table_props_in<C, Table>();
		return RecvTable( p.data(), static_cast<int>( p.size() ), intern( Table ) );
	}();
	return t;
}

template <class C>
RecvTable &table()
{
	static RecvTable t = [] {
		auto &p = table_props<C>();
		return RecvTable( p.data(), static_cast<int>( p.size() ), table_name<C>() );
	}();
	return t;
}

} // namespace ksr::recv

inline constexpr auto ST_EPS = 0.001;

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

	void Set( float minInterval, float maxInterval );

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

class CCommandContext
{
public:
	bool			needsprocessing;

	CUserCmd		cmd;
	int				command_number;
};

enum PlayerRenderMode_t
{
	PLAYER_RENDER_NONE = 0,
	PLAYER_RENDER_FIRSTPERSON,
	PLAYER_RENDER_THIRDPERSON,
};

//-----------------------------------------------------------------------------
// Purpose: Base Player class
//-----------------------------------------------------------------------------
// named by the From<> annotations below, so they cannot be class statics
void RecvProxy_LocalVelocityX( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_LocalVelocityY( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_LocalVelocityZ( const CRecvProxyData *pData, void *pStruct, void *pOut );

// Purpose: Client side CTeam class


// named by the BareArray<> annotation below; both live in c_team.cpp
void RecvProxy_PlayerList( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxyArrayLength_PlayerArray( void *pStruct, int objectID, int currentArrayLength );

namespace DefuserAllocation
{
	enum Type
	{
		None = 0,
		Random = 1,
		All = 2,
	};
};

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

template< typename Type >
class CDiscontinuousInterpolatedVar : public CInterpolatedVar<Type>
{
public:
	explicit CDiscontinuousInterpolatedVar( const char *pDebugName = nullptr )
		: CInterpolatedVar<Type>(pDebugName)
	{

	}

	// Returns 1 if the value will always be the same if currentTime is always increasing.
	int Interpolate( float currentTime )
	{
		int iRetVal = CInterpolatedVar<Type>::Interpolate(currentTime);
		if( m_Discontinuities.empty() )
		{
			return iRetVal;
		}

		ClearOldDiscontinuities();

		float fInterpolatedTime = currentTime - this->m_InterpolationAmount;

		for( int i = std::ssize( m_Discontinuities ); --i >= 0; )
		{
			if( m_Discontinuities[i].fBeforeTime < fInterpolatedTime )
			{
				break;
			}

			TransformValue( m_Discontinuities[i].matTransform, *(this->m_pValue) );
			iRetVal = 0;
		}

		return iRetVal;
	}

	void Reset( float flCurrentTime )
	{
		CInterpolatedVar<Type>::Reset(flCurrentTime);
		ClearOldDiscontinuities();
	}

	//transforms all history prior to fDiscontinuityTime by matTransform (with the assumption that newer entries are in the new space)
	//base interpolation is applied in the new space, with the inverse of matTransform applied to values interpolated to a time prior to fDiscontinuityTime
	void InsertDiscontinuity( const matrix3x4_t &matTransform, float fDiscontinuityTime )
	{
		ClearOldDiscontinuities();

		TransformBefore( matTransform, fDiscontinuityTime );

		int iInsertAfter;
		for( iInsertAfter = m_Discontinuities.Count(); --iInsertAfter >= 0; )
		{
			if( m_Discontinuities[iInsertAfter].fBeforeTime <= fDiscontinuityTime )
				break;
		}
		if( iInsertAfter < 0 )
		{
			iInsertAfter = m_Discontinuities.AddToTail();
		}
		else
		{
			iInsertAfter = m_Discontinuities.InsertAfter( iInsertAfter );
		}

		MatrixInvert( matTransform, m_Discontinuities[iInsertAfter].matTransform );
		m_Discontinuities[iInsertAfter].fBeforeTime = fDiscontinuityTime;
	}

	bool RemoveDiscontinuity( float fDiscontinuityTime, const matrix3x4_t *pFailureTransform = nullptr )
	{
		//assume the general case for this is rolling back in time for prediction
		for( int i = m_Discontinuities.Count(); --i >= 0; )
		{
			if( m_Discontinuities[i].fBeforeTime == fDiscontinuityTime )
			{
				TransformBefore( m_Discontinuities[i].matTransform, fDiscontinuityTime );
				m_Discontinuities.Remove( i );
				return true;
			}
		}

		if( pFailureTransform )
		{
			TransformBefore( *pFailureTransform, fDiscontinuityTime );
		}
		return false;
	}

	float GetInterpolationAmount( void ) { return this->m_InterpolationAmount; }
	float GetInterpolatedTime( float fCurTime ) //What's the timestamp on the value we'll use.
	{
		float fTargetTime = fCurTime - this->m_InterpolationAmount;
		float fOldestEntryTime = this->GetOldestEntry();
		fOldestEntryTime = std::min( fOldestEntryTime, fCurTime ); //pull entries in the future to now
		return std::max( fTargetTime, fOldestEntryTime );
	}

	bool HasDiscontinuityForTime( float fCurTime )
	{
		if( m_Discontinuities.Count() == 0 )
			return false;

		float fTargetTime = GetInterpolatedTime( fCurTime );

		return ( fTargetTime < m_Discontinuities[m_Discontinuities.Count()-1].fBeforeTime );
	}

	bool GetDiscontinuityTransform( float fCurTime, matrix3x4_t &matOut )
	{		
		if( m_Discontinuities.empty() )
			return false;

		float fTargetTime = GetInterpolatedTime( fCurTime );

		if( fTargetTime >= m_Discontinuities[std::ssize( m_Discontinuities )-1].fBeforeTime )
			return false;

		//common case is exactly 0 or 1 transforms. 0's handled above. Do a copy of the first transform now and skip it in the iterator below
		matOut = m_Discontinuities[std::ssize( m_Discontinuities ) - 1].matTransform;

		matrix3x4_t matTemp;
		matrix3x4_t *pSwapMatrices[2] = { &matOut, &matTemp };
		int iSwapRead = 0; //which of the swap indices has the newest value
		for( int i = std::ssize( m_Discontinuities ) - 1; --i >= 0; )
		{
			if( m_Discontinuities[i].fBeforeTime < fTargetTime )
			{
				break;
			}

			ConcatTransforms( m_Discontinuities[i].matTransform, *pSwapMatrices[iSwapRead], *pSwapMatrices[1 - iSwapRead] );
			iSwapRead = 1 - iSwapRead;
		}

		if( iSwapRead == 1 ) //matTemp has the most recent value one final copy necessary to output matrix
			matOut = matTemp;

		return true;			
	}

protected:
	struct Discontinuity_t
	{
		matrix3x4_t matTransform; //from current space to previous space
		float fBeforeTime;
	};

	void ClearOldDiscontinuities( void )
	{
		if( m_Discontinuities.empty() )
			return;

		float fOldestEntry = this->GetOldestEntry();
		while( fOldestEntry >= m_Discontinuities[0].fBeforeTime )
		{
			m_Discontinuities.erase( m_Discontinuities.begin() + 0 );
			if( m_Discontinuities.empty() )
				break;
		}
	}

	void TransformBefore( const matrix3x4_t &matTransform, float fDiscontinuityTime )
	{
		int iHead = this->GetHead();
		if( !this->IsValidIndex( iHead ) )
			return;

		float fTime;
		Type *pCurrent;
		int iCurrent;

		iCurrent = iHead;

		while( (pCurrent = this->GetHistoryValue( iCurrent, fTime )) != nullptr )
		{

			if( fTime < fDiscontinuityTime )
				TransformValue( matTransform, *pCurrent );

			iCurrent = this->GetNext( iCurrent );
			if( iCurrent == iHead )
				break;
		}
	}

	static void TransformValue( const matrix3x4_t &matTransform, Type &Value );

	std::vector< Discontinuity_t > m_Discontinuities;	
};

template<>
inline void CDiscontinuousInterpolatedVar<Vector>::TransformValue( const matrix3x4_t &matTransform, Vector &Value )
{
	Vector vTemp = Value;
	VectorTransform( vTemp, matTransform, Value );
}

template<>
inline void CDiscontinuousInterpolatedVar<QAngle>::TransformValue( const matrix3x4_t &matTransform, QAngle &Value )
{
	Value = TransformAnglesToWorldSpace( Value, matTransform );
}


// UNDONE: Remove and make dynamic?
inline constexpr auto RAGDOLL_MAX_ELEMENTS = 24;

struct ragdollelement_t
{
	Vector				originParentSpace;
	IPhysicsObject		*pObject;		// all valid elements have an object
	IPhysicsConstraint	*pConstraint;	// all valid elements have a constraint (except the root)
	int					parentIndex;
};

struct ragdoll_t
{
	int						listCount;
	bool					allowStretch;
	bool					unused;
	IPhysicsConstraintGroup *pGroup;
	// store these in separate arrays for save/load
	ragdollelement_t 	list[RAGDOLL_MAX_ELEMENTS];
	int					boneIndex[RAGDOLL_MAX_ELEMENTS];
	ragdollanimatedfriction_t animfriction;
};

// A root class has no base helper: the global GetScriptInstanceHelper_ScriptNoBase_t is not
// redeclared, which a module could not do.

#define DEFINE_SCRIPT_CONSTRUCTOR()															ScriptAddConstructorToClassDesc( pDesc, _className );
#define DEFINE_SCRIPT_INSTANCE_HELPER( className, p )										template <> IScriptInstanceHelper *GetScriptInstanceHelperOverride< className >( IScriptInstanceHelper * ) { return p; }
								
template <typename T> ScriptClassDesc_t *GetScriptDesc(T *);


namespace DT_BCCLocalPlayerExclusive { extern RecvTable g_RecvTable; }
namespace DT_BCCNonLocalPlayerExclusive { extern RecvTable g_RecvTable; }


#undef CBaseCombatWeapon
#undef CBaseWeaponWorldModel

namespace DT_LocalWeaponData { extern RecvTable g_RecvTable; }
namespace DT_LocalActiveWeaponData { extern RecvTable g_RecvTable; }

// DT_BaseEntity names DT_AnimTimeMustBeFirst as a sub-table prop; the global is defined by
// IMPLEMENT_REFLECT_TABLE_IN in baseentity.cpp.
namespace DT_AnimTimeMustBeFirst { extern RecvTable g_RecvTable; }

namespace DT_ServerAnimationData { extern RecvTable g_RecvTable; }

// For shared code.

namespace DT_OverlayVars { extern RecvTable g_RecvTable; }

namespace DT_Animationlayer { extern RecvTable g_RecvTable; }

// DT_LocalPlayerExclusive is named as the "localdata" prop of DT_BasePlayer, so the table has to be
// visible where the annotation sits.
namespace DT_LocalPlayerExclusive { extern RecvTable g_RecvTable; }