// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2007 Valve Corporation

module;
#include <stdarg.h>
#include "client_class.h"
#include "reflect_recvtable.h"
#include "edict.h"
#include "engine/ivdebugoverlay.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "materialsystem/materialsystem_config.h"
#include "view_shared.h"
#include "predictable_entity.h"
#include "basehandle.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "engine/ivmodelinfo.h"
#include "videocfg/videocfg.h"
#include "cdll_client_int.h"
#include "materialsystem/imaterialsystem.h"
#include "renderparm.h"
#include "networkvar.h"
module ks.client:env;

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.types;
import ks.core.vprof;
import ks.math.mathlib;
import ks.math.polyhedron;
import ks.math.ssemath;
import ks.math.vector2d;
import ks.math.vector4d;
import ks.math.vertexcolor;
import ks.math.vmatrix;
import ks.math.volumeculler;
import ks.math.vplane;
import ks.tier1.interfaces;
import ks.tier1.strtools;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.core.scratcharena;
import ks.core.wchartypes;
import ks.math.transform;
import ks.core.cmdline;
import ks.tier1.bitbuf;
import ks.tier1.keyvalues;
import ks.tier1.vector_ops;
import ks.core.random;
import :achievements_and_stats_interface;
import :core_types;
import :entity_core;
import :precache;

// The entity classes of env.cpp (a partition, so the closed set of entity kinds can see them).

class CEnvDOFController : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvDOFController > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_EnvDOFController" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvDOFController, CBaseEntity );
public:
	DECLARE_CLIENTCLASS();

	CEnvDOFController();
	~CEnvDOFController() noexcept;
	void	OnDataChanged_Impl( DataUpdateType_t updateType );

private:
	[[= ks::reflect::Net{} ]] bool  m_bDOFEnabled;
	[[= ks::reflect::Net{} ]] float m_flNearBlurDepth;
	[[= ks::reflect::Net{} ]] float m_flNearFocusDepth;
	[[= ks::reflect::Net{} ]] float m_flFarFocusDepth;
	[[= ks::reflect::Net{} ]] float m_flFarBlurDepth;
	[[= ks::reflect::Net{} ]] float m_flNearBlurRadius;
	[[= ks::reflect::Net{} ]] float m_flFarBlurRadius;

private:
	CEnvDOFController( const CEnvDOFController & );
};

class CEnvParticleScript : public CBaseAnimating, public IParticleEffect
{
	[[no_unique_address]] ks::kind_stamp< CEnvParticleScript > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CEnvParticleScript() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvParticleScript" } ]]
	[[= ks::reflect::From<"m_flSequenceScale", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CEnvParticleScript, CBaseAnimating );
	DECLARE_CLIENTCLASS();

	CEnvParticleScript();

// IParticleEffect overrides.
public:
	bool	ShouldSimulate_Impl() const { return m_bSimulate; }
	void	SetShouldSimulate_Impl( bool bSim ) { m_bSimulate = bSim; }

	void RenderParticles_Impl( CParticleRenderIterator *pIterator );
	void SimulateParticles_Impl( CParticleSimulateIterator *pIterator );

	const Vector &GetSortOrigin_Impl();

// CBaseAnimating overrides
public:
	// NOTE: Ths enclosed particle effect binding will do all the drawing
	// But we have to return true, unlike other particle systems, for the animation events to work
	bool ShouldDraw_Impl() { return true; }
	int	DrawModel_Impl( int flags, const RenderableInstance_t &instance ) { return 0; }

	void FireEvent_Impl( const Vector& origin, const QAngle& angles, int event, const char *options );
	void OnPreDataChanged_Impl( DataUpdateType_t updateType );
	void OnDataChanged_Impl( DataUpdateType_t updateType );
	
private:

	// Creates, destroys particles attached to an attachment
	void CreateParticle( const char *pAttachmentName, const char *pSpriteName );
	void DestroyAllParticles( const char *pAttachmentName );
	void DestroyAllParticles( );

private:
	struct ParticleScriptParticle_t : public Particle
	{
		int m_nAttachment;
		float m_flSize;
	};

	CParticleEffectBinding	m_ParticleEffect;
	float m_flMaxParticleSize;
	int m_nOldSequence;
	float m_flSequenceScale;
	bool m_bSimulate;
};

class CEnvScreenEffect : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvScreenEffect > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CEnvScreenEffect();
	~CEnvScreenEffect() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvScreenEffect" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvScreenEffect, CBaseEntity );
public:
	DECLARE_CLIENTCLASS();

	void ReceiveMessage_Impl( int classID, bf_read &msg );

private:
	[[= ks::reflect::Net{} ]] float	m_flDuration;
	[[= ks::reflect::Net{} ]] int		m_nType;
};

class CEnvScreenOverlay : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvScreenOverlay > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CEnvScreenOverlay();
	~CEnvScreenOverlay() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvScreenOverlay" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvScreenOverlay, CBaseEntity );
public:
	DECLARE_CLIENTCLASS();

	void	PreDataUpdate_Impl( DataUpdateType_t updateType );
	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

	void	HandleOverlaySwitch( void );
	void	StartOverlays( void );
	void	StopOverlays( void );
	void	StartCurrentOverlay( void );
	void	ClientThink_Impl( void );

protected:
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::String, .varlen = true } ]] char	m_iszOverlayNames[ MAX_SCREEN_OVERLAYS ][255];
	[[= ks::reflect::Net{ .varlen = true } ]] float	m_flOverlayTimes[ MAX_SCREEN_OVERLAYS ];
	[[= ks::reflect::Net{} ]] float	m_flStartTime;
	[[= ks::reflect::Net{} ]] int     m_iDesiredOverlay;
	[[= ks::reflect::Net{} ]] bool	m_bIsActive;
	bool	m_bWasActive;
	int		m_iCachedDesiredOverlay;
	int		m_iCurrentOverlay;
	float	m_flCurrentOverlayTime;
};

class CEnvTonemapController : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvTonemapController > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CEnvTonemapController() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvTonemapController" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvTonemapController, CBaseEntity );
public:
	DECLARE_CLIENTCLASS();

	CEnvTonemapController();

//private:
	[[= ks::reflect::Net{} ]] bool m_bUseCustomAutoExposureMin;
	[[= ks::reflect::Net{} ]] bool m_bUseCustomAutoExposureMax;
	[[= ks::reflect::Net{} ]] bool m_bUseCustomBloomScale;
	[[= ks::reflect::Net{} ]] float m_flCustomAutoExposureMin;
	[[= ks::reflect::Net{} ]] float m_flCustomAutoExposureMax;
	[[= ks::reflect::Net{} ]] float m_flCustomBloomScale;
	[[= ks::reflect::Net{} ]] float m_flCustomBloomScaleMinimum;
	[[= ks::reflect::Net{} ]] float m_flBloomExponent;
	[[= ks::reflect::Net{} ]] float m_flBloomSaturation;
	[[= ks::reflect::Net{} ]] float m_flTonemapPercentTarget;
	[[= ks::reflect::Net{} ]] float m_flTonemapPercentBrightPixels;
	[[= ks::reflect::Net{} ]] float m_flTonemapMinAvgLum;
	[[= ks::reflect::Net{} ]] float m_flTonemapRate;

private:
	CEnvTonemapController( const CEnvTonemapController & );
};
