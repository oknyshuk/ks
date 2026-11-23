// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "cmodel.h"
#include "vphysics_interface.h"
#include "ihandleentity.h"
#include "ispatialpartition.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "baseentity.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "irecipientfilter.h"
#include "particles/particles.h"
#include "string_t.h"
#include "declare_class.h"
#include "vphysics/constraints.h"
#include "shareddefs.h"
// headers the original (pre-split) context of these declarations included
#include "dt_recv.h"
#include "predictable_entity.h"
#include "worldsize.h"
#include "basecombatweapon_shared.h"
#include "env_debughistory.h"
#include "eventlist.h"
#include "igameevents.h"
#include "ispsharedmemory.h"
#include "vcollide_parse.h"
#include "stringregistry.h"
#include "vphysics/vehicles.h"
#include "tier2/resourceprecacher.h"
#include "vscript/ivscript.h"
#include "trains.h"
#include "vscript_game.h"

// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "bone_setup.h"
#include "gamestringpool.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "BaseAnimatingOverlay.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "engine/IEngineTrace.h"
#include "baseplayer_shared.h"
#include "shattersurfacetypes.h"
#include "modelentities.h"
#include "cached_file_data.h"
#include "vote_controller.h"
#include "vphysics/object_hash.h"
#include "rope_shared.h"
#include "videocfg/videocfg.h"

module ks.server:ndebugoverlay_ents;

import ks.core.types;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.math.mathlib;
import ks.tier1.iconvar;
import ks.core.dbg;
import ks.core.platform;
import ks.tier1.strtools;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.core.vprof;
import ks.tier1.fmtstr;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :env;
import :flex;
import :functors;
import :game_system;
import :gamerules;
import :logic;
import :nav;
import :phys_objects;
import :physics;
import :player;
import :props;
import :reflect_fields;
import :shared_defs;
import :sharedvar;
import :sound;
import :tempent;
import :triggers;
import :vscript_glue;
import :weapon_info;

class CConstantForceController : public IMotionEvent
{
	DECLARE_SIMPLE_DATADESC();

public:
	void Init( IMotionEvent::simresult_e controlType ) 
	{ 
		m_controlType = controlType;
	}

	void SetConstantForce( const Vector &linear, const AngularImpulse &angular );
	void ScaleConstantForce( float scale );
	
	IMotionEvent::simresult_e Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular );
	IMotionEvent::simresult_e	m_controlType;
	Vector			m_linear;
	AngularImpulse	m_angular;
	Vector			m_linearSave;
	AngularImpulse	m_angularSave;
};

class CMotorController : public IMotionEvent
{
	DECLARE_SIMPLE_DATADESC();

public:
	IMotionEvent::simresult_e Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular );
	float		m_speed;
	float		m_maxTorque;
	[[= ks::reflect::Key{ .name = "axis" } ]] Vector		m_axis;
	[[= ks::reflect::Key{ .name = "inertiafactor" } ]] float		m_inertiaFactor;

	float		m_lastSpeed;
	float		m_lastAcceleration;
	float		m_lastForce;
	float		m_restistanceDamping;
};

void DrawConstraintObjectsAxes(CBaseEntity *pConstraintEntity, IPhysicsConstraint *pConstraint);

struct hl_constraint_info_t
{
	hl_constraint_info_t() 
	{ 
		pObjects[0] = pObjects[1] = nullptr;
		pGroup = nullptr;
		anchorPosition[0].Init();
		anchorPosition[1].Init();
		swapped = false; 
		massScale[0] = massScale[1] = 1.0f;
	}
	Vector			anchorPosition[2];
	IPhysicsObject	*pObjects[2];
	IPhysicsConstraintGroup *pGroup;
	float			massScale[2];
	bool			swapped;
};

inline constexpr auto SF_CONSTRAINT_ASSUME_WORLD_GEOMETRY = 0x0008;

inline constexpr auto SF_CONSTRAINT_DISABLE_COLLISION = 0x0001;

inline constexpr auto SF_CONSTRAINT_NO_CONNECT_UNTIL_ACTIVATED = 0x0010; // Will only check the two attached entities at activation

inline constexpr auto SF_CONSTRAINT_START_INACTIVE = 0x0004;

struct constraint_anchor_t
{
	Vector		localOrigin;
	EHANDLE		hEntity;
	int			parentAttachment;
	string_t	name;
	float		massScale;
};

class CAnchorList : public CAutoGameSystem
{
public:
	CAnchorList( char const *name );
	void LevelShutdownPostEntity_Impl() 
	{
		m_list.clear(); m_list.shrink_to_fit();
	}

	void AddToList( CBaseEntity *pEntity, float massScale )
	{
		int index = std::ssize( m_list ); m_list.emplace_back();
		constraint_anchor_t *pAnchor = &m_list[index];

		pAnchor->hEntity = pEntity->GetParent();
		pAnchor->parentAttachment = pEntity->GetParentAttachment();
		pAnchor->name = pEntity->GetEntityName();
		pAnchor->localOrigin = pEntity->GetLocalOrigin();
		pAnchor->massScale = massScale;
	}

	constraint_anchor_t *Find( string_t name )
	{
		for ( int i = std::ssize( m_list )-1; i >=0; i-- )
		{
			if ( FStrEq( STRING(m_list[i].name), STRING(name) ) )
			{
				return &m_list[i];
			}
		}
		return nullptr;
	}

private:
	std::vector< constraint_anchor_t >	m_list;
};

extern CAnchorList g_AnchorList;

// The entity classes of ndebugoverlay.cpp (their members are defined there), visible to :entity_kinds.

class CPathCorner : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPathCorner > m_kindStamp{ this };
public:
	~CPathCorner();
private:
	DECLARE_CLASS( CPathCorner, CPointEntity );
public:

	void	Spawn_Impl( );
	float	GetDelay_Impl( void ) { return m_flWait; }
	int		DrawDebugTextOverlays_Impl(void);
	void	DrawDebugGeometryOverlays_Impl(void);

	// Input handlers	
	[[= ks::reflect::Input{ .name = "SetNextPathCorner", .type = FIELD_STRING } ]] void InputSetNextPathCorner( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "InPass", .type = FIELD_VOID } ]] void InputInPass( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:
	[[= ks::reflect::Key{ .name = "wait" } ]] float			m_flWait;
	[[= ks::reflect::Key{ .name = "OnPass" } ]] COutputEvent	m_OnPass;
};

class CPathCornerCrash : public CPathCorner
{
	[[no_unique_address]] ks::kind_stamp< CPathCornerCrash > m_kindStamp{ this };
public:
	~CPathCornerCrash();
private:
	DECLARE_CLASS( CPathCornerCrash, CPathCorner );
};

class CPhysForce : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPhysForce > m_kindStamp{ this };
public:
	DECLARE_CLASS( CPhysForce, CPointEntity );

	CPhysForce();
	~CPhysForce();

	DECLARE_DATADESC();

	void OnRestore_Impl( );
	void Spawn_Impl( void );
	void Activate_Impl( void );

	void ForceOn( void );
	void ForceOff( void );
	void ActivateForce( void );
	void SetAttachedObject( EHANDLE hObject ) { m_attachedObject = hObject; }

	// Input handlers
	[[= ks::reflect::Input{ .name = "Activate", .type = FIELD_VOID } ]] void InputActivate( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Deactivate", .type = FIELD_VOID } ]] void InputDeactivate( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "scale", .type = FIELD_FLOAT } ]] void InputForceScale( inputdata_t &inputdata );

	void SaveForce( void );
	void ScaleForce( float scale );

	// MUST IMPLEMENT THIS IN DERIVED CLASS (as SetupForces_Impl; this runs the one of the entity's class)
	void SetupForces( IPhysicsObject *pPhys, Vector &linear, AngularImpulse &angular );
	void SetupForces_Impl( IPhysicsObject *pPhys, Vector &linear, AngularImpulse &angular ) = delete;

	// optional
	void OnActivate( void );
	void OnActivate_Impl( void ) {}

protected:	
	IPhysicsMotionController	*m_pController;

	[[= ks::reflect::Key{ .name = "attach1" } ]] string_t		m_nameAttach;
	[[= ks::reflect::Key{ .name = "force" } ]] float			m_force;
	[[= ks::reflect::Key{ .name = "forcetime" } ]] float			m_forceTime;
	EHANDLE			m_attachedObject;
	bool			m_wasRestored;

	CConstantForceController m_integrator;
};

class CPhysThruster : public CPhysForce
{
	[[no_unique_address]] ks::kind_stamp< CPhysThruster > m_kindStamp{ this };
public:
	~CPhysThruster();
private:
	DECLARE_CLASS( CPhysThruster, CPhysForce );
public:

	void OnActivate_Impl( void );
	void SetupForces_Impl( IPhysicsObject *pPhys, Vector &linear, AngularImpulse &angular );

private:
	friend CBaseEntity *CreatePhysThruster( const Vector &vecOrigin, const QAngle &vecAngles, CBaseEntity *pOwner, float flForce, float flForcetime, bool bActive, int nFlags );
	
	Vector			m_localOrigin;
};

class CPhysTorque : public CPhysForce
{
	[[no_unique_address]] ks::kind_stamp< CPhysTorque > m_kindStamp{ this };
public:
	~CPhysTorque();
private:
	DECLARE_CLASS( CPhysTorque, CPhysForce );
public:
	DECLARE_DATADESC();
	void Spawn_Impl( void );
	void SetupForces_Impl( IPhysicsObject *pPhys, Vector &linear, AngularImpulse &angular );
private:	
	[[= ks::reflect::Key{ .name = "axis" } ]] Vector m_axis;
};

class CPhysMotor : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CPhysMotor > m_kindStamp{ this };
	DECLARE_CLASS( CPhysMotor, CLogicalEntity );
public:
	~CPhysMotor();
	DECLARE_DATADESC();
	void Spawn_Impl( void );
	void Activate_Impl( void );
	void Think_Impl( void );

	void TurnOn( void );
	void TargetSpeedChanged( void );
	void OnRestore_Impl();

	[[= ks::reflect::Input{ .name = "SetSpeed", .type = FIELD_FLOAT } ]] void InputSetTargetSpeed( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	void CalculateAcceleration();

	[[= ks::reflect::Key{ .name = "attach1" } ]] string_t	m_nameAttach;
	EHANDLE		m_attachedObject;
	[[= ks::reflect::Key{ .name = "spinup" } ]] float		m_spinUp;
	[[= ks::reflect::Key{ .name = "addangaccel" } ]] float		m_additionalAcceleration;
	float		m_angularAcceleration;
	float		m_lastTime;
	// FIXME: can we remove m_flSpeed from CBaseEntity?
	//float m_flSpeed;

	IPhysicsConstraint	*m_pHinge;
	IPhysicsMotionController *m_pController;
	CMotorController m_motor;
};

class CKeepUpright : public CPointEntity, public IMotionEvent
{
	[[no_unique_address]] ks::kind_stamp< CKeepUpright > m_kindStamp{ this };
	DECLARE_CLASS( CKeepUpright, CPointEntity );
public:
	DECLARE_DATADESC();

	CKeepUpright();
	~CKeepUpright();
	void Spawn_Impl();
	void Activate_Impl();

	// IMotionEvent
	simresult_e Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular );

	// Inputs
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata )
	{
		m_bActive = true;
	}
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata )
	{
		m_bActive = false;
	}

	[[= ks::reflect::Input{ .name = "SetAngularLimit", .type = FIELD_FLOAT } ]] void InputSetAngularLimit( inputdata_t &inputdata )
	{
		m_angularLimit = inputdata.value.Float();
	}

private:	
	friend CBaseEntity *CreateKeepUpright( const Vector &vecOrigin, const QAngle &vecAngles, CBaseEntity *pOwner, float flAngularLimit, bool bActive );

	Vector						m_worldGoalAxis;
	Vector						m_localTestAxis;
	IPhysicsMotionController	*m_pController;
	[[= ks::reflect::Key{ .name = "attach1" } ]] string_t					m_nameAttach;
	EHANDLE						m_attachedObject;
	[[= ks::reflect::Key{ .name = "angularlimit" } ]] float						m_angularLimit;
	bool						m_bActive;
	bool						m_bDampAllRotation;
};

class CConstraintAnchor : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CConstraintAnchor > m_kindStamp{ this };
public:
	~CConstraintAnchor();
private:
	DECLARE_CLASS( CConstraintAnchor, CPointEntity );
public:
	CConstraintAnchor()
	{
		m_massScale = 1.0f;
	}
	void Spawn_Impl( void )
	{
		if ( GetParent() )
		{
			g_AnchorList.AddToList( this, m_massScale );
			UTIL_Remove( this );
		}
	}
	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "massScale" } ]] float m_massScale;
};

class CPhysConstraintSystem : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CPhysConstraintSystem > m_kindStamp{ this };
	DECLARE_CLASS( CPhysConstraintSystem, CLogicalEntity );
public:

	void Spawn_Impl();
	~CPhysConstraintSystem();
	IPhysicsConstraintGroup *GetVPhysicsGroup() { return m_pMachine; }

	DECLARE_DATADESC();
private:
	IPhysicsConstraintGroup *m_pMachine;
	[[= ks::reflect::Key{ .name = "additionaliterations" } ]] int						m_additionalIterations;
};

class CPhysConstraint : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CPhysConstraint > m_kindStamp{ this };
	DECLARE_CLASS( CPhysConstraint, CLogicalEntity );
public:

	CPhysConstraint();
	~CPhysConstraint();

	DECLARE_DATADESC();

	void Spawn_Impl( void );
	void Precache_Impl( void );
	void Activate_Impl( void );

	void ClearStaticFlag( IPhysicsObject *pObj )
	{
		if ( !pObj )
			return;
		PhysClearGameFlags( pObj, FVPHYSICS_CONSTRAINT_STATIC );
	}

	void Deactivate(  );
	void Deactivate_Impl() {
		if ( !m_pConstraint )
			return;
		m_pConstraint->Deactivate();
		ClearStaticFlag( m_pConstraint->GetReferenceObject() );
		ClearStaticFlag( m_pConstraint->GetAttachedObject() );
		if ( m_spawnflags & SF_CONSTRAINT_DISABLE_COLLISION )
		{
			// constraint may be getting deactivated because an object got deleted, so check them here.
			IPhysicsObject *pRef = m_pConstraint->GetReferenceObject();
			IPhysicsObject *pAtt = m_pConstraint->GetAttachedObject();
			if ( pRef && pAtt )
			{
				PhysEnableEntityCollisions( pRef, pAtt );
			}
		}
	}

	void OnBreak( void )
	{
		Deactivate();
		if ( m_breakSound != NULL_STRING )
		{
			CBroadcastRecipientFilter filter;

			Vector origin = GetAbsOrigin();
			Vector refPos = origin, attachPos = origin;

			IPhysicsObject *pRef = m_pConstraint->GetReferenceObject();
			if ( pRef && (pRef != g_PhysWorldObject) )
			{
				pRef->GetPosition( &refPos, nullptr );
				attachPos = refPos;
			}
			IPhysicsObject *pAttach = m_pConstraint->GetAttachedObject();
			if ( pAttach && (pAttach != g_PhysWorldObject) )
			{
				pAttach->GetPosition( &attachPos, nullptr );
				if ( !pRef || (pRef == g_PhysWorldObject) )
				{
					refPos = attachPos;
				}
			}
			
			VectorAdd( refPos, attachPos, origin );
			origin *= 0.5f;

			EmitSound_t ep;
			ep.m_nChannel = CHAN_STATIC;
			ep.m_pSoundName = STRING(m_breakSound);
			ep.m_flVolume = VOL_NORM;
			ep.m_SoundLevel = ATTN_TO_SNDLVL( ATTN_STATIC );
			ep.m_pOrigin = &origin;

			EmitSound( filter, entindex(), ep );
		}
		m_OnBreak.FireOutput( this, this );
		// queue this up to be deleted at the end of physics 
		// The Deactivate() call should make sure we don't get more of these callbacks.
		PhysCallbackRemove( this->NetworkProp() );
	}

	[[= ks::reflect::Input{ .name = "Break", .type = FIELD_VOID } ]]
	void InputBreak( inputdata_t &inputdata )
	{
		if ( m_pConstraint ) 
			m_pConstraint->Deactivate();
		
		OnBreak();
	}

	[[= ks::reflect::Input{ .name = "ConstraintBroken", .type = FIELD_VOID } ]]
	void InputOnBreak( inputdata_t &inputdata )
	{
		OnBreak();
	}

	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]]
	void InputTurnOn( inputdata_t &inputdata )
	{
		if ( HasSpawnFlags( SF_CONSTRAINT_NO_CONNECT_UNTIL_ACTIVATED ) )
		{
			ActivateConstraint();
		}

		if ( !m_pConstraint || !m_pConstraint->GetReferenceObject() || !m_pConstraint->GetAttachedObject() )
			return;

		m_pConstraint->Activate();
		m_pConstraint->GetReferenceObject()->Wake();
		m_pConstraint->GetAttachedObject()->Wake();
	}

	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]]
	void InputTurnOff( inputdata_t &inputdata )
	{
		Deactivate();
	}

	int DrawDebugTextOverlays_Impl()
	{
		int pos = BaseClass::DrawDebugTextOverlays_Impl();
		if ( m_pConstraint && (m_debugOverlays & OVERLAY_TEXT_BIT) )
		{
			constraint_breakableparams_t params;
			V_memset(&params,0,sizeof(params));
			m_pConstraint->GetConstraintParams( &params );
			
			if ( (params.bodyMassScale[0] != 1.0f && params.bodyMassScale[0] != 0.0f) || (params.bodyMassScale[1] != 1.0f && params.bodyMassScale[1] != 0.0f) )
			{
				CFmtStr str("mass ratio %.4f:%.4f\n", params.bodyMassScale[0], params.bodyMassScale[1] );
				NDebugOverlay::EntityTextAtPosition( GetAbsOrigin(), pos, str.Access(), 0, 255, 255, 0, 255 );
			}
			pos++;
		}
		return pos;
	}

	void DrawDebugGeometryOverlays_Impl()
	{
		if ( m_debugOverlays & (OVERLAY_BBOX_BIT|OVERLAY_PIVOT_BIT|OVERLAY_ABSBOX_BIT) )
		{
			DrawConstraintObjectsAxes(this, m_pConstraint);
		}
		BaseClass::DrawDebugGeometryOverlays_Impl();
	}

	void GetBreakParams( constraint_breakableparams_t &params, const hl_constraint_info_t &info )
	{
		params.Defaults();
		params.forceLimit = lbs2kg(m_forceLimit);
		params.torqueLimit = lbs2kg(m_torqueLimit);
		params.isActive = HasSpawnFlags( SF_CONSTRAINT_START_INACTIVE ) ? false : true;
		params.bodyMassScale[0] = info.massScale[0];
		params.bodyMassScale[1] = info.massScale[1];
	}

	// the notify system calls this on the constrained entities - used to detect & follow teleports
	void NotifySystemEvent_Impl( CBaseEntity *pNotify, notify_system_event_t eventType, const notify_system_event_params_t &params );
	
	// gets called at setup time on first init and restore
	void OnConstraintSetup( hl_constraint_info_t &info );
	void OnConstraintSetup_Impl( hl_constraint_info_t &info ); 

	// return the internal constraint object (used by sound gadgets)
	inline IPhysicsConstraint *GetPhysConstraint() { return m_pConstraint; }

protected:	
	void GetConstraintObjects( hl_constraint_info_t &info );
	void SetupTeleportationHandling( hl_constraint_info_t &info );
	bool ActivateConstraint( void );
	public:
	// implemented by the derived classes (as CreateConstraint_Impl); this runs the one of the entity's class
	IPhysicsConstraint * CreateConstraint( IPhysicsConstraintGroup *pGroup, const hl_constraint_info_t &info );
	IPhysicsConstraint * CreateConstraint_Impl( IPhysicsConstraintGroup *pGroup, const hl_constraint_info_t &info ) = delete;
protected:

	IPhysicsConstraint	*m_pConstraint;

	// These are "template" values used to construct the hinge
	[[= ks::reflect::Key{ .name = "attach1" } ]] string_t		m_nameAttach1;
	[[= ks::reflect::Key{ .name = "attach2" } ]] string_t		m_nameAttach2;
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "breaksound" } ]] string_t		m_breakSound;
	[[= ks::reflect::Key{ .name = "constraintsystem" } ]] string_t		m_nameSystem;
	[[= ks::reflect::Key{ .name = "forcelimit" } ]] float			m_forceLimit;
	[[= ks::reflect::Key{ .name = "torquelimit" } ]] float			m_torqueLimit;
	unsigned int	m_teleportTick;
	[[= ks::reflect::Key{ .name = "teleportfollowdistance" } ]] float			m_minTeleportDistance;

	[[= ks::reflect::Key{ .name = "OnBreak" } ]] COutputEvent	m_OnBreak;
};

class ConstraintSoundInfo
{
public:
	// no ctor.
	// dtor
	~ConstraintSoundInfo();

	/// Call from the constraint's Activate()
	void OnActivate( CPhysConstraint *pOuter );

	/// Constraint should have a think function that calls this. It should pass in relative velocity
	/// between child and parent. (This need not be linear velocity; it may be angular.)
	void OnThink( CPhysConstraint *pOuter, const Vector &relativeVelocity );

	/// This is how often the think function should be run:
	inline float getThinkRate() const { return 0.09f; }

	/// Call this before the first call to OnThink()
	void StartThinking( CPhysConstraint *pOuter, const Vector &relativeVelocity, const Vector &forwardVector );

	/// Call this if you intend to stop calling OnThink():
	void StopThinking( CPhysConstraint *pOuter );

	/// Call from owner's Precache().
	void OnPrecache( CPhysConstraint *pOuter );

	VelocitySampler m_vSampler;
	SimpleConstraintSoundProfile m_soundProfile;

	Vector m_forwardAxis; ///< velocity in this direction is forward. The opposite direction is backward.

	string_t m_iszTravelSoundFwd,m_iszTravelSoundBack;			// Path/filename of WAV file to play.
	CSoundPatch		*m_pTravelSound;
	bool			m_bPlayTravelSound;

	string_t m_iszReversalSounds[SimpleConstraintSoundProfile::kREVERSAL_SOUND_ARRAY_SIZE];			// Path/filename of WAV files to play -- one per entry in threshold.
	// CSoundPatch		*m_pReversalSound;
	bool			m_bPlayReversalSound;

protected:
	/// Maintain consistency of internal datastructures on start
	void ValidateInternals( CPhysConstraint *pOuter );

	/// Stop playing any active sounds.
	void DeleteAllSounds();
};

class CPhysHinge : public CPhysConstraint, public IVPhysicsWatcher
{
	[[no_unique_address]] ks::kind_stamp< CPhysHinge > m_kindStamp{ this };
public:
	~CPhysHinge();
private:
	[[= ks::reflect::KeyFrom<"m_hinge.worldAxisDirection", ks::reflect::Key{ .name = "hingeaxis" } >{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPhysHinge, CPhysConstraint );

public:
	void Spawn_Impl( void );
	IPhysicsConstraint *CreateConstraint_Impl( IPhysicsConstraintGroup *pGroup, const hl_constraint_info_t &info )
	{
		if ( m_hinge.worldAxisDirection == vec3_origin )
		{
			DevMsg("ERROR: Hinge with bad data!!!\n" );
			return nullptr;
		}
		GetBreakParams( m_hinge.constraint, info );
		m_hinge.constraint.strength = 1.0;
		// BUGBUG: These numbers are very hard to edit
		// Scale by 1000 to make things easier
		// CONSIDER: Unify the units of torque around something other 
		// than HL units (kg * in^2 / s ^2)
		m_hinge.hingeAxis.SetAxisFriction( 0, 0, m_hingeFriction * 1000 );

		int hingeAxis = 0;
		if ( IsWorldHinge( info, &hingeAxis ) )
		{
			info.pObjects[1]->BecomeHinged( hingeAxis );
		}
		else
		{
			RemoveSpawnFlags( SF_CONSTRAINT_ASSUME_WORLD_GEOMETRY );
		}

		return physenv->CreateHingeConstraint( info.pObjects[0], info.pObjects[1], pGroup, m_hinge );
	}

	void DrawDebugGeometryOverlays_Impl()
	{
		if ( m_debugOverlays & (OVERLAY_BBOX_BIT|OVERLAY_PIVOT_BIT|OVERLAY_ABSBOX_BIT) )
		{
			NDebugOverlay::Line(m_hinge.worldPosition, m_hinge.worldPosition + 48 * m_hinge.worldAxisDirection, 0, 255, 0, false, 0 );
		}
		BaseClass::DrawDebugGeometryOverlays_Impl();
	}

	[[= ks::reflect::Input{ .name = "SetAngularVelocity", .type = FIELD_FLOAT } ]]
	void InputSetVelocity( inputdata_t &inputdata )
	{
		if ( !m_pConstraint || !m_pConstraint->GetReferenceObject() || !m_pConstraint->GetAttachedObject() )
			return;
	
		float speed = inputdata.value.Float();
		float massLoad = 1;
		int numMasses = 0;
		if ( m_pConstraint->GetReferenceObject()->IsMoveable() )
		{
			massLoad = m_pConstraint->GetReferenceObject()->GetInertia().Length();
			numMasses++;
			m_pConstraint->GetReferenceObject()->Wake();
		}
		if ( m_pConstraint->GetAttachedObject()->IsMoveable() )
		{
			massLoad += m_pConstraint->GetAttachedObject()->GetInertia().Length();
			numMasses++;
			m_pConstraint->GetAttachedObject()->Wake();
		}
		if ( numMasses > 0 )
		{
			massLoad /= (float)numMasses;
		}
		
		float loadscale = m_systemLoadScale != 0 ? m_systemLoadScale : 1;
		m_pConstraint->SetAngularMotor( speed, speed * loadscale * massLoad * loadscale * (1.0/TICK_INTERVAL) );
	}

	[[= ks::reflect::Input{ .name = "SetHingeFriction", .type = FIELD_FLOAT } ]]
	void InputSetHingeFriction( inputdata_t &inputdata )
	{
		m_hingeFriction = inputdata.value.Float();
		Msg("Setting hinge friction to %f\n", m_hingeFriction );
		m_hinge.hingeAxis.SetAxisFriction( 0, 0, m_hingeFriction * 1000 );
	}

	void Deactivate_Impl()
	{
		if ( HasSpawnFlags( SF_CONSTRAINT_ASSUME_WORLD_GEOMETRY ) )
		{
			if ( m_pConstraint && m_pConstraint->GetAttachedObject() )
			{
				// NOTE: RemoveHinged() is always safe
				m_pConstraint->GetAttachedObject()->RemoveHinged();
			}
		}

		BaseClass::Deactivate_Impl();
	}
	
	void NotifyVPhysicsStateChanged_Impl( IPhysicsObject *pPhysics, CBaseEntity *pEntity, bool bAwake )
	{
#if HINGE_NOTIFY
		contract_assert( m_pConstraint );
		if (!m_pConstraint) 
			return;

		// if something woke up, start thinking. If everything is asleep, stop thinking.
		if ( bAwake )
		{
			// Did something wake up when I was not thinking?
			if ( GetNextThink() == TICK_NEVER_THINK )
			{
				m_soundInfo.StartThinking(this, 
					VelocitySampler::GetRelativeAngularVelocity(m_pConstraint->GetAttachedObject(), m_pConstraint->GetReferenceObject()) ,
					m_hinge.worldAxisDirection
					);

				SetThink(&CPhysHinge::SoundThink);
				SetNextThink(gpGlobals->curtime + m_soundInfo.getThinkRate());
			}
		}
		else
		{
			// Is everything asleep? If so, stop thinking.
			if ( GetNextThink() != TICK_NEVER_THINK				&&
				m_pConstraint->GetAttachedObject()->IsAsleep() &&
				m_pConstraint->GetReferenceObject()->IsAsleep() )
			{
				m_soundInfo.StopThinking(this);
				SetNextThink(TICK_NEVER_THINK);
			}
		}
#endif
	}

#if HINGE_NOTIFY
	void OnConstraintSetup_Impl( hl_constraint_info_t &info )
	{
		CBaseEntity *pEntity0 = info.pObjects[0] ? static_cast<CBaseEntity *>(info.pObjects[0]->GetGameData()) : nullptr;
		if ( pEntity0 && !info.pObjects[0]->IsStatic()  )
		{
			WatchVPhysicsStateChanges( this, pEntity0 );
		}
		CBaseEntity *pEntity1 = info.pObjects[1] ? static_cast<CBaseEntity *>(info.pObjects[1]->GetGameData()) : nullptr;
		if ( pEntity1 && !info.pObjects[1]->IsStatic()  )
		{
			WatchVPhysicsStateChanges( this, pEntity1 );
		}
		BaseClass::OnConstraintSetup_Impl(info);
	}

	void SoundThink( void );
	// void Spawn( void );
	void Activate( void );
	void Precache( void );
#endif

	DECLARE_DATADESC();

#if HINGE_NOTIFY
protected:
	ConstraintSoundInfo m_soundInfo;
#endif

private:
	constraint_hingeparams_t m_hinge;
	[[= ks::reflect::Key{ .name = "hingefriction" } ]] float m_hingeFriction;
	[[= ks::reflect::Key{ .name = "systemloadscale" } ]] float	m_systemLoadScale;
	bool IsWorldHinge( const hl_constraint_info_t &info, int *pAxisOut );
};

class CPhysBallSocket : public CPhysConstraint
{
	[[no_unique_address]] ks::kind_stamp< CPhysBallSocket > m_kindStamp{ this };
public:
	~CPhysBallSocket();
private:
public:
	DECLARE_CLASS( CPhysBallSocket, CPhysConstraint );

	IPhysicsConstraint *CreateConstraint_Impl( IPhysicsConstraintGroup *pGroup, const hl_constraint_info_t &info )
	{
		constraint_ballsocketparams_t ballsocket;
	
		ballsocket.Defaults();
		
		for ( int i = 0; i < 2; i++ )
		{
			info.pObjects[i]->WorldToLocal( &ballsocket.constraintPosition[i], GetAbsOrigin() );
		}
		GetBreakParams( ballsocket.constraint, info );
		ballsocket.constraint.torqueLimit = 0;

		return physenv->CreateBallsocketConstraint( info.pObjects[0], info.pObjects[1], pGroup, ballsocket );
	}
};

class CPhysSlideConstraint : public CPhysConstraint, public IVPhysicsWatcher
{
	[[no_unique_address]] ks::kind_stamp< CPhysSlideConstraint > m_kindStamp{ this };
public:
	~CPhysSlideConstraint();
private:
public:
	DECLARE_CLASS( CPhysSlideConstraint, CPhysConstraint );

	DECLARE_DATADESC();
	IPhysicsConstraint *CreateConstraint_Impl( IPhysicsConstraintGroup *pGroup, const hl_constraint_info_t &info );
	[[= ks::reflect::Input{ .name = "SetVelocity", .type = FIELD_FLOAT } ]]
	void InputSetVelocity( inputdata_t &inputdata )
	{
		if ( !m_pConstraint || !m_pConstraint->GetReferenceObject() || !m_pConstraint->GetAttachedObject() )
			return;

		float speed = inputdata.value.Float();
		float massLoad = 1;
		int numMasses = 0;
		if ( m_pConstraint->GetReferenceObject()->IsMoveable() )
		{
			massLoad = m_pConstraint->GetReferenceObject()->GetMass();
			numMasses++;
			m_pConstraint->GetReferenceObject()->Wake();
		}
		if ( m_pConstraint->GetAttachedObject()->IsMoveable() )
		{
			massLoad += m_pConstraint->GetAttachedObject()->GetMass();
			numMasses++;
			m_pConstraint->GetAttachedObject()->Wake();
		}
		if ( numMasses > 0 )
		{
			massLoad /= (float)numMasses;
		}
		float loadscale = m_systemLoadScale != 0 ? m_systemLoadScale : 1;
		m_pConstraint->SetLinearMotor( speed, speed * loadscale * massLoad * (1.0/TICK_INTERVAL) );
	}

	void DrawDebugGeometryOverlays_Impl()
	{
		if ( m_debugOverlays & (OVERLAY_BBOX_BIT|OVERLAY_PIVOT_BIT|OVERLAY_ABSBOX_BIT) )
		{
			NDebugOverlay::Box( GetAbsOrigin(), -Vector(8,8,8), Vector(8,8,8), 0, 255, 0, 0, 0 );
			NDebugOverlay::Box( m_axisEnd, -Vector(4,4,4), Vector(4,4,4), 0, 0, 255, 0, 0 );
			NDebugOverlay::Line( GetAbsOrigin(), m_axisEnd, 255, 255, 0, false, 0 );
		}
		BaseClass::DrawDebugGeometryOverlays_Impl();
	}

	void NotifyVPhysicsStateChanged_Impl( IPhysicsObject *pPhysics, CBaseEntity *pEntity, bool bAwake )
	{
#if HINGE_NOTIFY
		contract_assert( m_pConstraint );
		if (!m_pConstraint) 
			return;

		// if something woke up, start thinking. If everything is asleep, stop thinking.
		if ( bAwake )
		{
			// Did something wake up when I was not thinking?
			if ( GetNextThink() == TICK_NEVER_THINK )
			{
				Vector axisDirection = m_axisEnd - GetAbsOrigin();
				VectorNormalize( axisDirection );
				UTIL_SnapDirectionToAxis( axisDirection );

				m_soundInfo.StartThinking(this, 
					VelocitySampler::GetRelativeVelocity(m_pConstraint->GetAttachedObject(), m_pConstraint->GetReferenceObject()),
					axisDirection
					);
				SetThink(&CPhysSlideConstraint::SoundThink);
				SetNextThink(gpGlobals->curtime + m_soundInfo.getThinkRate());
			}
		}
		else
		{
			// Is everything asleep? If so, stop thinking.
			if ( GetNextThink() != TICK_NEVER_THINK				&&
				 m_pConstraint->GetAttachedObject()->IsAsleep() &&
				 m_pConstraint->GetReferenceObject()->IsAsleep() )
			{
				m_soundInfo.StopThinking(this);
				SetNextThink(TICK_NEVER_THINK);
			}
		}
#endif
	}

#if HINGE_NOTIFY
	void OnConstraintSetup_Impl( hl_constraint_info_t &info )
	{
		CBaseEntity *pEntity0 = info.pObjects[0] ? static_cast<CBaseEntity *>(info.pObjects[0]->GetGameData()) : nullptr;
		if ( pEntity0 && !info.pObjects[0]->IsStatic()  )
		{
			WatchVPhysicsStateChanges( this, pEntity0 );
		}
		CBaseEntity *pEntity1 = info.pObjects[1] ? static_cast<CBaseEntity *>(info.pObjects[1]->GetGameData()) : nullptr;
		if ( pEntity1 && !info.pObjects[1]->IsStatic()  )
		{
			WatchVPhysicsStateChanges( this, pEntity1 );
		}
		BaseClass::OnConstraintSetup_Impl(info);
	}

	void SoundThink( void );
	// void Spawn( void );
	void Activate( void );
	void Precache( void );
#endif

	[[= ks::reflect::As{ FIELD_POSITION_VECTOR } ]] [[= ks::reflect::Key{ .name = "slideaxis" } ]] Vector	m_axisEnd;
	[[= ks::reflect::Key{ .name = "slidefriction" } ]] float	m_slideFriction;
	[[= ks::reflect::Key{ .name = "systemloadscale" } ]] float	m_systemLoadScale;

#if HINGE_NOTIFY
protected:
	ConstraintSoundInfo m_soundInfo;
#endif
};

class CPhysFixed : public CPhysConstraint
{
	[[no_unique_address]] ks::kind_stamp< CPhysFixed > m_kindStamp{ this };
public:
	~CPhysFixed();
private:
	DECLARE_CLASS( CPhysFixed, CPhysConstraint );
public:
	IPhysicsConstraint *CreateConstraint_Impl( IPhysicsConstraintGroup *pGroup, const hl_constraint_info_t &info );
	
	// just for debugging - move to the position of the reference entity
	void MoveToRefPosition()
	{
		if ( m_pConstraint )
		{
			matrix3x4_t xformRef;
			m_pConstraint->GetConstraintTransform( &xformRef, nullptr );
			IPhysicsObject *pObj = m_pConstraint->GetReferenceObject();
			if ( pObj && pObj->IsMoveable() )
			{
				Vector pos, posWorld;
				MatrixPosition( xformRef, pos );
				pObj->LocalToWorld(&posWorld, pos);
				SetAbsOrigin(posWorld);
			}
		}
	}
	int DrawDebugTextOverlays_Impl()
	{
		if ( m_debugOverlays & OVERLAY_TEXT_BIT )
		{
			MoveToRefPosition();
		}
		return BaseClass::DrawDebugTextOverlays_Impl();
	}
	void DrawDebugGeometryOverlays_Impl()
	{
		if ( m_debugOverlays & (OVERLAY_BBOX_BIT|OVERLAY_PIVOT_BIT|OVERLAY_ABSBOX_BIT) )
		{
			MoveToRefPosition();
		}
		BaseClass::DrawDebugGeometryOverlays_Impl();
	}
};

class CPhysPulley : public CPhysConstraint
{
	[[no_unique_address]] ks::kind_stamp< CPhysPulley > m_kindStamp{ this };
public:
	~CPhysPulley();
private:
	DECLARE_CLASS( CPhysPulley, CPhysConstraint );
public:
	DECLARE_DATADESC();

	void DrawDebugGeometryOverlays_Impl()
	{
		if ( m_debugOverlays & (OVERLAY_BBOX_BIT|OVERLAY_PIVOT_BIT|OVERLAY_ABSBOX_BIT) )
		{
			Vector origin = GetAbsOrigin();
			Vector refPos = origin, attachPos = origin;
			IPhysicsObject *pRef = m_pConstraint->GetReferenceObject();
			if ( pRef )
			{
				matrix3x4_t matrix;
				pRef->GetPositionMatrix( &matrix );
				VectorTransform( m_offset[0], matrix, refPos );
			}
			IPhysicsObject *pAttach = m_pConstraint->GetAttachedObject();
			if ( pAttach )
			{
				matrix3x4_t matrix;
				pAttach->GetPositionMatrix( &matrix );
				VectorTransform( m_offset[1], matrix, attachPos );
			}
			NDebugOverlay::Line( refPos, origin, 0, 255, 0, false, 0 );
			NDebugOverlay::Line( origin, m_position2, 128, 128, 128, false, 0 );
			NDebugOverlay::Line( m_position2, attachPos, 0, 255, 0, false, 0 );
			NDebugOverlay::Box( origin, -Vector(8,8,8), Vector(8,8,8), 128, 255, 128, 32, 0 );
			NDebugOverlay::Box( m_position2, -Vector(8,8,8), Vector(8,8,8), 255, 128, 128, 32, 0 );
		}
		BaseClass::DrawDebugGeometryOverlays_Impl();
	}

	IPhysicsConstraint *CreateConstraint_Impl( IPhysicsConstraintGroup *pGroup, const hl_constraint_info_t &info );

private:
	[[= ks::reflect::As{ FIELD_POSITION_VECTOR } ]] [[= ks::reflect::Key{ .name = "position2" } ]] Vector		m_position2;
	Vector		m_offset[2];
	[[= ks::reflect::Key{ .name = "addlength" } ]] float		m_addLength;
	[[= ks::reflect::Key{ .name = "gearratio" } ]] float		m_gearRatio;
};

class CPhysLength : public CPhysConstraint
{
	[[no_unique_address]] ks::kind_stamp< CPhysLength > m_kindStamp{ this };
public:
	~CPhysLength();
private:
	DECLARE_CLASS( CPhysLength, CPhysConstraint );
public:
	DECLARE_DATADESC();

	void DrawDebugGeometryOverlays_Impl()
	{
		if ( m_debugOverlays & (OVERLAY_BBOX_BIT|OVERLAY_PIVOT_BIT|OVERLAY_ABSBOX_BIT) )
		{
			Vector origin = GetAbsOrigin();
			Vector refPos = origin, attachPos = origin;
			IPhysicsObject *pRef = m_pConstraint->GetReferenceObject();
			if ( pRef )
			{
				matrix3x4_t matrix;
				pRef->GetPositionMatrix( &matrix );
				VectorTransform( m_offset[0], matrix, refPos );
			}
			IPhysicsObject *pAttach = m_pConstraint->GetAttachedObject();
			if ( pAttach )
			{
				matrix3x4_t matrix;
				pAttach->GetPositionMatrix( &matrix );
				VectorTransform( m_offset[1], matrix, attachPos );
			}
			Vector dir = attachPos - refPos;

			float len = VectorNormalize(dir);
			if ( len > m_totalLength )
			{
				Vector mid = refPos + dir * m_totalLength;
				NDebugOverlay::Line( refPos, mid, 0, 255, 0, false, 0 );
				NDebugOverlay::Line( mid, attachPos, 255, 0, 0, false, 0 );
			}
			else
			{
				NDebugOverlay::Line( refPos, attachPos, 0, 255, 0, false, 0 );
			}
		}
		BaseClass::DrawDebugGeometryOverlays_Impl();
	}

	IPhysicsConstraint *CreateConstraint_Impl( IPhysicsConstraintGroup *pGroup, const hl_constraint_info_t &info );

private:
	Vector		m_offset[2];
	[[= ks::reflect::As{ FIELD_POSITION_VECTOR } ]] [[= ks::reflect::Key{ .name = "attachpoint" } ]] Vector		m_vecAttach;
	[[= ks::reflect::Key{ .name = "addlength" } ]] float		m_addLength;
	[[= ks::reflect::Key{ .name = "minlength" } ]] float		m_minLength;
	float		m_totalLength;
};

class CRagdollConstraint : public CPhysConstraint
{
	[[no_unique_address]] ks::kind_stamp< CRagdollConstraint > m_kindStamp{ this };
public:
	~CRagdollConstraint();
private:
	DECLARE_CLASS( CRagdollConstraint, CPhysConstraint );
public:
	DECLARE_DATADESC();

	IPhysicsConstraint *CreateConstraint_Impl( IPhysicsConstraintGroup *pGroup, const hl_constraint_info_t &info );

private:
	[[= ks::reflect::Key{ .name = "xmin" } ]] float		m_xmin;	// constraint limits in degrees
	[[= ks::reflect::Key{ .name = "xmax" } ]] float		m_xmax;
	[[= ks::reflect::Key{ .name = "ymin" } ]] float		m_ymin;
	[[= ks::reflect::Key{ .name = "ymax" } ]] float		m_ymax;
	[[= ks::reflect::Key{ .name = "zmin" } ]] float		m_zmin;
	[[= ks::reflect::Key{ .name = "zmax" } ]] float		m_zmax;

	[[= ks::reflect::Key{ .name = "xfriction" } ]] float		m_xfriction;
	[[= ks::reflect::Key{ .name = "yfriction" } ]] float		m_yfriction;
	[[= ks::reflect::Key{ .name = "zfriction" } ]] float		m_zfriction;
};
