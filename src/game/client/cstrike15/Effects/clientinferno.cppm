// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

module;
#include "client_class.h"
#include "declare_class.h"
#include "edict.h"
#include "engine/ivmodelinfo.h"
#include "materialsystem/imesh.h"
#include "reflect_annotations.h"
// headers the original (pre-split) context of these declarations included
#include "activitylist.h"
#include "animation.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "bittools.h"
#include "worldsize.h"
#include "shareddefs.h"
#include "engine/IEngineSound.h"
#include "engine/IEngineTrace.h"
#include "iclientalphaproperty.h"
#include "icliententity.h"
#include "irecipientfilter.h"
#include "mouthinfo.h"
#include "networkvar.h"
#include "soundinfo.h"
#include "toolframework/itoolentity.h"
#include "utils/common/scriplib.h"
#include "vcollide_parse.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "cdll_client_int.h"
#include "predictable_entity.h"
#include "vscript_game.h"
#include "view_shared.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "entity_mixins.h"

module ks.client:cstrike15.Effects.clientinferno;

import ks.tier1.closed_set;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.tier1.tracked_ref;
import :core_types;
import :entity_core;
import :props;


using namespace ::ks::reflect;


// ClientInferno.cpp
// Render client-side Inferno effects
// Author: Michael Booth, February 2005

//-----------------------------------------------------------------------------------------------
/**
 * The client-side Inferno effect
 */
class CInferno : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CInferno > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Inferno" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CInferno, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CInferno();
	~CInferno() noexcept;

	void Spawn_Impl( void );
	void ClientThink_Impl();

	int DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	bool ShouldDraw_Impl()				{ return true; }
	RenderableTranslucencyType_t ComputeTranslucencyType_Impl() { return RENDERABLE_IS_TRANSLUCENT; }

	void GetRenderBounds_Impl( Vector& mins, Vector& maxs );

	// returns the bounds as an AABB in worldspace
	void GetRenderBoundsWorldspace_Impl( Vector& mins, Vector& maxs );

	void OnNewParticleEffect_Impl( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	void OnParticleEffectDeleted_Impl( CNewParticleEffect *pParticleEffect );

	const char* GetParticleEffectName(  );
	const char* GetParticleEffectName_Impl();

private:
	void UpdateParticles( void );
	ks::tracked_ref<CNewParticleEffect> m_burnParticleEffect;

	enum { MAX_INFERNO_FIRES = 100 };
	[[= ks::reflect::Net{} ]] int m_fireXDelta[ MAX_INFERNO_FIRES ];
	[[= ks::reflect::Net{} ]] int m_fireYDelta[ MAX_INFERNO_FIRES ];
	[[= ks::reflect::Net{} ]] int m_fireZDelta[ MAX_INFERNO_FIRES ];
	[[= ks::reflect::Net{} ]] bool m_bFireIsBurning[ MAX_INFERNO_FIRES ];
	Vector m_BurnNormal[ MAX_INFERNO_FIRES ];
	int m_fireUniqueID[ MAX_INFERNO_FIRES ];
	[[= ks::reflect::Net{} ]] int m_fireCount;
	int m_nInfernoType;
	int m_lastFireCount;						///< used to detect changes
	
	// these are the actual visible fires
	enum FireState { STARTING, BURNING, GOING_OUT, FIRE_OUT, UNKNOWN };
	struct Drawable
	{
		Vector m_pos;							///< position of flame
		Vector m_normal;						///< normal of flame surface
		int m_frame;							///< current animation frame
		float m_framerate;						///< rate of animation
		bool m_mirror;							///< if true, flame is mirrored about vertical axis

		int m_dlightIndex;

		FireState m_state;						///< the state of this fire
		float m_stateTimestamp;					///< when the fire entered its current state
		void SetState( FireState state )
		{
			m_state = state;
			m_stateTimestamp = gpGlobals->realtime;
		}

		float m_size;							///< current flame size
		float m_maxSize;						///< maximum size of full-grown flame

		void Draw( void );						///< render this flame
	};
	Drawable m_drawable[ MAX_INFERNO_FIRES ];
	int m_drawableCount;

	void SynchronizeDrawables( void );					///< compare m_fireX etc to m_drawable and update states
	Drawable *GetDrawable( const Vector &pos );	///< given a position, return the fire there

	float m_maxFireHalfWidth;
	float m_maxFireHeight;
	Vector m_minBounds, m_maxBounds;

	void DrawFire( CInferno::Drawable *fire, IMesh *mesh );	///< render an individual flame
	void RecomputeBounds( void );
};

//---------------------------------------------------------
//---------------------------------------------------------
class CFireCrackerBlast: public CInferno
{
	[[no_unique_address]] ks::kind_stamp< CFireCrackerBlast > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CFireCrackerBlast();
	~CFireCrackerBlast() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_FireCrackerBlast" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFireCrackerBlast, CInferno );
	DECLARE_CLIENTCLASS();

	const char* GetParticleEffectName_Impl();
};
