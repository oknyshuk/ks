// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation
// Copyright (c) Valve Corporation

// The entity core: C_BaseEntity and the classes its member signatures reach, which reach it back.
// They form one cycle of mutual references, so they share a partition.

module;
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
#include "networkvar.h"
#include "vphysics/player_controller.h"
#include "posedebugger.h"
#include "soundinfo.h"
#include "reflect_annotations.h"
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
#include "viewangleanim.h"
#include "engine/IEngineTrace.h"
#include "engine/IStaticPropMgr.h"
#include "engine/ivdebugoverlay.h"
#include "iclientnetworkable.h"
#include "iefx.h"
#include "iengineui.h"
#include "studio.h"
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
#include "mouthinfo.h"
#include "shattersurfacetypes.h"
#include "particles/particles.h"
#include "globalvars_base.h"
#include "iprediction.h"
#include "prediction_private.h"
#include "predictioncopy.h"
#include "materialsystem/imesh.h"

module ks.client:entity_core;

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
import ks.tier1.envelope;
import ks.math.pfns;
import ks.core.logging;
import :core_types;

using namespace ::ks::reflect;

// Defined later in this partition, named earlier through pointers and references.
class CAllBaseEntityIterator;
class CAnimationLayer;
class CBase3dView;
class CBaseAnimating;
class CBaseAnimatingOverlay;
class CBaseCombatCharacter;
class CBaseCombatWeapon;
class CBaseEntity;
class CBaseEntityIterator;
class CBaseFlex;
class CBasePlayer;
class CBaseViewModel;
class CBaseWeaponWorldModel;
class CBoneMergeCache;
class CClientEntityList;
class CClientRagdoll;
class CCollisionProperty;
class CColorCorrection;
class CFogController;
class CHintMessage;
class CHintMessageQueue;
class CHintMessageTimers;
class CHintSystem;
class CNewParticleEffect;
class CParticleEffectBinding;
class CParticleMgr;
class CParticleProperty;
class CParticleRenderIterator;
class CParticleSimulateIterator;
class CPointCamera;
class CPostProcessController;
class CPrediction;
class CRagdoll;
class CRecipientFilter;
class CRendering3dView;
class CRopeKeyframe;
class CRopeManager;
class CSceneEntity;
class CSceneEventInfo;
class CSequenceTransitioner;
class CSimpleRenderExecutor;
class CTakeDamageInfo;
class CTeam;
class CViewRender;
class CViewmodelAttachmentModel;
class IClientEntityListener;
class IHasOwner;
class IParticleEffect;
class ParticleDraw;
class VarMapEntry_t;
struct FireBulletsInfo_t;
struct ParticleEffectList_t;
struct VarMapping_t;
struct fogplayerparams_t;
struct thinkfunc_t;
struct touchlink_t;

typedef CHandle<CBaseEntity> EHANDLE;


// ==========================================================================================
// particlemgr (former :particlemgr)
// ==========================================================================================

// ------------------------------------------------------------------------------------ //
// Inlines.
// ------------------------------------------------------------------------------------ //

	

extern CClientEntityList *g_pEntityList;


// helper functions
const char *GetModelName( CBaseEntity *pBaseEntity );

// Maximum size of entity list

//
// This is the IClientEntityList implemenation. It serves two functions:
//
// 1. It converts server entity indices into IClientNetworkables for the engine.
//
// 2. It provides a place to store IClientUnknowns and gives out ClientEntityHandle_t's
//    so they can be indexed and retreived. For example, this is how static props are referenced
//    by the spatial partition manager - it doesn't know what is being inserted, so it's 
//	  given ClientEntityHandle_t's, and the handlers for spatial partition callbacks can
//    use the client entity list to look them up and check for supported interfaces.
//
class CClientEntityList
{
friend class CBaseEntityIterator;
friend class CAllBaseEntityIterator;

public:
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

	// Entity slot storage: the slots are set up by the constructor and emptied by the destructor.
	void InitEntInfos();
	void RemoveAllEntInfos();
	CBaseHandle AddEntityAtSlot( IHandleEntity *pEnt, int iSlot, int iForcedSerialNum );
	void RemoveEntityAtSlot( int iSlot );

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

public:
	// Constructor, destructor
								CClientEntityList( void );
	~CClientEntityList() noexcept;

	void						Release();		// clears everything and releases entities

// Implement IClientEntityList
public:

	IClientNetworkable*	GetClientNetworkable( int entnum );
	EntityCacheInfo_t	*GetClientNetworkableArray();
	IClientEntity*		GetClientEntity( int entnum );

	int					NumberOfEntities( bool bIncludeNonNetworkable = false );

	IClientUnknown*		GetClientUnknownFromHandle( ClientEntityHandle_t hEnt );
	IClientNetworkable*	GetClientNetworkableFromHandle( ClientEntityHandle_t hEnt );
	IClientEntity*		GetClientEntityFromHandle( ClientEntityHandle_t hEnt );

	int					GetHighestEntityIndex( void );

	void				SetMaxEntities( int maxents );
	int					GetMaxEntities( );

// Notifications from the slot storage when an entity is added or removed. It is safe to delete
// the entity in OnRemoveEntity: the pointer is not accessed after it.
private:

	void OnAddEntity( IHandleEntity *pEnt, CBaseHandle handle );
	void OnRemoveEntity( IHandleEntity *pEnt, CBaseHandle handle );

// Internal to client DLL.
public:

	// All methods of accessing specialized IClientUnknown's go through here.
	IClientUnknown*			GetListedEntity( int entnum );
	
	// Simple wrappers for convenience..
	CBaseEntity*			GetBaseEntity( int entnum );
	ICollideable*			GetCollideable( int entnum );

	IClientRenderable*		GetClientRenderableFromHandle( ClientEntityHandle_t hEnt );
	CBaseEntity*			GetBaseEntityFromHandle( ClientEntityHandle_t hEnt );
	ICollideable*			GetCollideableFromHandle( ClientEntityHandle_t hEnt );
	IClientThinkable*		GetClientThinkableFromHandle( ClientEntityHandle_t hEnt );

	// Convenience methods to convert between entindex + ClientEntityHandle_t
	ClientEntityHandle_t	EntIndexToHandle( int entnum );
	int						HandleToEntIndex( ClientEntityHandle_t handle );

	// Is a handle valid?
	bool					IsHandleValid( ClientEntityHandle_t handle ) const;

	// For backwards compatibility...
	CBaseEntity*			GetEnt( int entnum ) { return GetBaseEntity( entnum ); }

	void					RecomputeHighestEntityUsed( void );

	// Use this to iterate over all the C_BaseEntities.
	CBaseEntity* FirstBaseEntity() const;
	CBaseEntity* NextBaseEntity( CBaseEntity *pEnt ) const;

	class CPVSNotifyInfo
	{
	public:
		IPVSNotify *m_pNotify;
		IClientRenderable *m_pRenderable;
		unsigned char m_InPVSStatus;				// Combination of the INPVS_ flags.
	};

	// Get the list of all PVS notifiers.
	std::list<CPVSNotifyInfo>& GetPVSNotifiers();

	std::vector< IClientEntityListener * >	m_entityListeners;

	// add a class that gets notified of entity events
	void AddListenerEntity( IClientEntityListener *pListener );
	void RemoveListenerEntity( IClientEntityListener *pListener );

	void NotifyCreateEntity( CBaseEntity *pEnt );
	void NotifyRemoveEntity( CBaseEntity *pEnt );
	void SetDormant( int entityIndex, bool bDormant );
private:

	// Current count
	int					m_iNumServerEnts;
	// Max allowed
	int					m_iMaxServerEnts;

	int					m_iNumClientNonNetworkable;

	// Current last used slot
	int					m_iMaxUsedServerIndex;

	// This holds fast lookups for special edicts.
	EntityCacheInfo_t	m_EntityCacheInfo[NUM_ENT_ENTRIES];

	// For fast iteration. Slot handles live in EntityCacheInfo_t::m_BaseEntitiesIndex.
	ks::slot_pool<CBaseEntity*, unsigned short> m_BaseEntities;

private:

	void AddPVSNotifier( IClientUnknown *pUnknown );
	void RemovePVSNotifier( IClientUnknown *pUnknown );
	
	// These entities want to know when they enter and leave the PVS (server entities
	// already can get the equivalent notification with NotifyShouldTransmit, but client
	// entities have to get it this way).
	std::list<CPVSNotifyInfo> m_PVSNotifyInfos;
	std::map<IClientUnknown*,std::list<CPVSNotifyInfo>::iterator> m_PVSNotifierMap;	// Maps IClientUnknowns to their entries in m_PVSNotifyInfos.
};

// -------------------------------------------------------------------------------------------------- //
// Game-code CBaseHandle implementation.
// -------------------------------------------------------------------------------------------------- //


inline IHandleEntity* EntityFromHandle( const CBaseHandle &handle )
{
	return g_pEntityList->LookupEntity( handle );
}

// CHandle<T>::Get needs EntityFromHandle, i.e. the entity list: defined here rather than with the class.
template<class T>
inline T* CHandle<T>::Get() const
{
	return (T*)EntityFromHandle( *this );
}

inline bool operator !=( const CBaseHandle &handle, const IHandleEntity *pEnt )
{
	return EntityFromHandle( handle ) != pEnt;
}



//-----------------------------------------------------------------------------
// Purpose: Allows an entity to access its owner regardless of entity type 
//-----------------------------------------------------------------------------
class IHasOwner
{
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	IHasOwner();
	~IHasOwner() noexcept;
private:
public:
	CBaseEntity * GetOwnerViaInterface( void );
	CBaseEntity			*GetOwnerViaInterface_Impl( void ) = delete;

public:
	// The implementing entity class (the closed set over the entity classes deriving from this,
	// entity_kinds.cppm), set when the entity is made.
	std::uint16_t m_mixinKind = 0;
};

// Use this to iterate over *all* (even dormant) the C_BaseEntities in the client entity list.
class CAllBaseEntityIterator
{
public:
	CAllBaseEntityIterator();

	void Restart();
	CBaseEntity* Next();	// keep calling this until it returns null.

private:
	unsigned short m_CurBaseEntity;
};

class CBaseEntityIterator
{
public:
	CBaseEntityIterator();

	void Restart();
	CBaseEntity* Next();	// keep calling this until it returns null.

private:
	unsigned short m_CurBaseEntity;
};


// Implement this class and register with entlist to receive entity create/delete notification
class IClientEntityListener
{
public:
	void OnEntityCreated( CBaseEntity *pEntity ) {};
	//virtual void OnEntitySpawned( CBaseEntity *pEntity ) {};
	void OnEntityDeleted( CBaseEntity *pEntity ) {};
};

//-----------------------------------------------------------------------------
// Encapsulates collision representation for an entity
//-----------------------------------------------------------------------------
class CCollisionProperty : public ICollideable, public CEmbeddedNetworkVar
{
	[[= ks::reflect::NetTable{ .name = "DT_CollisionProperty", .base = false } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS_NOBASE( CCollisionProperty );
	DECLARE_PREDICTABLE();

public:
	CCollisionProperty();
	~CCollisionProperty() noexcept;

	void Init( CBaseEntity *pEntity );

	// Methods of ICollideable
	IHandleEntity	*GetEntityHandle();
 	const Vector&	OBBMins( ) const;
	const Vector&	OBBMaxs( ) const;
	void			WorldSpaceTriggerBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs ) const;
	bool			TestCollision( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	bool			TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	int				GetCollisionModelIndex();
	const model_t*	GetCollisionModel();
	const Vector&	GetCollisionOrigin() const;
	const QAngle&	GetCollisionAngles() const;
	const matrix3x4_t&	CollisionToWorldTransform() const;
	SolidType_t		GetSolid() const;
	int				GetSolidFlags() const;
	IClientUnknown*	GetIClientUnknown();
	int				GetCollisionGroup() const;
	void			WorldSpaceSurroundingBounds( Vector *pVecMins, Vector *pVecMaxs );
	uint			GetRequiredTriggerFlags() const;
	const matrix3x4_t *GetRootParentToWorldTransform() const;
	IPhysicsObject	*GetVPhysicsObject() const;

public:
	// Spatial partition management
	void						CreatePartitionHandle();
	void						DestroyPartitionHandle();
	SpatialPartitionHandle_t	GetPartitionHandle() const;

	// Marks the spatial partition dirty
	void			MarkPartitionHandleDirty();

	// Sets the collision bounds + the size (OBB)
	void			SetCollisionBounds( const Vector& mins, const Vector &maxs );

	// Sets special trigger bounds. The bloat amount indicates how much bigger the 
	// trigger bounds should be beyond the bounds set in SetCollisionBounds
	// This method will also set the FSOLID flag FSOLID_USE_TRIGGER_BOUNDS
	void			UseTriggerBounds( bool bEnable, float flBloat = 0.0f );

	// Sets the method by which the surrounding collision bounds is set
	// You must pass in values for mins + maxs if you select the USE_SPECIFIED_BOUNDS type. 
	void			SetSurroundingBoundsType( SurroundingBoundsType_t type, const Vector *pMins = nullptr, const Vector *pMaxs = nullptr );
	SurroundingBoundsType_t GetSurroundingBoundsType() const;

	// Sets the solid type (which type of collision representation)
	void			SetSolid( SolidType_t val );

	// Methods related to size. The OBB here is measured in CollisionSpace
	// (specified by GetCollisionToWorld)
	const Vector&	OBBSize( ) const;

	// Returns a radius (or the square of the radius) of a sphere 
	// *centered at the world space center* bounding the collision representation 
	// of the entity. NOTE: The world space center *may* move when the entity rotates.
	float			BoundingRadius() const;
	float			BoundingRadius2D() const;

	// Returns the center of the OBB in collision space
	const Vector &	OBBCenter( ) const;

	// center point of entity measured in world space
	// NOTE: This point *may* move when the entity moves depending on
	// which solid type is being used.
	const Vector &	WorldSpaceCenter( ) const;

	// Methods related to solid flags
	void			ClearSolidFlags( void );	
	void			RemoveSolidFlags( int flags );
	void			AddSolidFlags( int flags );
	bool			IsSolidFlagSet( int flagMask ) const;
	void		 	SetSolidFlags( int flags );
	bool			IsSolid() const;

	// Updates the spatial partition
	void			UpdatePartition( );

	// Are the bounds defined in entity space?
	bool			IsBoundsDefinedInEntitySpace() const;

	// Transforms a point in OBB space to world space
	const Vector &	CollisionToWorldSpace( const Vector &in, Vector *pResult ) const;

	// Transforms a point in world space to OBB space
	const Vector &	WorldToCollisionSpace( const Vector &in, Vector *pResult ) const;

	// Transforms a direction in world space to OBB space
	const Vector &	WorldDirectionToCollisionSpace( const Vector &in, Vector *pResult ) const;

	// Selects a random point in the bounds given the normalized 0-1 bounds 
	void			RandomPointInBounds( const Vector &vecNormalizedMins, const Vector &vecNormalizedMaxs, Vector *pPoint) const;

	// Is a worldspace point within the bounds of the OBB?
	bool			IsPointInBounds( const Vector &vecWorldPt ) const;

	// Computes a bounding box in world space surrounding the collision bounds
	void			WorldSpaceAABB( Vector *pWorldMins, Vector *pWorldMaxs ) const;

	// Computes a "normalized" point (range 0,0,0 - 1,1,1) in collision space
	// Useful for things like getting a point 75% of the way along z on the OBB, for example
	const Vector &	NormalizedToCollisionSpace( const Vector &in, Vector *pResult ) const;

	// Computes a "normalized" point (range 0,0,0 - 1,1,1) in world space
	const Vector &	NormalizedToWorldSpace( const Vector &in, Vector *pResult ) const;

	// Transforms a point in world space to normalized space
	const Vector &	WorldToNormalizedSpace( const Vector &in, Vector *pResult ) const;

	// Transforms a point in collision space to normalized space
	const Vector &	CollisionToNormalizedSpace( const Vector &in, Vector *pResult ) const;

	// Computes the nearest point in the OBB to a point specified in world space
	void			CalcNearestPoint( const Vector &vecWorldPt, Vector *pVecNearestWorldPt ) const;

	// Computes the distance from a point in world space to the OBB
	float			CalcDistanceFromPoint( const Vector &vecWorldPt ) const;
	float			CalcSqrDistanceFromPoint( const Vector &vecWorldPt ) const;

	// Does a rotation make us need to recompute the surrounding box?
	bool			DoesRotationInvalidateSurroundingBox( ) const;

	// Does VPhysicsUpdate make us need to recompute the surrounding box?
	bool			DoesVPhysicsInvalidateSurroundingBox( ) const;

	// Does a sequence change make us need to recompute the surrounding box?
	bool			DoesSequenceChangeInvalidateSurroundingBox( ) const;

	// Marks the entity has having a dirty surrounding box
	void			MarkSurroundingBoundsDirty();

	// Compute the largest dot product of the OBB and the specified direction vector
	float			ComputeSupportMap( const Vector &vecDirection ) const;

private:
	// Transforms an AABB measured in collision space to a box that surrounds it in world space
	void CollisionAABBToWorldAABB( const Vector &entityMins, const Vector &entityMaxs, Vector *pWorldMins, Vector *pWorldMaxs ) const;

	// Expand trigger bounds..
	void ComputeVPhysicsSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Expand trigger bounds..
	bool ComputeHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );
	bool ComputeEntitySpaceHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes the surrounding collision bounds based on the current sequence box
	void ComputeOBBBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes the surrounding collision bounds from the current sequence box
	void ComputeRotationExpandedSequenceBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes the surrounding collision bounds based on whatever algorithm we want...
	void ComputeCollisionSurroundingBox( bool bUseVPhysics, Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes the surrounding collision bounds from the OBB (not vphysics)
	void ComputeRotationExpandedBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes the surrounding collision bounds based on whatever algorithm we want...
	void ComputeSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Check for untouch
	void CheckForUntouch();

	// Updates the spatial partition
	void UpdateServerPartitionMask( );
	uint ComputeServerPartitionMask( );
	inline const Vector&	GetCollisionOrigin_Inline() const;

	// Outer
	CBaseEntity *GetOuter();
	const CBaseEntity *GetOuter() const;

private:
	CBaseEntity *m_pOuter;

// BEGIN PREDICTION DATA COMPACTION (these fields are together to allow for faster copying in prediction system)
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] [[= ks::reflect::Proxy<RecvProxy_OBBMins, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::vec< Vector > m_vecMins{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] [[= ks::reflect::Proxy<RecvProxy_OBBMaxs, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::vec< Vector > m_vecMaxs{ this };
	[[= ks::reflect::Net{ .bits = FSOLID_MAX_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_SolidFlags, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Proxy<RecvProxy_SolidFlags, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< unsigned short > m_usSolidFlags{ this };
	// One of the SOLID_ defines. Use GetSolid/SetSolid.
	[[= ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "solid" } ]] [[= ks::reflect::Proxy<SendProxy_Solid, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Proxy<RecvProxy_Solid, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< unsigned char > m_nSolidType{ this };			
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< unsigned char > m_triggerBloat{ this };
// END PREDICTION DATA COMPACTION

	float m_flRadius;

	// Spatial partition
	SpatialPartitionHandle_t m_Partition;
	[[= ks::reflect::Net{ .bits = SURROUNDING_TYPE_BIT_COUNT, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<RecvProxy_IntDirtySurround, ks::reflect::WireSide::Recv>{} ]] ks::net::var< unsigned char > m_nSurroundType{ this };

	// SUCKY: We didn't use to have to store this previously
	// but storing it here means that we can network it + avoid a ton of
	// client-side mismatch problems
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecSpecifiedSurroundingMins{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] [[= ks::reflect::Proxy<RecvProxy_VectorDirtySurround, ks::reflect::WireSide::Recv>{} ]] ks::net::vec< Vector > m_vecSpecifiedSurroundingMaxs{ this };

	// Cached off world-aligned surrounding bounds
	Vector	m_vecSurroundingMins;
	Vector	m_vecSurroundingMaxs;

	// pointer to the entity's physics object (vphysics.dll)
	//IPhysicsObject	*m_pPhysicsObject;
	
	friend class CBaseEntity;
};

//-----------------------------------------------------------------------------
// interface IParticleEffect:
//
// This is the interface that particles effects must implement. The effect is 
// responsible for starting itself and calling CParticleMgr::AddEffect, then it 
// will get the callbacks it needs to simulate and render the particles.
//-----------------------------------------------------------------------------

class IParticleEffect
{
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	IParticleEffect();
private:
// Overridables. Each is a dispatcher over the closed set of particle effect classes
// (ParticleEffectKinds, particle_effect_kinds.cppm; the dispatchers are in particlemgr.cpp) on
// m_particleKind; the implementations are the M_Impl.
public:
	
	// Not virtual: an effect is destroyed as its own class (DeleteParticleEffect, or as an entity).
					~IParticleEffect() {}
	
	// Called at the beginning of a frame to precalculate data for rendering 
	// the particles. If you manage your own list of particles and want to 
	// simulate them all at once, you can do that here and just render them in 
	// the SimulateAndRender call.
	void			Update( float fTimeDelta );
	void			Update_Impl( float fTimeDelta ) {}
	
	// Called once for the entire effect before the batch of SimulateAndRender() calls.
	// For particle systems using FLAGS_CAMERASPACE (the default), effectMatrix transforms the particles from
	// world space into camera space. You can change this matrix if you want your particles relative to something
	// else like an attachment's space.
	void			StartRender( VMatrix &effectMatrix );
	void			StartRender_Impl( VMatrix &effectMatrix ) {}

	// Simulate the particles.
	bool			ShouldSimulate() const;
	bool			ShouldSimulate_Impl() const = delete;
	void			SetShouldSimulate( bool bSim );
	void			SetShouldSimulate_Impl( bool bSim ) = delete;
	void			SimulateParticles( CParticleSimulateIterator *pIterator );
	void			SimulateParticles_Impl( CParticleSimulateIterator *pIterator ) = delete;

	// Render the particles.
	void			RenderParticles( CParticleRenderIterator *pIterator );
	void			RenderParticles_Impl( CParticleRenderIterator *pIterator ) = delete;

	// Implementing this is optional. It is called when an effect is removed. It is useful if
	// you hold onto pointers to the particles you created (so when this is called, you should
	// clean up your data so you don't reference the particles again).
	// NOTE: after calling this, the particle manager won't touch the IParticleEffect
	// or its associated CParticleEffectBinding anymore.
	void			NotifyRemove();
	void			NotifyRemove_Impl() {}

	// This method notifies the effect a particle is about to be deallocated.
	// Implementations should *not* actually deallocate it.
	// NOTE: The particle effect's GetNumActiveParticles is updated BEFORE this is called
	//       so if GetNumActiveParticles returns 0, then you know this is the last particle
	//       in the system being removed.
	void			NotifyDestroyParticle( Particle* pParticle );
	void			NotifyDestroyParticle_Impl( Particle* pParticle ) {}

	// Fill in the origin used to sort this entity.
	// This is a world space position.
	const Vector	&GetSortOrigin();
	const Vector	&GetSortOrigin_Impl() = delete;

	// Fill in the origin used to sort this entity.
// TODO: REMOVE THIS. ALL PARTICLE SYSTEMS SHOULD EITHER SET m_Pos IN CONJUNCTION WITH THE
// PARTICLE_LOCALSPACE FLAG, OR DO SETBBOX THEMSELVES.
	const Vector	*GetParticlePosition( Particle *pParticle ) { return &pParticle->m_Pos; }

	const char		*GetEffectName();
	const char		*GetEffectName_Impl() { return "???"; } 

	// Deletes a dynamically allocated (non-entity) effect as its own class.
	void			DeleteThis();

	// The class of the effect, in ParticleEffectKinds: given by StampParticleKind (non-entity
	// effects, particle_effect_kinds.cppm) or StampEntityMixinKinds (particle entities).
	std::uint16_t	m_particleKind = 0;
};

// In order to create a particle effect, you must have one of these around and
// implement IParticleEffect. Pass them both into CParticleMgr::AddEffect and you
// are good to go.
class CParticleEffectBinding : public CDefaultClientRenderable
{
	friend class CParticleMgr;
	friend class CParticleSimulateIterator;
	friend class CNewParticleEffect;

public:
	CParticleEffectBinding();
	~CParticleEffectBinding() noexcept;
	
// Helper functions to setup, add particles, etc..
public:

	// Simulate all the particles.
	void			SimulateParticles( float flTimeDelta );

	// Use this to specify materials when adding particles. 
	// Returns the index of the material it found or added.
	// Returns INVALID_MATERIAL_HANDLE if it couldn't find or add a material.
	PMaterialHandle	FindOrAddMaterial( const char *pMaterialName );

	// Allocate particles. The Particle manager will automagically
	// deallocate them when the IParticleEffect SimulateAndRender() method 
	// returns false. The first argument is the size of the particle
	// structure in bytes
	Particle*		AddParticle( int sizeInBytes, PMaterialHandle pMaterial );

	// This is an optional call you can make if you want to manually manage the effect's
	// bounding box. Normally, the bounding box is managed automatically, but in certain
	// cases it is more efficient to set it manually.
	//
	// Note: this is a WORLD SPACE bounding box, even if you've used SetLocalSpaceTransform.
	//
	// After you make this call, the particle manager will no longer update the bounding
	// box automatically if bDisableAutoUpdate is true.
	void			SetBBox( const Vector &bbMin, const Vector &bbMax, bool bDisableAutoUpdate = true );
	// gets a copy of the current bbox mins/maxs in worldspace
	void			GetWorldspaceBounds( Vector *pMins, Vector *pMaxs );

	// This tells the particle manager that your particles are transformed by the specified matrix.
	// That way, it can transform the bbox defined by Particle::m_Pos into world space correctly.
	//
	// It also sets up the matrix returned by CParticleMgr::GetModelView() to include this matrix, so you
	// can do TransformParticle with it like any other particle system.
	const matrix3x4_t&	GetLocalSpaceTransform() const;
	void			SetLocalSpaceTransform( const matrix3x4_t &transform );

	// This expands the bbox to contain the specified point. Returns true if bbox changed
	bool			EnlargeBBoxToContain( const Vector &pt );

	// The EZ particle singletons use this - they don't want to be added to all the leaves and drawn through the
	// leaf system - they are specifically told to draw each frame at a certain point.
	void			SetDrawThruLeafSystem( int bDraw );

	// Some view model particle effects want to be drawn right before the view model (after everything else is 
	// drawn).
	void			SetDrawBeforeViewModel( int bDraw );

	// Call this to have the effect removed whenever it safe to do so.
	// This is a lot safer than calling CParticleMgr::RemoveEffect.
	int				GetRemoveFlag()									{ return GetFlag( FLAGS_REMOVE ); }
	void			SetRemoveFlag()									{ SetFlag( FLAGS_REMOVE, 1 ); }

	// Set this flag to tell the particle manager to simulate your particles even
	// if the particle system isn't visible. Tempents and fast effects can always use
	// this if they want since they want to simulate their particles until they go away.
	// This flag is ON by default.
	int				GetAlwaysSimulate()								{ return GetFlag( FLAGS_ALWAYSSIMULATE ); }
	void			SetAlwaysSimulate( int bAlwaysSimulate )		{ SetFlag( FLAGS_ALWAYSSIMULATE, bAlwaysSimulate ); }

	void			SetIsNewParticleSystem( void )		{ SetFlag( FLAGS_NEW_PARTICLE_SYSTEM, 1 ); }
	// Set if the effect was drawn the previous frame.
	// This can be used by particle effect classes
	// to decide whether or not they want to spawn
	// new particles - if they weren't drawn, then
	// they can 'freeze' the particle system to avoid
	// overhead.
	int				WasDrawnPrevFrame()								{ return GetFlag( FLAGS_DRAWN_PREVFRAME ); }
	void			SetWasDrawnPrevFrame( int bWasDrawnPrevFrame )	{ SetFlag( FLAGS_DRAWN_PREVFRAME, bWasDrawnPrevFrame ); }

	// When the effect is in camera space mode, then the transforms are setup such that
	// the particle vertices are specified in camera space (in CParticleDraw) rather than world space. 
	//
	// This makes it faster to specify the particles - you only have to transform the center 
	// by CParticleMgr::GetModelView then add to X and Y to build the quad.
	//
	// Effects that want to specify verts (in CParticleDraw) in world space should set this to false and
	// ignore CParticleMgr::GetModelView.
	//
	// Camera space mode is ON by default.
	int				IsEffectCameraSpace()							{ return GetFlag( FLAGS_CAMERASPACE ); }
	void			SetEffectCameraSpace( int bCameraSpace )		{ SetFlag( FLAGS_CAMERASPACE, bCameraSpace ); }

	// This tells it whether or not to apply the local transform to the matrix returned by CParticleMgr::GetModelView().
	// Usually, you'll want this, so you can just say TransformParticle( pMgr->GetModelView(), vPos ), but you may want
	// to manually apply your local transform before saying TransformParticle.
	//
	// This is ON by default.
	int				GetAutoApplyLocalTransform() const				{ return GetFlag( FLAGS_AUTOAPPLYLOCALTRANSFORM ); }
	void			SetAutoApplyLocalTransform( int b )				{ SetFlag( FLAGS_AUTOAPPLYLOCALTRANSFORM, b ); }

	// If this is true, then the bbox is calculated from particle positions. This works
	// fine if you always simulate (SetAlwaysSimulateFlag) so the system can become visible
	// if it moves into the PVS. If you don't use this, then you should call SetBBox at 
	// least once to tell the particle manager where your entity is.
	int				GetAutoUpdateBBox()							{ return GetFlag( FLAGS_AUTOUPDATEBBOX ); }
	void			SetAutoUpdateBBox( int bAutoUpdate )		{ SetFlag( FLAGS_AUTOUPDATEBBOX, bAutoUpdate ); }

	// Get the current number of particles in the effect.
	int				GetNumActiveParticles();

	// The is the max size of the particles for use in bounding	computation
	void			SetParticleCullRadius( float flMaxParticleRadius );

	// Build a list of all active particles, returns actual count filled in
	int				GetActiveParticleList( int nCount, Particle **ppParticleList );

	// detect origin/bbox changes and update leaf system if necessary
	void			DetectChanges();

private:
	// Change flags..
	void			SetFlag( int flag, int bOn )	{ if( bOn ) m_Flags |= flag; else m_Flags &= ~flag; }
	int				GetFlag( int flag ) const		{ return m_Flags & flag; }

	void			Init( CParticleMgr *pMgr, IParticleEffect *pSim );
	void			Term();

	// Get rid of the specified particle.
	void			RemoveParticle( Particle *pParticle );

	void			StartDrawMaterialParticles(
						CEffectMaterial *pMaterial,
						float flTimeDelta,
						IMesh* &pMesh,
						CMeshBuilder &builder,
						ParticleDraw &particleDraw,
						bool bWireframe );

	int				DrawMaterialParticles( 
						bool bBucketSort,
						CEffectMaterial *pMaterial, 
						float flTimeDelta,
						bool bWireframe
						 );

	void			GrowBBoxFromParticlePositions( CEffectMaterial *pMaterial, bool &bboxSet, Vector &bbMin, Vector &bbMax );

	void			RenderStart( VMatrix &mTempModel, VMatrix &mTempView );
	void			RenderEnd( VMatrix &mModel, VMatrix &mView );

	void			BBoxCalcStart( Vector &bbMin, Vector &bbMax );
	void			BBoxCalcEnd( bool bboxSet, Vector &bbMin, Vector &bbMax );
	
	void			DoBucketSort( 
						CEffectMaterial *pMaterial, 
						float *zCoords, 
						int nZCoords,
						float minZ,
						float maxZ );

	int				GetRemovalInProgressFlag()					{ return GetFlag( FLAGS_REMOVALINPROGRESS ); }
	void			SetRemovalInProgressFlag()					{ SetFlag( FLAGS_REMOVALINPROGRESS, 1 ); }

	// BBox is recalculated before it's put into the tree for the first time.
	int				GetNeedsBBoxUpdate()						{ return GetFlag( FLAGS_NEEDS_BBOX_UPDATE ); }
	void			SetNeedsBBoxUpdate( int bFirstUpdate )		{ SetFlag( FLAGS_NEEDS_BBOX_UPDATE, bFirstUpdate ); }

	// Set on creation and cleared after the first PostRender (whether or not the system was rendered).
	int				GetFirstFrameFlag()							{ return GetFlag( FLAGS_FIRST_FRAME ); }
	void			SetFirstFrameFlag( int bFirstUpdate )		{ SetFlag( FLAGS_FIRST_FRAME, bFirstUpdate ); }

	int				WasDrawn()									{ return GetFlag( FLAGS_DRAWN ); }
	void			SetDrawn( int bDrawn )						{ SetFlag( FLAGS_DRAWN, bDrawn ); }

	// Update m_Min/m_Max. Returns false and sets the bbox to the sort origin if there are no particles.
	bool			RecalculateBoundingBox();

	CEffectMaterial* GetEffectMaterial( CParticleSubTexture *pSubTexture );

// IClientRenderable overrides.
public:		

	const Vector&			GetRenderOrigin( void );
	const QAngle&			GetRenderAngles( void );
	const matrix3x4_t &		RenderableToWorldTransform();
	void					GetRenderBounds( Vector& mins, Vector& maxs );
	bool					ShouldDraw( void );
	int						DrawModel( int flags, const RenderableInstance_t &instance );

private:
	enum
	{
		FLAGS_REMOVE =				(1<<0),	// Set in SetRemoveFlag
		FLAGS_REMOVALINPROGRESS =	(1<<1), // Set while the effect is being removed to prevent
											// infinite recursion.
		FLAGS_NEEDS_BBOX_UPDATE =	(1<<2),	// This is set until the effect's bbox has been updated once.
		FLAGS_AUTOUPDATEBBOX =		(1<<3),	// Update bbox automatically? Cleared in SetBBox.
		FLAGS_ALWAYSSIMULATE =		(1<<4), // See SetAlwaysSimulate.
		FLAGS_DRAWN =				(1<<5),	// Set if the effect is drawn through the leaf system.
		FLAGS_DRAWN_PREVFRAME =		(1<<6),	// Set if the effect was drawn the previous frame.
											// This can be used by particle effect classes
											// to decide whether or not they want to spawn
											// new particles - if they weren't drawn, then
											// they can 'freeze' the particle system to avoid
											// overhead.
		FLAGS_CAMERASPACE =			(1<<7),	// See SetEffectCameraSpace.
		FLAGS_DRAW_THRU_LEAF_SYSTEM=(1<<8),	// This is the default - do the effect's visibility through the leaf system.
		FLAGS_DRAW_BEFORE_VIEW_MODEL=(1<<9),// Draw before the view model? If this is set, it assumes FLAGS_DRAW_THRU_LEAF_SYSTEM goes off.
		FLAGS_AUTOAPPLYLOCALTRANSFORM=(1<<10), // Automatically apply the local transform to CParticleMgr::GetModelView()'s matrix.
		FLAGS_FIRST_FRAME =         (1<<11),	// Cleared after the first frame that this system exists (so it can simulate after rendering once).
		FLAGS_NEW_PARTICLE_SYSTEM=  (1<<12) // uses new particle system
	};

	VMatrix m_LocalSpaceTransform;
	bool m_bLocalSpaceTransformIdentity;	// If this is true, then m_LocalSpaceTransform is assumed to be identity.
	
	// Bounding box. Stored in WORLD space.
	Vector							m_Min;
	Vector							m_Max;

	// paramter copies to detect changes
	Vector							m_LastMin;
	Vector							m_LastMax;
	
	// The particle cull size
	float							m_flParticleCullRadius;

	// Number of active particles.
	unsigned short					m_nActiveParticles;

	// See CParticleMgr::m_FrameCode.
	unsigned short					m_FrameCode;

	// Position in CParticleMgr::m_Effects, if added.
	std::optional< std::list< CParticleEffectBinding * >::iterator > m_ListIndex;

	IParticleEffect					*m_pSim;
	CParticleMgr					*m_pParticleMgr;
	
	// Combination of the CParticleEffectBinding::FLAGS_ flags.
	int								m_Flags;

	// Materials this effect is using.
	enum { EFFECT_MATERIAL_HASH_SIZE = 8 };
	CEffectMaterial *m_EffectMaterialHash[EFFECT_MATERIAL_HASH_SIZE];

	// For faster iteration.
	std::vector< std::unique_ptr< CEffectMaterial > > m_Materials;

	// auto updates the bbox after N frames
	unsigned short					m_UpdateBBoxCounter;
};

class CParticleMgr
{
	friend class CParticleEffectBinding;
	friend class CParticleCollection;
	friend class CNonDrawingParticleSystem;
	friend class CClientTools;

public:

	CParticleMgr();
	~CParticleMgr() noexcept;

	// Call at init time to preallocate the bucket of particles.
	bool			Init(unsigned long nPreallocatedParticles, IMaterialSystem *pMaterial);

	// Shutdown - free everything.
	void			Term(bool bCanReferenceOtherStaticObjects = true);

	void			LevelInit();

	// Add and remove effects from the active list.
	// Note: once you call AddEffect, CParticleEffectBinding will automatically call
	//       RemoveEffect in its destructor.
	// Note: it's much safer to call CParticleEffectBinding::SetRemoveFlag instead of
	//       CParticleMgr::RemoveEffect.
	bool			AddEffect( CParticleEffectBinding *pEffect, IParticleEffect *pSim );
	void			RemoveEffect( CParticleEffectBinding *pEffect );

	void			AddEffect( CNewParticleEffect *pEffect );
	void			RemoveEffect( CNewParticleEffect *pEffect );

	// Called at level shutdown to free all the lingering particle effects (usually
	// CParticleEffect-derived effects that can linger with noone holding onto them).
	void			RemoveAllEffects();

	// This should be called at the start of the frame.
	void			IncrementFrameCode();
	
	// This updates all the particle effects and inserts them into the leaves.
	void			Simulate( float fTimeDelta );

	// This just marks effects that were drawn so during their next simulation they can know
	// if they were drawn in the previous frame.
	void			PostRender();

	// Draw the effects marked with SetDrawBeforeViewModel.
	void			DrawBeforeViewModelEffects();

	// Returns the modelview matrix
	VMatrix&		GetModelView();

	Particle		*AllocParticle( int size );
	void			FreeParticle( Particle * );

	PMaterialHandle	GetPMaterial( const char *pMaterialName );
	IMaterial*		PMaterialToIMaterial( PMaterialHandle hMaterial );

	//HACKHACK: quick fix that compensates for the fact that this system was designed to never release materials EVER.
	void RepairPMaterial( PMaterialHandle hMaterial );

	// Particles drawn with the ParticleSphere material will use this info.
	// This should be set in IParticleEffect.
	void GetDirectionalLightInfo( CParticleLightInfo &info ) const;
	void SetDirectionalLightInfo( const CParticleLightInfo &info );

	void SpewInfo( bool bDetail );

	// add a class that gets notified of entity events

	// Tool effect ids
	int AllocateToolParticleEffectId();

	// Remove all new effects
	void RemoveAllNewEffects();

	CNewParticleEffect *FirstNewEffect();
	CNewParticleEffect *NextNewEffect( CNewParticleEffect *pEffect );

	// Should particle effects be rendered?
	void RenderParticleSystems( bool bEnable );
	bool ShouldRenderParticleSystems() const;

	void RemoveOldParticleEffects( float flTime );   // Removes all particles created more than flTime in the past immediately
	void SetRemoveAllParticleEffects( void );	// Flags all the particle effects for removal.
	int GetNumParticles() const { return m_nCurrentParticlesAllocated; }

	CNonDrawingParticleSystem *CreateNonDrawingEffect( const char *pEffectName );

private:
	struct RetireInfo_t
	{
		CParticleCollection *m_pCollection;
		float m_flScreenArea;
		bool m_bFirstFrame;
	};

	// Call Update() on all the effects.
	void UpdateAllEffects( float flTimeDelta );

	void UpdateNewEffects( float flTimeDelta );				// update new particle effects

	void SpewActiveParticleSystems( );

	CParticleSubTextureGroup* FindOrAddSubTextureGroup( IMaterial *pPageMaterial );

	int ComputeParticleDefScreenArea( int nInfoCount, RetireInfo_t *pInfo, float *pTotalArea, CParticleSystemDefinition* pDef, 
		const CViewSetup& view, const VMatrix &worldToPixels, float flFocalDist );

	bool RetireParticleCollections( CParticleSystemDefinition* pDef, int nCount, RetireInfo_t *pInfo, float flScreenArea, float flMaxTotalArea );
	void BuildParticleSimList( std::vector< CNewParticleEffect* > &list );
	bool EarlyRetireParticleSystems( int nCount, CNewParticleEffect **ppEffects );
	static int RetireSort( const void *p1, const void *p2 ); 

private:

	int m_nCurrentParticlesAllocated;

	// Directional lighting info.
	CParticleLightInfo m_DirectionalLight;

	// Frame code, used to prevent CParticleEffects from simulating multiple times per frame.
	// Their DrawModel can be called multiple times per frame because of water reflections,
	// but we only want to simulate the particles once.
	unsigned short					m_FrameCode;

	bool							m_bUpdatingEffects;
	bool							m_bRenderParticleEffects;

	// All the active effects.
	std::list<CParticleEffectBinding*>		m_Effects;

	// all the active effects using the new particle interface
	ks::intrusive_dlist< CNewParticleEffect > m_NewEffects;
	ks::intrusive_dlist< CNonDrawingParticleSystem > m_NonDrawingParticleSystems;


	IMaterialSystem					*m_pMaterialSystem;

	// Store the concatenated modelview matrix
	VMatrix							m_mModelView;
	
	std::vector< std::unique_ptr< CParticleSubTextureGroup > >	m_SubTextureGroups;	// lookup by group name
	ks::idict< std::unique_ptr< CParticleSubTexture > >	m_SubTextures;		// lookup by material name
	CParticleSubTexture m_DefaultInvalidSubTexture; // Used when they specify an invalid material name.

	int m_nToolParticleEffectId;

	IThreadPool *m_pThreadPool[2];

};

//-----------------------------------------------------------------------------
// Particle effect
//-----------------------------------------------------------------------------
class CNewParticleEffect : public IParticleEffect, public CParticleCollection, public CDefaultClientRenderable
{
public:
	DECLARE_CLASS_NOBASE( CNewParticleEffect );
	private:
		ks::tracked_ref_list< CNewParticleEffect > m_References;
		template < class T > friend class ks::tracked_ref;;

public:
	template < class > friend class ks::intrusive_ptr;
	friend class CParticleSystemQuery;

	// list management
	CNewParticleEffect *m_pNext;
	CNewParticleEffect *m_pPrev;

	// Call this before adding a bunch of particles to give it a rough estimate of where
	// your particles are for sorting amongst other translucent entities.
	void SetSortOrigin( const Vector &vSortOrigin );
	bool ShouldDraw( void );
	int GetRenderFlags( void );
	const QAngle& GetRenderAngles( void );
	const matrix3x4_t& RenderableToWorldTransform();
	void GetRenderBounds( Vector& mins, Vector& maxs );
	bool	ShouldDrawForSplitScreenUser( int nSlot );

	// check if the new bounds of the particle system needs its client-leaf info needs to be updated
	void DetectChanges( void );
	const Vector &GetRenderOrigin( void );
	PMaterialHandle GetPMaterial( const char *name );
	bool RecalculateBoundingBox();
	Particle* AddParticle( unsigned int particleSize, PMaterialHandle material, const Vector &origin );
	const char *GetEffectName_Impl();
	void SetDontRemove( bool bSet );
	void SetDrawn( bool bDrawn );
	void SetFirstFrameFlag( bool bFirst );
	void SetNeedsBBoxUpdate( bool bNeedsUpdate );
	void SetAutoUpdateBBox( bool bNeedsUpdate );
	void SetRemoveFlag( void );
	bool GetRemoveFlag( void );
	bool GetFirstFrameFlag( void );
	bool GetNeedsBBoxUpdate( void );
	bool GetAutoUpdateBBox( void );
	bool ShouldPerformCullCheck() const;
	void MarkShouldPerformCullCheck( bool bEnable );
	CBaseEntity *GetOwner( void ) { return m_hOwner; }
	void SetOwner( CBaseEntity *pOwner );
	CNewParticleEffect* ReplaceWith( const char *pParticleSystemName );

	static CNewParticleEffect *Create( CBaseEntity *pOwner, const char *pParticleSystemName,
												 const char *pDebugName = nullptr );
	static CNewParticleEffect *Create( CBaseEntity *pOwner, CParticleSystemDefinition *pDef,
												 const char *pDebugName = nullptr );
	static CNewParticleEffect *CreatePrecached( CBaseEntity *pOwner, int nPrecacheIndex,
												 const char *pDebugName = nullptr );	
	static CNewParticleEffect *CreateOrAggregate( CBaseEntity *pOwner, const char *pParticleSystemName,
												  Vector const &vecAggregatePosition, const char *pDebugName = nullptr, 
												  int nSplitScreenUser = -1 );
	static CNewParticleEffect *CreateOrAggregate( CBaseEntity *pOwner, CParticleSystemDefinition *pDef,
												  Vector const &vecAggregatePosition, const char *pDebugName = nullptr,
												  int nSplitScreenUser = -1 );
	static CNewParticleEffect *CreateOrAggregatePrecached( CBaseEntity *pOwner, int nPrecacheIndex,
														   Vector const &vecAggregatePosition,
														   const char *pDebugName = nullptr,
														   int nSplitScreenUser = -1 );

	static void RemoveParticleEffect( int nPrecacheIndex );

	int DrawModel( int flags, const RenderableInstance_t &instance );

	bool SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime );

	void SetDrawOnlyForSplitScreenUser( int nSlot );

	// CParticleCollection overrides
public:
	void StopEmission( bool bInfiniteOnly = false, bool bRemoveAllParticles = false, bool bWakeOnStop = false, bool bPlayEndCap = false );
	void SetDormant( bool bDormant );
	void SetControlPoint( int nWhichPoint, const Vector &v );
	void SetControlPointEntity( int nWhichPoint, CBaseEntity *pEntity );
	void SetControlPointOrientation( int nWhichPoint, const Quaternion &q );
	void SetControlPointOrientation( int nWhichPoint, const Vector &forward, const Vector &right, const Vector &up );
	void SetControlPointForwardVector( int nWhichPoint, const Vector &v );
	void SetControlPointUpVector( int nWhichPoint, const Vector &v );
	void SetControlPointRightVector( int nWhichPoint, const Vector &v );

	[[gnu::always_inline]] inline EHANDLE const &GetControlPointEntity( int nWhichPoint )
	{
		return m_hControlPointOwners[ nWhichPoint ];
	}

// IParticleEffect overrides
public:

	void	SimulateParticles_Impl( CParticleSimulateIterator *pIterator )
	{
	}
	void	RenderParticles_Impl( CParticleRenderIterator *pIterator )
	{
	}		

	void				SetParticleCullRadius( float radius );
	void				NotifyRemove_Impl( void );
	const Vector &		GetSortOrigin_Impl( void );

//	virtual void				NotifyDestroyParticle( Particle* pParticle );
	void				Update_Impl( float flTimeDelta );

	// All Create() functions should call this so the effect deletes itself
	// when it is removed from the particle manager.
	void SetDynamicallyAllocated( bool bDynamic = true );

	bool				ShouldSimulate_Impl() const { return m_bSimulate; }
	void				SetShouldSimulate_Impl( bool bSim ) { m_bSimulate = bSim; }

	void SetToolRecording( bool bRecord );

	int AllocateToolParticleEffectId();
	int GetToolParticleEffectId() const;

	~CNewParticleEffect() noexcept;

protected:
	CNewParticleEffect( CBaseEntity *pOwner, const char *pEffectName );
	CNewParticleEffect( CBaseEntity *pOwner, CParticleSystemDefinition *pEffect );
	CNewParticleEffect( CBaseEntity *pOwner, int nPrecacheIndex );

	// Returns nonzero if Release() has been called.
	int		IsReleased();
	
	// Used to track down bugs.
	const char	*m_pDebugName;

	bool		m_bDontRemove : 1;
	bool		m_bRemove : 1;
	bool		m_bDrawn : 1;
	bool		m_bNeedsBBoxUpdate : 1;
	bool		m_bIsFirstFrame : 1;
	bool		m_bAutoUpdateBBox : 1;
	bool		m_bAllocated : 1;
	bool		m_bSimulate : 1;
	bool		m_bRecord : 1;
	bool		m_bShouldPerformCullCheck : 1;

	// if a particle system is created through the non-aggregation entry point, we can't aggregate into it
	bool        m_bDisableAggregation : 1;

	int			m_nToolParticleEffectId;
	Vector		m_vSortOrigin;
	EHANDLE		m_hOwner;
	EHANDLE     m_hControlPointOwners[MAX_PARTICLE_CONTROL_POINTS];

	// holds the min/max bounds used to manage this thing in the client leaf system
	Vector		m_LastMin;
	Vector		m_LastMax;

	int			m_nSplitScreenUser; // -1 means don't care
	Vector m_vecAggregationCenter;							// origin for aggregation if aggregation enabled

private:
	// Update the reference count.
	void		AddRef();
	void		Release();
	void		RecordControlPointOrientation( int nWhichPoint );
	void		Construct();
	void		RecordCreation();
	
	int			m_RefCount;		// When this goes to zero and the effect has no more active
								// particles, (and it's dynamically allocated), it will delete itself.

	matrix3x4a_t m_DrawModelMatrix;
	
	CNewParticleEffect( const CNewParticleEffect & ); // not defined, not accessible
};


//-----------------------------------------------------------------------------
// Purpose: Implements prediction in the client .dll
//-----------------------------------------------------------------------------
class CPrediction
{
// Construction
public:
	DECLARE_CLASS_NOBASE( CPrediction );

					CPrediction( void );
	~CPrediction() noexcept;

	void	Init( void );
	void	Shutdown( void );

// Implement IPrediction
public:

	void	Update
					( 
						int startframe,		// World update ( un-modded ) most recently received
						bool validframe,		// Is frame data valid
						int incoming_acknowledged, // Last command acknowledged to have been run by server (un-modded)
						int outgoing_command	// Last command (most recent) sent to server (un-modded)
					);

	void	OnReceivedUncompressedPacket( void );

	void	PreEntityPacketReceived( int commands_acknowledged, int current_world_update_packet, int server_ticks_elapsed );
	void	PostEntityPacketReceived( void );
	void	PostNetworkDataReceived( int commands_acknowledged );

	bool	InPrediction( void ) const;
	bool	IsFirstTimePredicted( void ) const;
	int		GetLastAcknowledgedCommandNumber( void ) const;

	int		GetIncomingPacketNumber( void ) const;

	float			GetIdealPitch( int nSlot ) const;

	// The engine needs to be able to access a few predicted values
	void	GetViewOrigin( Vector& org );
	void	SetViewOrigin( Vector& org );
	void	GetViewAngles( QAngle& ang );
	void	SetViewAngles( QAngle& ang );

	void	GetLocalViewAngles( QAngle& ang );
	void	SetLocalViewAngles( QAngle& ang );

	void	CheckMovingGround( CBasePlayer *player, double frametime );
	void	RunCommand( CBasePlayer *player, CUserCmd *ucmd, IMoveHelper *moveHelper );

	float			GetSavedTime() const;

// Internal
protected:
	void	SetupMove( CBasePlayer *player, CUserCmd *ucmd, IMoveHelper *pHelper, CMoveData *move );
	void	FinishMove( CBasePlayer *player, CUserCmd *ucmd, CMoveData *move );
	void	SetIdealPitch ( int nSlot, CBasePlayer *player, const Vector& origin, const QAngle& angles, const Vector& viewheight );

	void	CheckError( int nSlot, CBasePlayer *player, int commands_acknowledged );

	// Called before and after any movement processing
	void			StartCommand( CBasePlayer *player, CUserCmd *cmd );
	void			FinishCommand( CBasePlayer *player );

	// Helpers to call pre and post think for player, and to call think if a think function is set
	void			RunPreThink( CBasePlayer *player );
	void			RunThink (CBasePlayer *ent, double frametime );
	void			RunPostThink( CBasePlayer *player );

private:
	void	_Update
					( 
						int nSlot,
						bool received_new_world_update,
						bool validframe,		// Is frame data valid
						int incoming_acknowledged, // Last command acknowledged to have been run by server (un-modded)
						int outgoing_command	// Last command (most recent) sent to server (un-modded)
					);

	// Actually does the prediction work, returns false if an error occurred
	bool			PerformPrediction( int nSlot, CBasePlayer *localPlayer, bool received_new_world_update, int incoming_acknowledged, int outgoing_command );

	void			ShiftIntermediateDataForward( int nSlot, int slots_to_remove, int previous_last_slot );
	void			ShiftFirstPredictedIntermediateDataForward( int nSlot, int slots_to_remove );
	void			RestoreEntityToPredictedFrame( int nSlot, int predicted_frame );
	int				ComputeFirstCommandToExecute( int nSlot, bool received_new_world_update, int incoming_acknowledged, int outgoing_command );

	void			DumpEntity( CBaseEntity *ent, int commands_acknowledged );

	void			ShutdownPredictables( void );
	void			ReinitPredictables( void );

	void			RemoveStalePredictedEntities( int nSlot, int last_command_packet );
	void			RestoreOriginalEntityState( int nSlot );
	void			RunSimulation( int current_command, float curtime, CUserCmd *cmd, CBasePlayer *localPlayer );
	void			Untouch( int nSlot );
	void			StorePredictionResults( int nSlot, int predicted_frame );
	bool			ShouldDumpEntity( CBaseEntity *ent );

	void			SmoothViewOnMovingPlatform( CBasePlayer *pPlayer, Vector& offset );
	void			ResetSimulationTick();
	void			ShowPredictionListEntry( int listRow, int showlist, CBaseEntity *ent, int &totalsize, int &totalsize_intermediate );
	void			FinishPredictionList( int listRow, int showlist, int totalsize, int totalsize_intermediate );
	void			CheckPredictConvar();

// Data
protected:
	// Last object the player was standing on
	CHandle< CBaseEntity > m_hLastGround;
private:
	bool			m_bInPrediction;
	bool			m_bOldCLPredictValue;
	bool			m_bEnginePaused;

	int				m_nPreviousStartFrame;
	int				m_nIncomingPacketNumber;

	float			m_flLastServerWorldTimeStamp;

	// Last network origin for local player
	struct Split_t
	{
		Split_t()
		{
			m_bFirstTimePredicted = false;
			m_nCommandsPredicted = 0;
			m_nServerCommandsAcknowledged = 0;
			m_bPreviousAckHadErrors = false;
			m_flIdealPitch = 0.0f;
			m_nLastCommandAcknowledged = 0;
			m_bPreviousAckErrorTriggersFullLatchReset = false;
		}

		bool			m_bFirstTimePredicted;
		int				m_nCommandsPredicted;
		int				m_nServerCommandsAcknowledged;
		int				m_bPreviousAckHadErrors;
		float			m_flIdealPitch;
		int				m_nLastCommandAcknowledged;
		bool			m_bPreviousAckErrorTriggersFullLatchReset;
		std::vector< CHandle< CBaseEntity > > m_EntsWithPredictionErrorsInLastAck;
		bool			m_bPerformedTickShift;

	};

	Split_t				m_Split[ MAX_SPLITSCREEN_PLAYERS ];

	CGlobalVarsBase	m_SavedVars;

	bool			m_bPlayerOriginTypedescriptionSearched;
	std::vector< const typedescription_t * >	m_PlayerOriginTypeDescription; // A vector in cases where the .x, .y, and .z are separately listed

};

struct ParticleControlPoint_t
{
	ParticleControlPoint_t();

	int								iControlPoint;
	ParticleAttachment_t			iAttachType;
	int								iAttachmentPoint;
	Vector							vecOriginOffset;
	matrix3x4_t						matOffset;
	EHANDLE							hEntity;
};

struct ParticleEffectList_t
{
	ParticleEffectList_t()
	{
		pParticleEffect = nullptr;
	}

	std::vector< ParticleControlPoint_t >	pControlPoints;
	ks::intrusive_ptr<CNewParticleEffect>		pParticleEffect;
};

//-----------------------------------------------------------------------------
// Encapsulates particle handling for an entity
//-----------------------------------------------------------------------------
class CParticleProperty : public CEmbeddedNetworkVar
{
	[[= ks::reflect::NetTable{ .name = "DT_ParticleProperty", .base = false } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS_NOBASE( CParticleProperty );
	DECLARE_PREDICTABLE();

public:
	CParticleProperty();
	~CParticleProperty() noexcept;

	void				Init( CBaseEntity *pEntity );
	CBaseEntity			*GetOuter( void ) { return m_pOuter; }
	int					GetAllParticleEffectRenderables( IClientRenderable **pOutput, int iMaxOutput ); //gets a list of all renderables used by this particle property

	// Effect Creation
	CNewParticleEffect *Create( const char *pszParticleName, ParticleAttachment_t iAttachType, const char *pszAttachmentName );
	CNewParticleEffect *Create( const char *pszParticleName, ParticleAttachment_t iAttachType, int iAttachmentPoint = -1, Vector vecOriginOffset = vec3_origin, matrix3x4_t *vecOffsetMatrix = nullptr );
	CNewParticleEffect *CreatePrecached( int nPrecacheIndex, ParticleAttachment_t iAttachType, int iAttachmentPoint = -1, Vector vecOriginOffset = vec3_origin, matrix3x4_t *vecOffsetMatrix = nullptr );
	void				AddControlPoint( CNewParticleEffect *pEffect, int iPoint, CBaseEntity *pEntity, ParticleAttachment_t iAttachType, const char *pszAttachmentName = nullptr, Vector vecOriginOffset = vec3_origin, matrix3x4_t *vecOffsetMatrix = nullptr );
	void				AddControlPoint( int iEffectIndex, int iPoint, CBaseEntity *pEntity, ParticleAttachment_t iAttachType, int iAttachmentPoint = -1, Vector vecOriginOffset = vec3_origin, matrix3x4_t *vecOffsetMatrix = nullptr );

	inline void			SetControlPointParent( CNewParticleEffect *pEffect, int whichControlPoint, int parentIdx );
	void				SetControlPointParent( int iEffectIndex, int whichControlPoint, int parentIdx );

	// Commands
	void				StopEmission( CNewParticleEffect *pEffect = nullptr, bool bWakeOnStop = false, bool bDestroyAsleepSystems = false, bool bForceRemoveInstantly = false, bool bPlayEndCap = false );
	void				StopEmissionAndDestroyImmediately( CNewParticleEffect *pEffect = nullptr );

	// kill all particle systems involving a given entity for their control points
	void				StopParticlesInvolving( CBaseEntity *pEntity, bool bForceRemoveInstantly = false );
	void				StopParticlesNamed( const char *pszEffectName, bool bForceRemoveInstantly = false, int nSplitScreenPlayerSlot = -1 ); ///< kills all particles using the given definition name

	// Particle System hooks
	void				OnParticleSystemUpdated( CNewParticleEffect *pEffect, float flTimeDelta );
	void				OnParticleSystemDeleted( CNewParticleEffect *pEffect );

	void				OwnerSetDormantTo( bool bDormant );

	// Used to replace a particle effect with a different one; attaches the control point updating to the new one
	void				ReplaceParticleEffect( CNewParticleEffect *pOldEffect, CNewParticleEffect *pNewEffect );

	// Debugging
	void				DebugPrintEffects( void );

	bool				IsValidEffect( const CNewParticleEffect *pEffect ); //is this effect still alive?

	int					FindEffect( CNewParticleEffect *pEffect );
	int					FindEffect( const char *pEffectName );

private:
	CNewParticleEffect *Create( CParticleSystemDefinition *pDef, ParticleAttachment_t iAttachType, int iAttachmentPoint, Vector vecOriginOffset, matrix3x4_t *matOffset = nullptr );
	int					GetParticleAttachment( CBaseEntity *pEntity, const char *pszAttachmentName, const char *pszParticleName );
	void				UpdateParticleEffect( ParticleEffectList_t *pEffect, bool bInitializing = false, int iOnlyThisControlPoint = -1 );
	void				UpdateControlPoint( ParticleEffectList_t *pEffect, int iPoint, bool bInitializing );
	inline CNewParticleEffect *GetParticleEffectFromIdx( int idx );

private:
	CBaseEntity *m_pOuter;
	std::vector< ParticleEffectList_t >	m_ParticleEffects;
	int			m_iDormancyChangedAtFrame;

	friend class CBaseEntity;
};



// FIXME: Should we just pass the Particle draw members directly as
// arguments to IParticleEffect::SimulateAndRender?

// This file defines and implements the ParticleDraw class, which is used
// by ParticleEffects to render particles. It simply stores render + simulation
// state
//


class ParticleDraw
{
friend class CParticleEffectBinding;

public:

					ParticleDraw();

	void			Init( CMeshBuilder *pMeshBuilder, IMaterial *pMaterial, float fTimeDelta );

	// Time delta..
	float			GetTimeDelta() const;

	// Get the material being used (mostly useful for getting the tcoord padding).
	//IMaterial*		GetPMaterial();

	// This can return NULL if the particle system is only being simulated.
	CMeshBuilder*	GetMeshBuilder();

	CParticleSubTexture	*m_pSubTexture;

private:
	CMeshBuilder	*m_pMeshBuilder;
	IMaterial		*m_pMaterial;
	float			m_fTimeDelta;
};

// ------------------------------------------------------------------------- //
// Inlines
// ------------------------------------------------------------------------- //

ParticleDraw::ParticleDraw()
{
	m_pMaterial = 0;
}

void ParticleDraw::Init( CMeshBuilder *pMeshBuilder, IMaterial *pMaterial, float fTimeDelta )
{
	m_pMeshBuilder = pMeshBuilder;
	m_pMaterial = pMaterial;
	m_fTimeDelta = fTimeDelta;
}

float ParticleDraw::GetTimeDelta() const
{
	return m_fTimeDelta;
}

CMeshBuilder* ParticleDraw::GetMeshBuilder()
{
	return m_pMeshBuilder;
}

//
// Iterate the particles like this:
//
// Particle *pCur = pIterator->GetFirst();
// while ( pCur )
// {
//     ... render the particle here and figure out the sort key and position
//     pCur = pIterator->GetNext( sortKey, pCur->m_Pos );
// }
//
class CParticleRenderIterator
{
friend class CParticleMgr;
friend class CParticleEffectBinding;
public:
	CParticleRenderIterator();

	// The sort key is used to sort the particles incrementally as they're rendered.
	// They only get sorted in the main rendered view (ie: not in reflections or monitors).
	// These return const because you should only modify particles during their simulation.
	const Particle* GetFirst();
	const Particle* GetNext( float sortKey );

	// Use this to render. This can return NULL, in which case you shouldn't render.
	// This being NULL is a carryover from when particles rendered and simulated together and
	// it should GO AWAY SOON!
	ParticleDraw* GetParticleDraw() const;

private:

	void TestFlushBatch();

private:
	// Set by CParticleMgr.
	CParticleEffectBinding *m_pEffectBinding;
	CEffectMaterial *m_pMaterial;
	ParticleDraw *m_pParticleDraw;
	CMeshBuilder *m_pMeshBuilder;
	IMesh *m_pMesh;
	bool m_bBucketSort;
	IMaterialSystem *m_pMaterialSystem; // Needed when we have to break particles into multiple batches
	
	// Output after rendering.
	float m_MinZ;
	float m_MaxZ;
	float m_zCoords[MAX_TOTAL_PARTICLES];
	int m_nZCoords;
	
	Particle *m_pCur;
	bool m_bGotFirst;
	float m_flPrevZ;
	int m_nParticlesInCurrentBatch;
};

//
// Iterate the particles like this:
//
// Particle *pCur = pIterator->GetFirst();
// while ( pCur )
// {
//     ... simulate here.. call pIterator->RemoveParticle if you want the particle to go away
//     pCur = pIterator->GetNext();
// }
//
class CParticleSimulateIterator
{
friend class CParticleMgr;
friend class CParticleEffectBinding;
public:
	CParticleSimulateIterator();
	
	// Iterate through the particles, simulate them, and remove them if necessary.
	Particle* GetFirst();
	Particle* GetNext();
	float GetTimeDelta() const;

	void RemoveParticle( Particle *pParticle );
	void RemoveAllParticles();

private:
	CParticleEffectBinding *m_pEffectBinding;
	CEffectMaterial *m_pMaterial;
	float m_flTimeDelta;

	bool m_bGotFirst;
	Particle *m_pNextParticle;
};

// -------------------------------------------------------------------------------------------------------- //
// CParticleRenderIterator inlines
// -------------------------------------------------------------------------------------------------------- //

CParticleRenderIterator::CParticleRenderIterator()
{
	m_pCur = nullptr;
	m_bGotFirst = false;
	m_flPrevZ = 0;
	m_nParticlesInCurrentBatch = 0;
	m_MinZ = 1e24;
	m_MaxZ = -1e24;
	m_nZCoords = 0;
}

const Particle* CParticleRenderIterator::GetFirst()
{
	contract_assert( !m_bGotFirst );
	m_bGotFirst = true;

	m_pCur = m_pMaterial->m_Particles.m_pNext;
	if ( m_pCur == &m_pMaterial->m_Particles )
		return nullptr;

	m_pParticleDraw->m_pSubTexture = m_pCur->m_pSubTexture;
	return m_pCur;
}

ParticleDraw* CParticleRenderIterator::GetParticleDraw() const
{
	return m_pParticleDraw;
}

// -------------------------------------------------------------------------------------------------------- //
// CParticleSimulateIterator inlines
// -------------------------------------------------------------------------------------------------------- //

CParticleSimulateIterator::CParticleSimulateIterator()
{
	m_pNextParticle = nullptr;
}

Particle* CParticleSimulateIterator::GetFirst()
{

	Particle *pRet = m_pMaterial->m_Particles.m_pNext;
	if ( pRet == &m_pMaterial->m_Particles )
		return nullptr;

	m_pNextParticle = pRet->m_pNext;
	return pRet;
}

Particle* CParticleSimulateIterator::GetNext()
{
	Particle *pRet = m_pNextParticle;

	if ( pRet == &m_pMaterial->m_Particles )
		return nullptr;
	
	m_pNextParticle = pRet->m_pNext;
	return pRet;
}

void CParticleSimulateIterator::RemoveParticle( Particle *pParticle )
{
	m_pEffectBinding->RemoveParticle( pParticle );
}

void CParticleSimulateIterator::RemoveAllParticles()
{
	Particle *pParticle = GetFirst();
	while ( pParticle )
	{
		RemoveParticle( pParticle );
		pParticle = GetNext();
	}
}

float CParticleSimulateIterator::GetTimeDelta() const
{
	return m_flTimeDelta;
}

// Purpose: Define inline functions for the CParticleProperty class. The
//			definitions	exist in this include file to avoid cluttering up
//			particle_property.h, but this file should not be included from any-
//			where else.

/// Set the parent of a given control point on a given effect to the index of another control point. This is
/// in fact entirely redundant given the function is actually on the CNewParticleEffect, but is included here
/// for uniformity of interface.
void CParticleProperty::SetControlPointParent( CNewParticleEffect *pEffect, int whichControlPoint, int parentIdx )
{
	pEffect->SetControlPointParent(whichControlPoint, parentIdx);
}

/// Given an index, return a pointer to the relevant particle effect structure. For convenience.
CNewParticleEffect *CParticleProperty::GetParticleEffectFromIdx( int idx )
{
	return m_ParticleEffects[idx].pParticleEffect.get();
}

// ==========================================================================================
// baseentity (former :baseentity)
// ==========================================================================================

class CAnimationLayer
{
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CAnimationLayer() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_Animationlayer", .base = false } ]]
	static constexpr bool ks_class = true;

public:

	// This allows the datatables to access private members.
	ALLOW_DATATABLES_PRIVATE_ACCESS();

	CAnimationLayer();
	void Reset();

	void SetOwner( CBaseAnimatingOverlay *pOverlay );
	CBaseAnimatingOverlay *GetOwner() const;

	void SetOrder( int order );
	bool IsActive( void );
	float GetFadeout( float flCurTime );

	void SetSequence( int nSequence );
	void SetCycle( float flCycle );
	void SetPrevCycle( float flCycle );
	void SetPlaybackRate( float flPlaybackRate );
	void SetWeight( float flWeight );
	void SetWeightDeltaRate( float flDelta );

	int   GetOrder() const;
	int   GetSequence( ) const;
	float GetCycle( ) const;
	float GetPrevCycle( ) const;
	float GetPlaybackRate( ) const;
	float GetWeight( ) const;
	float GetWeightDeltaRate( ) const;

	// If the weights, cycle or sequence #s changed due to interpolation then 
	//  we'll need to recompute the bbox
	int GetInvalidatePhysicsBits() const;
	void SetInvalidatePhysicsBits( int iBit ) { m_nInvalidatePhysicsBits = iBit; }

public:
	float	m_flLayerAnimtime;
	float	m_flLayerFadeOuttime;

	// dispatch flags
	CStudioHdr	*m_pDispatchedStudioHdr;
	int		m_nDispatchedSrc;
	int		m_nDispatchedDst;

private:
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_OrderChanged, ks::reflect::WireSide::Recv>{} ]] int		m_nOrder;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_SequenceChanged, ks::reflect::WireSide::Recv>{} ]] CRangeCheckedVar<int, -1, 65535, 0>		m_nSequence;
	[[= ks::reflect::Net{} ]] CRangeCheckedVar<float, -2, 2, 0>		m_flPrevCycle;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_WeightChanged, ks::reflect::WireSide::Recv>{} ]] CRangeCheckedVar<float, -5, 5, 0>		m_flWeight;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_WeightDeltaRateChanged, ks::reflect::WireSide::Recv>{} ]] CRangeCheckedVar<float, -5, 5, 0>		m_flWeightDeltaRate;

	// used for automatic crossfades between sequence changes
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_PlaybackRateChanged, ks::reflect::WireSide::Recv>{} ]] CRangeCheckedVar<float, -50, 50, 1>		m_flPlaybackRate;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_CycleChanged, ks::reflect::WireSide::Recv>{} ]] CRangeCheckedVar<float, -2, 2, 0>		m_flCycle;

	CBaseAnimatingOverlay	*m_pOwner;
	int					m_nInvalidatePhysicsBits;

	friend class CBaseAnimatingOverlay;
	friend CAnimationLayer LoopingLerp( float flPercent, CAnimationLayer& from, CAnimationLayer& to );
	friend CAnimationLayer Lerp( float flPercent, const CAnimationLayer& from, const CAnimationLayer& to );
	friend CAnimationLayer LoopingLerp_Hermite( const CAnimationLayer& current, float flPercent, CAnimationLayer& prev, CAnimationLayer& from, CAnimationLayer& to );
	friend CAnimationLayer Lerp_Hermite( const CAnimationLayer& current, float flPercent, const CAnimationLayer& prev, const CAnimationLayer& from, const CAnimationLayer& to );
	friend void Lerp_Clamp( CAnimationLayer &val );
	friend int CheckForSequenceBoxChanges( const CAnimationLayer& newLayer, const CAnimationLayer& oldLayer );
};

CAnimationLayer::CAnimationLayer()
{
	m_pOwner = nullptr;
	m_nInvalidatePhysicsBits = 0;
	m_pDispatchedStudioHdr = nullptr;
	m_nDispatchedSrc = ACT_INVALID;
	m_nDispatchedDst = ACT_INVALID;

	Reset();
}

float CAnimationLayer::GetFadeout( float flCurTime )
{
	float s;

    if (m_flLayerFadeOuttime <= 0.0f)
	{
		s = 0;
	}
	else
	{
		// blend in over 0.2 seconds
		s = 1.0 - (flCurTime - m_flLayerAnimtime) / m_flLayerFadeOuttime;
		if (s > 0 && s <= 1.0)
		{
			// do a nice spline curve
			s = 3 * s * s - 2 * s * s * s;
		}
		else if ( s > 1.0f )
		{
			// Shouldn't happen, but maybe curtime is behind animtime?
			s = 1.0f;
		}
	}
	return s;
}

inline CAnimationLayer LoopingLerp( float flPercent, CAnimationLayer& from, CAnimationLayer& to )
{
	contract_assert( from.GetOwner() == to.GetOwner() );

	CAnimationLayer output;

	output.m_nSequence = to.m_nSequence;
	output.m_flCycle = LoopingLerp( flPercent, (float)from.m_flCycle, (float)to.m_flCycle );
	output.m_flPrevCycle = to.m_flPrevCycle;
	output.m_flWeight = Lerp( flPercent, from.m_flWeight, to.m_flWeight );
	output.m_nOrder = to.m_nOrder;

	output.m_flLayerAnimtime = to.m_flLayerAnimtime;
	output.m_flLayerFadeOuttime = to.m_flLayerFadeOuttime;
	output.SetOwner( to.GetOwner() );
	return output;
}

inline CAnimationLayer Lerp( float flPercent, const CAnimationLayer& from, const CAnimationLayer& to )
{
	contract_assert( from.GetOwner() == to.GetOwner() );

	CAnimationLayer output;

	output.m_nSequence = to.m_nSequence;
	output.m_flCycle = Lerp( flPercent, from.m_flCycle, to.m_flCycle );
	output.m_flPrevCycle = to.m_flPrevCycle;
	output.m_flWeight = Lerp( flPercent, from.m_flWeight, to.m_flWeight );
	output.m_nOrder = to.m_nOrder;

	output.m_flLayerAnimtime = to.m_flLayerAnimtime;
	output.m_flLayerFadeOuttime = to.m_flLayerFadeOuttime;
	output.SetOwner( to.GetOwner() );
	return output;
}

inline int CheckForSequenceBoxChanges( const CAnimationLayer& newLayer, const CAnimationLayer& oldLayer )
{
	int nChangeFlags = 0;

	bool bOldIsZero = ( oldLayer.GetWeight() == 0.0f );
	bool bNewIsZero = ( newLayer.GetWeight() == 0.0f );

	if ( ( newLayer.GetSequence() != oldLayer.GetSequence() ) ||
		 ( bNewIsZero != bOldIsZero ) ) 
	{
		nChangeFlags |= SEQUENCE_CHANGED | BOUNDS_CHANGED;
	}

	if ( newLayer.GetCycle() != oldLayer.GetCycle() )
	{
		nChangeFlags |= ANIMATION_CHANGED;
	}

	if ( newLayer.GetOrder() != oldLayer.GetOrder() )
	{
		nChangeFlags |= BOUNDS_CHANGED;
	}

	return nChangeFlags;
}

inline CAnimationLayer LoopingLerp_Hermite( const CAnimationLayer& current, float flPercent, CAnimationLayer& prev, CAnimationLayer& from, CAnimationLayer& to )
{
	contract_assert( prev.GetOwner() == from.GetOwner() );
	contract_assert( from.GetOwner() == to.GetOwner() );

	CAnimationLayer output;

	output.m_nSequence = to.m_nSequence;
	output.m_flCycle = LoopingLerp_Hermite( (float)current.m_flCycle, flPercent, (float)prev.m_flCycle, (float)from.m_flCycle, (float)to.m_flCycle );
	output.m_flPrevCycle = to.m_flPrevCycle;
	output.m_flWeight = Lerp( flPercent, from.m_flWeight, to.m_flWeight );
	output.m_nOrder = to.m_nOrder;

	output.m_flLayerAnimtime = to.m_flLayerAnimtime;
	output.m_flLayerFadeOuttime = to.m_flLayerFadeOuttime;

	output.SetOwner( to.GetOwner() );
	output.m_nInvalidatePhysicsBits = CheckForSequenceBoxChanges( output, current );
	return output;
}

// YWB:  Specialization for interpolating euler angles via quaternions...
inline CAnimationLayer Lerp_Hermite( const CAnimationLayer& current, float flPercent, const CAnimationLayer& prev, const CAnimationLayer& from, const CAnimationLayer& to )
{
	contract_assert( prev.GetOwner() == from.GetOwner() );
	contract_assert( from.GetOwner() == to.GetOwner() );

	CAnimationLayer output;

	output.m_nSequence = to.m_nSequence;
	output.m_flCycle = Lerp_Hermite( (float)current.m_flCycle, flPercent, (float)prev.m_flCycle, (float)from.m_flCycle, (float)to.m_flCycle );
	output.m_flPrevCycle = to.m_flPrevCycle;
	output.m_flWeight = Lerp( flPercent, from.m_flWeight, to.m_flWeight );
	output.m_nOrder = to.m_nOrder;

	output.m_flLayerAnimtime = to.m_flLayerAnimtime;
	output.m_flLayerFadeOuttime = to.m_flLayerFadeOuttime;
	output.SetOwner( to.GetOwner() );
 	output.m_nInvalidatePhysicsBits = CheckForSequenceBoxChanges( output, current );
	return output;
}

inline void Lerp_Clamp( CAnimationLayer &val )
{
	Lerp_Clamp( val.m_nSequence );
	Lerp_Clamp( val.m_flCycle );
	Lerp_Clamp( val.m_flPrevCycle );
	Lerp_Clamp( val.m_flWeight );
	Lerp_Clamp( val.m_nOrder );
	Lerp_Clamp( val.m_flLayerAnimtime );
	Lerp_Clamp( val.m_flLayerFadeOuttime );
}

// ------------------------------------------------------------------------------------------------ //
// CSequenceTransitioner declaration.
// ------------------------------------------------------------------------------------------------ //
class CSequenceTransitioner
{
public:
	void CheckForSequenceChange( 
		// Describe the current animation state with these parameters.
		CStudioHdr *hdr,
		int nCurSequence, 

		// Even if the sequence hasn't changed, you can force it to interpolate from the previous
		// spot in the same sequence to the current spot in the same sequence by setting this to true.
		bool bForceNewSequence,

		// Follows EF_NOINTERP.
		bool bInterpolate
		);

	void UpdateCurrent( 
		// Describe the current animation state with these parameters.
		CStudioHdr *hdr,
		int nCurSequence, 
		float flCurCycle,
		float flCurPlaybackRate,
		float flCurTime
		);

	void RemoveAll( void ) { m_animationQueue.clear(); };

public:
	std::vector< CAnimationLayer >	m_animationQueue;
};
struct FireBulletsInfo_t
{
	FireBulletsInfo_t()
	{
		m_iShots = 1;
		m_vecSpread.Init( 0, 0, 0 );
		m_flDistance = 8192;
		m_iTracerFreq = 4;
		m_flDamage = 0.0f;
		m_flPlayerDamage = 0.0f;
		m_pAttacker = nullptr;
		m_nFlags = 0;
		m_pAdditionalIgnoreEnt = nullptr;
		m_flDamageForceScale = 1.0f;

		m_bPrimaryAttack = true;
	}

	FireBulletsInfo_t( int nShots, const Vector &vecSrc, const Vector &vecDir, const Vector &vecSpread, float flDistance, int nAmmoType, bool bPrimaryAttack = true )
	{
		m_iShots = nShots;
		m_vecSrc = vecSrc;
		m_vecDirShooting = vecDir;
		m_vecSpread = vecSpread;
		m_flDistance = flDistance;
		m_iAmmoType = nAmmoType;
		m_iTracerFreq = 4;
		m_flDamage = 0;
		m_flPlayerDamage = 0;
		m_pAttacker = nullptr;
		m_nFlags = 0;
		m_pAdditionalIgnoreEnt = nullptr;
		m_flDamageForceScale = 1.0f;
		m_bPrimaryAttack = bPrimaryAttack;
	}

	int m_iShots;
	Vector m_vecSrc;
	Vector m_vecDirShooting;
	Vector m_vecSpread;
	float m_flDistance;
	int m_iAmmoType;
	int m_iTracerFreq;
	float m_flDamage;
	float m_flPlayerDamage;	// Damage to be used instead of m_flDamage if we hit a player
	int m_nFlags;			// See FireBulletsFlags_t
	float m_flDamageForceScale;
	CBaseEntity *m_pAttacker;
	CBaseEntity *m_pAdditionalIgnoreEnt;
	bool m_bPrimaryAttack;
};

// The interpolated variables entities register with AddVar. CDiscontinuousInterpolatedVar is its own
// alternative: its Interpolate and Reset extend the base's (they were virtual).
using InterpolatedVar = InterpolatedVarRef<
	CDiscontinuousInterpolatedVar< Vector >, CDiscontinuousInterpolatedVar< QAngle >,
	CInterpolatedVarArrayBase< float, false >, CInterpolatedVarArrayBase< float, true >,
	CInterpolatedVarArrayBase< Vector, false >, CInterpolatedVarArrayBase< Vector, true >,
	CInterpolatedVarArrayBase< QAngle, false >, CInterpolatedVarArrayBase< QAngle, true >,
	CInterpolatedVarArrayBase< CRangeCheckedVar< float, -2, 2, 0 >, false >,
	CInterpolatedVarArrayBase< CAnimationLayer, false > >;

class VarMapEntry_t
{
	
public:
	unsigned short		type;
	unsigned short		m_bNeedsToInterpolate;	// Set to false when this var doesn't
												// need Interpolate() called on it anymore.
	void				*data;
	InterpolatedVar		watcher;
};

struct VarMapping_t
{
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~VarMapping_t() noexcept;
	VarMapping_t()
	{
		m_nInterpolatedEntries = 0;
	}

	std::vector< VarMapEntry_t >	m_Entries;
	int							m_nInterpolatedEntries;
	float						m_lastInterpolationTime;
};

typedef void (CBaseEntity::*BASEPTR)(void);

//-----------------------------------------------------------------------------
// Purpose: think contexts
//-----------------------------------------------------------------------------
struct thinkfunc_t
{
	BASEPTR		m_pfnThink;
	string_t	m_iszContext;
	int			m_nNextThinkTick;
	int			m_nLastThinkTick;
};

//-----------------------------------------------------------------------------
// Purpose: Used for tracking many to one ground entity chains ( many ents can share a single ground entity )
//-----------------------------------------------------------------------------
struct groundlink_t
{
	EHANDLE					entity;
	groundlink_t			*nextLink;
	groundlink_t			*prevLink;
};

// The stores of ks::kind_stamp for entities (every entity class's first member): the kind of T while T is
// being constructed or destroyed, and the kind of T's parent after T is destroyed. Defined in
// entity_kinds.cppm, where the kinds are known; a constructor in an earlier partition calls them.
template < class T >
	requires std::is_base_of_v< CBaseEntity, T >
void ks_kind_enter( T *pEnt ) noexcept;
template < class T >
	requires std::is_base_of_v< CBaseEntity, T >
void ks_kind_leave( T *pEnt ) noexcept;

class CBaseEntity : public IClientEntity, public IClientModelRenderable, public CEntityCore
{
	[[= ks::reflect::NetTable{ .name = "DT_AnimTimeMustBeFirst", .base = false } ]]
	[[= ks::reflect::NetTable{ .name = "DT_BaseEntity", .base = false } ]]
	[[= ks::reflect::SubTable<"AnimTimeMustBeFirst", &DT_AnimTimeMustBeFirst::g_RecvTable,
	nullptr, true>{} ]]
	[[= ks::reflect::Bare<"movetype",
	ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int }, RecvProxy_MoveType>{} ]]
	[[= ks::reflect::Bare<"movecollide",
	ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int }, RecvProxy_MoveCollide>{} ]]
	[[= ks::reflect::PredFrom<"m_MoveType", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_MoveCollide", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_fFlags", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_vecViewOffset", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.25f } >{} ]]
	[[= ks::reflect::PredFrom<"m_vecVelocity", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.5f } >{} ]]
	[[= ks::reflect::PredFrom<"m_flFriction", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	static constexpr bool ks_class = true;

// Construction
	DECLARE_CLASS_NOBASE( CBaseEntity );

	friend class CPrediction;
	friend void cc_cl_interp_all_changed( ConVar *pConVar, const char *pOldString, float flOldValue );

public:
	DECLARE_DATADESC();
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();
	// script description of the most derived scripted class, dispatched over the entity kinds
	ScriptClassDesc_t *GetScriptDesc();
	ScriptClassDesc_t *GetScriptDesc_Impl();

									CBaseEntity();
	CBaseEntity( const CBaseEntity & ) = delete;
	CBaseEntity &operator=( const CBaseEntity & ) = delete;

protected:
	// Use UTIL_Remove to delete!
	// noexcept: without it GCC deduces the exception specification from every member of every base while
	// the reflection emitters enumerate an entity class, which loads module clusters lazily (GCC ICE).
	~CBaseEntity() noexcept;

public:
	// deletes the entity as the class of its kind (the destructor is not virtual)
	static void DestroyEntity( CBaseEntity *pEntity );
	// The class of this entity (EntityKinds, entity_kinds.cppm): the class whose constructor or destructor
	// runs, else the most-derived class, as a vptr was. CBaseEntity's own kind (0) here; every derived class
	// stores its kind through its ks::kind_stamp member. The dispatchers and entity_cast use it.
	std::uint16_t m_kind = 0;
	// The interface subobject of each mixin the entity implements, or nullptr; stamped by
	// StampEntityMixinKinds and read by mixin_cast (entity_kinds.cppm).
	const void *m_mixins[kEntityMixinCount] = {};
	const void *GetMixin( EntityMixin m ) const { return m_mixins[static_cast< unsigned >( m )]; }
	void SetMixin( EntityMixin m, const void *p ) { m_mixins[static_cast< unsigned >( m )] = p; }
protected:

public:
	static CBaseEntity				*CreatePredictedEntityByName( const char *classname, const char *module, int line, bool persist = false );
	static void						UpdateVisibilityAllEntities();

	// FireBullets uses shared code for prediction.
	void FireBullets( const FireBulletsInfo_t &info );
	bool ShouldDrawUnderwaterBulletBubbles();
	bool ShouldDrawWaterImpacts( void ){ return true; }
	bool HandleShotImpactingWater( const FireBulletsInfo_t &info, 
		const Vector &vecEnd, TraceFilterView pTraceFilter, Vector *pVecTracerDest );
	TraceFilterView GetBeamTraceFilter( void );
	void DispatchTraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	void TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	void DoImpactEffect( trace_t &tr, int nDamageType );
	void MakeTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );
	void MakeTracer_Impl( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );
	int GetTracerAttachment( void );
	void							ComputeTracerStartPosition( const Vector &vecShotSrc, Vector *pVecTracerStart );
	void							TraceBleed( float flDamage, const Vector &vecDir, trace_t *ptr, int bitsDamageType );
	int BloodColor();
	int BloodColor_Impl();
	const char* GetTracerType();
	const char* GetTracerType_Impl();

	// called when entity is damaged by predicted attacks
	void TakeDamage( const CTakeDamageInfo &info ){ }

	void Spawn( void );
	void Spawn_Impl( void );
	void SpawnClientEntity( void );
	void SpawnClientEntity_Impl( void );
	void Precache( void );
	void Precache_Impl( void );
	void Activate();
	void Activate_Impl();

	void							ParseMapData( CEntityMapData *mapData );
	void OnParseMapDataFinished();
	bool KeyValue( const char *szKeyName, const char *szValue );
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	bool KeyValue( const char *szKeyName, float flValue );
	bool KeyValue_Impl( const char *szKeyName, float flValue );
	bool KeyValue( const char *szKeyName, int nValue );
	bool KeyValue_Impl( const char *szKeyName, int nValue );
	bool KeyValue( const char *szKeyName, const Vector &vecValue );
	bool KeyValue_Impl( const char *szKeyName, const Vector &vecValue );
	bool GetKeyValue( const char *szKeyName, char *szValue, int iMaxLen );

		// Entities block Line-Of-Sight for NPCs by default.
	// Set this to false if you want to change this behavior.
	void							SetBlocksLOS( bool bBlocksLOS );
	bool							BlocksLOS( void );
	void							SetAIWalkable( bool bBlocksLOS );
	bool							IsAIWalkable( void );

	void InitSharedVars( void ){};

	void							Interp_SetupMappings( VarMapping_t *map );
	
	// Returns 1 if there are no more changes (ie: we could call RemoveFromInterpolationList).
	int								Interp_Interpolate( VarMapping_t *map, float currentTime );
	
	void							Interp_RestoreToLastNetworked( VarMapping_t *map, int flags );
	void							Interp_UpdateInterpolationAmounts( VarMapping_t *map );
	void							Interp_HierarchyUpdateInterpolationAmounts();

	// Called by the CLIENTCLASS macros.
	bool Init( int entnum, int iSerialNum );
	bool Init_Impl( int entnum, int iSerialNum );

	// Called in the destructor to shutdown everything.
	void							Term();

	// memory handling, uses calloc so members are zero'd out on instantiation
    void							*operator new( std::size_t stAllocateBlock );
	void							*operator new[]( std::size_t stAllocateBlock );
    void							*operator new( std::size_t stAllocateBlock, int nBlockUse, const char *pFileName, int nLine );
	void							*operator new[]( std::size_t stAllocateBlock, int nBlockUse, const char *pFileName, int nLine );
	void							operator delete( void *pMem );
	void							operator delete( void *pMem, int nBlockUse, const char *pFileName, int nLine ) { operator delete( pMem ); }

	// This just picks one of the routes to IClientUnknown.
	IClientUnknown*					GetIClientUnknown()	{ return this; }
	CBaseAnimating* GetBaseAnimating();
	CBaseAnimating* GetBaseAnimating_Impl(){ return nullptr; }
	CBaseAnimatingOverlay * GetBaseAnimatingOverlay();
	CBaseAnimatingOverlay * GetBaseAnimatingOverlay_Impl(){ return nullptr; }
	void SetClassname( const char *className );

	Class_T Classify( void );
	datamap_t *GetDataDescMap( void );
	datamap_t *GetPredDescMap( void );
	ClientClass *GetClientClass( void );
	Class_T Classify_Impl( void ){ return CLASS_NONE; }

	string_t						m_iClassname;

	HSCRIPT GetScriptInstance();

	HSCRIPT			m_hScriptInstance = nullptr;
	string_t		m_iszScriptId;

	[[= ks::reflect::Net{} ]] float m_flLastMadeNoiseTime;

// IClientUnknown overrides.
public:


	void					SetToolHandle( HTOOLHANDLE handle );
	HTOOLHANDLE				GetToolHandle() const;

	void					EnableInToolView( bool bEnable );
	bool					IsEnabledInToolView() const;

	void					SetToolRecording( bool recording );
	bool					IsToolRecording() const;
	bool					HasRecordedThisFrame() const;
	void RecordToolMessage();
	void OnToolStartRecording( void ){};

	// used to exclude entities from being recorded in the SFM tools
	void					DontRecordInTools();
	bool					ShouldRecordInTools() const;

protected:
	public:
	void Release();
	void Release_Impl();
protected:

// IClientEntity
public:
	ICollideable* GetCollideable(){ return CollisionProp(); }
	IClientNetworkable* GetClientNetworkable(){ return this; }
	IClientRenderable* GetClientRenderable(){ return this; }
	IClientEntity* GetIClientEntity(){ return this; }
	CBaseEntity* GetBaseEntity(){ return this; }
	IClientThinkable* GetClientThinkable(){ return this; }
	IClientModelRenderable* GetClientModelRenderable();
	IClientModelRenderable* GetClientModelRenderable_Impl();
	CClientAlphaProperty* GetClientAlphaProperty();

	// Inherited from IClientModelRenderable
public:
	bool GetRenderData( void *pData, ModelDataCategory_t nCategory );
	bool GetRenderData_Impl( void *pData, ModelDataCategory_t nCategory );

// Methods of IClientRenderable
public:

	const Vector& GetRenderOrigin( void );
	const Vector& GetRenderOrigin_Impl( void );
	const QAngle& GetRenderAngles( void );
	const QAngle& GetRenderAngles_Impl( void );
	Vector GetObserverCamOrigin( void ){ return GetRenderOrigin(); }	// Return the origin for player observers tracking this target
	const matrix3x4_t & RenderableToWorldTransform();
	bool IsTransparent( void );
	int GetRenderFlags( void );
	int GetRenderFlags_Impl( void );
	const model_t * GetModel( void ) const;
	int DrawModel( int flags, const RenderableInstance_t &instance );
	int DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	bool LODTest(){ return true; }   // NOTE: UNUSED
	void GetRenderBounds( Vector& mins, Vector& maxs );
	void GetRenderBounds_Impl( Vector& mins, Vector& maxs );
	IPVSNotify* GetPVSNotifyInterface();
	IPVSNotify* GetPVSNotifyInterface_Impl();
	void GetRenderBoundsWorldspace( Vector& absMins, Vector& absMaxs );
	void GetRenderBoundsWorldspace_Impl( Vector& absMins, Vector& absMaxs );

	void GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType );
	void GetShadowRenderBounds_Impl( Vector &mins, Vector &maxs, ShadowType_t shadowType );

	// Determine the color modulation amount
	void GetColorModulation( float* color );

	void OnThreadedDrawSetup();
	void OnThreadedDrawSetup_Impl(){}
public:
	bool TestCollision( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	bool TestCollision_Impl( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	bool TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	bool TestHitboxes_Impl( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );

	// To mimic server call convention
	CBaseEntity					*GetOwnerEntity( void ) const;
	void							SetOwnerEntity( CBaseEntity *pOwner );

	CBaseEntity					*GetEffectEntity( void ) const;
	void							SetEffectEntity( CBaseEntity *pEffectEnt );

	bool							IsAbleToHaveFireEffect( void ) const;

	// This function returns a value that scales all damage done by this entity.
	// Use CDamageModifier to hook in damage modifiers on a guy.
	float GetAttackDamageScale( void );

// IClientNetworkable implementation.
public:
	void NotifyShouldTransmit( ShouldTransmitState_t state );
	void NotifyShouldTransmit_Impl( ShouldTransmitState_t state );

	// save out interpolated values
	void PreDataUpdate( DataUpdateType_t updateType );
	void PreDataUpdate_Impl( DataUpdateType_t updateType );
	void PostDataUpdate( DataUpdateType_t updateType );
	void PostDataUpdate_Impl( DataUpdateType_t updateType );
	void OnDataUnchangedInPVS();

	void ValidateModelIndex( void );
	void ValidateModelIndex_Impl( void );

	// pvs info. NOTE: Do not override these!!
	void SetDormant( bool bDormant );
	void SetDormant_Impl( bool bDormant );
	bool IsDormant( void ) const;
	bool IsDormant_Impl( void ) const;

	void OnSetDormant( bool bDormant );
	void OnSetDormant_Impl( bool bDormant ){}

	// Tells the entity that it's about to be destroyed due to the client receiving
	// an uncompressed update that's caused it to destroy all entities & recreate them.
	void SetDestroyedOnRecreateEntities( void );
	void SetDestroyedOnRecreateEntities_Impl( void );

	int GetEFlags() const;
	void SetEFlags( int iEFlags );
	void					AddEFlags( int nEFlagMask );
	void					RemoveEFlags( int nEFlagMask );

	// checks to see if the entity is marked for deletion

	int entindex( void ) const;
	
	// This works for client-only entities and returns the GetEntryIndex() of the entity's handle,
	// so the sound system can get an IClientEntity from it.
	int GetSoundSourceIndex() const;	

	// Server to client message received
	void ReceiveMessage( int classID, bf_read &msg );
	void ReceiveMessage_Impl( int classID, bf_read &msg );

	void* GetDataTableBasePtr();

// IClientThinkable.
public:
	// Called whenever you registered for a think message (with SetNextClientThink).
	void ClientThink();
	void ClientThink_Impl();

	ClientThinkHandle_t GetThinkHandle();
	void SetThinkHandle( ClientThinkHandle_t hThink );

public:

	void AddVar( void *data, InterpolatedVar watcher, int type, bool bSetup=false );
	void RemoveVar( void *data, bool bAssert=true );
	VarMapping_t* GetVarMapping();

	VarMapping_t	m_VarMap;

public:
	// An inline version the game code can use
	CCollisionProperty		*CollisionProp();
	const CCollisionProperty*CollisionProp() const;
	CParticleProperty		*ParticleProp();
	const CParticleProperty *ParticleProp() const;
	CClientAlphaProperty	*AlphaProp();
	const CClientAlphaProperty *AlphaProp() const;

	// Simply here for game shared 
	bool					IsFloating();

	bool ShouldSavePhysics();
	bool ShouldSavePhysics_Impl();

// save/restore stuff
	void OnSave();
	void OnSave_Impl();
	void OnRestore();
	void OnRestore_Impl();
	// capabilities for save/restore
	int ObjectCaps( void );
	int ObjectCaps_Impl( void );
	// only overload these if you have special data to serialize

	bool IsRenderingInFastReflections() const;

private:
	bool ComputeIsRenderingInFastReflections() const;

	// Client code should call this under any circumstances where fast reflection rendering type may change
	void OnFastReflectionRenderingChanged();
	void OnDisableShadowDepthRenderingChanged();
	void OnDisableCSMRenderingChanged();
	void OnShadowDepthRenderingCacheableStateChanged();
	
public:

	// Called after spawn, and in the case of self-managing objects, after load
	bool CreateVPhysics();

	// Convenience routines to init the vphysics simulation for this object.
	// This creates a static object.  Something that behaves like world geometry - solid, but never moves
	IPhysicsObject *VPhysicsInitStatic( void );

	// This creates a normal vphysics simulated object
	IPhysicsObject *VPhysicsInitNormal( SolidType_t solidType, int nSolidFlags, bool createAsleep, solid_t *pSolid = nullptr );

	// This creates a vphysics object with a shadow controller that follows the AI
	// Move the object to where it should be and call UpdatePhysicsShadowToCurrentPosition()
	IPhysicsObject *VPhysicsInitShadow( bool allowPhysicsMovement, bool allowPhysicsRotation, solid_t *pSolid = nullptr );

private:
	// called by all vphysics inits
	bool			VPhysicsInitSetup();
public:

	void			VPhysicsSetObject( IPhysicsObject *pPhysics );
	void			VPhysicsSwapObject( IPhysicsObject *pSwap );
	// destroy and remove the physics object for this entity
	void VPhysicsDestroyObject( void );

	// Purpose: My physics object has been updated, react or extract data
	void VPhysicsUpdate( IPhysicsObject *pPhysics );
	void VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );
	void VPhysicsShadowUpdate( IPhysicsObject *pPhysics );
	void VPhysicsShadowUpdate_Impl( IPhysicsObject *pPhysics ){}
	int VPhysicsGetObjectList( IPhysicsObject **pList, int listMax );
	int VPhysicsGetObjectList_Impl( IPhysicsObject **pList, int listMax );
	bool VPhysicsIsFlesh( void );
	void VPhysicsCompensateForPredictionErrors( const byte *predictedFrame );

// IClientEntity implementation.
public:
	bool SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime );
	bool SetupBones_Impl( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime );
	void SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights );
	void SetupWeights_Impl( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights );
	bool UsesFlexDelayedWeights();
	bool UsesFlexDelayedWeights_Impl(){ return false; }
	void DoAnimationEvents( void );
	void DoAnimationEvents_Impl( void );

	const Vector& GetAbsOrigin( void ) const;
	const Vector& GetAbsOrigin_Impl( void ) const;
	const QAngle& GetAbsAngles( void ) const;
	inline Vector					Forward() const __restrict__; ///< get my forward (+x) vector
	inline Vector					Left() const __restrict__;    ///< get my left    (+y) vector
	inline Vector					Up() const __restrict__;      ///< get my up      (+z) vector

	const Vector&					GetNetworkOrigin() const;
	const QAngle&					GetNetworkAngles() const;

	void SetNetworkOrigin( const Vector& org );
	void SetNetworkAngles( const QAngle& ang );

	void							SetLocalOrigin( const Vector& origin );
	vec_t							GetLocalOriginDim( int iDim ) const;		// You can use the X_INDEX, Y_INDEX, and Z_INDEX defines here.
	void							SetLocalOriginDim( int iDim, vec_t flValue );

	void							SetLocalAngles( const QAngle& angles );
	vec_t							GetLocalAnglesDim( int iDim ) const;		// You can use the X_INDEX, Y_INDEX, and Z_INDEX defines here.
	void							SetLocalAnglesDim( int iDim, vec_t flValue );

	const Vector& GetPrevLocalOrigin() const;
	const QAngle& GetPrevLocalAngles() const;

	// change position, velocity, orientation instantly
	// passing NULL means no change
	void Teleport( const Vector *newPosition, const QAngle *newAngles, const Vector *newVelocity );

	void							SetLocalTransform( const matrix3x4_t &localTransform );

	void							SetModelName( string_t name );
	string_t						GetModelName( void ) const;

	int								GetModelIndex( void ) const;
	void SetModelIndex( int index );

	// These methods return a *world-aligned* box relative to the absorigin of the entity.
	// This is used for collision purposes and is *not* guaranteed
	// to surround the entire entity's visual representation
	// NOTE: It is illegal to ask for the world-aligned bounds for
	// SOLID_BSP objects
	const Vector& WorldAlignMins( ) const;
	const Vector& WorldAlignMaxs( ) const;

	// This defines collision bounds *in whatever space is currently defined by the solid type*
	//	SOLID_BBOX:		World Align
	//	SOLID_OBB:		Entity space
	//	SOLID_BSP:		Entity space
	//	SOLID_VPHYSICS	Not used
	void							SetCollisionBounds( const Vector& mins, const Vector &maxs );

	// NOTE: These use the collision OBB to compute a reasonable center point for the entity
	const Vector& WorldSpaceCenter( ) const;
	const Vector& WorldSpaceCenter_Impl( ) const;

	// FIXME: Do we want this?
	const Vector&					WorldAlignSize( ) const;
	bool							IsPointSized() const;

	// Returns a radius of a sphere 
	// *centered at the world space center* bounding the collision representation 
	// of the entity. NOTE: The world space center *may* move when the entity rotates.
	float							BoundingRadius() const;

	// Used when the collision prop is told to ask game code for the world-space surrounding box
	void ComputeWorldSpaceSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );
	void ComputeWorldSpaceSurroundingBox_Impl( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Returns the entity-to-world transform
	matrix3x4_t						&EntityToWorldTransform();
	const matrix3x4_t				&EntityToWorldTransform() const;

	// Some helper methods that transform a point from entity space to world space + back
	void							EntityToWorldSpace( const Vector &in, Vector *pOut ) const;
	void							WorldToEntitySpace( const Vector &in, Vector *pOut ) const;

	// This function gets your parent's transform. If you're parented to an attachment,
	// this calculates the attachment's transform and gives you that.
	//
	// You must pass in tempMatrix for scratch space - it may need to fill that in and return it instead of 
	// pointing you right at a variable in your parent.
	matrix3x4_t&					GetParentToWorldTransform( matrix3x4_t &tempMatrix );

	void GetVectors(Vector* forward, Vector* right, Vector* up) const;

	// Sets abs angles, but also sets local angles to be appropriate
	void							SetAbsOrigin( const Vector& origin );
 	void							SetAbsAngles( const QAngle& angles );

	void							SetDistanceFade( float flMinDist, float flMaxDist );
	void							SetGlobalFadeScale( float flFadeScale );
	float							GetMinFadeDist( ) const;
	float							GetMaxFadeDist( ) const;
	float							GetGlobalFadeScale( ) const;

	SolidType_t GetSolid( void ) const;
	int GetSolidFlags( void ) const;
	bool							IsSolidFlagSet( int flagMask ) const;
	void							SetSolidFlags( int nFlags );
	void							AddSolidFlags( int nFlags );
	void							RemoveSolidFlags( int nFlags );
	bool							IsSolid() const;

	class CMouthInfo * GetMouth( void );
	class CMouthInfo * GetMouth_Impl( void );

	// Retrieve sound spatialization info for the specified sound on this entity
	// Return false to indicate sound is not audible
	bool GetSoundSpatialization( SpatializationInfo_t& info );
	bool GetSoundSpatialization_Impl( SpatializationInfo_t& info );

	// Attachments
	int LookupAttachment( const char *pAttachmentName );
	int LookupAttachment_Impl( const char *pAttachmentName ){ return -1; }
	bool GetAttachment( int number, matrix3x4_t &matrix );
	bool GetAttachment_Impl( int number, matrix3x4_t &matrix );
	bool GetAttachment( int number, Vector &origin );
	bool GetAttachment_Impl( int number, Vector &origin );
	bool GetAttachment( int number, Vector &origin, QAngle &angles );
	bool GetAttachment_Impl( int number, Vector &origin, QAngle &angles );
	bool ComputeLightingOrigin( int nAttachmentIndex, Vector modelLightingCenter, const matrix3x4_t &matrix, Vector &transformedLightingCenter );
	bool ComputeLightingOrigin_Impl( int nAttachmentIndex, Vector modelLightingCenter, const matrix3x4_t &matrix, Vector &transformedLightingCenter );
	bool GetAttachmentVelocity( int number, Vector &originVel, Quaternion &angleVel );
	bool GetAttachmentVelocity_Impl( int number, Vector &originVel, Quaternion &angleVel );
	void InvalidateAttachments();
	void InvalidateAttachments_Impl(){}

	// Team handling
	CTeam * GetTeam( void );
	int GetTeamNumber( void ) const;
	int GetTeamNumber_Impl( void ) const;
	int GetPendingTeamNumber( void ) const;
	void ChangeTeam( int iTeamNum );
	int GetRenderTeamNumber( void );
	bool InSameTeam( CBaseEntity *pEntity );
	bool InLocalTeam( void );

	// ID Target handling
	bool IsValidIDTarget( void ){ return false; }
	const char * GetIDString( void ){ return ""; };

	// See CSoundEmitterSystem
	// Will return the sound guid. If negative, the guid is unknown (call may be successful or not). 0 if the sound was not emitted. Positive if the guid is valid.
	int		EmitSound( const char *soundname, float soundtime = 0.0f, float *duration = nullptr );  // Override for doing the general case of CPASAttenuationFilter( this ), and EmitSound( filter, entindex(), etc. );
	int		EmitSound( const char *soundname, HSOUNDSCRIPTHASH& handle, float soundtime = 0.0f, float *duration = nullptr );  // Override for doing the general case of CPASAttenuationFilter( this ), and EmitSound( filter, entindex(), etc. );
	void	StopSound( const char *soundname );
	void	StopSound( const char *soundname, HSOUNDSCRIPTHASH& handle );
	void	GenderExpandString( char const *in, char *out, int maxlen );

	void UpdateLastMadeNoiseTime( const char* pszSoundName = nullptr );

	static float GetSoundDuration( const char *soundname, char const *actormodel );

	static bool	GetParametersForSound( const char *soundname, CSoundParameters &params, const char *actormodel );
	static bool	GetParametersForSound( const char *soundname, HSOUNDSCRIPTHASH& handle, CSoundParameters &params, const char *actormodel );

	static int EmitSound( IRecipientFilter& filter, int iEntIndex, const char *soundname, const Vector *pOrigin = nullptr, float soundtime = 0.0f, float *duration = nullptr );
	static int EmitSound( IRecipientFilter& filter, int iEntIndex, const char *soundname, HSOUNDSCRIPTHASH& handle, const Vector *pOrigin = nullptr, float soundtime = 0.0f, float *duration = nullptr );
	static void StopSound( int iEntIndex, const char *soundname );
	static soundlevel_t LookupSoundLevel( const char *soundname );
	static soundlevel_t LookupSoundLevel( const char *soundname, HSOUNDSCRIPTHASH& handle );

	static int EmitSound( IRecipientFilter& filter, int iEntIndex, const EmitSound_t & params );
	static int EmitSound( IRecipientFilter& filter, int iEntIndex, const EmitSound_t & params, HSOUNDSCRIPTHASH& handle );

	static void StopSound( int iEntIndex, int iChannel, const char *pSample, bool bIsStoppingSpeakerSound = false );

	static void EmitAmbientSound( int entindex, const Vector& origin, const char *soundname, int flags = 0, float soundtime = 0.0f, float *duration = nullptr );

	// These files need to be listed in scripts/game_sounds_manifest.txt
	static HSOUNDSCRIPTHASH PrecacheScriptSound( const char *soundname );
	static void PrefetchScriptSound( const char *soundname );

	// For each client who appears to be a valid recipient, checks the client has disabled CC and if so, removes them from 
	//  the recipient list.
	static void RemoveRecipientsIfNotCloseCaptioning( CRecipientFilter& filter );
	static void EmitCloseCaption( IRecipientFilter& filter, int entindex, char const *token, std::vector< Vector >& soundorigins, float duration, bool warnifmissing = false );

	// Moves all aiments into their correct position for the frame
	static void	MarkAimEntsDirty();
	static void CalcAimEntPositions();

	static bool IsPrecacheAllowed();
	static void SetAllowPrecache( bool allow );

	static bool m_bAllowPrecache;

	static bool IsSimulatingOnAlternateTicks();

public:
	static bool	sm_bAccurateTriggerBboxChecks;	// SOLID_BBOX entities do a fully accurate trigger vs bbox check when this is set

// CBaseEntity local functions
public:

	void UpdatePartitionListEntry();
	void UpdatePartitionListEntry_Impl();

	// This can be used to setup the entity as a client-only entity. 
	// Override this to perform per-entity clientside setup
	bool InitializeAsClientEntity( const char *pszModelName, bool bRenderWithViewModels );
	bool InitializeAsClientEntity_Impl( const char *pszModelName, bool bRenderWithViewModels );

	// This function gets called on all client entities once per simulation phase. If the entity
	// is in the simulate list.  It dispatches events like OnDataChanged()
	// return false if this entity no longer needs to simulate, true otherwise
	bool Simulate();
	bool Simulate_Impl(){ return false; }

	// This event is triggered during the simulation phase if an entity's data has changed. It is 
	// better to hook this instead of PostDataUpdate() because in PostDataUpdate(), server entity origins
	// are incorrect and attachment points can't be used.
	void OnDataChanged( DataUpdateType_t type );
	void OnDataChanged_Impl( DataUpdateType_t type );

	// This is called once per frame before any data is read in from the server.
	void OnPreDataChanged( DataUpdateType_t type );
	void OnPreDataChanged_Impl( DataUpdateType_t type );

	bool IsStandable() const;
	bool IsBSPModel() const;

	// If this is a vehicle, returns the vehicle interface

	// Returns the aiment render origin + angles
	void GetAimEntOrigin( IClientEntity *pAttachedTo, Vector *pAbsOrigin, QAngle *pAbsAngles );
	void GetAimEntOrigin_Impl( IClientEntity *pAttachedTo, Vector *pAbsOrigin, QAngle *pAbsAngles );
	
	// get network origin from previous update
	const Vector& GetOldOrigin();

	// Methods relating to traversing hierarchy
	CBaseEntity *GetMoveParent( void ) const;
	CBaseEntity *GetRootMoveParent();
	CBaseEntity *FirstMoveChild( void ) const;
	CBaseEntity *NextMovePeer( void ) const;

	inline ClientEntityHandle_t		GetClientHandle() const	{ return ClientEntityHandle_t( m_RefEHandle ); }
	inline bool						IsServerEntity( void ) const;

	void							RenderForceOpaquePass( bool bEnable );
	bool							IsRenderForceOpaquePass() const;
	void							RenderWithViewModels( bool bEnable );
	bool							IsRenderingWithViewModels() const;
	void							DisableCachedRenderBounds( bool bDisabled );
	bool							IsCachedRenderBoundsDisabled() const;

	// NOTE: The goal of this function is different from IsTranslucent().
	// Here, we need to determine whether a renderable is inherently translucent
	// when run-time alpha modulation or any other game code is not taken into account
	RenderableTranslucencyType_t ComputeTranslucencyType( );
	RenderableTranslucencyType_t ComputeTranslucencyType_Impl( );
	uint8 OverrideAlphaModulation( uint8 nAlpha );
	uint8 OverrideAlphaModulation_Impl( uint8 nAlpha ){ return nAlpha; }
	uint8 OverrideShadowAlphaModulation( uint8 nAlpha ){ return nAlpha; }
	
	// Client code should call this under any circumstances where translucency type may change
	void							OnTranslucencyTypeChanged();

	// Client code should call this under any circumstances where splitscreen rendering may change
	void							OnSplitscreenRenderingChanged();

	void GetToolRecordingState( KeyValues *msg );
	void GetToolRecordingState_Impl( KeyValues *msg );
	void CleanupToolRecordingState( KeyValues *msg );
	void CleanupToolRecordingState_Impl( KeyValues *msg );

	// The value returned by here determines whether or not (and how) the entity
	// is put into the spatial partition.
	CollideType_t GetCollideType( void );
	CollideType_t GetCollideType_Impl( void );

	bool ShouldDraw();
	bool ShouldDraw_Impl();
	inline	bool					IsVisible() const;
	inline bool						IsVisibleToAnyPlayer() const;
			void					UpdateVisibility();
			void					UpdateVisibility_Impl();
	
	// Totally sucky, but I can't think of a better way of doing this
	// without changing zillions of ShouldDraw calls.
	bool ShouldSuppressForSplitScreenPlayer( int nSlot );
	bool ShouldSuppressForSplitScreenPlayer_Impl( int nSlot ){ return false; }

	// Returns true if the entity changes its position every frame on the server but it doesn't
	// set animtime. In that case, the client returns true here so it copies the server time to
	// animtime in OnDataChanged and the position history is correct for interpolation.
	bool IsSelfAnimating();
	bool IsSelfAnimating_Impl();

	// Set appropriate flags and store off data when these fields are about to change
	void OnLatchInterpolatedVariables( int flags );
	// For predictable entities, stores last networked value
	void							OnStoreLastNetworkedValue();

	// Initialize things given a new model.
	CStudioHdr * OnNewModel();
	CStudioHdr * OnNewModel_Impl();
	void OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	void OnNewParticleEffect_Impl( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );
	void OnParticleEffectDeleted_Impl( CNewParticleEffect *pParticleEffect );

	bool							IsSimulatedEveryTick() const;
	bool							IsAnimatedEveryTick() const;
	void							SetSimulatedEveryTick( bool sim );
	void							SetAnimatedEveryTick( bool anim );

	void							Interp_Reset( VarMapping_t *map );
	void ResetLatched();
	void ResetLatched_Impl();
	
	float							GetInterpolationAmount( int flags );
	float							GetLastChangeTime( int flags );

	//Get the time we would pass as an input to our interpolators
	float							GetEffectiveInterpolationCurTime( float currentTime );

	// Interpolate the position for rendering
	bool Interpolate( float currentTime );
	bool Interpolate_Impl( float currentTime );

	// Did the object move so far that it shouldn't interpolate?
	bool							Teleported( void );
	// Is this a submodel of the world ( *1 etc. in name ) ( brush models only )
	bool IsSubModel( void );
	// Deal with EF_* flags
	bool CreateLightEffects( void );
	bool CreateLightEffects_Impl( void );

	void							AddToAimEntsList();
	void							RemoveFromAimEntsList();

	// Reset internal fields
	void Clear( void );
	void Clear_Impl( void );
	// Helper to draw raw brush models
	int DrawBrushModel( bool bTranslucent, int nFlags, bool bTwoPass );

	// returns the material animation start time
	float GetTextureAnimationStartTime();
	// Indicates that a texture animation has wrapped
	void TextureAnimationWrapped();

	// Set the next think time. Pass in CLIENT_THINK_ALWAYS to have Think() called each frame.
	void SetNextClientThink( float nextThinkTime );

	// anything that has health can override this...
	void SetHealth(int iHealth);
	void SetHealth_Impl(int iHealth){}
	int GetHealth() const;
	int GetHealth_Impl() const{ return 0; }
	int GetMaxHealth() const;
	int GetMaxHealth_Impl() const{ return 1; }

	// Returns the health fraction
	float							HealthFraction() const;

	// Should this object cast shadows?
	ShadowType_t ShadowCastType();
	ShadowType_t ShadowCastType_Impl();

	// Should this object receive shadows?
	bool ShouldReceiveProjectedTextures( int flags );
	bool ShouldReceiveProjectedTextures_Impl( int flags );

	// Shadow-related methods
	bool IsShadowDirty( );
	void MarkShadowDirty( bool bDirty );
	IClientRenderable * GetShadowParent();
	IClientRenderable * FirstShadowChild();
	IClientRenderable * NextShadowPeer();

	// Sets up a render handle so the leaf system will draw this entity.
	void							AddToLeafSystem();
	void							AddToLeafSystem( bool bRenderWithViewModels );
	// remove entity form leaf system again
	void							RemoveFromLeafSystem();	

	// A method to apply a decal to an entity
	void AddDecal( const Vector& rayStart, const Vector& rayEnd,
										const Vector& decalCenter, int hitbox, int decalIndex, bool doTrace, trace_t& tr, int maxLODToDecal = ADDDECAL_TO_ALL_LODS, const Vector *saxis = nullptr, int nAdditionalDecalFlags = 0 );
	// A method to remove all decals from an entity
	void							RemoveAllDecals( void );

	// Is this a brush model?
	bool							IsBrushModel() const;

	// A random value 0-1 used by proxies to make sure they're not all in sync
	float							ProxyRandomValue() const { return m_flProxyRandomValue; }
	void							SetProxyRandomValue( float flNewValue ) { m_flProxyRandomValue = flNewValue; }

	// The spawn time of this entity
	float							SpawnTime() const { return m_flSpawnTime; }

	bool IsClientCreated( void ) const;
	bool IsClientCreated_Impl( void ) const;

	void UpdateOnRemove( void );
	void UpdateOnRemove_Impl( void );

	void SUB_Remove( void );
	void SUB_Remove_Impl( void );

	// Prediction stuff
	/////////////////
	void							CheckInitPredictable( const char *context );
	void							CheckShutdownPredictable( const char *context );
	CBasePlayer * GetPredictionOwner( void );
	CBasePlayer * GetPredictionOwner_Impl( void );

	void							AllocateIntermediateData( void );
	void							DestroyIntermediateData( void );
	void							ShiftIntermediateDataForward( int slots_to_remove, int previous_last_slot );
	void							ShiftFirstPredictedIntermediateDataForward( int slots_to_remove );
	void							ShiftIntermediateData_TickAdjust( int delta, int last_slot );

	void							*GetPredictedFrame( int framenumber );
	void							*GetFirstPredictedFrame( int framenumber ); //similar to GetPredictedFrame() but only stores the results from the first prediction of each command
	void							GetUnacknowledgedPredictedFrameRange( int &iStart, int &iEnd ); //Get the range of predicted frames we may restore from at any moment.
	void							*GetOriginalNetworkDataObject( void );
	bool							IsIntermediateDataAllocated( void ) const;

	void InitPredictable( CBasePlayer *pOwner );
	void							ShutdownPredictable( void );
	int								GetSplitUserPlayerPredictionSlot();

	void SetPredictable( bool state );
	void SetPredictable_Impl( bool state );
	bool							GetPredictable( void ) const;
	void							PreEntityPacketReceived( int commands_acknowledged );
	void							PostEntityPacketReceived( void );
	bool							PostNetworkDataReceived( int commands_acknowledged );
	void HandlePredictionError( bool bErrorInThisEntity );
	bool PredictionErrorShouldResetLatchedForAllPredictables( void );
	bool PredictionErrorShouldResetLatchedForAllPredictables_Impl( void ){ return true; } //legacy behavior is that any prediction error causes all predictables to reset latched
	bool PredictionIsPhysicallySimulated( void );
	bool PredictionIsPhysicallySimulated_Impl( void ){ return false; } //by default, all prediction is driven by player commands, return true if your prediction is based on server simulation ticks
	bool							GetPredictionEligible( void ) const;
	void							SetPredictionEligible( bool canpredict );

	enum
	{
		SLOT_ORIGINALDATA = -1,
	};

	void							SaveData( const char *context, int slot, int type );
	void							RestoreData( const char *context, int slot, int type );

	// Called after restoring data into prediction slots. This function is used in place of proxies
	// on the variables, so if some variable like m_nModelIndex needs to update other state (like 
	// the model pointer), it is done here.
	void OnPostRestoreData();

	char const * DamageDecal( int bitsDamageType, int gameMaterial );
	void DecalTrace( trace_t *pTrace, char const *decalName );
	void ImpactTrace( trace_t *pTrace, int iDamageType, const char *pCustomImpactName );
	void ImpactTrace_Impl( trace_t *pTrace, int iDamageType, const char *pCustomImpactName );

	bool ShouldPredict( void );
	bool ShouldPredict_Impl( void ){ return false; };
	
	// interface function pointers
	union{
		// Doing this lame union to force the compiler to properly align the
		// member function pointer to at least 16-bytes for warning control.
		void							(CBaseEntity::*m_pfnThink)(void);
		char						__dont_use_me_pad[16];
	};
	void Think( void );
	void Think_Impl( void );

	void							PhysicsDispatchThink( BASEPTR thinkFunc );
	
	// Toggle the visualization of the entity's abs/bbox
	enum
	{
		VISUALIZE_COLLISION_BOUNDS		= 0x1,
		VISUALIZE_SURROUNDING_BOUNDS	= 0x2,
		VISUALIZE_RENDER_BOUNDS			= 0x4,
	};

	void							ClearBBoxVisualization( void );
	void							ToggleBBoxVisualization( int fVisFlags );
	void							DrawBBoxVisualizations( void );

	bool PreRender( int nSplitScreenPlayerSlot );
	bool PreRender_Impl( int nSplitScreenPlayerSlot );

	bool							IsViewEntity() const;

// Methods implemented on both client and server
public:
	void							SetSize( const Vector &vecMin, const Vector &vecMax ); // UTIL_SetSize( pev, mins, maxs );
	char const * GetClassname( void );
	char const						*GetDebugName( void );
	const char * GetPlayerName() const{ return nullptr; }
	static int						PrecacheModel( const char *name ); 
	static bool						PrecacheSound( const char *name );
	static void						PrefetchSound( const char *name );
	void							Remove( ); // UTIL_Remove( this );

public:

	// Returns the attachment point index on our parent that our transform is relative to.
	// 0 if we're relative to the parent's absorigin and absangles.
	unsigned char			GetParentAttachment() const;

	// Externalized data objects ( see sharreddefs.h for DataObjectType_t )
	bool					HasDataObjectType( int type ) const;
	void					AddDataObjectType( int type );
	void					RemoveDataObjectType( int type );

	void					*GetDataObject( int type );
	void					*CreateDataObject( int type );
	void					DestroyDataObject( int type );
	void					DestroyAllDataObjects( void );

	// Determine approximate velocity based on updates from server
	void EstimateAbsVelocity( Vector& vel );
	void EstimateAbsVelocity_Impl( Vector& vel );

	// The player drives simulation of this entity
	void					SetPlayerSimulated( CBasePlayer *pOwner );
	bool					IsPlayerSimulated( void ) const;
	CBasePlayer				*GetSimulatingPlayer( void );
	void					UnsetPlayerSimulated( void );

	// Sorry folks, here lies TF2-specific stuff that really has no other place to go
	bool CanBePoweredUp( void ){ return false; }
	bool AttemptToPowerup( int iPowerup, float flTime, float flAmount = 0, CBaseEntity *pAttacker = nullptr, CDamageModifier *pDamageModifier = nullptr ){ return false; }

	void					SetCheckUntouch( bool check );
	bool					GetCheckUntouch() const;

	bool IsCurrentlyTouching( void ) const;

	void StartTouch( CBaseEntity *pOther );
	void StartTouch_Impl( CBaseEntity *pOther );
	void Touch( CBaseEntity *pOther );
	void EndTouch( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );

	void (CBaseEntity ::*m_pfnTouch)( CBaseEntity *pOther );

	void					PhysicsStep( void );

protected:
	static bool				sm_bDisableTouchFuncs;	// Disables PhysicsTouch and PhysicsStartTouch function calls

	[[= ks::reflect::Net{} ]] bool					m_bIsAutoaimTarget;

public:
	touchlink_t				*PhysicsMarkEntityAsTouched( CBaseEntity *other );
	void					PhysicsTouch( CBaseEntity *pentOther );
	void					PhysicsStartTouch( CBaseEntity *pentOther );

	// HACKHACK:Get the trace_t from the last physics touch call (replaces the even-hackier global trace vars)
	static const trace_t	&GetTouchTrace( void );

	// FIXME: Should be private, but I can't make em private just yet
	void					PhysicsImpact( CBaseEntity *other, trace_t &trace );
 	void					PhysicsMarkEntitiesAsTouching( CBaseEntity *other, trace_t &trace );
	void					PhysicsMarkEntitiesAsTouchingEventDriven( CBaseEntity *other, trace_t &trace );
	void					PhysicsTouchTriggers( const Vector *pPrevAbsOrigin = nullptr );

	// Physics helper
	static void				PhysicsRemoveTouchedList( CBaseEntity *ent );
	static void				PhysicsNotifyOtherOfUntouch( CBaseEntity *ent, CBaseEntity *other );
	static void				PhysicsRemoveToucher( CBaseEntity *other, touchlink_t *link );

	groundlink_t			*AddEntityToGroundList( CBaseEntity *other );
	void					PhysicsStartGroundContact( CBaseEntity *pentOther );

	static void				PhysicsNotifyOtherOfGroundRemoval( CBaseEntity *ent, CBaseEntity *other );
	static void				PhysicsRemoveGround( CBaseEntity *other, groundlink_t *link );
	static void				PhysicsRemoveGroundList( CBaseEntity *ent );

	void					StartGroundContact( CBaseEntity *ground );
	void					EndGroundContact( CBaseEntity *ground );

	void					SetGroundChangeTime( float flTime );
	float					GetGroundChangeTime( void );

	// Remove this as ground entity for all object resting on this object
	void					WakeRestingObjects();
	bool					HasNPCsOnIt();

	bool					PhysicsCheckWater( void );
	void					PhysicsCheckVelocity( void );
	void					PhysicsAddHalfGravity( float timestep );
	void					PhysicsAddGravityMove( Vector &move );

	unsigned int PhysicsSolidMaskForEntity( void ) const;
	unsigned int PhysicsSolidMaskForEntity_Impl( void ) const;

	void					SetGroundEntity( CBaseEntity *ground );
	CBaseEntity			*GetGroundEntity( void );
	CBaseEntity			*GetGroundEntity( void ) const { return const_cast<CBaseEntity *>(this)->GetGroundEntity(); }

	void					PhysicsPushEntity( const Vector& push, trace_t *pTrace );
	void					PhysicsCheckWaterTransition( void );

	// Performs the collision resolution for fliers.
	void					PerformFlyCollisionResolution( trace_t &trace, Vector &move );
	void					ResolveFlyCollisionBounce( trace_t &trace, Vector &vecVelocity, float flMinTotalElasticity = 0.0f );
	void					ResolveFlyCollisionSlide( trace_t &trace, Vector &vecVelocity );
	void					ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity );

	void					PhysicsCheckForEntityUntouch( void );

	// Creates the shadow (if it doesn't already exist) based on shadow cast type
	void					CreateShadow();

	// Destroys the shadow; causes its type to be recomputed if the entity doesn't go away immediately.
	void					DestroyShadow();

protected:
		// think function handling
	enum thinkmethods_t
	{
		THINK_FIRE_ALL_FUNCTIONS,
		THINK_FIRE_BASE_ONLY,
		THINK_FIRE_ALL_BUT_BASE,
	};
public:

	// Unlinks from hierarchy
	// Set the movement parent. Your local origin and angles will become relative to this parent.
	// If iAttachment is a valid attachment on the parent, then your local origin and angles 
	// are relative to the attachment on this entity.
	void SetParent( CBaseEntity *pParentEntity, int iParentAttachment=0 );

	bool					PhysicsRunThink( thinkmethods_t thinkMethod = THINK_FIRE_ALL_FUNCTIONS );
	bool					PhysicsRunSpecificThink( int nContextIndex, BASEPTR thinkFunc );

	void PhysicsSimulate( void );
	void PhysicsSimulate_Impl( void );
	bool IsAlive( void ) const;

	bool							IsInWorld( void ) { return true; }

	bool							IsWorld() const { return entindex() == 0; }
	/////////////////

	bool ShouldRegenerateOriginFromCellBits() const;
	bool ShouldRegenerateOriginFromCellBits_Impl() const;

	bool IsPlayer( void ) const;
	bool IsPlayer_Impl( void ) const{ return false; };
	bool IsWeaponWorldModel( void ) const;
	bool IsWeaponWorldModel_Impl( void ) const{ return false; };
	bool IsBaseCombatCharacter( void );
	bool IsBaseCombatCharacter_Impl( void ){ return false; };
	//virtual bool					IsGrenadeProjectile( void ) { return false; };
	CBaseCombatCharacter * MyCombatCharacterPointer( void );
	CBaseCombatCharacter * MyCombatCharacterPointer_Impl( void ){ return nullptr; }
	bool IsNPC( void ){ return false; }

	bool IsSprite( void ) const;
	bool IsSprite_Impl( void ) const{ return false; }
	bool IsProp( void ) const;
	bool IsProp_Impl( void ) const{ return false; }

	// TF2 specific
	bool IsBaseObject( void ) const{ return false; }
	bool IsBaseCombatWeapon( void ) const;
	bool IsBaseCombatWeapon_Impl( void ) const{ return false; }
	class CBaseCombatWeapon * MyCombatWeaponPointer();
	class CBaseCombatWeapon * MyCombatWeaponPointer_Impl(){ return nullptr; }

	// Entities like the player, weapon models, and view models have special logic per-view port related to visibility and the model to be used, etc.
	bool ShouldDrawForSplitScreenUser( int nSlot );
	void							SetBlurState( bool bShouldBlur );
	bool IsBlurred( void );

	bool IsBaseTrain( void ) const;
	bool IsBaseTrain_Impl( void ) const{ return false; }

	// Returns the eye point + angles (used for viewing + shooting)
	Vector EyePosition( void );
	Vector EyePosition_Impl( void );
	const QAngle& EyeAngles( void );
	const QAngle& EyeAngles_Impl( void );		// Direction of eyes
	const QAngle& LocalEyeAngles( void );
	const QAngle& LocalEyeAngles_Impl( void );	// Direction of eyes in local space (pl.v_angle)
	
	// position of ears
	Vector EarPosition( void );
	Vector EarPosition_Impl( void );

	Vector	EyePosition( void ) const;			// position of eyes
	const QAngle &EyeAngles( void ) const;		// Direction of eyes in world space
	const QAngle &LocalEyeAngles( void ) const;	// Direction of eyes
	Vector	EarPosition( void ) const;			// position of ears

	// Called by physics to see if we should avoid a collision test....
	bool ShouldCollide( int collisionGroup, int contentsMask ) const;

	// Sets physics parameters
	void				SetFriction( float flFriction );


	// Sets the model from a model index 
	void				SetModelByIndex( int nModelIndex );

	// Set model... (NOTE: Should only be used by client-only entities
	// Returns false if the model name is bogus
	bool				SetModel( const char *pModelName );

	void SetModelPointer( const model_t *pModel );
	void SetModelPointer_Impl( const model_t *pModel );

	// Access movetype and solid.
	void				SetMoveType( MoveType_t val, MoveCollide_t moveCollide = MOVECOLLIDE_DEFAULT );	// Set to one of the MOVETYPE_ defines.
	void				SetSolid( SolidType_t val );	// Set to one of the SOLID_ defines.

	// NOTE: Setting the abs velocity in either space will cause a recomputation
	// in the other space, so setting the abs velocity will also set the local vel
	void				SetLocalVelocity( const Vector &vecVelocity );
	void				SetAbsVelocity( const Vector &vecVelocity );
	const Vector&		GetAbsVelocity( ) const;

	void				ApplyLocalVelocityImpulse( const Vector &vecImpulse );
	void				ApplyAbsVelocityImpulse( const Vector &vecImpulse );
	void				ApplyLocalAngularVelocityImpulse( const AngularImpulse &angImpulse );

	// NOTE: Setting the abs velocity in either space will cause a recomputation
	// in the other space, so setting the abs velocity will also set the local vel
	void				SetLocalAngularVelocity( const QAngle &vecAngVelocity );

//	void				SetAbsAngularVelocity( const QAngle &vecAngAbsVelocity );
//	const QAngle&		GetAbsAngularVelocity( ) const;


	const Vector & GetViewOffset() const;
	void SetViewOffset( const Vector& v );

	void GetGroundVelocityToApply( Vector &vecGroundVel );
	void GetGroundVelocityToApply_Impl( Vector &vecGroundVel ){ vecGroundVel = vec3_origin; }

	// Invalidates the abs state of all children
	void InvalidatePhysicsRecursive( int nChangeFlags );

	ClientRenderHandle_t	GetRenderHandle() const;

	void				SetRemovalFlag( bool bRemove );

	bool				HasSpawnFlags( int nFlags ) const;

	// Effects...
	bool				IsEffectActive( int nEffectMask ) const;
	void				AddEffects( int nEffects );
	void				RemoveEffects( int nEffects );
	int					GetEffects( void ) const;
	void				ClearEffects( void );
	void				SetEffects( int nEffects );

	// Computes the abs position of a point specified in local space
	void				ComputeAbsPosition( const Vector &vecLocalPosition, Vector *pAbsPosition );

	// Computes the abs position of a direction specified in local space
	void				ComputeAbsDirection( const Vector &vecLocalDirection, Vector *pAbsDirection );

	// These methods encapsulate MOVETYPE_FOLLOW, which became obsolete
	void				FollowEntity( CBaseEntity *pBaseEntity, bool bBoneMerge = true );
	void				StopFollowingEntity( );	// will also change to MOVETYPE_NONE
	bool IsFollowingEntity();
	bool IsFollowingEntity_Impl();
	CBaseEntity			*GetFollowedEntity();

	// For shadows rendering the correct body + sequence...
	int GetBody();
	int GetBody_Impl(){ return 0; }
	int GetSkin();
	int GetSkin_Impl(){ return 0; }

	const Vector &ScriptGetForward( void ) { static Vector vecForward; GetVectors( &vecForward, nullptr, nullptr ); return vecForward; }
	const Vector &ScriptGetLeft( void ) { static Vector vecLeft; GetVectors( nullptr, &vecLeft, nullptr ); return vecLeft; }
	const Vector &ScriptGetUp( void ) { static Vector vecUp; GetVectors( nullptr, nullptr, &vecUp ); return vecUp; }

	// Stubs on client
	void	NetworkStateManualMode( bool activate )		{ }
	void	NetworkStateChanged()						{ }
	void	NetworkStateChanged( void *pVar )			{ }
	void	NetworkStateSetUpdateInterval( float N )	{ }
	void	NetworkStateForceUpdate()					{ }

	// Think functions with contexts
	int		RegisterThinkContext( const char *szContext );
	BASEPTR	ThinkSet( BASEPTR func, float flNextThinkTime = 0, const char *szContext = nullptr );
	void	SetNextThink( float nextThinkTime, const char *szContext = nullptr );
	float	GetNextThink( const char *szContext = nullptr );
	float	GetLastThink( const char *szContext = nullptr );
	int		GetNextThinkTick( const char *szContext = nullptr );
	int		GetLastThinkTick( const char *szContext = nullptr );
	
	// These set entity flags (EFL_*) to help optimize queries
	void	CheckHasThinkFunction( bool isThinkingHint = false );
	void	CheckHasGamePhysicsSimulation();
	bool	WillThink();
	bool	WillSimulateGamePhysics();
	int		GetFirstThinkTick();	// get first tick thinking on any context

	float	GetAnimTime() const;
	void	SetAnimTime( float at );

	float	GetSimulationTime() const;
	void	SetSimulationTime( float st );

	int		GetCreationTick() const;

	// Gets the model instance + shadow handle
	ModelInstanceHandle_t GetModelInstance(){ return m_ModelInstance; }
	void SetModelInstance( ModelInstanceHandle_t hInstance) { m_ModelInstance = hInstance; }
	bool SnatchModelInstance( CBaseEntity * pToEntity );
	ClientShadowHandle_t GetShadowHandle() const{ return m_ShadowHandle; }
	ClientRenderHandle_t& RenderHandle();

	void CreateModelInstance();

	// Sets the origin + angles to match the last position received
	void MoveToLastReceivedPosition( bool force = false );

	bool IsAutoaimTarget( void ) const;

protected:
	// Only meant to be called from subclasses
	void DestroyModelInstance();

	// Interpolate entity
	static void ProcessTeleportList();
	static void ProcessInterpolatedList();
	static void CheckInterpolatedVarParanoidMeasurement();

	// overrideable rules if an entity should interpolate
	public:
	bool ShouldInterpolate();
	bool ShouldInterpolate_Impl();
protected:

	// Call this in OnDataChanged if you don't chain it down!
	void MarkMessageReceived();

	// Gets the last message time
	float	GetLastMessageTime() const		{ return m_flLastMessageTime; }

	// For non-players
	int	PhysicsClipVelocity (const Vector& in, const Vector& normal, Vector& out, float overbounce );

protected:
	// Two part guts of Interpolate(). Shared with CBaseAnimating.
	enum
	{
		INTERPOLATE_STOP=0,
		INTERPOLATE_CONTINUE
	};

	// Returns INTERPOLATE_STOP or INTERPOLATE_CONTINUE.
	// bNoMoreChanges is set to 1 if you can call RemoveFromInterpolationList on the entity.
	int BaseInterpolatePart1( float &currentTime, Vector &oldOrigin, QAngle &oldAngles, int &bNoMoreChanges );
	void BaseInterpolatePart2( Vector &oldOrigin, QAngle &oldAngles, int nChangeFlags );

public:
	// Accessors for above
	static int						GetPredictionRandomSeed( void );
	static void						SetPredictionRandomSeed( const CUserCmd *cmd );
	static CBasePlayer				*GetPredictionPlayer( void );
	static void						SetPredictionPlayer( CBasePlayer *player );
	static void						CheckCLInterpChanged();

	// Collision group accessors
	int GetCollisionGroup() const;
	void SetCollisionGroup( int collisionGroup );
	void							CollisionRulesChanged();

	static CBaseEntity				*Instance( int iEnt );
	// Doesn't do much, but helps with trace results
	static CBaseEntity				*Instance( IClientEntity *ent );
	static CBaseEntity				*Instance( CBaseHandle hEnt );
	// For debugging shared code
	static bool						IsServer( void );
	static bool						IsClient( void );
	static char const				*GetDLLType( void );
	static void	SetAbsQueriesValid( bool bValid );
	static bool IsAbsQueriesValid( void );

	// Enable/disable abs recomputations on a stack.
	static void PushEnableAbsRecomputations( bool bEnable );
	static void PopEnableAbsRecomputations();

	// This requires the abs recomputation stack to be empty and just sets the global state. 
	// It should only be used at the scope of the frame loop.
	static void EnableAbsRecomputations( bool bEnable );		
	
	static bool IsAbsRecomputationsEnabled( void );

	static void PreRenderEntities( int nSplitScreenPlayerSlot );
	static void PurgeRemovedEntities();
	static void SimulateEntities();

	//A queue that processes after we simulate all client entities. For operations that modify the simulate list (portal ghostrenderables)
	static CCallQueue *				GetSimulateCallQueue( void );

	// Bloat the culling bbox past the parent ent's bbox in local space if EF_BONEMERGE_FASTCULL is set.
	void BoneMergeFastCullBloat( Vector &localMins, Vector &localMaxs, const Vector &thisEntityMins, const Vector &thisEntityMaxs ) const;
	void BoneMergeFastCullBloat_Impl( Vector &localMins, Vector &localMaxs, const Vector &thisEntityMins, const Vector &thisEntityMaxs ) const;

	// Accessors for color.
	const color24 GetRenderColor() const;
	byte GetRenderColorR() const;
	byte GetRenderColorG() const;
	byte GetRenderColorB() const;
	byte GetRenderAlpha() const;
	void SetRenderColor( byte r, byte g, byte b );
	void SetRenderColorR( byte r );
	void SetRenderColorG( byte g );
	void SetRenderColorB( byte b );
	void SetRenderAlpha( byte a );

	void SetRenderMode( RenderMode_t nRenderMode, bool bForceUpdate = false );
	RenderMode_t GetRenderMode() const;

	void SetRenderFX( RenderFx_t nRenderFX, float flStartTime = std::numeric_limits<float>::max(), float flDuration = 0.0f );
	RenderFx_t GetRenderFX() const;

	// Returns true if there was a change.
	bool SetCellBits( int cellbits = CELL_BASEENTITY_ORIGIN_CELL_BITS );

	static void RecvProxy_CellBits( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_CellX( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_CellY( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_CellZ( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_CellOrigin( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_CellOriginXY( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_CellOriginZ( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxyOldSpottedByMask( const CRecvProxyData *pData, void *pStruct, void *pOut );

	const char	*GetEntityName();

public:	

	// Determine what entity this corresponds to
	int								index;	

	// Entity flags that are only for the client (ENTCLIENTFLAG_ defines).
	unsigned short					m_EntClientFlags;

private:
	
	// Model for rendering
	const model_t					*model;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_ClrRender, ks::reflect::WireSide::Recv>{} ]] ks::net::color<> m_clrRender{ this };

public:
protected: // Cell data is available to derived classes for RecvProxy issues
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<CBaseEntity::RecvProxy_CellBits, ks::reflect::WireSide::Recv>{} ]] int								m_cellbits;
	int								m_cellwidth;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<CBaseEntity::RecvProxy_CellX, ks::reflect::WireSide::Recv>{} ]] int								m_cellX;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<CBaseEntity::RecvProxy_CellY, ks::reflect::WireSide::Recv>{} ]] int								m_cellY;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<CBaseEntity::RecvProxy_CellZ, ks::reflect::WireSide::Recv>{} ]] int								m_cellZ;
	Vector							m_vecCellOrigin; // cached cell offset position
// BEGIN PREDICTION DATA COMPACTION (these fields are together to allow for faster copying in prediction system)
// FTYPEDESC_INSENDTABLE STUFF
private:
	// A random value used by material proxies for each model instance.
	float							m_flProxyRandomValue;

	// For client/server entities, true if the entity goes outside the PVS.
	// Unused for client only entities.
	bool							m_bDormant;

	bool							m_bCanUseBrushModelFastPath;

// FTYPEDESC_INSENDTABLE STUFF (end)
private:
	// Effects to apply
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_EffectFlags, ks::reflect::WireSide::Recv>{} ]] int								m_fEffects;
public:
	// Team Handling
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{} ]] int								m_iTeamNum;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{} ]] int								m_iPendingTeamNum;
	int								m_nNextThinkTick;
	int								m_iHealth;
private:
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_NOERRORCHECK } ]] [[= ks::reflect::Net{ .wire = "m_angRotation" } ]] QAngle							m_angNetworkAngles;

	// Last values to come over the wire. Used for interpolation.
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = coordTolerance } ]] [[= ks::reflect::Net{ .wire = "m_vecOrigin" } ]] [[= ks::reflect::Proxy<CBaseEntity::RecvProxy_CellOrigin, ks::reflect::WireSide::Recv>{} ]] Vector							m_vecNetworkOrigin;

	// The moveparent received from networking data
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int, .wire = "moveparent" } ]] [[= ks::reflect::Proxy<RecvProxy_IntToMoveParent, ks::reflect::WireSide::Recv>{} ]] CHandle<CBaseEntity>			m_hNetworkMoveParent;
	// The owner!
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{} ]] EHANDLE							m_hOwnerEntity;

	[[= ks::reflect::Net{} ]] char							m_iName[MAX_PATH];

public:
	// Object model index
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } ]] [[= ks::reflect::Net{} ]] short							m_nModelIndex;
private:
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{} ]] unsigned char					m_nRenderFX;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{} ]] unsigned char 					m_nRenderMode;

public:
	char							m_lifeState;

// END PREDICTION DATA COMPACTION
public:

public:
	// Time animation sequence or frame was last changed
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int, .table = "DT_AnimTimeMustBeFirst" } ]] [[= ks::reflect::Proxy<RecvProxy_AnimTime, ks::reflect::WireSide::Recv>{} ]] float							m_flAnimTime;
	float							m_flOldAnimTime;

	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int } ]] [[= ks::reflect::Proxy<RecvProxy_SimulationTime, ks::reflect::WireSide::Recv>{} ]] float							m_flSimulationTime;
	float							m_flOldSimulationTime;
	
private:
	unsigned char 					m_nOldRenderMode;

public:
	// Used to store the state we were added to the BSP as, so it can
	// reinsert the entity if the state changes.
	ClientRenderHandle_t			m_hRender;	// link into spatial partition
	std::bitset< MAX_SPLITSCREEN_PLAYERS > m_VisibilityBits;

	// Interpolation says don't draw yet
	bool							m_bReadyToDraw;
	bool							m_bClientSideRagdoll;

	// Should we be interpolating?
	static bool						IsInterpolationEnabled();

	// 

	int								m_nLastThinkTick;

	char							m_takedamage;

	// was pev->speed
	float							m_flSpeed;

	// Certain entities (projectiles) can be created on the client

	// used so we know when things are no longer touching
	int								touchStamp;	

	// Called after predicted entity has been acknowledged so that no longer needed entity can
	//  be deleted
	// Return true to force deletion right now, regardless of isbeingremoved
	bool OnPredictedEntityRemove( bool isbeingremoved, CBaseEntity *predicted );
	bool OnPredictedEntityRemove_Impl( bool isbeingremoved, CBaseEntity *predicted );

	bool							IsDormantPredictable( void ) const;
	bool							BecameDormantThisPacket( void ) const;
	void							SetDormantPredictable( bool dormant );

	float							GetElasticity( void ) const;

	int								GetTextureFrameIndex( void );
	void							SetTextureFrameIndex( int iIndex );

	bool GetShadowCastDistance( float *pDist, ShadowType_t shadowType ) const;
	bool GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const;
	bool GetShadowCastDirection_Impl( Vector *pDirection, ShadowType_t shadowType ) const;
	CBaseEntity * GetShadowUseOtherEntity( void ) const;
	void SetShadowUseOtherEntity( CBaseEntity *pEntity );

	CDiscontinuousInterpolatedVar< QAngle >& GetRotationInterpolator();
	CDiscontinuousInterpolatedVar< Vector >& GetOriginInterpolator();
	bool AddRagdollToFadeQueue( void ){ return true; }

	// Dirty bits
	void							MarkRenderHandleDirty();

	// used by SourceTV since move-parents may be missing when child spawns.
	void							HierarchyUpdateMoveParent();

	void							SetCPULevels( int nMinCPULevel, int nMaxCPULevel );
	void							SetGPULevels( int nMinGPULevel, int nMaxGPULevel );
	int								GetMinCPULevel( ) const;
	int								GetMaxCPULevel( ) const;
	int								GetMinGPULevel( ) const;
	int								GetMaxGPULevel( ) const;

protected:
	// FIXME: Should I move the functions handling these out of C_ClientEntity
	// and into CBaseEntity? Then we could make these private.
	// Client handle

private:
	// Set by tools if this entity should route "info" to various tools listening to HTOOLENTITIES
	bool							m_bEnabledInToolView;
	bool							m_bToolRecording;
	HTOOLHANDLE						m_ToolHandle;
	int								m_nLastRecordedFrame;
	bool							m_bRecordInTools; // should this entity be recorded in the tools (we exclude some things like models for menus)

protected:
	// pointer to the entity's physics object (vphysics.dll)

	bool							m_bPredictionEligible;

	// Think contexts
	int								GetIndexForThinkContext( const char *pszContext );
	std::vector< thinkfunc_t >		m_aThinkFunctions;
	int								m_iCurrentThinkContext;

	int								m_spawnflags;

	// Allow studio models to tell us what their m_nBody value is
	public:
	int GetStudioBody( void );
	int GetStudioBody_Impl( void ){ return 0; }
protected:
	// call this in postdataupdate to detect hierarchy changes
	bool							IsParentChanging();

private:
	friend void OnRenderStart();

	// This can be used to setup the entity as a client-only entity. It gets an entity handle,
	// a render handle, and is put into the spatial partition.
	bool InitializeAsClientEntityByIndex( int iIndex, bool bRenderWithViewModels );

	// Figure out the smoothly interpolated origin for all server entities. Happens right before
	// letting all entities simulate.
	static void InterpolateServerEntities();
	
	// Check which entities want to be drawn and add them to the leaf system.
	static void	AddVisibleEntities();

	// Computes the base velocity
	void UpdateBaseVelocity( void );

	// Physics-related private methods
	void PhysicsPusher( void );
	void PhysicsNone( void );
	void PhysicsNoclip( void );
	void PhysicsParent( void );
	void PhysicsStepRunTimestep( float timestep );
	void PhysicsToss( void );
	void PhysicsCustom( void );

	// Simulation in local space of rigid children
	void PhysicsRigidChild( void );

	// Computes absolute position based on hierarchy
	void CalcAbsolutePosition( );
	void CalcAbsoluteVelocity();

	// Computes new angles based on the angular velocity
	void SimulateAngles( float flFrameTime );

	// Implement this if you use MOVETYPE_CUSTOM
	public:
	void PerformCustomPhysics( Vector *pNewPosition, Vector *pNewVelocity, QAngle *pNewAngles, QAngle *pNewAngVelocity );
private:

	// methods related to decal adding
	void AddStudioDecal( const Ray_t& ray, int hitbox, int decalIndex, bool doTrace, trace_t& tr, int maxLODToDecal = ADDDECAL_TO_ALL_LODS, int nAdditionalDecalFlags = 0 );
	void AddBrushModelDecal( const Ray_t& ray, const Vector& decalCenter, int decalIndex, bool doTrace, trace_t& tr, const Vector *saxis = nullptr, int nAdditionalDecalFlags = 0 );
public:
	void AddStudioMaterialDecal( const Ray_t& ray, IMaterial *pDecalMaterial, float flInputRadius, Vector vec_up );

	const float	GetUseLookAtAngle( void ) { return m_flUseLookAtAngle; }
private:

	void ComputePackedOffsets( void );
	int GetIntermediateDataSize( void );

	void UnlinkChild( CBaseEntity *pParent, CBaseEntity *pChild );
	void LinkChild( CBaseEntity *pParent, CBaseEntity *pChild );
	void HierarchySetParent( CBaseEntity *pNewParent );
	void UnlinkFromHierarchy();

	// Computes the water level + type
	void UpdateWaterState();

	// Checks a sweep without actually performing the move
	void PhysicsCheckSweep( const Vector& vecAbsStart, const Vector &vecAbsDelta, trace_t *pTrace );

	// FIXME: REMOVE!!!
	void MoveToAimEnt( );
	
	// Sets/Gets the next think based on context index
	void SetNextThink( int nContextIndex, float thinkTime );
	void SetLastThink( int nContextIndex, float thinkTime );
	float GetNextThink( int nContextIndex ) const;
	int	GetNextThinkTick( int nContextIndex ) const;

	void CleanUpAlphaProperty();

	[[= ks::reflect::Net{} ]] float							m_flUseLookAtAngle;

	// It's still in the list for "fixup purposes" and simulation, but don't try to render it any more...
	bool							m_bDormantPredictable;

	// So we can clean it up
	int								m_nIncomingPacketEntityBecameDormant;

	// The spawn time of the entity
	float							m_flSpawnTime;

	// Timestamp of message arrival
	float							m_flLastMessageTime;

	// Model instance data..
	ModelInstanceHandle_t			m_ModelInstance;

	// Shadow data
	ClientShadowHandle_t			m_ShadowHandle;
	std::bitset< MAX_SPLITSCREEN_PLAYERS > m_ShadowBits; // Per-splitscreen user shadow visibility bits

	ClientThinkHandle_t				m_hThink;

	[[= ks::reflect::Net{} ]] unsigned char					m_iParentAttachment; // 0 if we're relative to the parent's absorigin and absangles.
	unsigned char					m_iOldParentAttachment;

	// Prediction system
	bool							m_bPredictable;
	bool							m_bRenderWithViewModels;
	bool							m_bDisableCachedRenderBounds;
protected:
	// NOTE: This is a hack for portal2.  There is a piece of networking code in OnDataChangedInPVS() that slams m_flSimulationTime
	// this causes interpolation bugs on remote players in p2
	bool							m_bDisableSimulationFix;

	// Fades
	[[= ks::reflect::Net{} ]] float							m_fadeMinDist;
	[[= ks::reflect::Net{} ]] float							m_fadeMaxDist;
	[[= ks::reflect::Net{} ]] float							m_flFadeScale;

public:

	void							OnSimulationTimeChanging( float flPreviousSimulationTime, float flNextSimulationTime );

private:
	int								m_nSplitUserPlayerPredictionSlot;

	// Hierarchy
	CHandle<CBaseEntity>			m_pMoveParent;
	CHandle<CBaseEntity>			m_pMoveChild;
	CHandle<CBaseEntity>			m_pMovePeer;
	CHandle<CBaseEntity>			m_pMovePrevPeer;
	CHandle<CBaseEntity>			m_hOldMoveParent;

	string_t						m_ModelName;

	[[= ks::reflect::Pred{} ]] [[= ks::reflect::Net{} ]] ks::net::embedded< CCollisionProperty > m_Collision{ this };
	ks::net::embedded< CParticleProperty > m_Particles{ this };
	CClientAlphaProperty			*m_pClientAlphaProperty;

	// Physics state
	[[= ks::reflect::Net{} ]] float							m_flElasticity;

	[[= ks::reflect::Net{} ]] float							m_flShadowCastDistance;
	EHANDLE							m_ShadowDirUseOtherEntity;

	Vector							m_vecOldOrigin;
	QAngle							m_vecOldAngRotation;

	CDiscontinuousInterpolatedVar< Vector >		m_iv_vecOrigin;
	CDiscontinuousInterpolatedVar< QAngle >		m_iv_angRotation;

	// Specifies the entity-to-world transform

	// used to cull collision tests
	[[= ks::reflect::Net{} ]] int								m_CollisionGroup;

	// For storing prediction results and pristine network state
	byte							*m_pIntermediateData[ MULTIPLAYER_BACKUP ] = {};
	byte							*m_pIntermediateData_FirstPredicted[ MULTIPLAYER_BACKUP + 1 ] = {};
	byte							*m_pOriginalData = nullptr;
	int								m_nIntermediateDataCount = -1;
	static int						s_nIncomingPacketCommandsAcknowledged; //only set to a valid value during entity network update processing
	int								m_nIntermediateData_FirstPredictedShiftMarker = -1; //can't use predicted commands to optimize first predicted version of ShiftIntermediateDataForward(). Use this instead for its longer lifetime
	bool							m_bEverHadPredictionErrorsForThisCommand = false;

	bool							m_bIsPlayerSimulated = false;

	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int } ]] [[= ks::reflect::Proxy<RecvProxy_InterpolationAmountChanged, ks::reflect::WireSide::Recv>{} ]] ks::net::var< bool > m_bSimulatedEveryTick{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int } ]] [[= ks::reflect::Proxy<RecvProxy_InterpolationAmountChanged, ks::reflect::WireSide::Recv>{} ]] ks::net::var< bool > m_bAnimatedEveryTick{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bAlternateSorting{ this };
	//CNetworkVar( bool, m_bSpotted );

	[[= ks::reflect::Net{} ]] bool m_bSpotted;
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int } ]] [[= ks::reflect::Proxy<CBaseEntity::RecvProxyOldSpottedByMask, ks::reflect::WireSide::Recv>{} ]] bool m_bSpottedBy[MAX_PLAYERS + 1]; // OBSELETE USED BY OLD DEMOS

	[[= ks::reflect::Net{} ]] ks::net::array< uint32, kNumSpottedByMask > m_bSpottedByMask{ this };

	[[= ks::reflect::Net{} ]] unsigned char m_nMinCPULevel;
	[[= ks::reflect::Net{} ]] unsigned char m_nMaxCPULevel;
	[[= ks::reflect::Net{} ]] unsigned char m_nMinGPULevel;
	[[= ks::reflect::Net{} ]] unsigned char m_nMaxGPULevel;

	//Adrian
	[[= ks::reflect::Net{} ]] unsigned char					m_iTextureFrameIndex;

	// Bbox visualization
	unsigned char					m_fBBoxVisFlags;

	bool							m_bIsValidIKAttachment;

	// The list that holds OnDataChanged events uses this to make sure we don't get multiple
	// OnDataChanged calls in the same frame if the client receives multiple packets.
	int								m_DataChangeEventRef;

	// Player who is driving my simulation
	CHandle< CBasePlayer >			m_hPlayerSimulationOwner;

	[[= ks::reflect::Net{} ]] EHANDLE							m_hEffectEntity;
	
	// This is a random seed used by the networking code to allow client - side prediction code
	//  randon number generators to spit out the same random numbers on both sides for a particular
	//  usercmd input.
	static int						m_nPredictionRandomSeed;
	static CBasePlayer				*m_pPredictionPlayer;
	static bool						s_bAbsQueriesValid;
	static bool						s_bAbsRecomputationEnabled;

	static bool						s_bInterpolate;

	AimEntsListHandle_t				m_AimEntsListHandle;
	int								m_nCreationTick;

public:
	float							m_fRenderingClipPlane[4]; //world space clip plane when drawing
	bool							m_bEnableRenderingClipPlane; //true to use the custom clip plane when drawing
	float *							GetRenderClipPlane( void ); // Rendering clip plane, should be 4 floats, return value of NULL indicates a disabled render clip plane
	bool							IsSpotted( void ) { return m_bSpotted && !IsDormant(); }
	bool							IsSpottedBy( int nPlayerIndex );
	bool							IsSpottedByFriends( int nPlayerIndex );

protected:
	void SetIsSpottedBy( int nPlayerEntIndex );

	void AddToEntityList( entity_list_ids_t listId );
	void RemoveFromEntityList( entity_list_ids_t listId );
	unsigned short m_ListEntry[NUM_ENTITY_LISTS];	// Entry into each g_EntityList (or InvalidIndex() if not in the list).
	
	std::recursive_mutex m_CalcAbsolutePositionMutex;
	std::recursive_mutex m_CalcAbsoluteVelocityMutex;

private:
	bool							m_bIsBlurred;
};

//-----------------------------------------------------------------------------
// Purpose: Returns whether this entity was created on the client.
//-----------------------------------------------------------------------------
bool CBaseEntity::IsServerEntity( void ) const
{
	return index != -1;
}

bool CBaseEntity::IsVisible() const
{
	if ( INVALID_CLIENT_RENDER_HANDLE == m_hRender )
		return false;
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	return m_VisibilityBits[GET_ACTIVE_SPLITSCREEN_SLOT()];
}

bool CBaseEntity::IsVisibleToAnyPlayer() const
{
	return m_VisibilityBits.any();
}


// Purpose: Color correction entity with simple radial falloff

//------------------------------------------------------------------------------
// Purpose : Color correction entity with radial falloff
//------------------------------------------------------------------------------
class CColorCorrection : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CColorCorrection > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_ColorCorrection" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CColorCorrection, CBaseEntity );

	DECLARE_CLIENTCLASS();

	CColorCorrection();
	~CColorCorrection() noexcept;

	void OnDataChanged_Impl(DataUpdateType_t updateType);
	bool ShouldDraw_Impl();

	void Update(CBasePlayer *pPlayer, float ccScale);
	
	bool IsMaster() const { return m_bMaster; }
	bool IsClientSide() const;
	bool IsExclusive() const { return m_bExclusive; }

	void EnableOnClient( bool bEnable, bool bSkipFade = false );

	Vector GetOrigin();
	float  GetMinFalloff();
	float  GetMaxFalloff();

	void   SetWeight( float fWeight );

protected:
	void StartFade( int nSplitScreenSlot, float flDuration );
	float GetFadeRatio( int nSplitScreenSlot ) const;
	bool IsFadeTimeElapsed( int nSplitScreenSlot ) const;

	[[= ks::reflect::Net{} ]] Vector	m_vecOrigin;

	[[= ks::reflect::Net{} ]] float	m_minFalloff;
	[[= ks::reflect::Net{} ]] float	m_maxFalloff;
	[[= ks::reflect::Net{} ]] float	m_flFadeInDuration;
	[[= ks::reflect::Net{} ]] float	m_flFadeOutDuration;
	[[= ks::reflect::Net{} ]] float	m_flMaxWeight;
	[[= ks::reflect::Net{} ]] float	m_flCurWeight;		// networked from server
	[[= ks::reflect::Net{} ]] char	m_netLookupFilename[MAX_PATH];

	[[= ks::reflect::Net{} ]] bool	m_bEnabled;			// networked from server
	[[= ks::reflect::Net{} ]] bool	m_bMaster;
	[[= ks::reflect::Net{} ]] bool	m_bClientSide;
	[[= ks::reflect::Net{} ]] bool	m_bExclusive;

	bool	m_bEnabledOnClient[MAX_SPLITSCREEN_PLAYERS];
	float	m_flCurWeightOnClient[MAX_SPLITSCREEN_PLAYERS];
	bool	m_bFadingIn[MAX_SPLITSCREEN_PLAYERS];
	float	m_flFadeStartWeight[MAX_SPLITSCREEN_PLAYERS];
	float	m_flFadeStartTime[MAX_SPLITSCREEN_PLAYERS];
	float	m_flFadeDuration[MAX_SPLITSCREEN_PLAYERS];

	ClientCCHandle_t m_CCHandle;
};

// Crappy. Needs to be here because it wants to use 


struct fogplayerparams_t : public CEmbeddedNetworkVar
{
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~fogplayerparams_t() noexcept;
	DECLARE_CLASS_NOBASE( fogplayerparams_t );

	ks::net::handle< CFogController > m_hCtrl{ this };
	float					m_flTransitionTime;

	color32					m_OldColor;
	float					m_flOldStart;
	float					m_flOldEnd;
	float					m_flOldMaxDensity;
	float					m_flOldHDRColorScale;
	float					m_flOldFarZ;

	color32					m_NewColor;
	float					m_flNewStart;
	float					m_flNewEnd;
	float					m_flNewMaxDensity;
	float					m_flNewHDRColorScale;
	float					m_flNewFarZ;

	float					m_flZoomFogScale;

	fogplayerparams_t()
	{
		m_flTransitionTime = -1.0f;
		m_OldColor.r = m_OldColor.g = m_OldColor.g = m_OldColor.a = 0.0f;
		m_flOldStart = 0.0f;
		m_flOldEnd = 0.0f;
		m_flOldMaxDensity = 1.0f;
		m_flOldHDRColorScale = 1.0f;
		m_flOldFarZ = 0;
		m_NewColor.r = m_NewColor.g = m_NewColor.g = m_NewColor.a = 0.0f;
		m_flNewStart = 0.0f;
		m_flNewEnd = 0.0f;
		m_flNewMaxDensity = 1.0f;
		m_flNewHDRColorScale = 1.0f;
		m_flNewFarZ = 0;
		m_flZoomFogScale = 1.0f;
	}
};

//=============================================================================
//
// Class Fog Controller:
// Compares a set of integer inputs to the one main input
// Outputs true if they are all equivalant, false otherwise
//
class CFogController : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFogController > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CFogController() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_FogController", .base = false } ]]
	[[= ks::reflect::From<"m_fog.enable", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.blend", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.dirPrimary", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.colorPrimary", ks::reflect::Net{}, RecvProxy_Int32ToColor32>{} ]]
	[[= ks::reflect::From<"m_fog.colorSecondary", ks::reflect::Net{}, RecvProxy_Int32ToColor32>{} ]]
	[[= ks::reflect::From<"m_fog.start", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.end", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.farz", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.maxdensity", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.colorPrimaryLerpTo", ks::reflect::Net{}, RecvProxy_Int32ToColor32>{} ]]
	[[= ks::reflect::From<"m_fog.colorSecondaryLerpTo", ks::reflect::Net{}, RecvProxy_Int32ToColor32>{} ]]
	[[= ks::reflect::From<"m_fog.startLerpTo", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.endLerpTo", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.maxdensityLerpTo", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.lerptime", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.duration", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.HDRColorScale", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fog.ZoomFogScale", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_NETWORKCLASS();
	DECLARE_CLASS( CFogController, CBaseEntity );

	CFogController();

public:

	fogparams_t				m_fog;
};

// ==========================================================================================
// util (former :util)
// ==========================================================================================

//=============================================================================
class CRopeKeyframe : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CRopeKeyframe > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_RopeKeyframe", .base = false } ]]
	[[= ks::reflect::From<"m_nChangeCount", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_iRopeMaterialModelIndex", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_hStartPoint", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_hEndPoint", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_iStartAttachment", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_iEndAttachment", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fLockedPoints", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_Slack", ks::reflect::Net{}, RecvProxy_RecomputeSprings>{} ]]
	[[= ks::reflect::From<"m_RopeLength", ks::reflect::Net{}, RecvProxy_RecomputeSprings>{} ]]
	[[= ks::reflect::From<"m_RopeFlags", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_TextureScale", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_nSegments", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_bConstrainBetweenEndpoints", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_Subdiv", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_Width", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_flScrollSpeed", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_vecNetworkOrigin", ks::reflect::Net{ .wire = "m_vecOrigin" }>{} ]]
	[[= ks::reflect::From<"m_hNetworkMoveParent", ks::reflect::Net{ .wire = "moveparent" }, RecvProxy_IntToMoveParent>{} ]]
	[[= ks::reflect::From<"m_iParentAttachment", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_iDefaultRopeMaterialModelIndex", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_nMinCPULevel", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_nMaxCPULevel", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_nMinGPULevel", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_nMaxGPULevel", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:

	DECLARE_CLASS( CRopeKeyframe, CBaseEntity );
	DECLARE_CLIENTCLASS();

private:

	class CPhysicsDelegate : public CSimplePhysics::IHelper
	{
	public:
		CPhysicsDelegate() : CSimplePhysics::IHelper( this ), m_pKeyframe( nullptr ) {}
		void	GetNodeForces( CSimplePhysics::CNode *pNodes, int iNode, Vector *pAccel );
		void	ApplyConstraints( CSimplePhysics::CNode *pNodes, int nNodes );
	
		CRopeKeyframe	*m_pKeyframe;
	};

	friend class CPhysicsDelegate;

public:

					CRopeKeyframe();
					~CRopeKeyframe() noexcept;

	// This can be used for client-only ropes.
	static CRopeKeyframe* Create(
		CBaseEntity *pStartEnt,
		CBaseEntity *pEndEnt,
		int iStartAttachment=0,
		int iEndAttachment=0,
		float ropeWidth = 2,
		const char *pMaterialName = "cable/cable",		// Note: whoever creates the rope must
														// use PrecacheModel for whatever material
														// it specifies here.
		int numSegments = 5,
		int ropeFlags = ROPE_SIMULATE,
		rope_type ropeType = ROPE_TYPE_DEFAULT
		);

	// Create a client-only rope and initialize it with the parameters from the KeyValues.
	static CRopeKeyframe* CreateFromKeyValues( CBaseAnimating *pEnt, KeyValues *pValues );

	// Find ropes (with both endpoints connected) that intersect this AABB. This is just an approximation.
	static int GetRopesIntersectingAABB( CRopeKeyframe **pRopes, int nMaxRopes, const Vector &vAbsMin, const Vector &vAbsMax );

	// Set the slack.
	void SetSlack( int slack );

	void SetRopeFlags( int flags );
	void AddRopeFlags( int flags );
	int GetRopeFlags() const;

	void SetupHangDistance( float flHangDist );

	// Change which entities the rope is connected to.
	void SetStartEntity( CBaseEntity *pEnt );
	void SetEndEntity( CBaseEntity *pEnt );

	CBaseEntity* GetStartEntity() const;
	CBaseEntity* GetEndEntity() const;

	// Hook the physics. Pass in your own implementation of CSimplePhysics::IHelper. The
	// default implementation is returned so you can call through to it if you want.
	CSimplePhysics::IHelper*	HookPhysics( CSimplePhysics::IHelper *pHook );

	// Attach to things (you can also just lock the endpoints down yourself if you hook the physics).

	// Client-only right now. This could be moved to the server if there was a good reason.
	void			SetColorMod( const Vector &vColorMod );

	// Use this when rope length and slack change to recompute the spring length.
	void			RecomputeSprings();

	void ShakeRope( const Vector &vCenter, float flRadius, float flMagnitude );

	// Get the attachment position of one of the endpoints.
	bool			GetEndPointPos( int iPt, Vector &vPos );

	// Get the rope material data.
	IMaterial		*GetSolidMaterial( void )		{ return m_pMaterial; }

	struct BuildRopeQueuedData_t
	{
		Vector	*m_pPredictedPositions;
		Vector	*m_pLightValues;
		int		m_iNodeCount;
		Vector	m_vColorMod;
		float	m_RopeLength;
		float	m_Slack;
	};

	void			BuildRope( RopeSegData_t *pRopeSegment, const Vector &vCurrentViewForward, const Vector &vCurrentViewOrigin, BuildRopeQueuedData_t *pQueuedData );

// CBaseEntity overrides.
public:

	void	OnDataChanged_Impl( DataUpdateType_t updateType );
	void	ClientThink_Impl();
	int		DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	RenderableTranslucencyType_t ComputeTranslucencyType_Impl() { return RENDERABLE_IS_OPAQUE; }

	bool	ShouldDraw_Impl();
	const Vector& WorldSpaceCenter_Impl() const;

	// Specify ROPE_ATTACHMENT_START_POINT or ROPE_ATTACHMENT_END_POINT for the attachment.
	using BaseClass::GetAttachment_Impl;
	bool	GetAttachment_Impl( int number, Vector &origin, QAngle &angles );
	bool	GetAttachment_Impl( int number, matrix3x4_t &matrix );
	bool	GetAttachment_Impl( int number, Vector &origin );
	bool	GetAttachmentVelocity_Impl( int number, Vector &originVel, Quaternion &angleVel );

private:
	
	void			FinishInit( const char *pMaterialName );

	void			RunRopeSimulation( float flSeconds );
	Vector			ConstrainNode( const Vector &vNormal, const Vector &vNodePosition, const Vector &vMidpiont, float fNormalLength );
	void			ConstrainNodesBetweenEndpoints( void );

	bool			AnyPointsMoved();

	bool			DidEndPointMove( int iPt );
	bool			DetectRestingState( bool &bApplyWind );

	void			UpdateBBox();
	bool			InitRopePhysics();
	
	bool			GetEndPointAttachment( int iPt, Vector &vPos, QAngle &angle );
	
	Vector			*GetRopeSubdivVectors( int *nSubdivs );
	void			CalcLightValues();

	public: void			ReceiveMessage_Impl( int classID, bf_read &msg );
	private:
	bool			CalculateEndPointAttachment( CBaseEntity *pEnt, int iAttachment, Vector &vPos, QAngle *pAngles );

	void			UpdateHolidayLights( void );

private:
	// Track which links touched something last frame. Used to prevent wind from gusting on them.
	std::bitset<ROPE_MAX_SEGMENTS>		m_LinksTouchingSomething;
	int								m_nLinksTouchingSomething;
	bool							m_bApplyWind;
	int								m_fPrevLockedPoints;	// Which points are locked down.
	int								m_iForcePointMoveCounter;

	// Used to control resting state.
	bool			m_bPrevEndPointPos[2];
	Vector			m_vPrevEndPointPos[2];

	float			m_flCurScroll;		// for scrolling texture.
	float			m_flScrollSpeed;

	int				m_RopeFlags;			// Combo of ROPE_ flags.
	int				m_iRopeMaterialModelIndex;	// Index of sprite model with the rope's material.
	int				m_iDefaultRopeMaterialModelIndex;	// Index of the default sprite model with the rope's material.

	CRopePhysics<ROPE_MAX_SEGMENTS>	m_RopePhysics;
	Vector			m_LightValues[ROPE_MAX_SEGMENTS]; // light info when the rope is created.

	int				m_nSegments;		// Number of segments.
	
	EHANDLE			m_hStartPoint;		// StartPoint/EndPoint are entities
	EHANDLE			m_hEndPoint;
	short			m_iStartAttachment;	// StartAttachment/EndAttachment are attachment points.
	short			m_iEndAttachment;

	int				m_Subdiv;			// Number of subdivions in between segments.

	int				m_RopeLength;		// Length of the rope, used for tension.
	int				m_Slack;			// Extra length the rope is given.
	float			m_TextureScale;		// pixels per inch
	
	int				m_fLockedPoints;	// Which points are locked down.
	int				m_nChangeCount;

	float				m_Width;

	CPhysicsDelegate	m_PhysicsDelegate;

	IMaterial		*m_pMaterial;

	int				m_TextureHeight;	// Texture height, for texture scale calculations.

	// Instantaneous force
	Vector			m_vecImpulse;
	Vector			m_vecPreviousImpulse;

	// Simulated wind gusts.
	float			m_flCurrentGustTimer;
	float			m_flCurrentGustLifetime;	// How long will the current gust last?

	float			m_flTimeToNextGust;			// When will the next wind gust be?
	Vector			m_vWindDir;					// What direction does the current gust go in?

	Vector			m_vColorMod;				// Color modulation on all verts?

	Vector			m_vCachedEndPointAttachmentPos[2];
	QAngle			m_vCachedEndPointAttachmentAngle[2];

	// In network table, can't bit-compress
	bool			m_bConstrainBetweenEndpoints;	// Simulated segment points won't stretch beyond the endpoints

	bool			m_bEndPointAttachmentPositionsDirty : 1;
	bool			m_bEndPointAttachmentAnglesDirty : 1;
	bool			m_bNewDataThisFrame : 1;			// Set to true in OnDataChanged so that we simulate that frame
	bool			m_bPhysicsInitted : 1;				// It waits until all required entities are 
	// present to start simulating and rendering.

	rope_type		m_ropeType;

	friend class CRopeManager;
};
//void Rope_ShowRSpeeds();

//=============================================================================
//
// Rope Manager
//
class CRopeManager
{
public:

	CRopeManager();
	~CRopeManager() noexcept;

	void ResetRenderCache( void );
	void AddToRenderCache( CRopeKeyframe *pRope );
	void DrawRenderCache( IMatRenderContext *pRenderContext, bool bShadowDepth );

	void SetHolidayLightMode( bool bHoliday ) { m_bDrawHolidayLights = bHoliday; }
	bool IsHolidayLightMode( void );
	int GetHolidayLightStyle( void );
	
	enum { MAX_ROPE_RENDERCACHE	= 128 };

	void RemoveRopeFromQueuedRenderCaches( CRopeKeyframe *pRope );
	
private:
	struct RopeRenderData_t
	{
		IMaterial			*m_pSolidMaterial;
		int					m_nCacheCount;
		CRopeKeyframe		*m_aCache[MAX_ROPE_RENDERCACHE];
	};

	struct RopeQueuedRenderCache_t
	{
		RopeRenderData_t *pCaches;
		int iCacheCount;
		std::recursive_mutex *m_pRopeDataMutex;
		RopeQueuedRenderCache_t( void ) : pCaches(nullptr), iCacheCount(0) { };
	};

	void DrawRenderCache_NonQueued( bool bShadowDepth, RopeRenderData_t *pRenderCache, int nRenderCacheCount, const Vector &vCurrentViewForward, const Vector &vCurrentViewOrigin, CRopeKeyframe::BuildRopeQueuedData_t *pBuildRopeQueuedData, std::recursive_mutex *pRopeDataMutex );

	std::vector< RopeRenderData_t >	m_aRenderCache;
	
	//in queued material system mode we need to store off data for later use.
	IMaterial* m_pDepthWriteMaterial;
	std::deque<RopeQueuedRenderCache_t> m_RopeQueuedRenderCaches;	
	std::recursive_mutex		m_RopeQueuedRenderCaches_Mutex; //mutex just for changing m_RopeQueuedRenderCaches
	bool m_bDrawHolidayLights;
	bool m_bHolidayInitialized;
	int m_nHolidayLightsStyle;
};
extern CViewRender *view;

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
class CBase3dView : public CRefCounted<CBase3dView>,
					protected CViewSetup
{
	DECLARE_CLASS_NOBASE( CBase3dView );
public:
	explicit CBase3dView( CViewRender *pMainView );
	// Not virtual: the final Release deletes the view as its own class (OnFinalRelease, viewrender.cpp).
	~CBase3dView() {}

	VPlane *		GetFrustum();
	// GetDrawFlags, CRendering3dView::Draw and CBaseWorldView's view stack hooks dispatch over the
	// closed set of views (ViewKinds, viewrender.cpp) on m_viewKind.
	int				GetDrawFlags();
	int				GetDrawFlags_Impl() { return 0; }

	// Deletes the view as its own class; false: CRefCounted must not delete it again.
	bool			OnFinalRelease();

	// The class of the view, in ViewKinds; the leaf constructors (viewrender.cpp) assign it.
	std::uint16_t	m_viewKind = 0;

protected:
	// @MULTICORE (toml 8/11/2006): need to have per-view frustum. Change when move view stack to client
	VPlane			*m_Frustum;
	CViewRender *m_pMainView;
	int				m_nSlot;
};

//-----------------------------------------------------------------------------
// Base class for 3d views
//-----------------------------------------------------------------------------
class CRendering3dView : public CBase3dView
{
	DECLARE_CLASS( CRendering3dView, CBase3dView );
public:
	explicit CRendering3dView( CViewRender *pMainView );
	~CRendering3dView() { ReleaseLists(); }

	void Setup( const CViewSetup &setup );

	// What are we currently rendering? Returns a combination of DF_ flags.
	int				GetDrawFlags_Impl();
	void			Draw();
	void			Draw_Impl() {};

protected:

	// Fog setup
	void			EnableWorldFog( void );
	void			SetFogVolumeState( const VisibleFogVolumeInfo_t &fogInfo, bool bUseHeightFog );

	// Draw setup
	void			SetupRenderablesList( int viewID, bool bFastEntityRendering = false, bool bDrawDepthViewNonCachedObjectsOnly = false );

	// If iForceViewLeaf is not -1, then it uses the specified leaf as your starting area for setting up area portal culling.
	// This is used by water since your reflected view origin is often in solid space, but we still want to treat it as though
	// the first portal we're looking out of is a water portal, so our view effectively originates under the water.
	void			BuildWorldRenderLists( bool bDrawEntities, int iForceViewLeaf = -1, bool bUseCacheIfEnabled = true, bool bShadowDepth = false, float *pReflectionWaterHeight = nullptr );

	void			BuildWorldRenderLists_Epilogue( bool bShadowDepth );
	void			BuildRenderableRenderLists_Epilogue( int viewID );

	// Purpose: Builds render lists for renderables. Called once for refraction, once for over water
	void			BuildRenderableRenderLists( int viewID, bool bFastEntityRendering = false, bool bDrawDepthViewNonCachedObjectsOnly = false );

	// More concise version of the above BuildRenderableRenderLists().  Called for shadow depth map rendering
	void			BuildShadowDepthRenderableRenderLists();

	void			DrawWorld( IMatRenderContext *pRenderContext, float waterZAdjust );

	// Draws all opaque/translucent renderables in leaves that were rendered
	enum RenderablesRenderPath_t
	{
		RENDERABLES_RENDER_PATH_NORMAL							= 0,
		RENDERABLES_RENDER_PATH_SHADOWDEPTH_DEFAULT				= ( 1 << 0 ),
		RENDERABLES_RENDER_PATH_SHADOWDEPTH_BUILD_GEOCACHE		= ( 1 << 1 ),
		RENDERABLES_RENDER_PATH_SHADOWDEPTH_USE_GEOCACHE		= ( 1 << 2 ),
	};
	void			DrawOpaqueRenderables( IMatRenderContext *pRenderContext, RenderablesRenderPath_t eRenderPath, ERenderDepthMode_t DepthMode, std::vector< CClientRenderablesList::CEntry * > *pDeferClippedOpaqueRenderables_Out, RenderGroup_t nGroup = RENDER_GROUP_OPAQUE );
	void			DrawDeferredClippedOpaqueRenderables( IMatRenderContext *pRenderContext, RenderablesRenderPath_t eRenderPath, ERenderDepthMode_t DepthMode, std::vector< CClientRenderablesList::CEntry * > *pDeferClippedOpaqueRenderables );
	void			DrawTranslucentRenderables( bool bInSkybox, bool bShadowDepth );

	// Renders all translucent entities in the render list
	void			DrawTranslucentRenderablesNoWorld( bool bInSkybox );

	// Renders all translucent entities in the render list that ignore the z-buffer
	void			DrawNoZBufferTranslucentRenderables( void );

	// Renders all translucent world surfaces in a particular set of leaves
	void			DrawTranslucentWorldInLeaves( IMatRenderContext *pRenderContext, bool bShadowDepth );

	// Renders all translucent world + detail objects in a particular set of leaves
	void			DrawTranslucentWorldAndDetailPropsInLeaves( IMatRenderContext *pRenderContext, int iCurLeaf, int iFinalLeaf, int nEngineDrawFlags, int &nDetailLeafCount, LeafIndex_t* pDetailLeafList, bool bShadowDepth );

	// Purpose: Computes the actual world list info based on the render flags
	void			PruneWorldListInfo();

	// Sets up automatic z-prepass on the 360 and PS/3. No-op on PC.
	void			BeginConsoleZPass();
	void			EndConsoleZPass();

	void ReleaseLists();

	//-----------------------------------------------
	// Combination of DF_ flags.
	int m_DrawFlags;
	int m_ClearFlags;

	IWorldRenderList *m_pWorldRenderList;

	CClientRenderablesList *m_pRenderables;
	ClientWorldListInfo_t *m_pWorldListInfo;
	
	ViewCustomVisibility_t *m_pCustomVisibility;
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

class CSimpleRenderExecutor
{
public:
	explicit CSimpleRenderExecutor( CViewRender *pMainView ) : m_pMainView( pMainView ) {}

	void AddView( CRendering3dView *pView );

private:
	CViewRender *m_pMainView;
};

class CViewRender 
{
	DECLARE_CLASS_NOBASE( CViewRender );
public:
	void	Init( void );
	void	Shutdown( void );

	const CViewSetup *GetPlayerViewSetup( int nSlot = -1 ) const;

	void	StartPitchDrift( void );
	void	StopPitchDrift( void );

	float	GetZNear();
	float	GetZFar();

	void	OnRenderStart();
	void			DriftPitch (void);

	static CViewRender *	GetMainView() { return static_cast<CViewRender *>( view ); }

	void			AddViewToScene( CRendering3dView *pView ) { m_SimpleExecutor.AddView( pView ); }

	CMaterialReference &GetWhite();

	void	InitFadeData( void );

public:
	// Sets up the view parameters
	void			SetUpView();

	// Sets up the view parameters of map overview mode (cl_leveloverview)
	void			SetUpOverView();
	// renders the third person overview spectator mode
	void			SetUpChaseOverview();

	// generates a low-res screenshot for save games
	void	WriteSaveGameScreenshotOfSize( const char *pFilename, int width, int height );
	void			WriteSaveGameScreenshot( const char *filename );

	// This stores all of the view setup parameters that the engine needs to know about

	CViewSetup				&GetView( int nSlot = -1 );
	const CViewSetup		&GetView( int nSlot = -1 ) const;

	CViewSetup		m_UserView[ MAX_SPLITSCREEN_PLAYERS ];
	bool			m_bAllowViewAccess;
	// Pitch drifting data
	CPitchDrift		m_PitchDrift;

	void	RenderPreScene( const CViewSetup &view ) { }
	void	PreViewDrawScene( const CViewSetup &view ) {}
	void	PostViewDrawScene( const CViewSetup &view ) {}

	float			m_flOldChaseOverviewScale;
	float			m_flIdealChaseOverviewScale;
	float			m_flNextIdealOverviewScaleUpdate;
public:
					CViewRender();
	~CViewRender( void ) {}

//	static bool		IsThirdPersonOverview( void );

// Implementation of CViewRender interface
public:

	void			SetupVis( const CViewSetup& view, unsigned int &visFlags, ViewCustomVisibility_t *pCustomVisibility = nullptr );

	// Render functions
	void	Render( vrect_t *rect );
	void	RenderView( const CViewSetup &view, const CViewSetup &hudViewSetup, int nClearFlags, int whatToDraw );
	void	RenderPlayerSprites();
	void	Render2DEffectsPreHUD( const CViewSetup &view );
	void	Render2DEffectsPostHUD( const CViewSetup &view );
	void	RenderSmokeOverlay( bool bPreViewModel = true ) {};
	float			GetLastRenderSmokeOverlayAmount() const { return m_flSmokeOverlayAmount; }

	void			DisableFog( void );

	// Called once per level change
	void			LevelInit( void );
	void			LevelShutdown( void );

	// Add entity to transparent entity queue

	bool			ShouldDrawEntities( void );
	bool			ShouldDrawBrushModels( void );

	const CViewSetup *GetViewSetup( ) const;
	
	void			DisableVis( void );

	// Sets up the view model position relative to the local player
	void			MoveViewModels( );

	// Gets the abs origin + angles of the view models
	void			GetViewModelPosition( int nIndex, Vector *pPos, QAngle *pAngle );

	void			SetCheapWaterStartDistance( float flCheapWaterStartDistance );
	void			SetCheapWaterEndDistance( float flCheapWaterEndDistance );

	void			GetWaterLODParams( float &flCheapWaterStartDistance, float &flCheapWaterEndDistance );

	void	QueueOverlayRenderView( const CViewSetup &view, int nClearFlags, int whatToDraw );

	void	GetScreenFadeDistances( float *pMin, float *pMax, float *pScale );

	CBaseEntity *GetCurrentlyDrawingEntity();
	void		  SetCurrentlyDrawingEntity( CBaseEntity *pEnt );

	bool		UpdateShadowDepthTexture( ITexture *pRenderTarget, ITexture *pDepthTexture, const CViewSetup &shadowView, bool bRenderWorldAndObjects = true, bool bRenderViewModels = false );

	int GetBaseDrawFlags() { return m_BaseDrawFlags; }
	bool ShouldForceNoVis()  { return m_bForceNoVis; }
	int				BuildRenderablesListsNumber() const { return m_BuildRenderableListsNumber; }
	int				IncRenderablesListsNumber()  { return ++m_BuildRenderableListsNumber; }

	int				BuildWorldListsNumber() const;
	int				IncWorldListsNumber() { return ++m_BuildWorldListsNumber; }

	VPlane*	GetFrustum() { return ( m_pActiveRenderer ) ? m_pActiveRenderer->GetFrustum() : m_Frustum; }

	// What are we currently rendering? Returns a combination of DF_ flags.
	int		GetDrawFlags() { return ( m_pActiveRenderer ) ? m_pActiveRenderer->GetDrawFlags() : 0; }

	CBase3dView *	GetActiveRenderer() { return m_pActiveRenderer; }
	CBase3dView *	SetActiveRenderer( CBase3dView *pActiveRenderer ) { CBase3dView *pPrevious = m_pActiveRenderer; m_pActiveRenderer =  pActiveRenderer; return pPrevious; }

	void			FreezeFrame( float flFreezeTime );

	void SetWaterOverlayMaterial( IMaterial *pMaterial )
	{
		m_UnderWaterOverlayMaterial.Init( pMaterial );
	}

	void			DrawViewModelsShadowDepth( const CViewSetup &view );

public:
	int				m_BuildWorldListsNumber;

	// General draw methods
	// baseDrawFlags is a combination of DF_ defines. DF_MONITOR is passed into here while drawing a monitor.
	void			ViewDrawScene( bool bDrew3dSkybox, SkyboxVisibility_t nSkyboxVisible, const CViewSetup &view, int nClearFlags, view_id_t viewID, bool bDrawViewModel = false, int baseDrawFlags = 0, ViewCustomVisibility_t *pCustomVisibility = nullptr );

	void			DrawMonitors( const CViewSetup &cameraView );

	bool			DrawOneMonitor( ITexture *pRenderTarget, int cameraNum, CPointCamera *pCameraEnt, const CViewSetup &cameraView, CBasePlayer *localPlayer, 
						int x, int y, int width, int height );

	// Drawing primitives
	bool			ShouldDrawViewModel( bool drawViewmodel );
	void			DrawViewModels( const CViewSetup &view, bool drawViewmodel, bool bDrawScopeLensMask = false );

	void			PerformScreenSpaceEffects( int x, int y, int w, int h );

	// Overlays
	void			SetScreenOverlayMaterial( IMaterial *pMaterial );
	IMaterial		*GetScreenOverlayMaterial( );
	void			PerformScreenOverlay( int x, int y, int w, int h );

	void DrawUnderwaterOverlay( void );

	// Water-related methods
	void			DrawWorldAndEntities( bool drawSkybox, const CViewSetup &view, int nClearFlags, ViewCustomVisibility_t *pCustomVisibility = nullptr );

	void			ViewDrawScene_Intro( const CViewSetup &view, int nClearFlags, const IntroData_t &introData );

	// Determines what kind of water we're going to use
	void			DetermineWaterRenderInfo( const VisibleFogVolumeInfo_t &fogVolumeInfo, WaterRenderInfo_t &info );

	bool			UpdateRefractIfNeededByList( CViewModelRenderablesList::RenderGroups_t &list );
	void			DrawRenderablesInList( CViewModelRenderablesList::RenderGroups_t &list, int flags = 0 );

	// Sets up, cleans up the main 3D view
	void			SetupMain3DView( int nSlot, const CViewSetup &view, const CViewSetup &hudViewSetup, int &nClearFlags, ITexture *pRenderTarget );
	void			CleanupMain3DView( const CViewSetup &view );

	void			GetLetterBoxRectangles( int nSlot, const CViewSetup &view, std::vector< vrect_t >& vecLetterBoxRectangles );
	void			DrawLetterBoxRectangles( int nSlot, const std::vector< vrect_t >& vecLetterBoxRectangles );

	void			EnableWaterDepthFeathing( IMaterial *pWaterMaterial, bool bEnable );

	// This stores the current view
 	CViewSetup		m_CurrentView;

	// VIS Overrides
	// Set to true to turn off client side vis ( !!!! rendering will be slow since everything will draw )
	bool			m_bForceNoVis;	

	// Some cvars needed by this system
	const ConVar	*m_pDrawEntities;
	const ConVar	*m_pDrawBrushModels;

	// Some materials used...
	CMaterialReference	m_TranslucentSingleColor;
	CMaterialReference	m_ModulateSingleColor;
	CMaterialReference	m_ScreenOverlayMaterial;
	CMaterialReference m_UnderWaterOverlayMaterial;

	Vector				m_vecLastFacing;
	float				m_flCheapWaterStartDistance;
	float				m_flCheapWaterEndDistance;

	CViewSetup			m_OverlayViewSetup;
	int					m_OverlayClearFlags;
	int					m_OverlayDrawFlags;
	bool				m_bDrawOverlay;

	int					m_BaseDrawFlags;	// Set in ViewDrawScene and OR'd into m_DrawFlags as it goes.
	CBaseEntity		*m_pCurrentlyDrawingEntity;

	int				m_BuildRenderableListsNumber;

	friend class CBase3dView;

	Frustum m_Frustum;

	CBase3dView *m_pActiveRenderer;
	CSimpleRenderExecutor m_SimpleExecutor;

	struct FreezeParams_t
	{
		FreezeParams_t() : m_bTakeFreezeFrame( false ), m_flFreezeFrameUntil( 0.0f ) {}

		bool			m_bTakeFreezeFrame;
		float			m_flFreezeFrameUntil;
	};

	FreezeParams_t		m_FreezeParams[ MAX_SPLITSCREEN_PLAYERS ];

	FadeData_t			m_FadeData;

	CMaterialReference	m_WhiteMaterial;

	void OnScreenFadeMinSize( const CCommand &args );
	CConCommandMemberAccessor< CViewRender > m_OnScreenFadeMinSize_register{ this, "screenfademinsize", &CViewRender::OnScreenFadeMinSize, "Modify global screen fade min size in pixels", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY };
	void OnScreenFadeMaxSize( const CCommand &args );
	CConCommandMemberAccessor< CViewRender > m_OnScreenFadeMaxSize_register{ this, "screenfademaxsize", &CViewRender::OnScreenFadeMaxSize, "Modify global screen fade max size in pixels", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY };

	float				m_flSmokeOverlayAmount;
};

// ==========================================================================================
// baseanimatedtextureproxy (former :baseanimatedtextureproxy)
// ==========================================================================================

class CBaseAnimating : public CBaseEntity, public CCustomMaterialOwner
{
	[[no_unique_address]] ks::kind_stamp< CBaseAnimating > m_kindStamp{ this };
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	[[= ks::reflect::NetTable{ .name = "DT_ServerAnimationData", .base = false } ]]
	[[= ks::reflect::From<"m_flCycle", ks::reflect::Net{ .table = "DT_ServerAnimationData" }>{} ]]
	[[= ks::reflect::NetTable{ .name = "DT_BaseAnimating" } ]]
	[[= ks::reflect::From<"m_bClientSideRagdoll", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::SubTable<"serveranimdata", &DT_ServerAnimationData::g_RecvTable, nullptr, false>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBaseAnimating, CBaseEntity );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();
	ScriptClassDesc_t *GetScriptDesc_Impl();

	enum
	{
		NUM_POSEPAREMETERS = 24,
		NUM_BONECTRLS = 4
	};

	// Inherited from IClientUnknown
public:
	IClientModelRenderable*	GetClientModelRenderable_Impl();

	// Inherited from IClientModelRenderable
public:
	bool GetRenderData_Impl( void *pData, ModelDataCategory_t nCategory );

public:
	CBaseAnimating();
	~CBaseAnimating() noexcept;

#ifdef DEBUG
	std::vector< float > m_flBoneSetupPerfHistory;
#endif

	CBaseAnimating*		GetBaseAnimating_Impl() { return this; }

	bool UsesPowerOfTwoFrameBufferTexture( void );

	int GetRenderFlags_Impl( void );

	bool	Interpolate_Impl( float currentTime );
	bool	Simulate_Impl();	
	void	Release_Impl();	

	float	GetAnimTimeInterval( void ) const;

	// Get bone controller values.
	void GetBoneControllers( float controllers[MAXSTUDIOBONECTRLS] );
	void	GetBoneControllers_Impl(float controllers[MAXSTUDIOBONECTRLS]);
	float	SetBoneController ( int iController, float flValue );

	LocalFlexController_t GetNumFlexControllers( void );
	const char *GetFlexDescFacs( int iFlexDesc );
	const char *GetFlexControllerName( LocalFlexController_t iFlexController );
	const char *GetFlexControllerType( LocalFlexController_t iFlexController );

	void	GetAimEntOrigin_Impl( IClientEntity *pAttachedTo, Vector *pAbsOrigin, QAngle *pAbsAngles );

	// Computes a box that surrounds all hitboxes
	bool ComputeHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );
	bool ComputeEntitySpaceHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Gets the hitbox-to-world transforms, returns false if there was a problem
	bool HitboxToWorldTransforms( matrix3x4_t *pHitboxToWorld[MAXSTUDIOBONES] );

	// base model functionality
	float		  ClampCycle( float cycle, bool isLooping );
	void GetPoseParameters( CStudioHdr *pStudioHdr, float poseParameter[MAXSTUDIOPOSEPARAM] );
	void CalcBoneMerge( int boneMask );
	void BuildTransformations( CStudioHdr *pStudioHdr, BoneVector *pos, BoneQuaternion q[], const matrix3x4_t& cameraTransform, int boneMask, CBoneBitList &boneComputed );
	void BuildTransformations_Impl( CStudioHdr *pStudioHdr, BoneVector *pos, BoneQuaternion q[], const matrix3x4_t& cameraTransform, int boneMask, CBoneBitList &boneComputed );
	void BuildJiggleTransformations( int boneIndex, const mstudiojigglebone_t *jiggleParams, const matrix3x4_t &goalMX, bool coordSystemIsFlipped );
	void ApplyBoneMatrixTransform( matrix3x4_t& transform );
	void ApplyBoneMatrixTransform_Impl( matrix3x4_t& transform );
 	int	VPhysicsGetObjectList_Impl( IPhysicsObject **pList, int listMax );

	// model specific
	bool SetupBones_Impl( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime );

	void UpdateIKLocks( float currentTime );
	void CalculateIKLocks( float currentTime );
	int DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	int InternalDrawModel( int flags, const RenderableInstance_t &instance );
	int	InternalDrawModel_Impl( int flags, const RenderableInstance_t &instance );
	bool OnInternalDrawModel( ClientModelRenderInfo_t *pInfo );
	bool OnInternalDrawModel_Impl( ClientModelRenderInfo_t *pInfo );
	bool OnPostInternalDrawModel( ClientModelRenderInfo_t *pInfo );
	void		DoInternalDrawModel( class IMatRenderContext *pRenderContext, ClientModelRenderInfo_t *pInfo, DrawModelState_t *pState, matrix3x4_t *pBoneToWorldArray = nullptr );

	//
	CMouthInfo *GetMouth_Impl();
	void	ControlMouth( CStudioHdr *pStudioHdr );
	
	void DoExtraBoneProcessing( CStudioHdr *pStudioHdr, BoneVector pos[], BoneQuaternion q[], matrix3x4a_t boneToWorld[], CBoneBitList &boneComputed, CIKContext *pIKContext );
	void DoExtraBoneProcessing_Impl( CStudioHdr *pStudioHdr, BoneVector pos[], BoneQuaternion q[], matrix3x4a_t boneToWorld[], CBoneBitList &boneComputed, CIKContext *pIKContext ) { contract_assert( false ); }

	// override in sub-classes
	void DoAnimationEvents( CStudioHdr *pStudio );
	void DoAnimationEvents_Impl( CStudioHdr *pStudio );
	void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );
	void FireEvent_Impl( const Vector& origin, const QAngle& angles, int event, const char *options );
	void FireObsoleteEvent( const Vector& origin, const QAngle& angles, int event, const char *options );
	const char* ModifyEventParticles( const char* token ) { return token; }

	// Parses and distributes muzzle flash events
	bool DispatchMuzzleEffect( const char *options, bool isFirstPerson );
	void EjectParticleBrass( const char *pEffectName, const int iAttachment );

	// virtual	void AllocateMaterials( void );
	// virtual	void FreeMaterials( void );

	CStudioHdr *OnNewModel_Impl( void );
	CStudioHdr	*GetModelPtr() const;
	void InvalidateMdlCache() { UnlockStudioHdr(); delete m_pStudioHdr; m_pStudioHdr = nullptr; }
	
	void SetPredictable_Impl( bool state );
	void UseClientSideAnimation();
	bool	IsUsingClientSideAnimation()	{ return m_bClientSideAnimation; }

	// CBaseClientShader **p_ClientShaders;

	void StandardBlendingRules( CStudioHdr *pStudioHdr, BoneVector pos[], BoneQuaternionAligned q[], float currentTime, int boneMask );
	void StandardBlendingRules_Impl( CStudioHdr *pStudioHdr, BoneVector pos[], BoneQuaternionAligned q[], float currentTime, int boneMask );
	void UnragdollBlend( CStudioHdr *hdr, BoneVector pos[], BoneQuaternion q[], float currentTime );

	bool m_bMaintainSequenceTransitions; // kill-switch so entities can opt out of automatic transitions
	void MaintainSequenceTransitions( IBoneSetup &boneSetup, float flCycle, BoneVector pos[], BoneQuaternion q[] );
	void AccumulateLayers( IBoneSetup &boneSetup, BoneVector pos[], BoneQuaternion q[], float currentTime );
	void AccumulateLayers_Impl( IBoneSetup &boneSetup, BoneVector pos[], BoneQuaternion q[], float currentTime );

	// Attachments
	int	LookupAttachment_Impl( const char *pAttachmentName );
	int		LookupRandomAttachment( const char *pAttachmentNameSubstring );

	int		LookupPoseParameter( CStudioHdr *pStudioHdr, const char *szName );
	inline int LookupPoseParameter( const char *szName ) { return LookupPoseParameter(GetModelPtr(), szName); }

	float	SetPoseParameter( CStudioHdr *pStudioHdr, const char *szName, float flValue );
	inline float SetPoseParameter( const char *szName, float flValue ) { return SetPoseParameter( GetModelPtr(), szName, flValue ); }
	float	SetPoseParameter( CStudioHdr *pStudioHdr, int iParameter, float flValue );
	inline float SetPoseParameter( int iParameter, float flValue ) { return SetPoseParameter( GetModelPtr(), iParameter, flValue ); }
	float	GetPoseParameter( int iParameter );

	float	GetPoseParameterRaw( int iPoseParameter );  // returns raw 0..1 value
	bool	GetPoseParameterRange( int iPoseParameter, float &minValue, float &maxValue );

	int		LookupBone( const char *szName );
	void	GetBonePosition( int iBone, Vector &origin, QAngle &angles );
	void	GetBonePosition( int iBone, Vector &origin );
	void	GetBoneTransform( int iBone, matrix3x4_t &pBoneToWorld );
	int		GetHitboxBone( int hitboxIndex );
	
	void	GetHitboxBonePosition( int iBone, Vector &origin, QAngle &angles, QAngle hitboxOrientation );
	void	GetHitboxBoneTransform( int iBone, QAngle hitboxOrientation, matrix3x4_t &pOut );

	void	CopySequenceTransitions( CBaseAnimating *pCopyFrom );
	//bool solveIK(float a, float b, const Vector &Foot, const Vector &Knee1, Vector &Knee2);
	//void DebugIK( mstudioikchain_t *pikchain );

	// Bone attachments
	void		AttachEntityToBone( CBaseAnimating* attachTarget, int boneIndexAttached=-1, Vector bonePosition=Vector(0,0,0), QAngle boneAngles=QAngle(0,0,0) );
	void				AddBoneAttachment( CBaseAnimating* newBoneAttachment );
	void				RemoveBoneAttachment( CBaseAnimating* boneAttachment );
	void				RemoveBoneAttachments();
	void				DestroyBoneAttachments();
	void				MoveBoneAttachments( CBaseAnimating* attachTarget );
	int					GetNumBoneAttachments();
	CBaseAnimating*	GetBoneAttachment( int i );
	void		NotifyBoneAttached( CBaseAnimating* attachTarget );

	void PostBuildTransformations( CStudioHdr *pStudioHdr, BoneVector *pos, BoneQuaternion q[] );
	void		PostBuildTransformations_Impl( CStudioHdr *pStudioHdr, BoneVector *pos, BoneQuaternion q[] ) {}

private:
	void		UpdateBoneAttachments( void );

public:

	void					PreDataUpdate_Impl( DataUpdateType_t updateType );
	void					PostDataUpdate_Impl( DataUpdateType_t updateType );
	
	void					NotifyShouldTransmit_Impl( ShouldTransmitState_t state );
	void					OnPreDataChanged_Impl( DataUpdateType_t updateType );
	void					OnDataChanged_Impl( DataUpdateType_t updateType );

	// This can be used to force client side animation to be on. Only use if you know what you're doing!
	// Normally, the server entity should set this.
	void							ForceClientSideAnimationOn();
	
	void							AddToClientSideAnimationList();
	void							RemoveFromClientSideAnimationList();

	bool					IsSelfAnimating_Impl();
	void					ResetLatched_Impl();

	// implements these so ragdolls can handle frustum culling & leaf visibility
	Vector GetThirdPersonViewPosition( void );
	Vector					GetThirdPersonViewPosition_Impl( void );
	void					GetRenderBounds_Impl( Vector& theMins, Vector& theMaxs );
	const Vector&			GetRenderOrigin_Impl( void );
	const QAngle&			GetRenderAngles_Impl( void );

	bool					GetSoundSpatialization_Impl( SpatializationInfo_t& info );

	// Attachments.
	using BaseClass::GetAttachment_Impl;
	// by name; the by-number GetAttachment is CBaseEntity's dispatcher
	using CBaseEntity::GetAttachment;
	bool							GetAttachment( const char *szName, Vector &absOrigin );
	bool							GetAttachment( const char *szName, Vector &absOrigin, QAngle &absAngles );

	// Inherited from CBaseEntity
	bool					GetAttachment_Impl( int number, Vector &origin );
	bool					GetAttachment_Impl( int number, Vector &origin, QAngle &angles );
	bool					GetAttachment_Impl( int number, matrix3x4_t &matrix );
	bool					GetAttachmentVelocity_Impl( int number, Vector &originVel, Quaternion &angleVel );
	bool					ComputeLightingOrigin_Impl( int nAttachmentIndex, Vector modelLightingCenter, const matrix3x4_t &matrix, Vector &transformedLightingCenter );

	void					InvalidateAttachments_Impl();
	
	// Returns the attachment in local space
	bool							GetAttachmentLocal( int iAttachment, matrix3x4_t &attachmentToLocal );
	bool							GetAttachmentLocal( int iAttachment, Vector &origin, QAngle &angles );
	bool                            GetAttachmentLocal( int iAttachment, Vector &origin );

	// Should this object cast render-to-texture shadows?
	ShadowType_t			ShadowCastType_Impl();

	// Should we collide?
	CollideType_t			GetCollideType_Impl( void );

	bool					TestCollision_Impl( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	bool					TestHitboxes_Impl( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );

	// returns true if we are of type CClientRagdoll
	bool IsClientRagdoll(  ) const;
	bool					IsClientRagdoll_Impl() const { return false; }

	// returns true if we're currently being ragdolled
	bool							IsRagdoll() const;
	CBaseAnimating * BecomeRagdollOnClient(  );
	CBaseAnimating			*BecomeRagdollOnClient_Impl();
	CClientRagdoll			*CreateClientRagdoll( bool bRestoring = false );
	CBaseAnimating					*CreateRagdollCopy();
	bool							InitAsClientRagdoll( const matrix3x4_t *pDeltaBones0, const matrix3x4_t *pDeltaBones1, const matrix3x4_t *pCurrentBonePosition, float boneDt, Vector vecForceOverride, bool bleedOut=true );
	bool							InitAsClientRagdoll( const matrix3x4_t *pDeltaBones0, const matrix3x4_t *pDeltaBones1, const matrix3x4_t *pCurrentBonePosition, float boneDt, bool bleedOut=true );
	void							IgniteRagdoll( CBaseAnimating *pSource );
	void							TransferDissolveFrom( CBaseAnimating *pSource );
	void					SaveRagdollInfo( int numbones, const matrix3x4_t &cameraTransform, CBoneAccessor &pBoneToWorld );
	bool					RetrieveRagdollInfo( BoneVector *pos, BoneQuaternion *q );
	void					Clear_Impl( void );
	void							ClearRagdoll();
	void							CreateUnragdollInfo( CBaseAnimating *pRagdoll );
	void							ForceSetupBonesAtTime( matrix3x4a_t *pBonesOut, float flTime );
	void GetRagdollInitBoneArrays( matrix3x4a_t *pDeltaBones0, matrix3x4a_t *pDeltaBones1, matrix3x4a_t *pCurrentBones, float boneDt );
	void					GetRagdollInitBoneArrays_Impl( matrix3x4a_t *pDeltaBones0, matrix3x4a_t *pDeltaBones1, matrix3x4a_t *pCurrentBones, float boneDt );

	// For shadows rendering the correct body + sequence...
	int GetBody_Impl()			{ return m_nBody; }
	int GetSkin_Impl()			{ return m_nSkin; }

	bool							IsOnFire() { return ( (GetFlags() & FL_ONFIRE) != 0 ); }
	float							GetFrozenAmount() { return m_flFrozen; }

	inline float					GetPlaybackRate() const;
	inline void						SetPlaybackRate( float rate );

	void							SetModelScale( float scale, ModelScaleType_t scaleType = HIERARCHICAL_MODEL_SCALE );
	inline float					GetModelScale() const { return m_flModelScale; }
	float							GetModelHierarchyScale() const;	// Get the overall scale of the entire hierarchy (model scale can be local, per-bone)

	ModelScaleType_t GetModelScaleType() const;
	void SetModelScaleType( ModelScaleType_t scaleType );

	inline bool						IsModelScaleFractional() const;  /// very fast way to ask if the model scale is < 1.0f  (faster than if (GetModelScale() < 1.0f) )

	int								GetSequence();
	void SetSequence( int nSequence );
	void					SetSequence_Impl(int nSequence);
	inline void						ResetSequence(int nSequence);
	void							OnNewSequence( );
	float							GetSequenceGroundSpeed( CStudioHdr *pStudioHdr, int iSequence );
	inline float					GetSequenceGroundSpeed( int iSequence ) { return GetSequenceGroundSpeed(GetModelPtr(), iSequence); }
	bool							IsSequenceLooping( CStudioHdr *pStudioHdr, int iSequence );
	inline bool						IsSequenceLooping( int iSequence ) { return IsSequenceLooping(GetModelPtr(),iSequence); }
	float							GetSequenceMoveDist( CStudioHdr *pStudioHdr, int iSequence );
	void							GetSequenceLinearMotion( int iSequence, Vector *pVec );
	float							GetSequenceLinearMotionAndDuration( int iSequence, Vector *pVec );
	bool							GetSequenceMovement( int nSequence, float fromCycle, float toCycle, Vector &deltaPosition, QAngle &deltaAngles );
	void							GetBlendedLinearVelocity( Vector *pVec );
	void							SetMovementPoseParams( const Vector &vecLocalVelocity, int iMoveX, int iMoveY, int iXSign = 1, int iYSign = 1 );
	int								LookupSequence ( const char *label );
	int								LookupSequence ( CStudioHdr* pHdr, const char *label );
	int								LookupActivity( const char *label );
	float							GetFirstSequenceAnimTag( int sequence, int nDesiredTag, float flStart = 0, float flEnd = 1 );
	float							GetAnySequenceAnimTag( int sequence, int nDesiredTag, float flDefault );
	char const						*GetSequenceName( int iSequence ); 
	char const						*GetSequenceActivityName( int iSequence );
	Activity						GetSequenceActivity( int iSequence );
	void					StudioFrameAdvance(); // advance animation frame to some time in the future
	void							ExtractBbox( int nSequence, Vector &mins, Vector &maxs );

	// Clientside animation
	float					FrameAdvance( float flInterval = 0.0f );
	float					GetSequenceCycleRate( CStudioHdr *pStudioHdr, int iSequence );
	float GetLayerSequenceCycleRate( CAnimationLayer *pLayer, int iSequence );
	float					GetLayerSequenceCycleRate_Impl( CAnimationLayer *pLayer, int iSequence ) { return GetSequenceCycleRate(GetModelPtr(),iSequence); }
	void UpdateClientSideAnimation(  );
	void					UpdateClientSideAnimation_Impl();
	void							ClientSideAnimationChanged();
	unsigned int ComputeClientSideAnimationFlags(  );
	unsigned int			ComputeClientSideAnimationFlags_Impl();
	float							GetGroundSpeed( void ) { return m_flGroundSpeed; }
	void					ReachedEndOfSequence() { return; }

	void SetCycle( float flCycle );
	float GetCycle() const;

	void SetBodygroup( int iGroup, int iValue );
	int GetBodygroup( int iGroup );
	void SetBodygroupPreset( char const *szName );

	void SetSkin( int iSkin );
	void SetBody( int iBody );

	const char *GetBodygroupName( int iGroup );
	int FindBodygroupByName( const char *name );
	int GetBodygroupCount( int iGroup );
	int GetNumBodyGroups( void );

	void							SetHitboxSet( int setnum );
	void							SetHitboxSetByName( const char *setname );
	int								GetHitboxSet( void );
	char const						*GetHitboxSetName( void );
	int								GetHitboxSetCount( void );
	void							DrawClientHitboxes( float duration = 0.0f, bool monocolor = false );
	void							DrawSkeleton( CStudioHdr const* pHdr, int iBoneMask ) const;

	CBaseAnimating*				FindFollowedEntity();

	bool					IsActivityFinished( void ) { return m_bSequenceFinished; }
	inline bool						IsSequenceFinished( void );
	inline bool						SequenceLoops( void ) { return m_bSequenceLoops; }

	// All view model attachments origins are stretched so you can place entities at them and
	// they will match up with where the attachment winds up being drawn on the view model, since
	// the view models are drawn with a different FOV.
	//
	// If you're drawing something inside of a view model's DrawModel() function, then you want the
	// original attachment origin instead of the adjusted one. To get that, call this on the 
	// adjusted attachment origin.
	void UncorrectViewModelAttachment( Vector &vOrigin );
	void					UncorrectViewModelAttachment_Impl( Vector &vOrigin ) {}

	// Call this if SetupBones() has already been called this frame but you need to move the
	// entity and rerender.
	void							InvalidateBoneCache();
	bool							IsBoneCacheValid() const;	// Returns true if the bone cache is considered good for this frame.
	void							GetCachedBoneMatrix( int boneIndex, matrix3x4_t &out );

	// Wrappers for CBoneAccessor.
	const matrix3x4a_t&				GetBone( int iBone ) const;
	matrix3x4a_t&					GetBoneForWrite( int iBone );
	matrix3x4a_t*					GetBoneArrayForWrite();

	bool							isBoneAvailableForRead( int iBone ) const;
	bool							isBoneAvailableForWrite( int iBone ) const;

	// Used for debugging. Will produce asserts if someone tries to setup bones or
	// attachments before it's allowed.
	// Use the "AutoAllowBoneAccess" class to auto push/pop bone access.
	// Use a distinct "tag" when pushing/popping - asserts when push/pop tags do not match.
	struct AutoAllowBoneAccess
	{
		AutoAllowBoneAccess( bool bAllowForNormalModels, bool bAllowForViewModels );
		~AutoAllowBoneAccess() noexcept;
	};
	static void						PushAllowBoneAccess( bool bAllowForNormalModels, bool bAllowForViewModels, char const *tagPush );
	static void						PopBoneAccess( char const *tagPop );
	static void						ThreadedBoneSetup();
	static bool						InThreadedBoneSetup();
	static void						InitBoneSetupThreadPool();
	static void						ShutdownBoneSetupThreadPool();
	void							MarkForThreadedBoneSetup();
	static void						SetupBonesOnBaseAnimating( CBaseAnimating *&pBaseAnimating );

	// Invalidate bone caches so all SetupBones() calls force bone transforms to be regenerated.
	static void						InvalidateBoneCaches();
	// Enable/Disable use of stale data, instead of updating contents of bonecache
	static void						EnableNewBoneSetupRequest( bool bEnable ) { s_bEnableNewBoneSetupRequest = bEnable; };
	// Enable/Disable Invalidation of Bone Caches
	static void						EnableInvalidateBoneCache( bool bEnable ) { s_bEnableInvalidateBoneCache = bEnable; };

	// Purpose: My physics object has been updated, react or extract data
	void					VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );

	void DisableMuzzleFlash();		// Turn off the muzzle flash (ie: signal that we handled the server's event).
	void DoMuzzleFlash(  );
	void DoMuzzleFlash_Impl();	// Force a muzzle flash event. Note: this only QUEUES an event, so
									// ProcessMuzzleFlashEvent will get called later.
	bool ShouldMuzzleFlash() const;	// Is the muzzle flash event on?

	// This is called to do the actual muzzle flash effect.
	void ProcessMuzzleFlashEvent(  );
	void ProcessMuzzleFlashEvent_Impl();
	
	// Update client side animations
	static void UpdateClientSideAnimations();

	// Load the model's keyvalues section and create effects listed inside it
	void InitModelEffects( void );

	// Sometimes the server wants to update the client's cycle to get the two to run in sync (for proper hit detection)
	void SetServerIntendedCycle( float intended );
	void SetServerIntendedCycle_Impl( float intended ) { intended; }
	float GetServerIntendedCycle( void );
	float GetServerIntendedCycle_Impl( void ) { return -1.0f; }

	// For prediction
	int								SelectWeightedSequence ( int activity );
	int								SelectWeightedSequenceFromModifiers( Activity activity, const ActivityModifierSym_t *pActivityModifiers, int iModifierCount );
	void							ResetSequenceInfo( void );
	float							SequenceDuration( void );
	float							SequenceDuration( CStudioHdr *pStudioHdr, int iSequence );
	inline float					SequenceDuration( int iSequence ) { return SequenceDuration(GetModelPtr(), iSequence); }
	int								FindTransitionSequence( int iCurrentSequence, int iGoalSequence, int *piDir );

	void							RagdollMoved( void );

	void					GetToolRecordingState_Impl( KeyValues *msg );
	void					CleanupToolRecordingState_Impl( KeyValues *msg );

	void							SetReceivedSequence( void );
	bool ShouldResetSequenceOnNewModel( void );
	bool					ShouldResetSequenceOnNewModel_Impl( void );

	// View models say yes to this.
	bool IsViewModel( void ) const;
	bool					IsViewModel_Impl( void ) const;
	bool ShouldFlipModel( void );
	bool					ShouldFlipModel_Impl( void ) { return false; }

	// viewmodel or viewmodelattachmentmodel or lowerbody
	bool IsViewModelOrAttachment( void ) const;
	bool					IsViewModelOrAttachment_Impl( void ) const;

	void							EnableJiggleBones( void );
	void							DisableJiggleBones( void );

	void							ScriptSetPoseParameter( const char *szName, float fValue );

	void							SetRenderOriginOverride( const Vector &vec );
	void							DisableRenderOriginOverride( void );
	bool							IsUsingRenderOriginOverride( void ) { return m_vecRenderOriginOverride != vec3_invalid; }

	CBaseAnimating *		GetBoneSetupDependancy( void ) { return GetMoveParent() ? GetMoveParent()->GetBaseAnimating() : nullptr; }
	
	bool							GetRootBone( matrix3x4_t &rootBone );
	inline void						SetUseParentLightingOrigin( bool value ){ m_bUseParentLightingOrigin = value; }

	void					SetCustomMaterial( ICustomMaterial *pCustomMaterial, int nIndex = 0 );

	void					SetAllowFastPath( bool bAllow ) { m_bCanUseFastPath = bAllow; }

protected:
	// View models scale their attachment positions to account for FOV. To get the unmodified
	// attachment position (like if you're rendering something else during the view model's DrawModel call),
	// use TransformViewModelAttachmentToWorld.
	void FormatViewModelAttachment( int nAttachment, matrix3x4_t &attachmentToWorld );
	void					FormatViewModelAttachment_Impl( int nAttachment, matrix3x4_t &attachmentToWorld ) {}

	bool							IsBoneAccessAllowed() const;
	CMouthInfo&						MouthInfo();

	// Models used in a ModelPanel say yes to this
	bool					IsMenuModel() const;

	// Allow studio models to tell CBaseEntity what their m_nBody value is
	public: int						GetStudioBody_Impl( void ) { return m_nBody; }
	protected:

	bool					CalcAttachments();

	bool					ComputeStencilState( ShaderStencilState_t *pStencilState );

	bool					WantsInterpolatedVars() { return true; }

	void					ResetSequenceLooping() { m_bSequenceFinished = false; }

private:
	// This method should return true if the bones have changed + SetupBones needs to be called
	float LastBoneChangedTime(  );
	float					LastBoneChangedTime_Impl() { return std::numeric_limits<float>::max(); }

	CBoneList*						RecordBones( CStudioHdr *hdr, matrix3x4_t *pBoneState );

	bool							PutAttachment( int number, const matrix3x4_t &attachmentToWorld );
	void							TermRopes();

	void							DelayedInitModelEffects( void );
	void							ParseModelEffects( KeyValues *modelKeyValues );

	void							UpdateRelevantInterpolatedVars();
	void							AddBaseAnimatingInterpolatedVars();
	void							RemoveBaseAnimatingInterpolatedVars();

	void							LockStudioHdr();
	void							UnlockStudioHdr();

public:
	CRagdoll						*m_pRagdoll;
	CBaseAnimating					*m_pClientsideRagdoll;

	// Hitbox set to use (default 0)
	[[= ks::reflect::Net{} ]] int								m_nHitboxSet;

	CSequenceTransitioner			m_SequenceTransitioner;
private:

// BEGIN PREDICTION DATA COMPACTION (these fields are together to allow for faster copying in prediction system)
// FTYPEDESC_INSENDTABLE STUFF
protected:

	//float							m_flCycle;
	// This needs to be ranged checked because some interpolation edge cases
	// can assign it to values far out of range. Interpolation vars will only
	// clamp range checked vars.
	CRangeCheckedVar<float, -2, 2, 0>		m_flCycle;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_NOERRORCHECK } ]] [[= ks::reflect::Net{} ]] float							m_flPlaybackRate;// Animation playback framerate

// FTYPEDESC_INSENDTABLE STUFF (end)
public:
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{} ]] int								m_nSkin;// Texture group to use
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{} ]] int								m_nBody;// Object bodygroup

	int								m_nCustomBlendingRuleMask;

	unsigned int					m_nAnimLODflags;
	unsigned int					m_nAnimLODflagsOld;

	inline void SetAnimLODflag( unsigned int nNewFlag )		{ m_nAnimLODflags |= (nNewFlag); }
	inline void UnSetAnimLODflag( unsigned int nNewFlag )	{ m_nAnimLODflags &= (~nNewFlag); }
	inline bool IsAnimLODflagSet( unsigned int nFlag )		{ return (m_nAnimLODflags & (nFlag)) != 0; }
	inline void ClearAnimLODflags( void )					{ m_nAnimLODflags = 0; }

	int								m_nComputedLODframe;
	float							m_flDistanceFromCamera;

protected:
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_NOERRORCHECK } ]] [[= ks::reflect::Net{} ]] int								m_nNewSequenceParity;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_NOERRORCHECK } ]] [[= ks::reflect::Net{} ]] int								m_nResetEventsParity;
	int								m_nPrevNewSequenceParity;
	int								m_nPrevResetEventsParity;

	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.02f } ]] [[= ks::reflect::Net{} ]] float							m_flEncodedController[MAXSTUDIOBONECTRLS];	
private:
	// This is compared against m_nOldMuzzleFlashParity to determine if the entity should muzzle flash.
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{} ]] unsigned char					m_nMuzzleFlashParity;
// END PREDICTION DATA COMPACTION

	bool							ShouldSkipAnimationFrame( float currentTime );
	int								m_nLastNonSkippedFrame;

	BoneVector						m_pos_cached[MAXSTUDIOBONES];
	BoneQuaternionAligned			m_q_cached[MAXSTUDIOBONES];

protected:
	CIKContext						*m_pIk;

	int								m_iEyeAttachment;

	// Decomposed ragdoll info
	bool							m_bStoreRagdollInfo;
	RagdollInfo_t					*m_pRagdollInfo;
	[[= ks::reflect::Net{} ]] Vector							m_vecForce;
	[[= ks::reflect::Net{} ]] int								m_nForceBone;

	// Is bone cache valid
	// bone transformation matrix
	unsigned long					m_iMostRecentModelBoneCounter;
	unsigned long					m_iMostRecentBoneSetupRequest;
	CBaseAnimating *				m_pNextForThreadedBoneSetup;
	int								m_iPrevBoneMask;
	int								m_iAccumulatedBoneMask;

	static bool						s_bEnableInvalidateBoneCache;
	static bool						s_bEnableNewBoneSetupRequest;

	CBoneAccessor					m_BoneAccessor;
	std::recursive_mutex				m_BoneSetupLock;

	ClientSideAnimationListHandle_t	m_ClientSideAnimationListHandle;

	// Client-side animation
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int } ]] bool							m_bClientSideFrameReset;

	// Bone attachments. Used for attaching one BaseAnimating to another's bones.
	// Client side only.
	std::vector< CHandle<CBaseAnimating> > m_BoneAttachments;
	int								m_boneIndexAttached;
	Vector							m_bonePosition;
	QAngle							m_boneAngles;
	CHandle<CBaseAnimating>		m_pAttachedTo;

protected:

	[[= ks::reflect::Net{} ]] float							m_flFrozen;

	// Can we use the fast rendering path?
	bool							m_bCanUseFastPath;

private:
	float							m_flGroundSpeed;	// computed linear movement rate for current sequence
	float							m_flLastEventCheck;	// cycle index of when events were last checked
	bool							m_bSequenceFinished;// flag set when StudioAdvanceFrame moves across a frame boundry
	bool							m_bSequenceLoops;	// true if the sequence loops

	bool							m_bIsUsingRelativeLighting;

	// Mouth lipsync/envelope following values
	CMouthInfo						m_mouth;

	[[= ks::reflect::Net{} ]] ks::net::var< float > m_flModelScale{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< ModelScaleType_t > m_ScaleType{ this };

	// Ropes that got spawned when the model was created.
	std::vector<CRopeKeyframe*> m_Ropes;

	// event processing info
	float							m_flPrevEventCycle;
	int								m_nEventSequence;

	// Animation blending factors
	[[= ks::reflect::Net{} ]] float							m_flPoseParameter[MAXSTUDIOPOSEPARAM];
	CInterpolatedVarArray< float, MAXSTUDIOPOSEPARAM >		m_iv_flPoseParameter;
	float							m_flOldPoseParameters[MAXSTUDIOPOSEPARAM];

	CInterpolatedVarArray< float, MAXSTUDIOBONECTRLS >		m_iv_flEncodedController;
	float							m_flOldEncodedController[MAXSTUDIOBONECTRLS];

	// Clientside animation
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int } ]] bool							m_bClientSideAnimation;
	bool							m_bLastClientSideFrameReset;

	Vector							m_vecPreRagdollMins;
	Vector							m_vecPreRagdollMaxs;
	bool							m_builtRagdoll;
	bool							m_bReceivedSequence;
	bool							m_bIsStaticProp;

	// Current animation sequence
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_Sequence, ks::reflect::WireSide::Recv>{} ]] int								m_nSequence;

	// Current cycle location from server
protected:
	CInterpolatedVar< CRangeCheckedVar<float, -2, 2, 0> >		m_iv_flCycle;
	//CInterpolatedVar< float >		m_iv_flCycle;
	float							m_flOldCycle;
	float							m_prevClientCycle;
	float							m_prevClientAnimTime;

	// True if bone setup should latch bones for demo polish subsystem
	bool							m_bBonePolishSetup;

	bool UpdateBlending( int flags, const RenderableInstance_t &instance );
	
	void CheckIfEntityShouldForceRTTShadows( void );
	ShadowType_t GetShadowCastTypeForStudio( CStudioHdr *pStudioHdr );
	bool m_bForceRTTShadows;

private:
	int m_nPrevBody;
	int m_nPrevSkin;

	float							m_flOldModelScale = 0.0f;
	int								m_nOldSequence = 0;
	CBoneMergeCache					*m_pBoneMergeCache = nullptr;	// This caches the strcmp lookups that it has to do
														// when merg

	std::vector< matrix3x4a_t >		m_CachedBoneData; // never access this directly. Use m_BoneAccessor.
	float							m_flLastBoneSetupTime = 0.0f;
	CJiggleBones					*m_pJiggleBones = nullptr;
	bool							m_isJiggleBonesEnabled;

	// Calculated attachment points
	std::vector< CAttachmentData >		m_Attachments;

	void							SetupBones_AttachmentHelper( CStudioHdr *pStudioHdr );
	[[= ks::reflect::Net{} ]] EHANDLE							m_hLightingOrigin;

	unsigned char					m_nOldMuzzleFlashParity;

	bool							m_bInitModelEffects;

	static bool						m_bBoneListInUse;
	static CBoneList				m_recordingBoneList;

	[[= ks::reflect::Net{} ]] bool							m_bSuppressAnimSounds;

private:
	mutable CStudioHdr				*m_pStudioHdr;
	mutable MDLHandle_t				m_hStudioHdr;
	std::recursive_mutex				m_StudioHdrInitLock;

	ks::tracked_ref<CNewParticleEffect>	m_ejectBrassEffect;
	int								m_iEjectBrassAttachment;

	Vector							m_vecRenderOriginOverride;
	bool							m_bUseParentLightingOrigin;

	friend class CBaseAnimatingOverlay;
};

class CClientRagdoll : public CBaseAnimating, public IPVSNotify
{
	[[no_unique_address]] ks::kind_stamp< CClientRagdoll > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CClientRagdoll() noexcept;
private:
public:
	CClientRagdoll( bool bRestoring = true , bool fullInit = true);
public:
	DECLARE_CLASS( CClientRagdoll, CBaseAnimating );

	// inherited from IClientUnknown
	IClientModelRenderable*	GetClientModelRenderable_Impl();

	// inherited from IPVSNotify
	void OnPVSStatusChanged( bool bInPVS );

	void Release_Impl( void );
	void SetupWeights_Impl( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights );
	void ImpactTrace_Impl( trace_t *pTrace, int iDamageType, const char *pCustomImpactName );
	void ClientThink_Impl( void );
	void ReleaseRagdoll( void ) { m_bReleaseRagdoll = true;	}
	bool ShouldSavePhysics_Impl( void ) { return true; }
	void	OnSave_Impl();
	void	OnRestore_Impl();
	int ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() | FCAP_SAVE_NON_NETWORKABLE; }
	IPVSNotify*				GetPVSNotifyInterface_Impl() { return this; }

	void	HandleAnimatedFriction( void );
	void SUB_Remove_Impl( void );

	void	FadeOut( void );
	float LastBoneChangedTime_Impl();

	inline bool IsFadingOut() { return m_bFadingOut; }

	bool m_bFadeOut;
	bool m_bImportant;
	float m_flEffectTime;

	// returns true if we are of type CClientRagdoll
	bool					IsClientRagdoll_Impl() const { return true; }

private:
	int m_iCurrentFriction;
	int m_iMinFriction;
	int m_iMaxFriction;
	float m_flFrictionModTime;
	float m_flFrictionTime;

	int  m_iFrictionAnimState;
	bool m_bReleaseRagdoll;

	bool m_bFadingOut;

	float m_flScaleEnd[NUM_HITBOX_FIRES];
	float m_flScaleTimeStart[NUM_HITBOX_FIRES];
	float m_flScaleTimeEnd[NUM_HITBOX_FIRES];
};

//-----------------------------------------------------------------------------
// Purpose: Serves the 90% case of calling SetSequence / ResetSequenceInfo.
//-----------------------------------------------------------------------------
void CBaseAnimating::ResetSequence(int nSequence)
{
	SetSequence( nSequence );
	ResetSequenceInfo();
}

float CBaseAnimating::GetPlaybackRate() const
{
	return m_flPlaybackRate * clamp( 1.0f - m_flFrozen, 0.0f, 1.0f );
}

void CBaseAnimating::SetPlaybackRate( float rate )
{
	m_flPlaybackRate = rate;
}

//-----------------------------------------------------------------------------
// Purpose: return a pointer to an updated studiomdl cache cache
//-----------------------------------------------------------------------------

bool CBaseAnimating::IsModelScaleFractional() const   /// very fast way to ask if the model scale is < 1.0f
{
	return std::bit_cast< int >( m_flModelScale.Get() ) < 0x3f800000;
}

bool CBaseAnimating::IsSequenceFinished( void ) 
{ 
	return m_bSequenceFinished; 
}

float CBaseAnimating::SequenceDuration( void )
{ 
	return SequenceDuration( GetSequence() ); 
}

class CBaseAnimatingOverlay : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CBaseAnimatingOverlay > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CBaseAnimatingOverlay() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_BaseAnimatingOverlay" } ]]
	[[= ks::reflect::SubTable<"overlay_vars", &DT_OverlayVars::g_RecvTable, nullptr, true>{} ]]
	[[= ks::reflect::NetTable{ .name = "DT_OverlayVars", .base = false } ]]
	// 15, i.e. CBaseAnimatingOverlay::MAX_OVERLAYS -- the class is incomplete here
	[[= ks::reflect::UtlVec<"m_AnimOverlay", 15,
	&DT_Animationlayer::g_RecvTable,
	ResizeAnimationLayerCallback, "DT_OverlayVars">{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseAnimatingOverlay, CBaseAnimating );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	// Inherited from CBaseAnimating
public:
	CBaseAnimatingOverlay *GetBaseAnimatingOverlay_Impl() { return this; }

	void	AccumulateLayers_Impl( IBoneSetup &boneSetup, BoneVector pos[], BoneQuaternion q[], float currentTime );
	void	DoAnimationEvents_Impl( CStudioHdr *pStudioHdr );
	void	GetRenderBounds_Impl( Vector& theMins, Vector& theMaxs );
	CStudioHdr *OnNewModel_Impl();

	bool	Interpolate_Impl( float flCurrentTime );

public:
	enum
	{
		MAX_OVERLAYS = 15,
	};

	CBaseAnimatingOverlay();
	CAnimationLayer* GetAnimOverlay( int i, bool bUseOrder = true );
	void			SetNumAnimOverlays( int num );	// This makes sure there is space for this # of layers.
	int				GetNumAnimOverlays() const;
	void			SetOverlayPrevEventCycle( int nSlot, float flValue );

	void			CheckInterpChanges( void );
	void			CheckForLayerPhysicsInvalidate( void );

	bool UpdateDispatchLayer( CAnimationLayer *pLayer, CStudioHdr *pWeaponStudioHdr, int iSequence );
	bool UpdateDispatchLayer_Impl( CAnimationLayer *pLayer, CStudioHdr *pWeaponStudioHdr, int iSequence );
	void AccumulateDispatchedLayers( CBaseAnimatingOverlay *pWeapon, CStudioHdr *pWeaponStudioHdr, IBoneSetup &boneSetup, BoneVector pos[], BoneQuaternion q[], float currentTime );
	void RegenerateDispatchedLayers( IBoneSetup &boneSetup, BoneVector pos[], BoneQuaternion q[], float currentTime );

	void AccumulateInterleavedDispatchedLayers( CBaseAnimatingOverlay *pWeapon, IBoneSetup &boneSetup, BoneVector pos[], BoneQuaternion q[], float currentTime, bool bSetupInvisibleWeapon = false );

	void NotifyOnLayerChangeSequence( const CAnimationLayer* pLayer, const int nNewSequence );
	void	NotifyOnLayerChangeSequence_Impl( const CAnimationLayer* pLayer, const int nNewSequence ) {};
	void NotifyOnLayerChangeWeight( const CAnimationLayer* pLayer, const float flNewWeight );
	void	NotifyOnLayerChangeWeight_Impl( const CAnimationLayer* pLayer, const float flNewWeight ) {};
	void NotifyOnLayerChangeCycle( const CAnimationLayer* pLayer, const float flNewCycle );
	void	NotifyOnLayerChangeCycle_Impl( const CAnimationLayer* pLayer, const float flNewCycle ) {};

private:
	void CheckForLayerChanges( CStudioHdr *hdr, float currentTime );

	std::vector< CAnimationLayer >	m_AnimOverlay;
	std::vector< CInterpolatedVar< CAnimationLayer > >	m_iv_AnimOverlay;

	float m_flOverlayPrevEventCycle[ MAX_OVERLAYS ];

	CBaseAnimatingOverlay( const CBaseAnimatingOverlay & ); // not defined, not accessible

	friend void ResizeAnimationLayerCallback( void *pStruct, int offsetToUtlVector, int len );
};

// IMPLEMENT_CLIENTCLASS_DT, so this half carries a baseclass prop; the server half is _NOBASE
class CSceneEntity : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSceneEntity > m_kindStamp{ this };
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	[[= ks::reflect::NetTable{ .name = "DT_SceneEntity" } ]]
	[[= ks::reflect::UtlVec<"m_hActorList", MAX_ACTORS_IN_SCENE, nullptr>{} ]]
	static constexpr bool ks_class = true;

	friend class CChoreoEventCallback;

public:
	DECLARE_CLASS( CSceneEntity, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CSceneEntity( void );
	~CSceneEntity() noexcept;

	// From IChoreoEventCallback
	void StartEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );
	void EndEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );
	void ProcessEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );
	bool CheckEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );

	void PostDataUpdate_Impl( DataUpdateType_t updateType );
	void PreDataUpdate_Impl( DataUpdateType_t updateType );

	void StopClientOnlyScene();
	void SetupClientOnlyScene( const char *pszFilename, CBaseFlex *pOwner = nullptr , bool bMultiplayer = false );

	void ClientThink_Impl();

	void					OnResetClientTime();

	CHandle< CBaseFlex >	GetActor( int i ){ return ( i < std::ssize( m_hActorList ) ) ? m_hActorList[i] : INVALID_EHANDLE; }

	void			DispatchStartSpeak( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event, soundlevel_t iSoundlevel );
	void			DispatchEndSpeak( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );

	bool IsClientOnly( void ){ return m_bClientOnly; }
	bool IsMultiplayer() const	{ return m_bMultiplayer; }

private:

	void					ResetActorFlexesForScene();

	// Scene load/unload
	CChoreoScene			*LoadScene( const char *filename );
	void					LoadSceneFromFile( const char *filename );
	void					UnloadScene( void );
	void					PrefetchAnimBlocks( CChoreoScene *pScene );

	CBaseFlex				*FindNamedActor( CChoreoActor *pChoreoActor );

	void			DispatchStartFlexAnimation( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void			DispatchEndFlexAnimation( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void			DispatchStartExpression( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void			DispatchEndExpression( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void			DispatchStartGesture( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void			DispatchEndGesture( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartSequence( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchEndSequence( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void					DispatchProcessLoop( CChoreoScene *scene, CChoreoEvent *event );

	char const				*GetSceneFileName();

	void					DoThink( float frametime );

	void					ClearSceneEvents( CChoreoScene *scene, bool canceled );
	void					SetCurrentTime( float t, bool forceClientSync );

	bool					GetHWMorphSceneFileName( const char *pFilename, char *pHWMFilename );

private:

	void					CheckQueuedEvents();
	void					WipeQueuedEvents();
	void					QueueStartEvent( float starttime, CChoreoScene *scene, CChoreoEvent *event );

	[[= ks::reflect::Net{} ]] bool		m_bIsPlayingBack;
	[[= ks::reflect::Net{} ]] bool		m_bPaused;
	[[= ks::reflect::Net{} ]] bool		m_bMultiplayer;
	float		m_flCurrentTime;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_ForcedClientTime, ks::reflect::WireSide::Recv>{} ]] float		m_flForceClientTime;
	[[= ks::reflect::Net{} ]] int			m_nSceneStringIndex;
	bool		m_bClientOnly;

	CHandle< CBaseFlex >	m_hOwner; // if set, this overrides the m_hActorList in FindNamedActor()

	std::vector< CHandle< CBaseFlex > > m_hActorList;

private:
	bool		m_bWasPlaying;

	CChoreoScene *m_pScene;

	struct QueuedEvents_t
	{
		float			starttime;
		CChoreoScene	*scene;
		CChoreoEvent	*event;
	};

	std::vector< QueuedEvents_t > m_QueuedEvents;
};



//-----------------------------------------------------------------------------
// Purpose: One of a number of currently playing scene events for this actor
//-----------------------------------------------------------------------------
// FIXME: move this, it's only used in in baseflex and baseactor
class CSceneEventInfo
{
public:
	CSceneEventInfo();
	~CSceneEventInfo() noexcept; // out-of-line default destructor to deal with template on forward-declared class

	// The event handle of the current scene event
	CChoreoEvent	*m_pEvent;

	// Current Scene
	CChoreoScene	*m_pScene;

	// Current actor
	CChoreoActor	*m_pActor;

	CHandle< CSceneEntity >	m_hSceneEntity;

	// Set after the first time the event has been configured ( allows
	//  bumping markov index only at start of event playback, not every frame )
	bool			m_bStarted;

public:
	//	EVENT local data...
	// FIXME: Evil, make accessors or figure out better place
	// FIXME: This won't work, scenes don't save and restore...
	int						m_iLayer;
	int						m_iPriority;
	int						m_nSequence;
	bool					m_bIsGesture;
	float					m_flWeight; // used for suppressions of posture while moving

	// movement, faceto targets?
	EHANDLE					m_hTarget;
	bool					m_bIsMoving;
	bool					m_bHasArrived;
	float					m_flInitialYaw;
	float					m_flTargetYaw;
	float					m_flFacingYaw;

	// generic AI events
	int						m_nType;
	float					m_flNext;

	// is this event only client side?
	bool					m_bClientSide; 

	// cached flex file
	const flexsettinghdr_t *m_pExpHdr; 

	void					InitWeight( CBaseFlex *pActor );
	float					UpdateWeight( CBaseFlex *pActor );
};

// For phoneme emphasis track

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CBaseFlex : public CBaseAnimatingOverlay
{
	[[no_unique_address]] ks::kind_stamp< CBaseFlex > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseFlex" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseFlex, CBaseAnimatingOverlay );
public:
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					CBaseFlex();
	~CBaseFlex() noexcept;

	void Spawn_Impl();

	IClientModelRenderable*	GetClientModelRenderable_Impl();

	void InitPhonemeMappings();

	void		SetupMappings( char const *pchFileRoot );

	CStudioHdr *OnNewModel_Impl( void );

	void	StandardBlendingRules_Impl( CStudioHdr *hdr, BoneVector pos[], BoneQuaternionAligned q[], float currentTime, int boneMask );

	void OnThreadedDrawSetup_Impl();

	// model specific
	void BuildTransformations_Impl( CStudioHdr *pStudioHdr, BoneVector *pos, BoneQuaternion q[], const matrix3x4_t& cameraTransform, int boneMask, CBoneBitList &boneComputed );
	void	SetupWeights_Impl( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights );
	bool	UsesFlexDelayedWeights_Impl();

	bool	GetSoundSpatialization_Impl( SpatializationInfo_t& info );

	void	GetToolRecordingState_Impl( KeyValues *msg );

	// Called at the lowest level to actually apply a flex animation
	void			AddFlexAnimation( CSceneEventInfo *info );

	void			SetFlexWeight( LocalFlexController_t index, float value );
	float			GetFlexWeight( LocalFlexController_t index );

	// Look up flex controller index by global name
	LocalFlexController_t				FindFlexController( const char *szName );

public:
	[[= ks::reflect::Net{} ]] Vector			m_viewtarget;
	CInterpolatedVar< Vector >	m_iv_viewtarget;
	// indexed by model local flexcontroller
	[[= ks::reflect::Net{} ]] float			m_flexWeight[MAXSTUDIOFLEXCTRL];
	CInterpolatedVarArray< float, MAXSTUDIOFLEXCTRL >	m_iv_flexWeight;

	[[= ks::reflect::Net{} ]] int				m_blinktoggle;

	static int		AddGlobalFlexController( const char *szName );
	static char const *GetGlobalFlexControllerName( int idx );

	// bah, this should be unified with all prev/current stuff.

public:

	// Keep track of what scenes are being played
	void				StartChoreoScene( CChoreoScene *scene );
	void				RemoveChoreoScene( CChoreoScene *scene );

	// Start the specifics of an scene event
	bool		StartSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, CBaseEntity *pTarget );

	bool		ProcessSequenceSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );

	// Remove all playing events
	void				ClearSceneEvents( CChoreoScene *scene, bool canceled );

	// Stop specifics of event
	bool		ClearSceneEvent( CSceneEventInfo *info, bool fastKill, bool canceled );

	// Add the event to the queue for this actor
	void				AddSceneEvent( CChoreoScene *scene, CChoreoEvent *event, CBaseEntity *pTarget = nullptr, bool bClientSide = false, CSceneEntity *pSceneEntity = nullptr );

	// Remove the event from the queue for this actor
	void				RemoveSceneEvent( CChoreoScene *scene, CChoreoEvent *event, bool fastKill );

	// Checks to see if the event should be considered "completed"
	bool				CheckSceneEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );

	// Checks to see if a event should be considered "completed"
	bool		CheckSceneEventCompletion( CSceneEventInfo *info, float currenttime, CChoreoScene *scene, CChoreoEvent *event );

	int					FlexControllerLocalToGlobal( const flexsettinghdr_t *pSettinghdr, int key );
	void				EnsureTranslations( const flexsettinghdr_t *pSettinghdr );

	// For handling scene files
	const void			*FindSceneFile( const char *filename );

	static void			InvalidateFlexCaches();
	bool				IsFlexCacheValid() const;

private:
	Vector	SetViewTarget( CStudioHdr *pStudioHdr, const float *pGlobalFlexWeight );
	void	RunFlexRules( CStudioHdr *pStudioHdr, const float *pGlobalFlexWeight, float *dest );

	// Manipulation of events for the object
	// Should be called by think function to process all scene events
	// The default implementation resets m_flexWeight array and calls
	//  AddSceneEvents
	void ProcessSceneEvents( bool bFlexEvents, float *pGlobalFlexWeight );

	// Assumes m_flexWeight array has been set up, this adds the actual currently playing
	//  expressions to the flex weights and adds other scene events as needed
	bool ProcessSceneEvent( float *pGlobalFlexWeight, bool bFlexEvents, CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );

	bool RequestStartSequenceSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, CBaseEntity *pTarget );

	bool ProcessFlexAnimationSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );
	bool ProcessFlexSettingSceneEvent( float *pGlobalFlexWeight, CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );
	void AddFlexSetting( float *pGlobalFlexWeight, const char *expr, float scale, 
		const flexsettinghdr_t *pSettinghdr, bool newexpression );

	// Array of active SceneEvents, in order oldest to newest
	std::vector< CSceneEventInfo >		m_SceneEvents;
	std::vector< CChoreoScene * >		m_ActiveChoreoScenes;

	bool				HasSceneEvents() const;

private:
	// Mapping for each loaded scene file used by this actor: local flex controller index -> global
	std::map< const flexsettinghdr_t *, std::vector< int > > m_LocalToGlobal;

	float			m_blinktime;
	int				m_prevblinktoggle;

	int						m_iBlink;
	LocalFlexController_t	m_iEyeUpdown;
	LocalFlexController_t	m_iEyeRightleft;
	int				m_iMouthAttachment;

	float			*m_flFlexDelayedWeight;

	int					m_iMostRecentFlexCounter;
	Vector				m_CachedViewTarget;
	std::vector< float > m_CachedFlexWeights;
	std::vector< float > m_CachedDelayedFlexWeights;

	// shared flex controllers
	static int		g_numflexcontrollers;
	static char		*g_flexcontroller[MAXSTUDIOFLEXCTRL*4]; // room for global set of flexcontrollers
	static float	s_pGlobalFlexWeight[MAXSTUDIOFLEXCTRL*4];

protected:

	enum
	{
		PHONEME_CLASS_WEAK = 0,
		PHONEME_CLASS_NORMAL,
		PHONEME_CLASS_STRONG,

		NUM_PHONEME_CLASSES
	};

	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	struct Emphasized_Phoneme
	{
		// Global fields, setup at start
		char			classname[ 64 ];
		bool			required;
		// Global fields setup first time tracks played
		bool			basechecked;
		const flexsettinghdr_t *base;
		const flexsetting_t *exp;

		// Local fields, processed for each sentence
		bool			valid;
		float			amount;
	};

	Emphasized_Phoneme m_PhonemeClasses[ NUM_PHONEME_CLASSES ];

private:

	CBaseFlex( const CBaseFlex & ); // not defined, not accessible

	const flexsetting_t *FindNamedSetting( const flexsettinghdr_t *pSettinghdr, const char *expr );

	void			ProcessVisemes( Emphasized_Phoneme *classes, float *pGlobalFlexWeight );
	void			AddVisemesForSentence( float *pGlobalFlexWeight, Emphasized_Phoneme *classes, float emphasis_intensity, CSentence *sentence, float t, float dt, bool juststarted );
	void			AddViseme( float *pGlobalFlexWeight, Emphasized_Phoneme *classes, float emphasis_intensity, int phoneme, float scale, bool newexpression );
	bool			SetupEmphasisBlend( Emphasized_Phoneme *classes, int phoneme );
	void			ComputeBlendedSetting( Emphasized_Phoneme *classes, float emphasis_intensity );

};

class CBaseCombatCharacter : public CBaseFlex
{
	[[no_unique_address]] ks::kind_stamp< CBaseCombatCharacter > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseCombatCharacter" } ]]
	[[= ks::reflect::NetTable{ .name = "DT_BCCLocalPlayerExclusive", .base = false } ]]
	[[= ks::reflect::NetTable{ .name = "DT_BCCNonLocalPlayerExclusive", .base = false } ]]
	[[= ks::reflect::SubTable<"bcc_localdata", &DT_BCCLocalPlayerExclusive::g_RecvTable,
	nullptr, true>{} ]]
	[[= ks::reflect::SubTable<"bcc_nonlocaldata", &DT_BCCNonLocalPlayerExclusive::g_RecvTable,
	nullptr, true>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseCombatCharacter, CBaseFlex );
public:
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					CBaseCombatCharacter( void );
	~CBaseCombatCharacter() noexcept;

	bool	IsBaseCombatCharacter_Impl( void ) { return true; };
	CBaseCombatCharacter *MyCombatCharacterPointer_Impl( void ) { return this; }

	void DropPhysicsMag( const char *options );
	void DropPhysicsMag_Impl( const char *options ) {}

	// -----------------------
	// Vision
	// -----------------------
	enum FieldOfViewCheckType { USE_FOV, DISREGARD_FOV };
	bool IsAbleToSee( const CBaseEntity *entity, FieldOfViewCheckType checkFOV );	// Visible starts with line of sight, and adds all the extra game checks like fog, smoke, camo...
	bool IsAbleToSee( CBaseCombatCharacter *pBCC, FieldOfViewCheckType checkFOV );	// Visible starts with line of sight, and adds all the extra game checks like fog, smoke, camo...

	bool IsLookingTowards( const CBaseEntity *target, float cosTolerance = BCC_DEFAULT_LOOK_TOWARDS_TOLERANCE ) const;	// return true if our view direction is pointing at the given target, within the cosine of the angular tolerance. LINE OF SIGHT IS NOT CHECKED.
	bool IsLookingTowards( const Vector &target, float cosTolerance = BCC_DEFAULT_LOOK_TOWARDS_TOLERANCE ) const;	// return true if our view direction is pointing at the given target, within the cosine of the angular tolerance. LINE OF SIGHT IS NOT CHECKED.

	bool IsInFieldOfView( CBaseEntity *entity ) const;	// Calls IsLookingAt with the current field of view.  
	bool IsInFieldOfView( const Vector &pos ) const;

	enum LineOfSightCheckType
	{
		IGNORE_NOTHING,
		IGNORE_ACTORS
	};
	bool IsLineOfSightClear( CBaseEntity *entity, LineOfSightCheckType checkType = IGNORE_NOTHING ) const;// strictly LOS check with no other considerations
	bool IsLineOfSightClear( const Vector &pos, LineOfSightCheckType checkType = IGNORE_NOTHING, CBaseEntity *entityToIgnore = nullptr ) const;

	int	LastHitGroup() const { return m_LastHitGroup; }

	// -----------------------
	// Ammo
	// -----------------------
	void				RemoveAmmo( int iCount, int iAmmoIndex );
	void				RemoveAmmo( int iCount, const char *szName );
	void				RemoveAllAmmo( );
	int					GetAmmoCount( int iAmmoIndex ) const;
	int					GetAmmoCount( char *szName ) const;

	CBaseCombatWeapon*	Weapon_OwnsThisType( const char *pszWeapon, int iSubType = 0 ) const;  // True if already owns a weapon of this class
	CBaseCombatWeapon *Weapon_GetSlot( int slot ) const;
	CBaseCombatWeapon *Weapon_GetPosition( int pos ) const;

	bool Weapon_Switch( CBaseCombatWeapon *pWeapon, int viewmodelindex = 0 );
	bool		Weapon_Switch_Impl( CBaseCombatWeapon *pWeapon, int viewmodelindex = 0 );
	bool Weapon_CanSwitchTo( CBaseCombatWeapon *pWeapon );
	bool		Weapon_CanSwitchTo_Impl(CBaseCombatWeapon *pWeapon);
	
	// I can't use my current weapon anymore. Switch me to the next best weapon.
	bool SwitchToNextBestWeapon(CBaseCombatWeapon *pCurrent);

	CBaseCombatWeapon * GetActiveWeapon( void ) const;
	CBaseCombatWeapon	*GetActiveWeapon_Impl( void ) const;
	int							WeaponCount() const;
	CBaseCombatWeapon	*GetWeapon( int i ) const;

	// This is a sort of hack back-door only used by physgun!
	void SetAmmoCount( int iCount, int iAmmoIndex );

	bool HasEverBeenInjured( void ) const;
	float GetTimeSinceLastInjury( void ) const;
	RelativeDamagedDirection_t GetLastInjuryRelativeDirection( void ) { return m_nRelativeDirectionOfLastInjury; }

	float				GetNextAttack() const { return m_flNextAttack; }
	void				SetNextAttack( float flWait ) { m_flNextAttack = flWait; }

	int			BloodColor_Impl();

	// Blood color (see BLOOD_COLOR_* macros in baseentity.h)
	void SetBloodColor( int nBloodColor );

	void DoMuzzleFlash_Impl();

public:

// BEGIN PREDICTION DATA COMPACTION (these fields are together to allow for faster copying in prediction system)
	[[= ks::reflect::Net{ .table = "DT_BCCLocalPlayerExclusive" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] float			m_flNextAttack;

private:
	bool ComputeLOS( const Vector &vecEyePosition, const Vector &vecTarget ) const;

public:
	[[= ks::reflect::Net{} ]] int m_LastHitGroup;

private:
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::array< int, MAX_AMMO_TYPES > m_iAmmo{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] CHandle<CBaseCombatWeapon>		m_hMyWeapons[MAX_WEAPONS];
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] CHandle< CBaseCombatWeapon > m_hActiveWeapon;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::As{ FIELD_TIME } ]] float m_flTimeOfLastInjury;
	[[= ks::reflect::Net{} ]] RelativeDamagedDirection_t m_nRelativeDirectionOfLastInjury;

// END PREDICTION DATA COMPACTION

protected:

	int			m_bloodColor;			// color of blood particless

private:

private:
	CBaseCombatCharacter( const CBaseCombatCharacter & ); // not defined, not accessible

//-----------------------

public:
	void		OnDataChanged_Impl( DataUpdateType_t updateType );
};

// ==========================================================================================
// iinput (former :iinput)
// ==========================================================================================


//--------------------------------------------------------------------------------------------------------
class CViewmodelAttachmentModel : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CViewmodelAttachmentModel > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CViewmodelAttachmentModel();
	~CViewmodelAttachmentModel() noexcept;
private:
	DECLARE_CLASS( CViewmodelAttachmentModel, CBaseAnimating );
public:

	bool InitializeAsClientEntity_Impl( const char *pszModelName, bool bRenderWithViewModels );

	void SetViewmodel( CBaseViewModel *pVM );
	int InternalDrawModel_Impl( int flags, const RenderableInstance_t &instance );

private:
	CHandle< CBaseViewModel > m_hViewmodel;
};

class CBaseViewModel : public CBaseAnimating, public IHasOwner
{
	[[no_unique_address]] ks::kind_stamp< CBaseViewModel > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseViewModel", .base = false } ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex, .side = ks::reflect::WireSide::Send }>{} ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv }, RecvProxy_Viewmodel>{} ]]
	[[= ks::reflect::From<"m_nBody", ks::reflect::Net{ .bits = ANIMATION_BODY_BITS }>{} ]]
	[[= ks::reflect::From<"m_nSkin", ks::reflect::Net{ .bits = 10 }>{} ]]
	[[= ks::reflect::From<"m_nSequence", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED, .side = ks::reflect::WireSide::Send }>{} ]]
	[[= ks::reflect::From<"m_nSequence", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv }, RecvProxy_ViewmodelSequenceNum>{} ]]
	[[= ks::reflect::From<"m_flPlaybackRate", ks::reflect::Net{ .bits = 8, .low = -4.0, .high = 12.0f, .flags = SPROP_ROUNDUP }>{} ]]
	[[= ks::reflect::From<"m_fEffects", ks::reflect::Net{ .bits = EF_MAX_BITS, .flags = SPROP_UNSIGNED, .side = ks::reflect::WireSide::Send }>{} ]]
	[[= ks::reflect::From<"m_fEffects", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv }, RecvProxy_EffectFlags>{} ]]
	[[= ks::reflect::From<"m_nNewSequenceParity", ks::reflect::Net{ .bits = EF_PARITY_BITS, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nResetEventsParity", ks::reflect::Net{ .bits = EF_PARITY_BITS, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nMuzzleFlashParity", ks::reflect::Net{ .bits = EF_MUZZLEFLASH_BITS, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::PredFrom<"m_nModelIndex", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } >{} ]]
	[[= ks::reflect::PredFrom<"m_nSkin", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_nBody", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_nSequence", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_flPlaybackRate", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.125f } >{} ]]
	[[= ks::reflect::PredFrom<"m_fEffects", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_OVERRIDE } >{} ]]
	[[= ks::reflect::PredFrom<"m_flAnimTime", ks::reflect::Pred{ .flags = 0 } >{} ]]
	[[= ks::reflect::PredFrom<"m_flCycle", ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE | FTYPEDESC_OVERRIDE | FTYPEDESC_NOERRORCHECK } >{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseViewModel, CBaseAnimating );
public:

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

							CBaseViewModel( void );
							~CBaseViewModel() noexcept;

	bool IsViewable(void) { return false; }

	void					UpdateOnRemove_Impl( void );

	// Weapon client handling
	void			SendViewModelMatchingSequence( int sequence );
	void			SetWeaponModel( const char *pszModelname, CBaseCombatWeapon *weapon );

	void CalcViewModelLag( Vector& origin, QAngle& angles, QAngle& original_angles );
	void			CalcViewModelLag_Impl( Vector& origin, QAngle& angles, QAngle& original_angles );
	void CalcViewModelView( CBasePlayer *owner, const Vector& eyePosition, 
								const QAngle& eyeAngles );
	void			CalcViewModelView_Impl( CBasePlayer *owner, const Vector& eyePosition, 
								const QAngle& eyeAngles );
	void AddViewModelBob( CBasePlayer *owner, Vector& eyePosition, QAngle& eyeAngles );
	void			AddViewModelBob_Impl( CBasePlayer *owner, Vector& eyePosition, QAngle& eyeAngles ) {};

	void					CalcViewModelUnzoom( CBasePlayer *owner, Vector& origin, QAngle& angles );

	// Initializes the viewmodel for use							
	void					SetOwner( CBaseEntity *pEntity );
	void					SetIndex( int nIndex );
	// Returns which viewmodel it is
	int						ViewModelIndex( ) const;

	void			Precache_Impl( void );

	void			Spawn_Impl( void );

	CBaseEntity *GetOwner( void ) { return m_hOwner; };

	void AddEffects( int nEffects );
	void RemoveEffects( int nEffects );

	void					SpawnControlPanels();
	void					DestroyControlPanels();
	void					SetControlPanelsActive( bool bState );
	void					ShowControlPanells( bool show );

	CBaseCombatWeapon *GetOwningWeapon( void );
	
	CBaseEntity	*GetOwnerViaInterface_Impl( void ) { return GetOwner(); }

	bool			IsSelfAnimating_Impl()
	{
		return true;
	}

	Vector					m_vecLastFacing;

	bool			IsViewModel_Impl() const { return true; }
	bool			IsViewModelOrAttachment_Impl() const { return true; }

	void					UpdateAllViewmodelAddons( void );

	CViewmodelAttachmentModel *AddViewmodelArmModel( const char *pszModel, int nSkintoneIndex = -1 );
	CViewmodelAttachmentModel* FindArmModelForLoadoutPosition( loadout_positions_t nPosition ) const;
	void					AddViewmodelLabel( CEconItemView *pItem );
	void					AddViewmodelStatTrak( CEconItemView *pItem, int nStatTrakType, int nWeaponID, AccountID_t holderAcctId );
	void					AddViewmodelStickers( CEconItemView *pItem, int nWeaponID );
	bool					ViewmodelStickersAreValid( int nWeaponID );

	void					RemoveViewmodelArmModels( void );
	void					RemoveViewmodelLabel( void );
	void					RemoveViewmodelStatTrak( void );
	void					RemoveViewmodelStickers( void );

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bShouldIgnoreOffsetAndAccuracy{ this };
	void			SetShouldIgnoreOffsetAndAccuracy( bool bIgnore ) { m_bShouldIgnoreOffsetAndAccuracy = bIgnore; }

	void			FireEvent_Impl( const Vector& origin, const QAngle& angles, int event, const char *options );

	void			OnDataChanged_Impl( DataUpdateType_t updateType );
	void			PostDataUpdate_Impl( DataUpdateType_t updateType );

	CBasePlayer	*GetPredictionOwner_Impl( void );

	bool			Interpolate_Impl( float currentTime );

	bool			ShouldFlipModel_Impl( void );
	void					UpdateAnimationParity( void );

	void			PostBuildTransformations_Impl( CStudioHdr *pStudioHdr, BoneVector *pos, BoneQuaternion q[] );
	Vector m_vecCamDriverLastPos;
	QAngle m_angCamDriverLastAng;
	float m_flCamDriverAppliedTime;
	float m_flCamDriverWeight;

	void			ApplyBoneMatrixTransform_Impl( matrix3x4_t& transform );

	bool			ShouldDraw_Impl();
	bool			ShouldSuppressForSplitScreenPlayer_Impl( int nSlot );
	int				DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	int DrawOverriddenViewmodel( CBaseViewModel *pViewmodel, int flags, const RenderableInstance_t &instance );
	uint8			OverrideAlphaModulation_Impl( uint8 nAlpha );
	RenderableTranslucencyType_t ComputeTranslucencyType_Impl( void );

	// Should this object cast shadows?
	ShadowType_t	ShadowCastType_Impl() { return SHADOWS_NONE; }

	// Should this object receive shadows?
	bool			ShouldReceiveProjectedTextures_Impl( int flags )
	{
		return false;
	}

	void			GetBoneControllers_Impl(float controllers[MAXSTUDIOBONECTRLS]);

	// See C_StudioModel's definition of this.
	void			UncorrectViewModelAttachment_Impl( Vector &vOrigin );

	// (inherited from CBaseAnimating)
	void			FormatViewModelAttachment_Impl( int nAttachment, matrix3x4_t &attachmentToWorld );

	CBaseCombatWeapon		*GetWeapon() const { return m_hWeapon.Get(); }

	bool			ShouldResetSequenceOnNewModel_Impl( void ) { return false; }

	// Attachments
	int				LookupAttachment_Impl( const char *pAttachmentName );
	using BaseClass::GetAttachment_Impl;
	bool			GetAttachment_Impl( int number, matrix3x4_t &matrix );
	bool			GetAttachment_Impl( int number, Vector &origin );
	bool			GetAttachment_Impl( int number, Vector &origin, QAngle &angles );
	bool			GetAttachmentVelocity_Impl( int number, Vector &originVel, Quaternion &angleVel );

	bool 			Simulate_Impl( void );

private:
	CBaseViewModel( const CBaseViewModel & ); // not defined, not accessible

	void					UpdateParticles( int nSlot );

	public: void 			OnNewParticleEffect_Impl( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	private:
	public: void 			OnParticleEffectDeleted_Impl( CNewParticleEffect *pParticleEffect );
	private:

	ks::tracked_ref<CNewParticleEffect> m_viewmodelParticleEffect;

private:
	typedef CHandle< CBaseCombatWeapon > CBaseCombatWeaponHandle;
// FTYPEDESC_INSENDTABLE STUFF
	[[= ks::reflect::Net{ .bits = VIEWMODEL_INDEX_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nViewModelIndex{ this };		// Which viewmodel is it?
	// Used to force restart on client, only needs a few bits
	[[= ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nAnimationParity{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_Weapon, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< CBaseCombatWeaponHandle > m_hWeapon{ this };
// FTYPEDESC_INSENDTABLE STUFF (end)

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_Owner, ks::reflect::WireSide::Recv>{} ]] ks::net::handle< CBaseEntity > m_hOwner{ this };				// Player or AI carrying this weapon

	// soonest time Update will call WeaponIdle
	float					m_flTimeWeaponIdle;							

	Activity				m_Activity;

	// Weapon art
	string_t				m_sVMName;			// View model of this weapon
	string_t				m_sAnimationPrefix;		// Prefix of the animations that should be used by the player carrying this weapon

	int						m_nOldAnimationParity;

public:
	float					m_fCycleOffset;

	void					UpdateStatTrakGlow( void );
	void					SetStatTrakGlowMultiplier( float flNewIdealGlow ) { m_flStatTrakGlowMultiplierIdeal = flNewIdealGlow; }
	const float				GetStatTrakGlowMultiplier( void ){ return m_flStatTrakGlowMultiplier; }

	void					SetScopeStencilMaskMode( bool bEnabled ) { m_bScopeStencilMaskModeEnabled = bEnabled; }
	bool					GetScopeStencilMaskMode( void ) { return m_bScopeStencilMaskModeEnabled; }

private:

	bool					m_bScopeStencilMaskModeEnabled;
	CHandle< CViewmodelAttachmentModel > m_viewmodelScopeStencilMask;

	std::vector< CHandle< CViewmodelAttachmentModel > > m_vecViewmodelArmModels; // gloves, sleeves, etc
	CHandle< CViewmodelAttachmentModel > m_viewmodelStatTrakAddon;
	CHandle< CViewmodelAttachmentModel > m_viewmodelUidAddon;
	int						m_iAddOnPlayerClass;
	int						m_iAddOnWeaponID;
	float					m_flStatTrakGlowMultiplierIdeal;
	float					m_flStatTrakGlowMultiplier;

	//stickers
	typedef CHandle<CViewmodelAttachmentModel>	StickerHandle_t;
	std::vector< StickerHandle_t >	m_hStickerModelAddons;
	CBaseAnimating* m_pMaterialPreviewShape;

	char					m_szLastSound[64];
	float					m_flLastSoundTime;
	bool					IsSoundSameAsPreviousSound( const char* soundName, float flPastTimeThreshold ) { return ( gpGlobals->curtime - m_flLastSoundTime < flPastTimeThreshold ) && !V_strcmp( soundName, m_szLastSound ); }
	void					ResetTimeSincePreviousSound( void ) { m_flLastSoundTime = gpGlobals->curtime; }
	void					SetPreviousSoundStr( const char* soundName ) { V_strcpy( m_szLastSound, soundName ); }
		
};

//-----------------------------------------------------------------------------
// Purpose: Base weapon class, shared on client and server
//-----------------------------------------------------------------------------

using BASECOMBATWEAPON_DERIVED_FROM = CBaseAnimating;

class CBaseWeaponWorldModel : public CBaseAnimatingOverlay
{
	[[no_unique_address]] ks::kind_stamp< CBaseWeaponWorldModel > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseWeaponWorldModel", .base = false } ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex, .side = ks::reflect::WireSide::Send }>{} ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv }, RecvProxy_WeaponWorldmodel>{} ]]
	[[= ks::reflect::From<"m_nBody", ks::reflect::Net{ .bits = ANIMATION_BODY_BITS }>{} ]]
	[[= ks::reflect::From<"m_fEffects", ks::reflect::Net{ .bits = EF_MAX_BITS, .flags = SPROP_UNSIGNED, .side = ks::reflect::WireSide::Send }>{} ]]
	[[= ks::reflect::From<"m_fEffects", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv }, RecvProxy_EffectFlagsWeaponWorldmodel>{} ]]
	[[= ks::reflect::From<"m_hMoveParent", ks::reflect::Net{ .side = ks::reflect::WireSide::Send, .wire = "moveparent" }>{} ]]
	[[= ks::reflect::From<"m_hNetworkMoveParent", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv, .wire = "moveparent" }, RecvProxy_IntToMoveParent>{} ]]
	[[= ks::reflect::PredFrom<"m_nModelIndex", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } >{} ]]
	[[= ks::reflect::PredFrom<"m_nBody", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_fEffects", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_OVERRIDE } >{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseWeaponWorldModel, CBaseAnimatingOverlay );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

public:
	CBaseWeaponWorldModel();
	~CBaseWeaponWorldModel() noexcept;
	void SetOwningWeapon( CBaseCombatWeapon *pWeaponParent );
	void ShowWorldModel( bool bVisible );
	bool HoldsPlayerAnimations( void );

	void ApplyCustomMaterialsAndStickers( void );
	void	FireEvent_Impl( const Vector& origin, const QAngle& angles, int event, const char *options );
	bool	ShouldDraw_Impl( void ) ;
	void	OnDataChanged_Impl( DataUpdateType_t updateType );

	float * GetRenderClipPlane( void );
	int DrawModel_Impl( int flags, const RenderableInstance_t &instance );

	bool SetupBones_Impl( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime );

	bool IsFollowingEntity_Impl() { return true; } // weapon world models are ALWAYS carried by players

	bool	IsWeaponWorldModel_Impl( void ) const { return true; };

	void ValidateParent( void );

	int GetLeftHandAttachBoneIndex();
	int GetRightHandAttachBoneIndex();
	int GetMuzzleAttachIndex();
	int GetMuzzleBoneIndex();
	void ResetCachedBoneIndices();

	bool HasDormantOwner( void );

	typedef CHandle<CBaseCombatWeapon> CBaseCombatWeaponHandle;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_WeaponWorldmodelCosmetics, ks::reflect::WireSide::Recv>{} ]] ks::net::var< CBaseCombatWeaponHandle > m_hCombatWeaponParent{ this };

private:
	WeaponHoldsPlayerAnimCapability_t m_nHoldsPlayerAnims;
	
	int m_nLeftHandAttachBoneIndex;
	int m_nRightHandAttachBoneIndex;
	int m_nMuzzleAttachIndex;
	int m_nMuzzleBoneIndex;

	bool m_bStickersApplied;

};

//-----------------------------------------------------------------------------
// Purpose: Client side rep of CBaseTFCombatWeapon 
//-----------------------------------------------------------------------------
// Hacky
class CBaseCombatWeapon : public BASECOMBATWEAPON_DERIVED_FROM
{
	[[no_unique_address]] ks::kind_stamp< CBaseCombatWeapon > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseCombatWeapon" } ]]
	[[= ks::reflect::NetTable{ .name = "DT_LocalWeaponData", .base = false } ]]
	[[= ks::reflect::NetTable{ .name = "DT_LocalActiveWeaponData", .base = false } ]]
	[[= ks::reflect::SubTable<"LocalWeaponData", &DT_LocalWeaponData::g_RecvTable,
	nullptr, true>{} ]]
	[[= ks::reflect::SubTable<"LocalActiveWeaponData", &DT_LocalActiveWeaponData::g_RecvTable,
	nullptr, true>{} ]]
	[[= ks::reflect::From<"m_nNextThinkTick", ks::reflect::Net{ .bits = -1, .table = "DT_LocalActiveWeaponData" }>{} ]]
	[[= ks::reflect::PredFrom<"m_nNextThinkTick", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_NOERRORCHECK } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBaseCombatWeapon, BASECOMBATWEAPON_DERIVED_FROM );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

							CBaseCombatWeapon();
	~CBaseCombatWeapon() noexcept;

	// Get unique weapon ID
	// FIXMEL4DTOMAINMERGE
	// We might have to disable this code in main until we refactor all weapons to use this system, as it's a pretty good perf boost
	int GetWeaponID( void ) const;
	int GetWeaponID_Impl( void ) const		{ return 0; }

	// Dispatched over the entity kinds (basecombatweapon.cpp); the const overload reads the same item.
	const CEconItemView*	GetEconItemView( void ) const { return const_cast< CBaseCombatWeapon * >( this )->GetEconItemView(); }
	CEconItemView*			GetEconItemView( void );
	CEconItemView*			GetEconItemView_Impl( void ) { static CEconItemView s_DummyEconItemView; return &s_DummyEconItemView; }

	// Xuid methods stub (econ removed)
	uint64 GetOriginalOwnerXuid(  ) const;
	uint64 GetOriginalOwnerXuid_Impl() const { return 0; }
	void SetOriginalOwnerXuid( uint32, uint32 );
	void SetOriginalOwnerXuid_Impl( uint32, uint32 ) {}

	bool			IsBaseCombatWeapon_Impl( void ) const { return true; }
	CBaseCombatWeapon *MyCombatWeaponPointer_Impl( void ) { return this; }

	// A derived weapon class should return true here so that weapon sounds, etc, can
	//  apply the proper filter
	bool IsPredicted( void ) const;
	bool			IsPredicted_Impl( void ) const { return false; }

	void			Spawn_Impl( void );
	void			Precache_Impl( void );

	void					MakeTracer_Impl( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );

	// Subtypes are used to manage multiple weapons of the same type on the player.
	int				GetSubType( void ) { return m_iSubType; }
	void			SetSubType( int iType ) { m_iSubType = iType; }

	void Equip( CBaseCombatCharacter *pOwner );
	void Drop( const Vector &vecVelocity );
	void			Drop_Impl( const Vector &vecVelocity );

	int UpdateClientData( CBasePlayer *pPlayer );

	bool IsAllowedToSwitch( void );
	bool CanBeSelected( void );
	bool			CanBeSelected_Impl( void );
	bool VisibleInWeaponSelection( void );
	bool HasAmmo( void );

	// Weapon Pickup For Player
	void SetPickupTouch( void );
	void DefaultTouch( CBaseEntity *pOther );
	void 			DefaultTouch_Impl( CBaseEntity *pOther );	// default weapon touch
	void GiveTo( CBaseEntity *pOther );

	// HUD Hints
	bool ShouldDisplayAltFireHUDHint(  );
	void DisplayAltFireHudHint(  );
	void RescindAltFireHudHint(  );

	bool ShouldDisplayReloadHUDHint(  );
	void DisplayReloadHudHint(  );
	void RescindReloadHudHint(  );

	// Weapon client handling
	void SetViewModelIndex( int index = 0 );
	bool SendWeaponAnim( int iActivity );
	bool			SendWeaponAnim_Impl( int iActivity );
	void SendViewModelAnim( int nSequence );
	void			SendViewModelAnim_Impl( int nSequence );
	float					GetViewModelSequenceDuration();	// Return how long the current view model sequence is.
	bool					IsViewModelSequenceFinished( void ); // Returns if the viewmodel's current animation is finished

	void SetViewModel(  );

	bool HasWeaponIdleTimeElapsed( void );
	void SetWeaponIdleTime( float time );
	float GetWeaponIdleTime( void );

	// Weapon selection
	bool HasAnyAmmo( void );
	bool HasPrimaryAmmo( void );
	bool			HasPrimaryAmmo_Impl( void );						// Returns true is weapon has ammo
	bool HasSecondaryAmmo( void );
	bool					UsesPrimaryAmmo( void );					// returns true if the weapon actually uses primary ammo
	bool					UsesSecondaryAmmo( void );					// returns true if the weapon actually uses secondary ammo
	void					GiveDefaultAmmo( void );
	
	bool			CanHolster( void ) { return true; };		// returns true if the weapon can be holstered
	bool DefaultDeploy( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt );
	bool			DefaultDeploy_Impl( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt );
	bool CanDeploy( void );
	bool			CanDeploy_Impl( void ) { return true; }			// return true if the weapon's allowed to deploy
	bool Deploy( void );
	bool			Deploy_Impl( void );								// returns true is deploy was successful
	bool Holster( CBaseCombatWeapon *pSwitchingTo = nullptr );
	bool			Holster_Impl( CBaseCombatWeapon *pSwitchingTo = nullptr );
	CBaseCombatWeapon *GetLastWeapon( void ) { return this; }
	void SetWeaponVisible( bool visible );
	bool IsWeaponVisible( void );
	bool ReloadOrSwitchWeapons( void );
	bool			HolsterOnDetach() { return false; }
	bool			IsHolstered(){ return false; }

	// Weapon behaviour
	void ItemPreFrame( void );
	void			ItemPreFrame_Impl( void );					// called each frame by the player PreThink
	void ItemPostFrame( void );
	void			ItemPostFrame_Impl( void );					// called each frame by the player PostThink
	void ItemBusyFrame( void );
	void			ItemBusyFrame_Impl( void );					// called each frame by the player PostThink, if the player's not ready to attack yet
	void			ItemHolsterFrame( void ) {};			// called each frame by the player PreThink, if the weapon is holstered
	void WeaponIdle( void );
	void			WeaponIdle_Impl( void );						// called when no buttons pressed
	void HandleFireOnEmpty(  );
																	// but they are out of ammo. The default implementation
																	// either reloads, switches weapons, or plays an empty sound.

	bool			ShouldBlockPrimaryFire() { return true; }

	void			CreateMove( float flInputSampleTime, CUserCmd *pCmd, const QAngle &vecOldViewAngles ) {}

	bool IsZoomed(  ) const;
	bool			IsZoomed_Impl() const { return false; }		// Is this weapon in its 'zoomed in' mode?

	// Reloading
	void CheckReload( void );
	void FinishReload( void );
	void AbortReload( void );
	bool Reload( void );
	bool			Reload_Impl( void );
	bool					DefaultReload( int iClipSize1, int iClipSize2, int iActivity );

	// Weapon firing
	void PrimaryAttack( void );
	void			PrimaryAttack_Impl( void );						// do "+ATTACK"
	void SecondaryAttack( void );
	void			SecondaryAttack_Impl( void ) { return; }			// do "+ATTACK2"
	void BaseForceFire( CBaseCombatCharacter *pOperator, CBaseEntity *pTarget = nullptr );

	// Firing animations
	Activity GetPrimaryAttackActivity( void );
	Activity GetSecondaryAttackActivity( void );
	Activity GetDrawActivity( void );
	float			GetDefaultAnimSpeed( void ) { return 1.0; }

	// Bullet launch information
	int GetBulletType( void );
	const Vector&	GetBulletSpread( void );
	Vector			GetBulletSpread( WeaponProficiency_t proficiency )		{ return GetBulletSpread(); }
	float			GetSpreadBias( WeaponProficiency_t proficiency )			{ return 1.0; }
	float			GetAccuracyFishtail() const { return 0.0f; }
	float GetFireRate( void );
	int				GetMinBurst() { return 1; }
	int				GetMaxBurst() { return 1; }
	float			GetMinRestTime() { return 0.3; }
	float			GetMaxRestTime() { return 0.6; }
	int				GetRandomBurst() { return random_valve->RandomInt( GetMinBurst(), GetMaxBurst() ); }
	void WeaponSound( WeaponSound_t sound_type, float soundtime = 0.0f );
	void StopWeaponSound( WeaponSound_t sound_type );
	const WeaponProficiencyInfo_t * GetProficiencyValues(  );

	// Autoaim
	float			GetMaxAutoAimDeflection() { return 0.99f; }
	float			WeaponAutoAimScale() { return 1.0f; } // allows a weapon to influence the perceived size of the target's autoaim radius.

	// TF Sprinting functions
	bool			StartSprinting( void ) { return false; };
	bool			StopSprinting( void ) { return false; };

	// TF Injury functions
	float			GetDamage( float flDistance, int iLocation ) { return 0.0; };

	void			SetActivity( Activity act, float duration );
	inline void				SetActivity( Activity eActivity ) { m_Activity = eActivity; }
	inline Activity			GetActivity( void ) { return m_Activity; }

	void AddViewKick( void );

	const char * GetDeathNoticeName( void );

	CBaseCombatCharacter	*GetOwner() const;
	void					SetOwner( CBaseCombatCharacter *owner );
	void OnPickedUp( CBaseCombatCharacter *pNewOwner );
	void			OnPickedUp_Impl( CBaseCombatCharacter *pNewOwner );

	void AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles );
	void			AddViewmodelBob_Impl( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles ) {};
	float CalcViewmodelBob( void );
	float			CalcViewmodelBob_Impl( void ) { return 0.0f; };

	// Returns information about the various control panels
	void GetControlPanelInfo( int nPanelIndex, const char *&pPanelName );
	void GetControlPanelClassName( int nPanelIndex, const char *&pPanelName );

	bool			ShouldShowControlPanels( void ) { return true; }

	void					Lock( float lockTime, CBaseEntity *pLocker );
	bool					IsLocked( CBaseEntity *pAsker );

	//All weapons can be picked up by NPCs by default
	bool			CanBePickedUpByNPCs( void ) { return true;	}

public:

	// Weapon info accessors for data in the weapon's data file
	const CCSWeaponInfo	&GetWpnData( void ) const;
	const char * GetViewModel( int viewmodelindex = 0 ) const;
	const char		*GetViewModel_Impl( int viewmodelindex = 0 ) const;
	const char * GetWorldModel( void ) const;
	const char		*GetWorldModel_Impl( void ) const;
	const char * GetWorldDroppedModel( void ) const;
	const char * GetAnimPrefix( void ) const;
	int				GetMaxClip1( void ) const { return GetWpnData().GetPrimaryClipSize( GetEconItemView() ); }
	int				GetMaxClip2( void ) const { return GetWpnData().GetSecondaryClipSize( GetEconItemView() ); }
	int				GetDefaultClip1( void ) const { return GetWpnData().GetDefaultPrimaryClipSize( GetEconItemView() ); }
	int				GetDefaultClip2( void ) const { return GetWpnData().GetDefaultSecondaryClipSize( GetEconItemView() ); }
	int GetReserveAmmoMax( AmmoPosition_t nAmmoPos ) const;
	int GetWeight( void ) const;
	bool AllowsAutoSwitchTo( void ) const;
	bool AllowsAutoSwitchFrom( void ) const;
	int GetWeaponFlags( void ) const;
	int GetSlot( void ) const;
	int GetPosition( void ) const;
	char const * GetName( void ) const;
	char const		*GetName_Impl( void ) const;
	char const * GetPrintName( void ) const;
	char const * GetShootSound( int iIndex ) const;
	char const		*GetShootSound_Impl( int iIndex ) const;
	int GetRumbleEffect(  ) const;
	bool UsesClipsForAmmo1( void ) const;
	bool UsesClipsForAmmo2( void ) const;
	bool					IsMeleeWeapon() const;

	void			OnMouseWheel( int nDirection ) {}

	// derive this function if you mod uses encrypted weapon info files
	const unsigned char * GetEncryptionKey( void );

	int				GetPrimaryAmmoType( void )  const { return m_iPrimaryAmmoType; }
	int				GetSecondaryAmmoType( void )  const { return m_iSecondaryAmmoType; }
	int						Clip1() const { return m_iClip1; }
	int						Clip2() const { return m_iClip2; }

	// Ammo quantity queries for weapons that do not use clips. These are only
	// used to determine how much ammo is in a weapon that does not have an owner.
	// That is, a weapon that's on the ground for the player to get ammo out of.
	int GetPrimaryAmmoCount() { return m_iPrimaryAmmoCount; }
	void SetPrimaryAmmoCount( int count ) { m_iPrimaryAmmoCount = count; }

	int GetSecondaryAmmoCount() { return m_iSecondaryAmmoCount; }
	void SetSecondaryAmmoCount( int count ) { m_iSecondaryAmmoCount = count; }

	int GetReserveAmmoCount( AmmoPosition_t nAmmoPosition, CBaseCombatCharacter * pForcedOwner = nullptr  );
	int SetReserveAmmoCount( AmmoPosition_t nAmmoPosition, int nCount, bool bSuppressSound = false, CBaseCombatCharacter * pOwner = nullptr );
	int GiveReserveAmmo( AmmoPosition_t nAmmoPosition, int nCount, bool bSuppressSound = false, CBaseCombatCharacter * pOwner = nullptr );

	CHudTexture const * GetSpriteActive( void ) const;
	CHudTexture const * GetSpriteInactive( void ) const;
	CHudTexture const * GetSpriteAmmo( void ) const;
	CHudTexture const * GetSpriteAmmo2( void ) const;
	CHudTexture const * GetSpriteCrosshair( void ) const;
	CHudTexture const * GetSpriteAutoaim( void ) const;
	CHudTexture const * GetSpriteZoomedCrosshair( void ) const;
	CHudTexture const * GetSpriteZoomedAutoaim( void ) const;

	Activity ActivityOverride( Activity baseAct, bool *pRequired );
	acttable_t*		ActivityList( void ) { return nullptr; }
	int				ActivityListCount( void ) { return 0; }

	void			Activate_Impl( void );

public:

// Server Only Methods

	void			UpdateVisibility_Impl( void );

	void			BoneMergeFastCullBloat_Impl( Vector &localMins, Vector &localMaxs, const Vector &thisEntityMins, const Vector &thisEntityMaxs  ) const;
	bool OnFireEvent( CBaseViewModel *pViewModel, const Vector& origin, const QAngle& angles, int event, const char *options );
	bool			OnFireEvent_Impl( CBaseViewModel *pViewModel, const Vector& origin, const QAngle& angles, int event, const char *options )
	{
        return false;
    }

	// Should this object cast shadows?
	ShadowType_t	ShadowCastType_Impl();
	void			SetDormant_Impl( bool bDormant );
	void			OnDataChanged_Impl( DataUpdateType_t updateType );
	void			OnRestore_Impl();
	void			UpdateOnRemove_Impl( void );

	void Redraw( void );
	void ViewModelDrawn( int nFlags, CBaseViewModel *pViewModel );
	// Get the position that bullets are seen coming out. Note: the returned values are different
	// for first person and third person.
	bool					GetShootPosition( Vector &vOrigin, QAngle &vAngles );
	void DrawCrosshair( void );
	void			DrawCrosshair_Impl( void );
	bool			ShouldDrawCrosshair( void ) { return true; }
	
	// Weapon state checking
	bool IsCarriedByLocalPlayer( void );
	bool IsActiveByLocalPlayer( void );

	bool					IsBeingCarried() const;

	// Returns the aiment render origin + angles
	int				DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	bool			ShouldDraw_Impl( void );
	bool			ShouldSuppressForSplitScreenPlayer_Impl( int nSlot );
	bool ShouldDrawPickup( void );
	void			HandleInput( void ) { return; };
	void			OverrideMouseInput( float *x, float *y ) { return; };
	int				KeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding ) { return 1; }
	bool			AddLookShift( void ) { return true; };

	void			GetViewmodelBoneControllers(CBaseViewModel *pViewModel, float controllers[MAXSTUDIOBONECTRLS]) { return; }

	void			NotifyShouldTransmit_Impl( ShouldTransmitState_t state );

	void			GetToolRecordingState_Impl( KeyValues *msg );
	bool					IsFirstPersonSpectated( void ); //true if the weapon is held by someone we're spectating in first person

	void			GetWeaponCrosshairScale( float &flScale ) { flScale = 1.f; }

	void			GetToolViewModelState( KeyValues *msg ) {} // this is just a stub for viewmodels to request recording of weapon-specific effects, etc

	// Viewmodel overriding
	bool			IsOverridingViewmodel( void ) { return false; };
	int				DrawOverriddenViewmodel( CBaseViewModel *pViewmodel, int flags, const RenderableInstance_t &instance ) { return 0; };
	bool					WantsToOverrideViewmodelAttachments( void ) { return false; }

	IClientModelRenderable*	GetClientModelRenderable_Impl();

	static std::vector< CBaseCombatWeapon * >& GetWeaponList( void );

	void					ApplyThirdPersonStickers( CBaseAnimating *pWeaponModelTargetOverride = nullptr );

// 	virtual float GetAttributeFloat( const char* szAttribClassName ) const;
// 	virtual bool GetAttributeBool( const char* szAttribClassName ) const;
// 	virtual int GetAttributeInt( const char* szAttribClassName ) const;

	WEAPON_FILE_INFO_HANDLE	GetWeaponFileInfoHandle() const { return m_hWeaponFileInfo; }

	// Is the carrier alive?
	bool					IsCarrierAlive() const;
	bool			IsAlwaysActive( void ) { return false; }

	bool			CanLower( void ) { return false; }
	bool			Ready( void ) { return false; }
	bool			Lower( void ) { return false; }

	void HideThink( void );
	bool			CanReload( void ){ return true; }

	bool			IsSilentPickupThirdperson( CBaseCombatCharacter *pNewOwner ) { return false; }

// FTYPEDESC_INSENDTABLE STUFF
private:
	typedef CHandle< CBaseCombatCharacter > CBaseCombatCharacterHandle;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< CBaseCombatCharacterHandle > m_hOwner{ this };				// Player carrying this weapon
public:
	// Networked fields
	[[= ks::reflect::Net{ .bits = VIEWMODEL_INDEX_BITS, .flags = SPROP_UNSIGNED, .table = "DT_LocalWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nViewModelIndex{ this };
	// Weapon firing
	[[= ks::reflect::Net{ .table = "DT_LocalActiveWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = TD_MSECTOLERANCE } ]] ks::net::var< float > m_flNextPrimaryAttack{ this };						// soonest time ItemPostFrame will call PrimaryAttack
	[[= ks::reflect::Net{ .table = "DT_LocalActiveWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = TD_MSECTOLERANCE } ]] ks::net::var< float > m_flNextSecondaryAttack{ this };						// soonest time ItemPostFrame will call SecondaryAttack

	// Weapon art
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } ]] ks::net::var< int > m_iViewModelIndex{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } ]] ks::net::var< int > m_iWorldModelIndex{ this };

	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } ]] ks::net::var< int > m_iWorldDroppedModelIndex{ this };

	[[= ks::reflect::Net{ .bits = 8, .table = "DT_LocalWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iWeaponModule{ this };

	[[= ks::reflect::Net{ .bits = 8 } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iNumEmptyAttacks{ this };

	typedef CHandle<CBaseWeaponWorldModel> CBaseWeaponWorldModelHandle;
	[[= ks::reflect::Net{} ]] ks::net::var< CBaseWeaponWorldModelHandle > m_hWeaponWorldModel{ this };

	CBaseWeaponWorldModel* GetWeaponWorldModel( void ) { return m_hWeaponWorldModel->Get(); }

public:
	// Weapon data
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<RecvProxy_State, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iState{ this };				// See WEAPON_* definition
	[[= ks::reflect::Net{ .bits = 8, .table = "DT_LocalWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iPrimaryAmmoType{ this };		// "primary" ammo index into the ammo info array 
	[[= ks::reflect::Net{ .bits = 8, .table = "DT_LocalWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iSecondaryAmmoType{ this };	// "secondary" ammo index into the ammo info array
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_IntAddOne, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Proxy<RecvProxy_IntSubOne, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iClip1{ this };				// number of shots left in the primary weapon clip, -1 it not used
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_IntAddOne, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Proxy<RecvProxy_IntSubOne, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iClip2{ this };				// number of shots left in the secondary weapon clip, -1 it not used

	[[= ks::reflect::Net{ .bits = 10 } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iPrimaryReserveAmmoCount{ this };	// amount of reserve ammo. This used to be on the player ( m_iAmmo ) but we're moving it to the weapon.
	[[= ks::reflect::Net{ .bits = 10 } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iSecondaryReserveAmmoCount{ this };	// amount of reserve ammo. This used to be on the player ( m_iAmmo ) but we're moving it to the weapon.

public:

// Non-networked prediction fields
	[[= ks::reflect::Net{ .table = "DT_LocalActiveWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = TD_MSECTOLERANCE } ]] ks::net::var< float > m_flTimeWeaponIdle{ this };							// soonest time ItemPostFrame will call WeaponIdle
	// Sounds
	float					m_flNextEmptySoundTime;				// delay on empty sound playing
	float					m_fMinRange1;			// What's the closest this weapon can be used?
	float					m_fMinRange2;			// What's the closest this weapon can be used?
	float					m_fMaxRange1;			// What's the furthest this weapon can be used?
	float					m_fMaxRange2;			// What's the furthest this weapon can be used?
	float					m_fFireDuration;		// The amount of time that the weapon has sustained firing
	int						m_iReloadActivityIndex;
	
private:
	Activity				m_Activity;
	int						m_iPrimaryAmmoCount;
	int						m_iSecondaryAmmoCount;

public:
	string_t				m_iszName;				// Classname of this weapon.

private:
	bool					m_bRemoveable;
public:
	// Weapon state
	ks::net::var< bool > m_bInReload{ this };									// Are we in the middle of a reload;
	bool					m_bFireOnEmpty;												// True when the gun is empty and the player is still holding down the attack key(s)
	bool					m_bFiresUnderwater;		// true if this weapon can fire underwater
	bool					m_bAltFiresUnderwater;		// true if this weapon can fire underwater
	bool					m_bReloadsSingly;		// Tryue if this weapon reloads 1 round at a time

	float					m_flWeaponTauntHideTimeout;

// FTYPEDESC_INSENDTABLE STUFF (end)
public:
	Activity				GetIdealActivity( void ) { return m_IdealActivity; }
	int						GetIdealSequence( void ) { return m_nIdealSequence; }

	bool					SetIdealActivity( Activity ideal );
	void					MaintainIdealActivity( void );

private:
	int						m_nIdealSequence;
	Activity				m_IdealActivity;

public:


	int						WeaponState() const { return m_iState; }

	int						m_iSubType;

	float					m_flUnlockTime;
	EHANDLE					m_hLocker;				// Who locked this weapon.

	[[= ks::reflect::Net{ .bits = -1, .table = "DT_LocalWeaponData" } ]] ks::net::var< bool > m_bFlipViewModel{ this };
	
	[[= ks::reflect::Net{ .bits = -1, .table = "DT_LocalWeaponData" } ]] ks::net::var< int > m_iWeaponOrigin{ this };			// How the player acquired the weapon

	IPhysicsConstraint		*GetConstraint() { return m_pConstraint; }

	CStudioHdr			*OnNewModel_Impl() ;
	void						ClassifyWeaponModel( void );
	WeaponModelClassification_t	GetWeaponModelClassification( void );
	void						VerifyAndSetContextSensitiveWeaponModel( void );

private:
	WeaponModelClassification_t m_WeaponModelClassification;

	WEAPON_FILE_INFO_HANDLE	m_hWeaponFileInfo;
	IPhysicsConstraint		*m_pConstraint;

	int						m_iAltFireHudHintCount;		// How many times has this weapon displayed its alt-fire HUD hint?
	int						m_iReloadHudHintCount;		// How many times has this weapon displayed its reload HUD hint?
	bool					m_bAltFireHudHintDisplayed;	// Have we displayed an alt-fire HUD hint since this weapon was deployed?
	bool					m_bReloadHudHintDisplayed;	// Have we displayed a reload HUD hint since this weapon was deployed?
	float					m_flHudHintPollTime;	// When to poll the weapon again for whether it should display a hud hint.
	float					m_flHudHintMinDisplayTime; // if the hint is squelched before this, reset my counter so we'll display it again.
	
	// Server only
	bool					m_bJustRestored;
	
	// Allow weapons resource to access m_hWeaponFileInfo directly
	friend class			WeaponsResource;

protected:	
	int						m_iOldState;

};

struct touchlink_t
{
	CBaseEntity		*entityTouched;
	int					touchStamp;
	touchlink_t			*nextLink;
	touchlink_t			*prevLink;
	int					flags;
};

class CPointCamera : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointCamera > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PointCamera" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CPointCamera, CBaseEntity );
	DECLARE_CLIENTCLASS();

public:
	CPointCamera();
	~CPointCamera() noexcept;

	bool IsActive();
	
	// CBaseEntity.
	bool	ShouldDraw_Impl();

	float			GetFOV();
	float			GetResolution();
	bool			IsFogEnabled();
	void			GetFogColor( unsigned char &r, unsigned char &g, unsigned char &b );
	float			GetFogStart();
	float			GetFogMaxDensity();
	float			GetFogEnd();
	bool			UseScreenAspectRatio() const { return m_bUseScreenAspectRatio; }

	void	GetToolRecordingState_Impl( KeyValues *msg );

protected:
	[[= ks::reflect::Net{} ]] float m_FOV;
	[[= ks::reflect::Net{} ]] float m_Resolution;
	[[= ks::reflect::Net{} ]] bool m_bFogEnable;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_Int32ToColor32, ks::reflect::WireSide::Recv>{} ]] color32 m_FogColor;
	[[= ks::reflect::Net{} ]] float m_flFogStart;
	[[= ks::reflect::Net{} ]] float m_flFogEnd;
	[[= ks::reflect::Net{} ]] float m_flFogMaxDensity;
	[[= ks::reflect::Net{} ]] bool m_bActive;
	[[= ks::reflect::Net{} ]] bool m_bUseScreenAspectRatio;

public:
	CPointCamera	*m_pNext;
};

//=============================================================================
//
// Class Postprocess Controller:
//
class CPostProcessController : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPostProcessController > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PostProcessController" } ]]
	[[= ks::reflect::From<"m_PostProcessParameters.m_flParameters",
	ks::reflect::Net{ .wire = "m_flPostProcessParameters" }>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPostProcessController, CBaseEntity );
public:
	DECLARE_CLIENTCLASS();

	CPostProcessController();
	~CPostProcessController() noexcept;

	void PostDataUpdate_Impl( DataUpdateType_t updateType );

	static CPostProcessController* GetMasterController() { return ms_pMasterController; }

	PostProcessParameters_t	m_PostProcessParameters;
	
private:
	[[= ks::reflect::Net{} ]] bool m_bMaster;

	static CPostProcessController* ms_pMasterController;
};

class CTakeDamageInfo
{
public:
	DECLARE_CLASS_NOBASE( CTakeDamageInfo );

					CTakeDamageInfo();
					CTakeDamageInfo( CBaseEntity *pInflictor, CBaseEntity *pAttacker, float flDamage, int bitsDamageType, int iKillType = 0, int iObjectsPenetrated = 0 );
					CTakeDamageInfo( CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, float flDamage, int bitsDamageType, int iKillType = 0, int iObjectsPenetrated = 0 );
					CTakeDamageInfo( CBaseEntity *pInflictor, CBaseEntity *pAttacker, const Vector &damageForce, const Vector &damagePosition, float flDamage, int bitsDamageType, int iKillType = 0, Vector *reportedPosition = nullptr, int iObjectsPenetrated = 0 );
					CTakeDamageInfo( CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, const Vector &damageForce, const Vector &damagePosition, float flDamage, int bitsDamageType, int iKillType = 0, Vector *reportedPosition = nullptr, int iObjectsPenetrated = 0 );
	
	// Inflictor is the weapon or rocket (or player) that is dealing the damage.
	CBaseEntity*	GetInflictor() const;
	void			SetInflictor( CBaseEntity *pInflictor );

	// Weapon is the weapon that did the attack.
	// For hitscan weapons, it'll be the same as the inflictor. For projectile weapons, the projectile 
	// is the inflictor, and this contains the weapon that created the projectile.
	CBaseEntity*	GetWeapon() const;
	void			SetWeapon( CBaseEntity *pWeapon );

	// Attacker is the character who originated the attack (like a player or an AI).
	CBaseEntity*	GetAttacker() const;
	void			SetAttacker( CBaseEntity *pAttacker );

	float			GetDamage() const;
	void			SetDamage( float flDamage );
	float			GetMaxDamage() const;
	void			SetMaxDamage( float flMaxDamage );
	void			ScaleDamage( float flScaleAmount );
	void			AddDamage( float flAddAmount );
	void			SubtractDamage( float flSubtractAmount );

	float			GetBaseDamage() const;
	bool			BaseDamageIsValid() const;

	Vector			GetDamageForce() const;
	void			SetDamageForce( const Vector &damageForce );
	void			ScaleDamageForce( float flScaleAmount );

	Vector			GetDamagePosition() const;
	void			SetDamagePosition( const Vector &damagePosition );

	Vector			GetReportedPosition() const;
	void			SetReportedPosition( const Vector &reportedPosition );

	int				GetDamageType() const;
	void			SetDamageType( int bitsDamageType );
	void			AddDamageType( int bitsDamageType );
	int				GetDamageCustom( void ) const;
	void			SetDamageCustom( int iDamageCustom );
	int				GetDamageStats( void ) const;
	void			SetDamageStats( int iDamageStats );

	int				GetAmmoType() const;
	void			SetAmmoType( int iAmmoType );
	const char *	GetAmmoName() const;

	float			GetRadius() const;
	void			SetRadius( float fRadius );

	int				GetObjectsPenetrated() const;	// Returns number of objects this damage has passed through
	void			SetObjectsPenetrated( int iObjectrPenetrated );

	int				GetDamagedOtherPlayers() const     { return m_iDamagedOtherPlayers; }
	void			SetDamagedOtherPlayers( int iVal ) { m_iDamagedOtherPlayers = iVal; }

	void			Set( CBaseEntity *pInflictor, CBaseEntity *pAttacker, float flDamage, int bitsDamageType, int iKillType = 0, int iObjectsPenetrated = 0);
	void			Set( CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, float flDamage, int bitsDamageType, int iKillType = 0, int iObjectsPenetrated = 0 );
	void			Set( CBaseEntity *pInflictor, CBaseEntity *pAttacker, const Vector &damageForce, const Vector &damagePosition, float flDamage, int bitsDamageType, int iKillType = 0, Vector *reportedPosition = nullptr, int iObjectsPenetrated = 0 );
	void			Set( CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, const Vector &damageForce, const Vector &damagePosition, float flDamage, int bitsDamageType, int iKillType = 0, Vector *reportedPosition = nullptr, int iObjectsPenetrated = 0 );

	void			AdjustPlayerDamageInflictedForSkillLevel();
	void			AdjustPlayerDamageTakenForSkillLevel();

	// Given a damage type (composed of the #defines above), fill out a string with the appropriate text.
	// For designer debug output.
	static void		DebugGetDamageTypeString(unsigned int DamageType, char *outbuf, int outbuflength );

//private:
	void			CopyDamageToBaseDamage();

	uint32			GetBulletID() const				{ return m_uiBulletID; }
	uint8			GetRecoilIndex() const			{ return m_uiRecoilIndex; }
	void			SetBulletID( uint32 bulletid, uint8 uiRecoilIndex ); 
protected:
	void			Init( CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, const Vector &damageForce, const Vector &damagePosition, const Vector &reportedPosition, float flDamage, int bitsDamageType, int iKillType, int iObjectsPenetrated );

	Vector			m_vecDamageForce;
	Vector			m_vecDamagePosition;
	Vector			m_vecReportedPosition;	// Position players are told damage is coming from
	EHANDLE			m_hInflictor;
	EHANDLE			m_hAttacker;
	EHANDLE			m_hWeapon;
	float			m_flDamage;
	float			m_flMaxDamage;
	float			m_flBaseDamage;			// The damage amount before skill leve adjustments are made. Used to get uniform damage forces.
	int				m_bitsDamageType;
	int				m_iDamageCustom;
	int				m_iDamageStats;
	int				m_iAmmoType;			// AmmoType of the weapon used to cause this damage, if any
	float			m_flRadius;
	int				m_iDamagedOtherPlayers;
	int				m_iObjectsPenetrated;	// Number of objects penetrated
	uint32			m_uiBulletID;
	uint8			m_uiRecoilIndex;

	DECLARE_SIMPLE_DATADESC();
};

// ==========================================================================================
// sharedvar (former :sharedvar)
// ==========================================================================================



//--------------------------------------------------------------------------------------------------------------
class CHintMessage
{
public:
	CHintMessage( const char * hintString, std::vector< const char * > * args, float duration );
	~CHintMessage() noexcept;

	float GetDuration() const { return m_duration; }
	void Send( CBasePlayer *client );

	bool IsEquivalent( const char *hintString, std::vector< const char * > * args ) const;

private:
	const char * m_hintString;					///< hintString is a pointer to a string that should never be deleted.
	std::vector< char * > m_args;				///< list of arguments.  The memory for these strings is internal to the CHintMessage.
	float m_duration;							///< time until the next message can be displayed
};

//--------------------------------------------------------------------------------------------------------------
class CHintMessageQueue
{
public:
	CHintMessageQueue( CBasePlayer *pPlayer );
	void		Reset();
	void		Update();
	bool		AddMessage( const char* message, float duration = 6.0f, std::vector< const char * > * args = nullptr );
	inline bool IsEmpty() { return m_messages.empty(); }

private:
	float		m_tmMessageEnd;
	std::vector< CHintMessage * > m_messages;
	CBasePlayer *m_pPlayer;
};

//--------------------------------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------------------------------
// Timers that manage hint messages that should be displayed after some time.
class CHintMessageTimers
{
public:
	CHintMessageTimers( void );
	CHintMessageTimers( CHintSystem *pSystem, CHintMessageQueue *pQueue );

	void		Reset();
	void		Update();

	// Add / Register timers that will be started/stopped during play
	void		AddTimer( int iHintID, float timer_duration, float message_duration = 6.0f, std::vector< const char * > * args = nullptr );
	void		RemoveTimer( int iHintID );

	// Start / Stop timers that were previously registered via AddTimer()
	void		StartTimer( int iHintID );
	void		StopTimer( int iHintID );

private:
	int			GetTimerIndex( int iHintID );

private:
	struct hintmessagetime_t
	{
		hintmessagetime_t( float flTimerDuration ) :
			timer(flTimerDuration)
		{
			iHintID = 0;
			flMessageDuration = 6.0;
		}

		~hintmessagetime_t()
		{
			for ( int i=0; i<std::ssize( args ); ++i )
			{
				delete[] args[i];
			}
			args.clear();
		}

		int						iHintID;
		CStopwatch				timer;
		float					flMessageDuration;
		std::vector< char * >	args;
	};

	std::vector< hintmessagetime_t* >  m_Timers;
	CHintMessageQueue				  *m_pQueue;
	CHintSystem						  *m_pHintSystem;
};

// Purpose: A class embedded in players to provide hints to that player



typedef bool (*HintTimerCallback)( CBasePlayer *pOnPlayer );

//-----------------------------------------------------------------------------
// Purpose: A class embedded in players to provide hints to that player
//-----------------------------------------------------------------------------
class CHintSystem
{
	DECLARE_CLASS_NOBASE( CHintSystem );

public:
	CHintSystem();
	~CHintSystem() noexcept;

	//-----------------------------------------------------
	// Call this from your player constructor
	void Init( CBasePlayer *pPlayer, int iMaxHintTypes, const char **pszHintStrings );

	//-----------------------------------------------------
	// CBasePlayer calls these for you, if you fall back to its 
	// versions of Spawn(), Event_Killed(), and PreThink().
	// Call this when your player respawns
	void				ResetHints( void );

	// Call this when your player dies
	void				ResetHintTimers( void );

	// Call this when in your player PreThink()
	void				Update( void );

	//-----------------------------------------------------
	// Hint addition
	// Call these to add a hint directly onscreen
	bool 				HintMessage( int hint, bool bForce = false, bool bOnlyIfClear = false );
	void 				HintMessage( const char *pMessage );

	// Call this to add a hint timer. It'll be reset for you automatically 
	// everytime ResetHintTimers() is called.
	void				RegisterHintTimer( int iHintID, float flTimerDuration, bool bOnlyIfClear = false, HintTimerCallback pfnCallback = nullptr );

	// Call these to start & stop registered hint timers
	void				StartHintTimer( int iHintID );
	void				StopHintTimer( int iHintID );
	void				RemoveHintTimer( int iHintID );
	bool				TimerShouldFire( int iHintID );

	// Set whether a player should see any hints at all
	void				SetShowHints( bool bShowHints ) { m_bShowHints = bShowHints; }
	void				SetHintPlayed( int iHintID );
	bool				ShouldShowHints( void );

	// Returns true if the hint has been played already
	bool				HasPlayedHint( int iHintID );
	void				PlayedAHint( void );
	void				ClearHintHistory( void ) { std::ranges::fill( m_HintHistory, false ); }

	// Not really an optimal solution, but saves us querying the hud element,
	// which wouldn't be easy with derived versions in different mods.
	bool				HintIsCurrentlyVisible( void ) { return (gpGlobals->curtime - m_flLastHintPlayedAt < 11 ); }

private:
	void				ReAddHintTimerIfNotDisplayed( int iHintID, float flTimerDuration );

private:
	CBasePlayer			*m_pPlayer;

	float				m_flLastHintPlayedAt;
	bool				m_bShowHints;
	std::vector< bool >	m_HintHistory;
	const char			**m_pszHintMessages;
	CHintMessageQueue	*m_pHintMessageQueue;
	CHintMessageTimers	*m_pHintMessageTimers;

	struct onresethints_t
	{
		int					iHintID;
		float				flTimer;
		bool				bOnlyIfClear;
		HintTimerCallback	pfnCallback;
	};
	std::vector< onresethints_t >	m_RegisteredResetHints;
};

class CBasePlayer : public CBaseCombatCharacter, public CPlayerMoveCore
{
	[[no_unique_address]] ks::kind_stamp< CBasePlayer > m_kindStamp{ this };
	template < std::meta::info, const auto & > friend struct ks::closed_set;
public:
	using CBaseEntity::GetHealth;
	[[= ks::reflect::NetTable{ .name = "DT_BasePlayer" } ]]
	[[= ks::reflect::SubTable<"localdata", &DT_LocalPlayerExclusive::g_RecvTable,
	nullptr, true>{} ]]
	[[= ks::reflect::From<"m_iHealth", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_lifeState", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_iAmmo", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_fFlags", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_hGroundEntity", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_PlayerFog.m_hCtrl", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::PredFrom<"m_iHealth", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_nNextThinkTick", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_lifeState", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_nWaterLevel", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_vecBaseVelocity", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.05 } >{} ]]
	[[= ks::reflect::PredFrom<"m_hGroundEntity", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::From<"m_flFriction", ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" }>{} ]]
	[[= ks::reflect::From<"m_nNextThinkTick", ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" }>{} ]]
	[[= ks::reflect::From<"m_vecBaseVelocity", ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" }>{} ]]
	[[= ks::reflect::From<"m_nWaterLevel", ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" }>{} ]]
	[[= ks::reflect::From<"m_vecViewOffset",
	ks::reflect::Net{ .table = "DT_LocalPlayerExclusive", .index = 0 }>{} ]]
	[[= ks::reflect::From<"m_vecViewOffset",
	ks::reflect::Net{ .table = "DT_LocalPlayerExclusive", .index = 1 }>{} ]]
	[[= ks::reflect::From<"m_vecViewOffset",
	ks::reflect::Net{ .table = "DT_LocalPlayerExclusive", .index = 2 }>{} ]]
	[[= ks::reflect::From<"m_vecVelocity",
	ks::reflect::Net{ .table = "DT_LocalPlayerExclusive", .index = 0 },
	RecvProxy_LocalVelocityX>{} ]]
	[[= ks::reflect::From<"m_vecVelocity",
	ks::reflect::Net{ .table = "DT_LocalPlayerExclusive", .index = 1 },
	RecvProxy_LocalVelocityY>{} ]]
	[[= ks::reflect::From<"m_vecVelocity",
	ks::reflect::Net{ .table = "DT_LocalPlayerExclusive", .index = 2 },
	RecvProxy_LocalVelocityZ>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBasePlayer, CBaseCombatCharacter );

	// Names CPlayerMoveCore shares with the entity chain mean the entity's here.
	using CBaseCombatCharacter::GetFlags;
	using CBaseCombatCharacter::AddFlag;
	using CBaseCombatCharacter::RemoveFlag;
	using CBaseCombatCharacter::GetMoveType;
	using CBaseCombatCharacter::GetMoveCollide;
	using CBaseCombatCharacter::SetMoveCollide;
	using CBaseCombatCharacter::GetBaseVelocity;
	using CBaseCombatCharacter::SetBaseVelocity;
	using CBaseCombatCharacter::GetWaterLevel;
	using CBaseCombatCharacter::SetWaterLevel;
	using CBaseCombatCharacter::GetWaterType;
	using CBaseCombatCharacter::SetWaterType;
	using CBaseCombatCharacter::GetGravity;
	using CBaseCombatCharacter::SetGravity;
	using CBaseCombatCharacter::GetAbsVelocity;
	using CBaseCombatCharacter::entindex;
	using CBaseCombatCharacter::IsServer;
	using CBaseCombatCharacter::GetGroundEntity;
	using CBaseCombatCharacter::SetGroundEntity;
	using CBaseCombatCharacter::SetMoveType;
	using CBaseCombatCharacter::GetViewOffset;
	using CBaseCombatCharacter::SetViewOffset;
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	CBasePlayer();
	~CBasePlayer() noexcept;

	void	Spawn_Impl( void );
	void SharedSpawn(  );
	bool GetPlayerID( CPlayerId *pID );
	void	UpdateOnRemove_Impl( void );
	Class_T		Classify_Impl( void ) { return CLASS_PLAYER; }

	// IClientEntity overrides.
	void	OnPreDataChanged_Impl( DataUpdateType_t updateType );
	void	OnDataChanged_Impl( DataUpdateType_t updateType );

	void	PreDataUpdate_Impl( DataUpdateType_t updateType );
	void	PostDataUpdate_Impl( DataUpdateType_t updateType );
	void OnTimeJump(  );
	void	OnTimeJump_Impl();
	static void OnTimeJumpAllPlayers();
	
	void	ClientThink_Impl( ) ;

	void	ReceiveMessage_Impl( int classID, bf_read &msg );

	void	OnRestore_Impl();

	void	MakeTracer_Impl( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );

	void	GetToolRecordingState_Impl( KeyValues *msg );

	float GetPlayerMaxSpeed(  );
	float GetPlayerMaxSpeed_Impl();
	
	void	SetAnimationExtension( const char *pExtension );

	CBaseViewModel				*GetViewModel( int viewmodelindex = 0 ) const;
	CBaseCombatWeapon	*GetActiveWeapon_Impl( void ) const;
	const char			*GetTracerType_Impl( void );

	// View model prediction setup
	void CalcView( Vector &eyeOrigin, QAngle &eyeAngles, float &zNear, float &zFar, float &fov );
	void		CalcView_Impl( Vector &eyeOrigin, QAngle &eyeAngles, float &zNear, float &zFar, float &fov );
	void CalcViewModelView( const Vector& eyeOrigin, const QAngle& eyeAngles );
	
	// Handle view smoothing when going up stairs
	void				SmoothViewOnStairs( Vector& eyeOrigin );
	float CalcRoll( const QAngle& angles, const Vector& velocity, float rollangle, float rollspeed );
	void				CalcViewRoll( QAngle& eyeAngles );
	void CalcViewBob( Vector& eyeOrigin );
	void CalcAddViewmodelCameraAnimation( Vector& eyeOrigin, QAngle& eyeAngles );

	void SetPlayerUnderwater( bool state );
	void					UpdateUnderwaterState( void );
	bool					IsPlayerUnderwater( void ) { return m_bPlayerUnderwater; }

	CBaseCombatCharacter *ActivePlayerCombatCharacter( void ) { return this; }

	Vector Weapon_ShootPosition(  );
	Vector			Weapon_ShootPosition_Impl();
	bool Weapon_CanUse( CBaseCombatWeapon *pWeapon );
	void			Weapon_DropPrimary( void ) {}

	Vector GetAutoaimVector( float flScale );
	void					SetSuitUpdate(const char *name, int fgroup, int iNoRepeat);

	// Input handling
	bool CreateMove( float flInputSampleTime, CUserCmd *pCmd );
	bool	CreateMove_Impl( float flInputSampleTime, CUserCmd *pCmd );
	void AvoidPhysicsProps( CUserCmd *pCmd );
	
	void PlayerUse( void );
	CBaseEntity		*FindUseEntity( void );
	bool IsUseableEntity( CBaseEntity *pEntity, unsigned int requiredCaps );

	// Data handlers
	bool	IsPlayer_Impl( void ) const { return true; }
	int		GetHealth_Impl() const { return m_iHealth; }

	int		GetBonusProgress() const { return m_iBonusProgress; }
	int		GetBonusChallenge() const { return m_iBonusChallenge; }

	// observer mode
	int GetObserverMode(  ) const;
	int			GetObserverMode_Impl() const;
	CBaseEntity * GetObserverTarget(  ) const;
	CBaseEntity	*GetObserverTarget_Impl() const;
	void SetObserverTarget( EHANDLE hObserverTarget );
	void		SetObserverTarget_Impl( EHANDLE hObserverTarget );

	bool			AudioStateIsUnderwater( Vector vecMainViewOrigin );

	bool IsObserver() const;
	bool IsCameraMan() const;
	bool IsActiveCameraMan() const { return m_bActiveCameraMan; }
	bool IsHLTV() const;
	void ResetObserverMode();
	bool IsBot( void ) const; 

	// Eye position..
	Vector		 EyePosition_Impl();
	const QAngle &EyeAngles_Impl();		// Direction of eyes
	void				 EyePositionAndVectors( Vector *pPosition, Vector *pForward, Vector *pRight, Vector *pUp );
	const QAngle &LocalEyeAngles_Impl();		// Direction of eyes
	
	// This can be overridden to return something other than m_pRagdoll if the mod uses separate 
	// entities for ragdolls.
	CRagdoll* GetRepresentativeRagdoll(  ) const;
	CRagdoll* GetRepresentativeRagdoll_Impl() const;

	// override the initial bone position for ragdolls
	void GetRagdollInitBoneArrays_Impl( matrix3x4a_t *pDeltaBones0, matrix3x4a_t *pDeltaBones1, matrix3x4a_t *pCurrentBones, float boneDt );

	// Returns eye vectors
	void			EyeVectors( Vector *pForward, Vector *pRight = nullptr, Vector *pUp = nullptr );

	bool			IsSuitEquipped( void ) { return m_Local.m_bWearingSuit; };

	// Team handlers
	void TeamChange( int iNewTeam );
	void	TeamChange_Impl( int iNewTeam );

	// Flashlight
	void	Flashlight( void );
	void	UpdateFlashlight( void );
	void	TurnOffFlashlight( void );	// TERROR
	const char *GetFlashlightTextureName( void ) const { return nullptr; } // TERROR
	float GetFlashlightFOV( void ) const { return 0.0f; } // TERROR
	float GetFlashlightFarZ( void ) const { return 0.0f; } // TERROR
	float GetFlashlightLinearAtten( void ) const { return 0.0f; } // TERROR
	bool CastsFlashlightShadows( void ) const { return true; } // TERROR
	void GetFlashlightOffset( const Vector &vecForward, const Vector &vecRight, const Vector &vecUp, Vector *pVecOffset ) const;
	Vector	m_vecFlashlightOrigin;
	Vector	m_vecFlashlightForward;
	Vector	m_vecFlashlightUp;
	Vector	m_vecFlashlightRight;

	// Weapon selection code
	bool				IsAllowedToSwitchWeapons( void ) { return !IsObserver(); }
	CBaseCombatWeapon * GetActiveWeaponForSelection( void );

	// Returns the view model if this is the local player. If you're in third person or 
	// this is a remote player, it returns the active weapon
	// (and its appropriate left/right weapon if this is TF2).
	CBaseAnimating* GetRenderedWeaponModel(  );

	bool				IsOverridingViewmodel( void ) { return false; };
	int					DrawOverriddenViewmodel( CBaseViewModel *pViewmodel, int flags, const RenderableInstance_t &instance ) { return 0; };

	float				GetDefaultAnimSpeed( void ) { return 1.0; }

	void						SetMaxSpeed( float flMaxSpeed ) { m_flMaxspeed = flMaxSpeed; }
	float						MaxSpeed() const		{ return m_flMaxspeed; }

	// Should this object cast shadows?
	ShadowType_t		ShadowCastType_Impl() { return SHADOWS_NONE; }

	bool				ShouldReceiveProjectedTextures_Impl( int flags )
	{
		return false;
	}

	// Makes sure s_pLocalPlayer is properly initialized
	void						CheckForLocalPlayer( int nSplitScreenSlot );
	void						SetAsLocalPlayer();

	/// Is the passed in player one of the split screen users
	static bool					IsLocalPlayer( const CBaseEntity *pl );
	/// is this player a local player ( call when you have already verified that your pointer really is a CBasePlayer )
	inline bool					IsLocalPlayer( void ) const;

	// Global/static methods
	void ThirdPersonSwitch( bool bThirdperson );
	void				ThirdPersonSwitch_Impl( bool bThirdperson );
	bool						ShouldDrawLocalPlayer();
	static CBasePlayer			*GetLocalPlayer( int nSlot = -1 );
	static void					SetRemoteSplitScreenPlayerViewsAreLocalPlayer( bool bSet ); //if true, calls to GetLocalPlayer() will return a remote splitscreen player when applicable.
	static bool					HasAnyLocalPlayer();
	static int					GetSplitScreenSlotForPlayer( CBaseEntity *pl );

	void						AddSplitScreenPlayer( CBasePlayer *pOther );
	void						RemoveSplitScreenPlayer( CBasePlayer *pOther );
	std::vector< CHandle< CBasePlayer > >& GetSplitScreenPlayers( void );
	void						AddPictureInPicturePlayer( CBasePlayer *pOther );
	void						RemovePictureInPicturePlayer( CBasePlayer *pOther );
	std::vector< CHandle< CBasePlayer > >& GetSplitScreenAndPictureInPicturePlayers( void );
	std::vector< CHandle< CBasePlayer > >& GetPictureInPicturePlayers( void );

	bool						IsSplitScreenPartner( CBasePlayer *pPlayer );

	bool						IsSplitScreenPlayer() const;
	int							GetSplitScreenPlayerSlot();
	bool						HasAttachedSplitScreenPlayers() const;

	IClientModelRenderable*	GetClientModelRenderable_Impl();
	
	CrossPlayPlatform_t			GetCrossPlayPlatform( void ) const;

	bool				PreRender_Impl( int nSplitScreenPlayerSlot );

	int							GetUserID( void ) const;
	bool CanSetSoundMixer( void );

	// return the entity used for soundscape radius checks
	CBaseEntity * GetSoundscapeListener(  );

	int GetLastKillerIndex(  );
	int					GetLastKillerIndex_Impl() { return 0; }

	void						AddToPlayerSimulationList( CBaseEntity *other );
	void						SimulatePlayerSimulatedEntities( void );
	void						RemoveFromPlayerSimulationList( CBaseEntity *ent );
	void						ClearPlayerSimulationList( void );

	void				PhysicsSimulate_Impl( void );
	void				VPhysicsShadowUpdate_Impl( IPhysicsObject *pPhysics );
	bool				IsFollowingPhysics( void ) { return false; }
	bool						IsRideablePhysics( IPhysicsObject *pPhysics );
	IPhysicsObject				*GetGroundVPhysics();
	void						UpdatePhysicsShadowToCurrentPosition( void );
	void						UpdateVPhysicsPosition( const Vector &position, const Vector &velocity, float secondsToArrival );
	void						UpdatePhysicsShadowToPosition( const Vector &vecAbsOrigin );
	void						PostThinkVPhysics( void );
	void						SetTouchedPhysics( bool bTouch );
	bool						TouchedPhysics( void );
	void						SetPhysicsFlag( int nFlag, bool bSet );
	bool						HasPhysicsFlag( unsigned int flag ) { return (m_afPhysicsFlags & flag) != 0; }
	void						SetVCollisionState( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity, int collisionState );
	unsigned int		PhysicsSolidMaskForEntity_Impl( void ) const { return MASK_PLAYERSOLID; }
	void						PhysicsTouchTriggers( const Vector *pPrevAbsOrigin = nullptr ); // prediction calls it on CBasePlayer object

	// Prediction stuff
	bool				ShouldPredict_Impl( void );
	CBasePlayer		*GetPredictionOwner_Impl( void );

	void PreThink( void );
	void PostThink( void );

	void ItemPreFrame( void );
	void ItemPostFrame( void );
	void AbortReload( void );

	void SelectLastItem( void );
	void Weapon_SetLast( CBaseCombatWeapon *pWeapon );
	bool				Weapon_ShouldSetLast( CBaseCombatWeapon *pOldWeapon, CBaseCombatWeapon *pNewWeapon ) { return true; }
	bool Weapon_ShouldSelectItem( CBaseCombatWeapon *pWeapon );
	void Weapon_Drop( CBaseCombatWeapon *pWeapon, const Vector *pvecTarget             , const Vector *pVelocity );
	bool				Weapon_Switch_Impl( CBaseCombatWeapon *pWeapon, int viewmodelindex = 0 );		// Switch to given weapon if has ammo (false if failed)
	CBaseCombatWeapon *GetLastWeapon( void ) { return m_hLastWeapon.Get(); }
	void						ResetAutoaim( void );
	void SelectItem( const char *pstr, int iSubType = 0 );

	void UpdateClientData( void );

	float GetFOV( void ) const;
	float				GetFOV_Impl( void ) const;	
	int GetDefaultFOV( void ) const;
	bool				IsZoomed( void )	{ return false; }
	bool						SetFOV( CBaseEntity *pRequester, int FOV, float zoomRate = 0.0f, int iZoomStart = 0 );
	void						ClearZoomOwner( void );

	float						GetFOVDistanceAdjustFactor();

	void ViewPunch( const QAngle &angleOffset );
	void						ViewPunchReset( float tolerance = 0 );

	void						UpdateButtonState( int nUserCmdButtonMask );
	int							GetImpulse( void ) const;

	bool				Simulate_Impl();

	bool				ShouldInterpolate_Impl();

	bool				ShouldDraw_Impl();
	int					DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	bool				ShouldSuppressForSplitScreenPlayer_Impl( int nSlot );
	const char * GetPlayerModelName( void );

	// Called when not in tactical mode. Allows view to be overriden for things like driving a tank.
	void OverrideView( CViewSetup *pSetup );

	CBaseEntity				*GetViewEntity( void ) const { return m_hViewEntity; }

	// returns the player name
	const char *				GetPlayerName();
	const Vector GetPlayerMins( void ) const;
	const Vector GetPlayerMaxs( void ) const;

	void UpdateCollisionBounds( void );

	// Is the player dead?
	bool				IsPlayerDead();
	bool				IsPoisoned( void ) { return m_Local.m_bPoisoned; }

	CBaseEntity* GetUseEntity( void ) const;
	CBaseEntity* GetPotentialUseEntity( void ) const;

	// Vehicles...

	void SetAnimation( PLAYER_ANIM playerAnim );
	void			SetAnimation_Impl( PLAYER_ANIM playerAnim );

	float					GetTimeBase( void ) const;
	float					GetFinalPredictedTime() const;
	float					PredictedServerTime() const;

	float					m_fLastUpdateServerTime;
	int						m_nLastUpdateTickBase;
	int						m_nLastUpdateServerTickCount;

	bool					IsInVGuiInputMode() const;
	bool					IsInViewModelVGuiInputMode() const;

	CCommandContext		*GetCommandContext();

	// Get the command number associated with the current usercmd we're running (if in predicted code).
	int CurrentCommandNumber() const;
	const CUserCmd *GetCurrentUserCommand() const;
	CUserCmd const *GetLastUserCommand( void );

	QAngle GetViewPunchAngle(  );
	void					SetViewPunchAngle( const QAngle &angle );
	QAngle GetAimPunchAngle(  );
	QAngle			GetAimPunchAngle_Impl();
	void					SetAimPunchAngle( const QAngle &angle );
	void					SetAimPunchAngleVelocity( const QAngle &punchAngleVelocity );
	
	// TrackIR
	const Vector&		GetEyeOffset() const;
	void				SetEyeOffset( const Vector& v );

	const QAngle &		GetEyeAngleOffset() const;
	void				SetEyeAngleOffset( const QAngle & qa );
	// TrackIR

	const Vector &		GetAimDirection() const;
	void				SetAimDirection( const Vector & v );

	bool					IsCoach( void ) const;
	int						GetCoachingTeam( void ) const;

	// This supercedes GetTeamNumber(). It returns the same value if the user is a T or CT.
	// If the player is a coach it returns coaching team.
	int						GetAssociatedTeamNumber( void ) const;	

	// Is TEAM_SPECTATOR and is not a coach.
	// Use this when you want true omniscient spectators and not team coaches.
	bool					IsSpectator( void ) const; 

	// Returns the eye or pointer angle plus the punch angle.
	QAngle					GetFinalAimAngle();

	float					GetWaterJumpTime() const;
	void					SetWaterJumpTime( float flWaterJumpTime );
	float					GetSwimSoundTime( void ) const;
	void					SetSwimSoundTime( float flSwimSoundTime );

	float					GetNextDecalTime( void ) const { return m_flNextDecalTime; }
	float					GetDeathTime( void ) { return m_flDeathTime; }
	float					GetForceTeamTime( void ) { return m_fForceTeam; }

	void		SetPreviouslyPredictedOrigin( const Vector &vecAbsOrigin );
	const Vector &GetPreviouslyPredictedOrigin() const;

	// CS wants to allow small FOVs for zoomed-in AWPs.
	float GetMinFOV(  ) const;
	float GetMinFOV_Impl() const;

	void DoMuzzleFlash_Impl();

	void UpdateStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity );
	void UpdateStepSound_Impl( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity  );
	void PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	surfacedata_t * GetFootstepSurface( const Vector &origin, const char *surfaceName );
	surfacedata_t * GetFootstepSurface_Impl( const Vector &origin, const char *surfaceName );
	void GetStepSoundVelocities( float *velwalk, float *velrun );
	void SetStepSoundTime( stepsoundtimes_t iStepSoundTime, bool bWalking );

	// Called by prediction when it detects a prediction correction.
	// vDelta is the line from where the client had predicted the player to at the usercmd in question,
	// to where the server says the client should be at said usercmd.
	void NotePredictionError( const Vector &vDelta );
	
	// Called by the renderer to apply the prediction error smoothing.
	void GetPredictionErrorSmoothingVector( Vector &vOffset ); 

	void ExitLadder() {}
	surfacedata_t *GetLadderSurface( const Vector &origin );

	void	ForceButtons( int nButtons );
	void	UnforceButtons( int nButtons );

	void SetLadderNormal( Vector vecLadderNormal ) { m_vecLadderNormal = vecLadderNormal; }
	const Vector &GetLadderNormal( void ) const { return m_vecLadderNormal; }
	int GetLadderSurfaceProps( void ) const { return m_ladderSurfaceProps; }

	// Hints
	CHintSystem		*Hints( void ) { return nullptr; }
	bool					ShouldShowHints( void ) { return Hints() ? Hints()->ShouldShowHints() : false; }
	bool 					HintMessage( int hint, bool bForce = false, bool bOnlyIfClear = false ) { return Hints() ? Hints()->HintMessage( hint, bForce, bOnlyIfClear ) : false; }
	void 					HintMessage( const char *pMessage ) { if (Hints()) Hints()->HintMessage( pMessage ); }

	IMaterial * GetHeadLabelMaterial( void );
	void UpdateSpeechVOIP( bool bVoice );
	bool ShouldShowVOIPIcon(  ) const;
	const char * GetVOIPParticleEffectName(  ) const;
	const char			*GetVOIPParticleEffectName_Impl() const { return /*TODO: make real effect*/"impact_physics_dust"; }
	CNewParticleEffect * GetVOIPParticleEffect( void );
	CNewParticleEffect	*GetVOIPParticleEffect_Impl( void );
	bool				IsPlayerTalkingOverVOIP() { return m_bPlayerIsTalkingOverVOIP; }
	bool						m_bPlayerIsTalkingOverVOIP;

	void SetLastKillerDamageAndFreezeframe( int nLastKillerDamageTaken, int nLastKillerHitsTaken, int nLastKillerDamageGiven, int nLastKillerHitsGiven );

	// Fog
	fogparams_t		*GetFogParams( void ) { return &m_CurrentFog; }
	void					FogControllerChanged( bool bSnap );
	void					UpdateFogController( void );
	void					UpdateFogBlend( void );

	CPostProcessController* GetActivePostProcessController() const;
	CColorCorrection*		GetActiveColorCorrection() const;

	void					IncrementEFNoInterpParity();
	int						GetEFNoInterpParity() const;

	float					GetFOVTime( void ){ return m_flFOVTime; }

	PlayerRenderMode_t GetPlayerRenderMode( int nSlot );

	void			OnAchievementAchieved( int iAchievement ) {}

	bool					ShouldAnnounceAchievement( void ){ return m_flNextAchievementAnnounceTime < gpGlobals->curtime; }
	void					SetNextAchievementAnnounceTime( float flTime ){ m_flNextAchievementAnnounceTime = flTime; }
	void			OnSwitchWeapons( CBaseCombatWeapon* pWeapon ){}

	bool					HasFiredWeapon( void ) { return m_bFiredWeapon; }
	void					SetFiredWeapon( bool bFlag ) { m_bFiredWeapon = bFlag; }

	[[= ks::reflect::Net{} ]] ks::net::var< int > m_iCoachingTeam{ this };	// When on TEAM_SPECTATOR, is this player restricted to a team, aka 'coaching' a team

protected:
	fogparams_t				m_CurrentFog;
	EHANDLE					m_hOldFogController;

public:
	// RecvProxies
	
	static void RecvProxy_ObserverTarget( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_ObserverMode( const CRecvProxyData *pData, void *pStruct, void *pOut );

	void OnObserverModeChange( bool bIsObserverTarget = false );

	static void RecvProxy_LocalOriginXY( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_LocalOriginZ( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_NonLocalOriginXY( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_NonLocalOriginZ( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_NonLocalCellOriginXY( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_NonLocalCellOriginZ( const CRecvProxyData *pData, void *pStruct, void *pOut );

	bool ShouldRegenerateOriginFromCellBits_Impl() const;

	void SetUseEntity( CBaseEntity *pUseEntity );

public:

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flDuckAmount{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flDuckSpeed{ this };
	Vector2D m_vecLastPositionAtFullCrouchSpeed;

	// Data for only the local player
	[[= ks::reflect::Pred{} ]] [[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] ks::net::embedded< CPlayerLocalData > m_Local{ this };

	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] EHANDLE m_hTonemapController;

	// Data common to all other players, too
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{} ]] CPlayerState			pl;

public:
// BEGIN PREDICTION DATA COMPACTION (these fields are together to allow for faster copying in prediction system)

// FTYPEDESC_INSENDTABLE STUFF
	// Player FOV values
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] int						m_iFOV;				// field of view
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = 0 } ]] int						m_iFOVStart;		// starting value of the FOV changing over time (client only)
	int						m_afButtonLast;
	int						m_afButtonPressed;
	int						m_afButtonReleased;
	int						m_nButtons;
protected:
	int						m_nImpulse;
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_ladderSurfaceProps{ this };
	int						m_flPhysics;
public:
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = 0 } ]] float					m_flFOVTime;		// starting time of the FOV zoom
private:
protected:
private:
	[[= ks::reflect::Net{} ]] ks::net::vec< Vector > m_vecLadderNormal{ this };

// FTYPEDESC_INSENDTABLE STUFF (end)
public:
	char					m_szAnimExtension[32];
private:
	int						m_nOldTickBase;
private:
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] int						m_iBonusProgress;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] int						m_iBonusChallenge;

private:
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.5f } ]] float					m_flMaxspeed;

public:
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] EHANDLE					m_hZoomOwner;		// This is a pointer to the entity currently controlling the player's zoom
protected:
	//HACKHACK: these 9 are only partially ported from server counterpart
	IPhysicsPlayerController	*m_pPhysicsController;
	IPhysicsObject				*m_pShadowStand;
	IPhysicsObject				*m_pShadowCrouch;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] int							m_vphysicsCollisionState;
	Vector						m_oldOrigin;
	bool						m_bTouchedPhysObject;
	bool						m_bPhysicsWasFrozen;
	Vector						m_vNewVPhysicsPosition;
	Vector						m_vNewVPhysicsVelocity;
	CUserCmd					m_LastCmd;

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_NOERRORCHECK } ]] unsigned int			m_afPhysicsFlags;
	typedef CHandle<CBaseCombatWeapon> CBaseCombatWeaponHandle;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] CBaseCombatWeaponHandle	m_hLastWeapon;
	// players own view models, left & right hand
	[[= ks::reflect::Net{ .varlen = true } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] CHandle< CBaseViewModel >	m_hViewModel[ MAX_VIEWMODELS ];	

	ks::tracked_ref< CNewParticleEffect > m_speechVOIPParticleEffect;

	bool m_bCanShowFreezeFrameNow;
public:
	int m_nLastKillerDamageTaken;
	int m_nLastKillerHitsTaken;
	int m_nLastKillerDamageGiven;
	int m_nLastKillerHitsGiven;
public:
	// For weapon prediction
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] bool					m_fOnTarget;		//Is the crosshair on a target?

	[[= ks::reflect::Net{} ]] EHANDLE			m_hUseEntity;

// END PREDICTION DATA COMPACTION
public:

	[[= ks::reflect::Net{} ]] int						m_iDefaultFOV;		// default FOV if no other zooms are occurring
												// Only this entity can change the zoom state once it has ownership
	int				m_afButtonForced;	// These are forced onto the player's inputs

	CUserCmd		*m_pCurrentCommand;

	[[= ks::reflect::Net{} ]] EHANDLE			m_hViewEntity;
	[[= ks::reflect::Net{} ]] bool			m_bShouldDrawPlayerWhileUsingViewEntity;

	// Movement constraints
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] EHANDLE m_hConstraintEntity;
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] Vector m_vecConstraintCenter;
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] float m_flConstraintRadius;
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] float m_flConstraintWidth;
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] float m_flConstraintSpeedFactor;
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] bool m_bConstraintPastRadius;

	CUserMessageBinder m_UMCMsg_SendLastKillerDamageToClient;

	// Record hits on client and server for comparison.
	int m_totalHitsOnClient; 

	[[= ks::reflect::Net{} ]] int			m_iDeathPostEffect;

protected:

	void CalcPlayerView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	void CalcObserverView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	void		CalcObserverView_Impl( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	Vector GetChaseCamViewOffset( CBaseEntity *target );
	void				CalcChaseCamView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	void				CalcInEyeCamView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	float GetDeathCamInterpolationTime(  );
	float		GetDeathCamInterpolationTime_Impl();
	void CalcDeathCamView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	void		CalcDeathCamView_Impl( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	void CalcRoamingView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	void CalcFreezeCamView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	void		CalcFreezeCamView_Impl( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );

	// Check to see if we're in vgui input mode...
	void DetermineVguiInputMode( CUserCmd *pCmd );

	// Used by prediction, sets the view angles for the player
	void SetLocalViewAngles( const QAngle &viewAngles );
	void SetViewAngles( const QAngle& ang );

	// used by client side player footsteps 
	surfacedata_t* GetGroundSurface();

protected:
	// Did we just enter a vehicle this frame?

// DATA
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<CBasePlayer::RecvProxy_ObserverMode, ks::reflect::WireSide::Recv>{} ]] int				m_iObserverMode;	// if in spectator mode != 0
	[[= ks::reflect::Net{} ]] bool			m_bActiveCameraMan;
	[[= ks::reflect::Net{} ]] bool			m_bCameraManXRay;
	[[= ks::reflect::Net{} ]] bool			m_bCameraManOverview;
	[[= ks::reflect::Net{} ]] bool			m_bCameraManScoreBoard;
	[[= ks::reflect::Net{} ]] uint8			m_uCameraManGraphs;
	bool			m_bLastActiveCameraManState;
	bool			m_bLastCameraManXRayState;
	bool			m_bLastCameraManOverviewState;
	bool			m_bLastCameraManScoreBoardState;
	uint8			m_uLastCameraManGraphsState;
	int				m_iOldObserverMode;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<CBasePlayer::RecvProxy_ObserverTarget, ks::reflect::WireSide::Recv>{} ]] EHANDLE			m_hObserverTarget;	// current observer target
	float			m_flObserverChaseDistance; // last distance to observer traget
	float			m_flObserverChaseApproach;
	Vector			m_vecObserverEyeDirPrevious;
	Vector			m_vecFreezeFrameStart;
	float			m_flFreezeFrameStartTime;	// Time at which we entered freeze frame observer mode
	float			m_flFreezeFrameDistance;
	bool			m_bWasFreezeFraming; 
	float			m_flFreezePanelExtendedStartTime;
	bool			m_bWasFreezePanelExtended;
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] float m_flDeathTime;		// last time player died
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] float m_flNextDecalTime;	// next time player can paint a decal
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] float m_fForceTeam;		// last time player died
	CDiscontinuousInterpolatedVar< Vector >	m_iv_vecViewOffset;

private:
	// Make sure no one calls this...
	CBasePlayer& operator=( const CBasePlayer& src );
	CBasePlayer( const CBasePlayer & ); // not defined, not accessible

	// Vehicle stuff.
	
	// Not replicated

protected:
	QAngle			m_vecOldViewAngles;

private:
	bool			m_bWasFrozen;

	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] [[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] int				m_nTickBase;
	int				m_nFinalPredictedTick;

	EHANDLE			m_pCurrentVguiScreen;

	bool			m_bFiredWeapon;

	// Player flashlight dynamic light pointers
	bool			m_bFlashlightEnabled[ MAX_SPLITSCREEN_PLAYERS ];

	std::vector< CHandle< CBaseEntity > > m_SimulatedByThisPlayer;
	
	float					m_flOldPlayerZ;
	float					m_flOldPlayerViewOffsetZ;
	

	// For UI purposes...
	int				m_iOldAmmo[ MAX_AMMO_TYPES ];

	CCommandContext		m_CommandContext;

	bool							m_bPlayerUnderwater;

	friend class CPrediction;
	friend class CASW_Prediction;
	friend class CDOTAPrediction;

	// HACK FOR TF2 Prediction
	friend class CTFGameMovementRecon;
	friend class CTFGameMovement;
	friend class CCSGameMovement;
	friend class CHL2GameMovement;
	friend class CPortalGameMovement;
	friend class CASW_MarineGameMovement;
	
	// Accessors for gamemovement
	float GetStepSize( void ) const { return m_Local.m_flStepSize; }

	float m_flNextAvoidanceTime;
	float m_flAvoidanceRight;
	float m_flAvoidanceForward;
	float m_flAvoidanceDotForward;
	float m_flAvoidanceDotRight;

protected:
	bool IsDucked( void ) const { return m_Local.m_bDucked; }
	bool IsDucking( void ) const { return m_Local.m_bDucking; }
	float GetFallVelocity( void ) { return m_Local.m_flFallVelocity; }
	void ForceSetupBonesAtTimeFakeInterpolation( matrix3x4a_t *pBonesOut, float curtimeOffset );

	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] float m_flLaggedMovementValue;

	// These are used to smooth out prediction corrections. They're most useful when colliding with
	// vphysics objects. The server will be sending constant prediction corrections, and these can help
	// the errors not be so jerky.
	Vector m_vecPredictionError;
	float m_flPredictionErrorTime;
	
	Vector m_vecPreviouslyPredictedOrigin; // Used to determine if non-gamemovement game code has teleported, or tweaked the player's origin

	[[= ks::reflect::Net{} ]] char m_szLastPlaceName[MAX_PLACE_NAME_LENGTH];	// received from the server

	// Texture names and surface data, used by CGameMovement

	bool			m_bStartedFreezeFrame;
	bool			m_bAbortedFreezeFrame;
	bool			m_bSentFreezeFrame;
	float			m_flFreezeZOffset;
	[[= ks::reflect::Net{} ]] byte			m_ubEFNoInterpParity;
	byte			m_ubOldEFNoInterpParity;

	float			m_flNextAchievementAnnounceTime;

	// If we have any attached split users, this is the list of them
	std::vector< CHandle< CBasePlayer > > m_hSplitScreenPlayers;
	std::vector< CHandle< CBasePlayer > > m_hSplitScreenAndPipPlayers;
	std::vector< CHandle< CBasePlayer > > m_hPipPlayers;
	int						m_nSplitScreenSlot = 0; //-1 == not a split player
	CHandle< CBasePlayer > m_hSplitOwner;
	bool					m_bIsLocalPlayer = false;

private:

	struct StepSoundCache_t
	{
		StepSoundCache_t() : m_usSoundNameIndex( 0 ) {}
		CSoundParameters	m_SoundParameters;
		unsigned short		m_usSoundNameIndex;
	};
	// One for left and one for right side of step
	StepSoundCache_t		m_StepSoundCache[ 2 ];

public:
	// HACK: Only used for cstrike players, making virtual here because a ton of base player code needs to know about that state. 
	enum eObserverInterpState
	{
		OBSERVER_INTERP_NONE,			// Not interpolating
		OBSERVER_INTERP_TRAVELING,		// Camera moving quickly towards target, hide most 1st person effects
		OBSERVER_INTERP_SETTLING,		// Camera very close to final position but still interpolating (to avoid a pop)... draw viewmodel/scope state but keep interpolating
	};
	eObserverInterpState GetObserverInterpState( void ) const;
	eObserverInterpState GetObserverInterpState_Impl( void ) const { return OBSERVER_INTERP_NONE; }
	bool IsInObserverInterpolation( void ) const;
	bool IsInObserverInterpolation_Impl( void ) const { return false; }

	const char *GetLastKnownPlaceName( void ) const	{ return m_szLastPlaceName; }	// return the last nav place name the player occupied

	float GetLaggedMovementValue( void ){ return m_flLaggedMovementValue;	}
	bool  ShouldGoSouth( Vector vNPCForward, Vector vNPCRight ); //Such a bad name.

	void SetOldPlayerZ( float flOld ) { m_flOldPlayerZ = flOld;	}
	
	const fogplayerparams_t& GetPlayerFog() const { return m_PlayerFog; }

private:
	friend class CMoveHelperClient;

	[[= ks::reflect::Net{} ]] ks::net::handle< CPostProcessController > m_hPostProcessCtrl{ this };	// active postprocessing controller
	[[= ks::reflect::Net{} ]] ks::net::handle< CColorCorrection > m_hColorCorrectionCtrl{ this };		// active FXVolume color correction

	// fog params
	fogplayerparams_t		m_PlayerFog;

	float m_flTimeLastTouchedGround;

public:
	float GetAirTime( void );
	bool IsHoldingTaunt( void ) const;
	bool IsHoldingTaunt_Impl( void ) const { return false; }
	bool IsHoldingLookAtWeapon( void ) const;
	bool IsHoldingLookAtWeapon_Impl( void ) const { return false; }

private:
	void UpdateSplitScreenAndPictureInPicturePlayerList();

	//HACK: always contains the last origin we received through CBasePlayer::RecvProxy_LocalOriginXY() & CBasePlayer::RecvProxy_LocalOriginZ(). Intended to fix bug 85693 without as small a scale change as possible
	//only works because we receive both the local and nonlocal representations of our origin on recreation. It just happens that the nonlocal wins out by default because it comes last
	Vector m_vecHack_RecvProxy_LocalPlayerOrigin; 

private:
	// Eye/angle offsets - used for TrackIR and motion controllers
	Vector							m_vecEyeOffset;
	QAngle							m_EyeAngleOffset;
	Vector							m_AimDirection;
};

bool	CBasePlayer::IsLocalPlayer( void ) const
{
	return m_bIsLocalPlayer;
}

class CTeam : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CTeam > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Team", .base = false } ]]
	[[= ks::reflect::BareArray<"player_array_element", "\"player_array\"", MAX_PLAYERS, 0,
	kSizeofIgnore, ks::reflect::Net{},
	RecvProxy_PlayerList, RecvProxyArrayLength_PlayerArray>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CTeam, CBaseEntity );
public:
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					CTeam();
	~CTeam() noexcept;

	void	PreDataUpdate_Impl( DataUpdateType_t updateType );

	// Data Handling
	const char	*Get_Name( void );
	const char	*Get_ClanName( void );
	const char	*Get_FlagImageString( void );
	const char	*Get_LogoImageString( void );
	int				Get_Score( void )				{ return m_scoreTotal; }
	int				Get_Score_First_Half( void )	{ return m_scoreFirstHalf; }
	int				Get_Score_Second_Half( void )	{ return m_scoreSecondHalf; }	
	int				Get_Score_Overtime( void )		{ return m_scoreOvertime; }
	uint32			GetClanID( void )				{ return m_iClanID; }
	
	int		Get_Deaths( void );
	int		Get_Ping( void );

	// Player Handling
	int		Get_Number_Players( void );
	bool	ContainsPlayer( int iPlayerIndex );
	CBasePlayer*	GetPlayer( int idx );

	// for shared code, use the same function name
	int		GetNumPlayers( void ) { return Get_Number_Players(); }

	int		GetGGLeader( int nTeam );

	int		GetTeamNumber_Impl() const;

	void	RemoveAllPlayers();

// IClientThinkable overrides.
public:

	void				ClientThink_Impl();

public:

	// Data received from the server
	std::vector< int > m_aPlayers;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] char	m_szTeamname[ MAX_TEAM_NAME_LENGTH ];
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] char	m_szClanTeamname[ MAX_TEAM_NAME_LENGTH ];
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] char	m_szTeamFlagImage[ MAX_TEAM_FLAG_ICON_LENGTH ];
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] char	m_szTeamLogoImage[ MAX_TEAM_LOGO_ICON_LENGTH ];
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] char	m_szTeamMatchStat[ MAX_PATH ];
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] int		m_scoreTotal;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] int		m_scoreFirstHalf;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] int		m_scoreSecondHalf;	
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] int		m_scoreOvertime;
	[[= ks::reflect::Net{} ]] int		m_nGGLeaderEntIndex_CT;
	[[= ks::reflect::Net{} ]] int		m_nGGLeaderEntIndex_T;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] uint32	m_iClanID;

	// Data for the scoreboard
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] int		m_iDeaths;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] int		m_iPing;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] int		m_iPacketloss;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] int		m_iTeamNum;
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE } ]] [[= ks::reflect::Net{} ]] int		m_bSurrendered;
	[[= ks::reflect::Net{} ]] int		m_numMapVictories;
};

// ==========================================================================================
// props (former :props)
// ==========================================================================================

#undef CBaseAnimating

class CBoneMergeCache
{
public:

	CBoneMergeCache();
	
	void Init( CBaseAnimating *pOwner );

	// Updates the lookups that let it merge bones quickly.
	void UpdateCache();
	
	// This copies the transform from all bones in the followed entity that have 
	// names that match our bones.
	void MergeMatchingBones( int boneMask );
	
	void MergeMatchingPoseParams( void );

	void CopyFromFollow( const BoneVector followPos[], const BoneQuaternion followQ[], int boneMask, BoneVector myPos[], BoneQuaternion myQ[] );
	void CopyToFollow( const BoneVector myPos[], const BoneQuaternion myQ[], int boneMask, BoneVector followPos[], BoneQuaternion followQ[] );
	bool IsCopied( );

	// Returns true if the specified bone is one that gets merged in MergeMatchingBones.
	int IsBoneMerged( int iBone ) const;

	// Gets the origin for the first merge bone on the parent.
	bool GetAimEntOrigin( Vector *pAbsOrigin, QAngle *pAbsAngles );
	bool GetRootBone( matrix3x4_t &rootBone );

	void ForceCacheClear( void ) { m_bForceCacheClear = true; UpdateCache(); }

	const unsigned short *GetRawIndexMapping( void ) { return &m_iRawIndexMapping[0]; }

protected:

	// This is the entity that we're keeping the cache updated for.
	CBaseAnimating *m_pOwner;

	// All the cache data is based off these. When they change, the cache data is regenerated.
	// These are either all valid pointers or all NULL.
	CBaseAnimating *m_pFollow;
	CStudioHdr		*m_pFollowHdr;
	const studiohdr_t *m_pFollowRenderHdr;
	CStudioHdr		*m_pOwnerHdr;
	const studiohdr_t *m_pOwnerRenderHdr;

	// keeps track if this entity is part of a reverse bonemerge
	int				m_nCopiedFramecount;

	// This is the mask we need to use to set up bones on the followed entity to do the bone merge
	int				m_nFollowBoneSetupMask;

	// Cache data.
	class CMergedBone
	{
	public:
		unsigned short m_iMyBone;		// index of MergeCache's owner's bone
		unsigned short m_iParentBone;	// index of m_pFollow's matching bone
	};

	// This is an array of pose param indices on the follower to pose param indices on the owner
	int				m_nOwnerToFollowPoseParamMapping[MAXSTUDIOPOSEPARAM];

	std::vector< CMergedBone > m_MergedBones;
	std::vector< bool > m_BoneMergeBits;	// One bit for each bone. The bit is set if the bone gets merged.

	unsigned short m_iRawIndexMapping[ MAXSTUDIOBONES ];

	bool m_bForceCacheClear;
};

#define RAGDOLL_VISUALIZE	0


class CRagdoll
{
public:
	CRagdoll();
	~CRagdoll() noexcept;

	DECLARE_SIMPLE_DATADESC();
	
	void Init( 
		CBaseEntity *ent, 
		CStudioHdr *pstudiohdr, 
		const Vector &forceVector, 
		int forceBone, 
		const matrix3x4_t *pDeltaBones0, 
		const matrix3x4_t *pDeltaBones1, 
		const matrix3x4_t *pCurrentBonePosition, 
		float boneDt,
		bool bFixedConstraints=false,
		bool bBleedOutOnSleep=true);

	void RagdollBone( CBaseEntity *ent, const mstudiobone_t *pbones, int boneCount, bool *boneSimulated, CBoneAccessor &pBoneToWorld );
	const Vector& GetRagdollOrigin( );
	void GetRagdollBounds( Vector &theMins, Vector &theMaxs );
	void	BuildRagdollBounds( CBaseEntity *ent );
	
	IPhysicsObject *GetElement( int elementNum );
	IPhysicsConstraintGroup *GetConstraintGroup() { return m_ragdoll.pGroup; }
	void DrawWireframe();
	void VPhysicsUpdate( IPhysicsObject *pPhysics );
	int RagdollBoneCount() const { return m_ragdoll.listCount; }
	bool TransformVectorToWorld( int iBoneIndex, const Vector *vTemp, Vector *vOut );
	
	void	SetInitialBonePosition( CStudioHdr *pstudiohdr, const CBoneAccessor &pDesiredBonePosition );

	bool IsValid() { return m_ragdoll.listCount > 0; }
	bool IsAsleep( void ) const { return m_allAsleep; }

	void ResetRagdollSleepAfterTime( void );
	float GetLastVPhysicsUpdateTime() const { return m_lastUpdate; }
	IPhysicsObject *RagdollPhysicsObject( int i ) { return m_ragdoll.list[ i ].pObject; }

public:

	void			CheckSettleStationaryRagdoll();
	void			PhysForceRagdollToSleep();
	void			CreateBloodPool();

private:

	ragdoll_t	m_ragdoll;
	Vector		m_mins, m_maxs;
	Vector		m_origin;
	float		m_lastUpdate;
	bool		m_allAsleep;
	Vector		m_vecLastOrigin;
	float		m_flLastOriginChangeTime;
	float		m_flAwakeTime;
	bool		m_doBleedOut;

#if RAGDOLL_VISUALIZE
	matrix3x4_t			m_savedBone1[MAXSTUDIOBONES];
	matrix3x4_t			m_savedBone2[MAXSTUDIOBONES];
	matrix3x4_t			m_savedBone3[MAXSTUDIOBONES];
#endif

public:
	
	ragdoll_t *GetRagdoll( void ){ return &m_ragdoll; }
};


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CRecipientFilter : public IRecipientFilter
{
public:
					CRecipientFilter();
					~CRecipientFilter() noexcept;

public:

	void			CopyFrom( const CRecipientFilter& src );

	void			Reset( void );

	void			MakeReliable( void );
		
	void			AddAllPlayers( void );
	void			AddRecipientsByPVS( const Vector& origin );
	void			AddRecipientsByPAS( const Vector& origin );
	void			AddRecipient( CBasePlayer *player );
	void			RemoveRecipient( CBasePlayer *player );
	void			AddRecipientsByTeam( CTeam *team );
	void			RemoveRecipientsByTeam( CTeam *team );

	void			UsePredictionRules( void );
	bool			IsUsingPredictionRules( void ) const;

	bool			IgnorePredictionCull( void ) const;
	void			SetIgnorePredictionCull( bool ignore );

	void			AddPlayersFromBitMask( CPlayerBitVec& playerbits );

	void			RemoveSplitScreenPlayers();
	void			ReplaceSplitScreenPlayersWithOwners();

	void			RemoveDuplicateRecipients();

private:

	// If using prediction rules, the filter itself suppresses local player
	bool				m_bUsingPredictionRules;
	// If ignoring prediction cull, then external systems can determine
	//  whether this is a special case where culling should not occur
	bool				m_bIgnorePredictionCull;
};

// CBaseEntity inlines
bool CBaseEntity::IsPlayerSimulated( void ) const
{
	return m_bIsPlayerSimulated;
}

Vector	CBaseEntity::Forward() const __restrict__  ///< get my forward (+x) vector
{
	const matrix3x4_t &mat = EntityToWorldTransform();
	return Vector( mat[0][0], mat[1][0], mat[2][0] );
}

Vector	CBaseEntity::Left() const __restrict__     ///< get my left    (+y) vector
{
	const matrix3x4_t &mat = EntityToWorldTransform();
	return Vector( mat[0][1], mat[1][1], mat[2][1] );
}

Vector	CBaseEntity::Up() const  __restrict__      ///< get my up      (+z) vector
{
	const matrix3x4_t &mat = EntityToWorldTransform();
	return Vector( mat[0][2], mat[1][2], mat[2][2] );
}

// ==========================================================================================
// Inline and template member definitions of this partition's classes (moved from the partitions that
// used to hold them: an inline definition must be reachable wherever the member is used).
// ==========================================================================================

[[gnu::always_inline]] inline void CAnimationLayer::SetPrevCycle( float flPrevCycle )
{
	m_flPrevCycle = flPrevCycle;
}

[[gnu::always_inline]] inline void CAnimationLayer::SetPlaybackRate( float flPlaybackRate )
{
	m_flPlaybackRate = flPlaybackRate;
}

[[gnu::always_inline]] inline void CAnimationLayer::SetWeightDeltaRate( float flDelta )
{
	m_flWeightDeltaRate = flDelta;
}

[[gnu::always_inline]] inline int	CAnimationLayer::GetSequence( ) const
{
	return m_nSequence;
}

[[gnu::always_inline]] inline float CAnimationLayer::GetCycle( ) const
{
	return m_flCycle;
}

[[gnu::always_inline]] inline float CAnimationLayer::GetPrevCycle( ) const
{
	return m_flPrevCycle;
}

[[gnu::always_inline]] inline float CAnimationLayer::GetPlaybackRate( ) const
{
	return m_flPlaybackRate;
}

[[gnu::always_inline]] inline float CAnimationLayer::GetWeight( ) const
{
	return m_flWeight;
}

[[gnu::always_inline]] inline float CAnimationLayer::GetWeightDeltaRate( ) const
{
	return m_flWeightDeltaRate;
}

[[gnu::always_inline]] inline int CAnimationLayer::GetOrder() const
{
	return m_nOrder;
}

[[gnu::always_inline]] inline int CAnimationLayer::GetInvalidatePhysicsBits() const
{
	return m_nInvalidatePhysicsBits;
}

[[gnu::always_inline]] inline int CBaseEntity::GetSplitUserPlayerPredictionSlot()
{
	contract_assert( m_bPredictable );
	return m_nSplitUserPlayerPredictionSlot;
}
