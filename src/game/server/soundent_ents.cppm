// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2006 Valve Corporation

module;
#include "declare_class.h"
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "util.h"
#include "edict.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "ihandleentity.h"
#include "irecipientfilter.h"
#include "engine/ivdebugoverlay.h"
#include "server_class.h"
#include "reflect_sendtable.h"
#include "shareddefs.h"
#include "reflect_annotations.h"
#include "model_types.h"
#include "predictable_entity.h"
#include "dt_recv.h"
module ks.server:soundent_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.exprevaluator;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.tslist;
import ks.core.vprof;
import ks.math.ssemath;
import ks.tier1.convar;
import ks.tier1.envelope;
import ks.tier1.fixed_pool;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.tier1.keyvalues;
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

struct SoundCommand_t : public ks::pooled< SoundCommand_t >
{
	SoundCommand_t( void ) { std::memset( this, 0, sizeof(*this) ); }
	SoundCommand_t( CSoundPatch *pSound, float executeTime, soundcommands_t command, float deltaTime, float value ) : m_pPatch(pSound), m_time(executeTime), m_deltaTime(deltaTime), m_command(command), m_value(value) {}

	CSoundPatch		*m_pPatch;
	float			m_time;
	float			m_deltaTime;
	soundcommands_t	m_command;
	float			m_value;
	
	SoundCommand_t	*m_pNext;

	DECLARE_SIMPLE_DATADESC();
	private:
		static ks::fixed_pool s_Allocator;
		friend class ks::pooled< SoundCommand_t >;
};

typedef std::unique_ptr< SoundCommand_t > SOUNDCOMMANDPTR;


class CAISound : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CAISound > m_kindStamp{ this };
public:
	~CAISound();
private:
public:
	CAISound()
	{
		// Initialize these new keyvalues appropriately
		// in order to support legacy instances of ai_sound.
		m_iSoundContext = 0x00000000;
		m_iVolume = 0;
		m_flDuration = 0.3;
	}

	DECLARE_CLASS( CAISound, CPointEntity );

	DECLARE_DATADESC();

	// data
	[[= ks::reflect::Key{ .name = "soundtype" } ]] int			m_iSoundType;
	[[= ks::reflect::Key{ .name = "soundcontext" } ]] int			m_iSoundContext;
	[[= ks::reflect::Key{ .name = "volume" } ]] int			m_iVolume;
	[[= ks::reflect::Key{ .name = "duration" } ]] float		m_flDuration;
	[[= ks::reflect::Key{ .name = "locationproxy" } ]] string_t	m_iszProxyEntityName;

	// Input handlers
	[[= ks::reflect::Input{ .name = "InsertSound", .type = FIELD_INTEGER } ]] void InputInsertSound( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EmitAISound", .type = FIELD_VOID } ]] void InputEmitAISound( inputdata_t &inputdata );
};

class CParticlePerformanceMonitor : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CParticlePerformanceMonitor > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CParticlePerformanceMonitor();
private:
public:
	~CParticlePerformanceMonitor();
private:
	[[= ks::reflect::NetTable{ .name = "DT_ParticlePerformanceMonitor" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CParticlePerformanceMonitor, CPointEntity );
public:
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	void	Spawn_Impl( void );
	int		UpdateTransmitState_Impl( void );

	// Inputs
	[[= ks::reflect::Input{ .name = "TurnOnDisplay", .type = FIELD_VOID } ]] void	InputTurnOnDisplay( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOffDisplay", .type = FIELD_VOID } ]] void	InputTurnOffDisplay( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StartMeasuring", .type = FIELD_VOID } ]] void	InputStartMeasuring( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StopMeasuring", .type = FIELD_VOID } ]] void	InputStopMeasuring( inputdata_t &inputdata );

private:
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bDisplayPerf{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bMeasurePerf{ this };
};

// The sound envelope controller (GetController()); its member functions are defined in soundent.cpp
class CSoundEnvelopeController : public CAutoGameSystemPerFrame
{
public:
	~CSoundEnvelopeController();
private:
	//-----------------------------------------------------------------------------
	// internal functions, private to this file
	//-----------------------------------------------------------------------------
public:
	CSoundEnvelopeController( void );

	void ProcessCommand( SoundCommand_t *pCmd );
	void RemoveFromList( CSoundPatch *pSound );

	void	OnRestore_Impl();

	//-----------------------------------------------------------------------------
	// external interface functions
	//-----------------------------------------------------------------------------
public:
	static CSoundEnvelopeController &GetController( void );

	// Start this sound playing, or reset if already playing with new volume/pitch
	void			Play( CSoundPatch *pSound, float volume, float pitch, float flStartTime = 0 );
	void			CommandAdd( CSoundPatch *pSound, float executeDeltaTime, soundcommands_t command, float commandTime, float commandValue );
	
	void			SystemReset( void );
	void			SystemUpdate( void );
	void			CommandClear( CSoundPatch *pSound );
	void			ShutdownSound( CSoundPatch *pSound );

	CSoundPatch		*SoundCreate( IRecipientFilter& filter, int nEntIndex, const char *pSoundName );

	CSoundPatch		*SoundCreate( IRecipientFilter& filter, int nEntIndex, int channel, const char *pSoundName, 
						float attenuation, float scriptVolume = 1.0f );

	CSoundPatch		*SoundCreate( IRecipientFilter& filter, int nEntIndex, int channel, const char *pSoundName, 
						float attenuation, const Vector *pSoundOrigin, float scriptVolume = 1.0f );

	CSoundPatch		*SoundCreate( IRecipientFilter& filter, int nEntIndex, int channel, const char *pSoundName, 
						soundlevel_t soundlevel );

	CSoundPatch		*SoundCreate( IRecipientFilter& filter, int nEntIndex, const EmitSound_t &es );

	void			SoundDestroy( CSoundPatch *pSound );
	void			SoundChangePitch( CSoundPatch *pSound, float pitchTarget, float deltaTime );
	void			SoundChangeVolume( CSoundPatch *pSound, float volumeTarget, float deltaTime );
	void			SoundFadeOut( CSoundPatch *pSound, float deltaTime, bool destroyOnFadeout = false );
	float			SoundGetPitch( CSoundPatch *pSound );
	float			SoundGetVolume( CSoundPatch *pSound );

	string_t		SoundGetName( CSoundPatch *pSound ) { return pSound->GetName(); }
	string_t		SoundGetScriptName( CSoundPatch *pSound ) { return pSound->GetScriptName(); }
	void			SoundSetCloseCaptionDuration( CSoundPatch *pSound, float flDuration ) { pSound->SetCloseCaptionDuration(flDuration); }

	float			SoundPlayEnvelope( CSoundPatch *pSound, soundcommands_t soundCommand, envelopePoint_t *points, int numPoints );
	float			SoundPlayEnvelope( CSoundPatch *pSound, soundcommands_t soundCommand, envelopeDescription_t *envelope );

	void			CheckLoopingSoundsForPlayer( CBasePlayer *pPlayer );

	// Inserts the command into the list, sorted by time
	void			CommandInsert( SOUNDCOMMANDPTR pCommand );

	void PreClientUpdate_Impl()
	{
		SystemUpdate();
	}

	void LevelShutdownPreEntity_Impl() 
	{
		SystemReset();
	}
	
private:
	std::vector< CSoundPatch * >			m_soundList;
	std::vector< SOUNDCOMMANDPTR >		m_commandList;	// heap by SoundCommandLessFunc (ks::heap_*)
	float				m_flLastTime;
};


