// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "materialsystem/imesh.h"
#include "tier2/resourceprecacher.h"
#include "client_class.h"
#include "declare_class.h"
#include "edict.h"
#include "engine/IEngineSound.h"
#include "icliententity.h"
#include "reflect_annotations.h"
#include "smoke_trail.h"
#include "te_effect_dispatch.h"
#include "cdll_client_int.h"
#include "reflect_recvtable.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "irecipientfilter.h"
#include "soundchars.h"
#include "utils/common/scriplib.h"
#include "baseentity.h"
#include "ihandleentity.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "filesystem.h"
#include "tier2/interval.h"
#include "dlight.h"
module ks.client:smoke;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.numeric;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.gamemovement;
import ks.core.basetypes;
import ks.game.entity_cast;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vmatrix;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.intrusive_ptr;
import ks.tier1.registry;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.math.vector2d;
import ks.tier1.exprevaluator;
import ks.tier1.strtools;
import ks.core.color;
import ks.core.dbg;
import ks.core.logging;
import ks.core.platform;
import ks.core.scratcharena;
import ks.core.vprof;
import ks.tier1.cvar;
import ks.tier1.icvar;
import ks.tier1.intern_pool;
import ks.tier1.keyvalues;
import ks.core.tslist;
import ks.tier1.envelope;
import ks.tier1.fixed_pool;
import ks.tier1.vector_ops;
import ks.core.cmdline;
import ks.math.vector4d;
import :achievements_and_stats_interface;
import :core_types;
import :effects;
import :entity;
import :entity_core;
import :game_system;
import :particles;
import :precache;

// The entity classes of smoke.cpp (a partition, so the closed set of entity kinds can see them).


inline constexpr auto SMOKESTACK_MAX_MATERIALS = 1;


// The emitters of the rocket trail and smoke trail particles (smoke.cpp).
class CRocketTrailParticle : public CSimpleEmitter
{
public:
	
	CRocketTrailParticle( const char *pDebugName );
	
	//Create
	static CRocketTrailParticle *Create( const char *pDebugName );

	//Roll
	float UpdateRoll_Impl( SimpleParticle *pParticle, float timeDelta );

	//Alpha
	float UpdateAlpha_Impl( const SimpleParticle *pParticle );

private:
	CRocketTrailParticle( const CRocketTrailParticle & );
};

class CSmokeParticle : public CSimpleEmitter
{
public:
	
	CSmokeParticle( const char *pDebugName );
	
	//Create
	static CSmokeParticle *Create( const char *pDebugName );

	//Alpha
	float UpdateAlpha_Impl( const SimpleParticle *pParticle );

	//Color
	Vector UpdateColor_Impl( const SimpleParticle *pParticle );

	//Roll
	float UpdateRoll_Impl( SimpleParticle *pParticle, float timeDelta );

private:
	CSmokeParticle( const CSmokeParticle & );
};

class CSmokeStack : public CBaseParticleEntity, public IPrototypeAppEffect
{
	[[no_unique_address]] ks::kind_stamp< CSmokeStack > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_SmokeStack" } ]]
	[[= ks::reflect::From<"m_AmbientLight.m_vPos", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_AmbientLight.m_vColor", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_AmbientLight.m_flIntensity", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_DirLight.m_vPos", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_DirLight.m_vColor", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_DirLight.m_flIntensity", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CSmokeStack, CBaseParticleEntity );

	CSmokeStack();
	~CSmokeStack() noexcept;

	class SmokeStackParticle : public Particle
	{
	public:
		Vector		m_Velocity;
		Vector		m_vAccel;
		float		m_Lifetime;
		float		m_flAngle;
		float		m_flRollDelta;
		float		m_flSortPos;
	};

//CBaseEntity
public:
	void	OnDataChanged_Impl( DataUpdateType_t updateType );
	void	ClientThink_Impl();

//IPrototypeAppEffect
public:
	void	Start_Impl(CParticleMgr *pParticleMgr, IPrototypeArgAccess *pArgs);
	bool	GetPropEditInfo_Impl(RecvTable **ppTable, void **ppObj);

//IParticleEffect
public:
	void	Update_Impl(float fTimeDelta);
	void RenderParticles_Impl( CParticleRenderIterator *pIterator );
	void SimulateParticles_Impl( CParticleSimulateIterator *pIterator );
	void	StartRender_Impl( VMatrix &effectMatrix );

private:

	void QueueLightParametersInRenderer();

//Stuff from the datatable
public:

	CParticleSphereRenderer	m_Renderer;

	[[= ks::reflect::Net{} ]] float			m_SpreadSpeed;
	[[= ks::reflect::Net{} ]] float			m_Speed;
	[[= ks::reflect::Net{} ]] float			m_StartSize;
	[[= ks::reflect::Net{} ]] float			m_EndSize;
	[[= ks::reflect::Net{} ]] float			m_Rate;
	[[= ks::reflect::Net{} ]] float			m_JetLength;	// Length of the jet. Lifetime is derived from this.

	[[= ks::reflect::Net{} ]] int				m_bEmit;		// Emit particles?
	[[= ks::reflect::Net{} ]] float			m_flBaseSpread;

	class CLightInfo
	{
	public:
		Vector		m_vPos;
		Vector		m_vColor;
		float		m_flIntensity;
	};

	// Note: there are two ways the directional light can be specified. The default is to use 
	// DirLightColor and a default dirlight source (from above or below).
	//		In this case, m_DirLight.m_vPos and m_DirLight.m_flIntensity are ignored.
	//
	// The other is to attach a directional env_particlelight to us.
	//		In this case, m_DirLightSource is ignored and all the m_DirLight parameters are used.
	CParticleLightInfo	m_AmbientLight;
	CParticleLightInfo	m_DirLight;

	Vector			m_vBaseColor;
	
	[[= ks::reflect::Net{} ]] Vector			m_vWind;
	[[= ks::reflect::Net{} ]] float			m_flTwist;
	[[= ks::reflect::Net{} ]]
	[[= ks::reflect::Proxy<RecvProxy_IntSubOne, ks::reflect::WireSide::Recv>{} ]] int				m_iMaterialModel;

private:
	CSmokeStack( const CSmokeStack & );

	float			m_TwistMat[2][2];
	int				m_bTwist;

	float			m_flAlphaScale;
	float			m_InvLifetime;		// Calculated from m_JetLength / m_Speed;

	CParticleMgr		*m_pParticleMgr;
	PMaterialHandle	m_MaterialHandle[SMOKESTACK_MAX_MATERIALS];
	TimedEvent		m_ParticleSpawn;
	int				m_iMaxFrames;
	bool			m_bInView;
	[[= ks::reflect::Net{} ]] float			m_flRollSpeed;
};

class CSporeTrail : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< CSporeTrail > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_SporeTrail" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSporeTrail, CBaseParticleEntity );
	DECLARE_CLIENTCLASS();
	
	CSporeTrail( void );
	~CSporeTrail() noexcept;

public:
	void	SetEmit( bool bEmit );

// CBaseEntity
public:
	void	OnDataChanged_Impl( DataUpdateType_t updateType );
	void	GetAimEntOrigin_Impl( IClientEntity *pAttachedTo, Vector *pAbsOrigin, QAngle *pAbsAngles );

// IPrototypeAppEffect
public:
	void	Start( CParticleMgr *pParticleMgr, IPrototypeArgAccess *pArgs );

// IParticleEffect
public:
	void	Update_Impl( float fTimeDelta );
	void RenderParticles_Impl( CParticleRenderIterator *pIterator );
	void SimulateParticles_Impl( CParticleSimulateIterator *pIterator );
	void	StartRender_Impl( VMatrix &effectMatrix );

public:
	[[= ks::reflect::Net{} ]] Vector	m_vecEndColor;

	[[= ks::reflect::Net{} ]] float	m_flSpawnRate;
	[[= ks::reflect::Net{} ]] float	m_flParticleLifetime;
	[[= ks::reflect::Net{} ]] float	m_flStartSize;
	[[= ks::reflect::Net{} ]] float	m_flEndSize;
	[[= ks::reflect::Net{} ]] float	m_flSpawnRadius;

	Vector	m_vecVelocityOffset;

	[[= ks::reflect::Net{} ]] bool	m_bEmit;

private:
	CSporeTrail( const CSporeTrail & );

	void			AddParticles( void );

	PMaterialHandle		m_hMaterial;
	TimedEvent			m_teParticleSpawn;
	//ks::intrusive_ptr<SporeSmokeEffect> m_pSmokeEffect;

	Vector			m_vecPos;
	Vector			m_vecLastPos;	// This is stored so we can spawn particles in between the previous and new position
									// to eliminate holes in the trail.

	VMatrix			m_mAttachmentMatrix;
	CParticleMgr		*m_pParticleMgr;
};

class CSpotlightEnd : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSpotlightEnd > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CSpotlightEnd() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_SpotlightEnd" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSpotlightEnd, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CSpotlightEnd();

public:
	void	OnDataChanged_Impl(DataUpdateType_t updateType);
	bool	ShouldDraw_Impl();
	void	ClientThink_Impl( void );

	bool ShouldInterpolate_Impl();

//	Vector	m_vSpotlightOrg;
//	Vector	m_vSpotlightDir;
	[[= ks::reflect::Net{} ]] float	m_flLightScale;
	[[= ks::reflect::Net{} ]] float	m_Radius;

private:
	dlight_t*	m_pDynamicLight;

	//dlight_t*	m_pModelLight;
};

enum soundfadestyle_t
{
	FADE_VOLUME_LINEAR = 0,
	FADE_VOLUME_SINE = 1,
};

struct soundfader_t
{
	float m_flCurrent;
	float m_flTarget;
	float m_flRate;
	float m_flStart;
	float m_flFadeT;
	int	m_nType;

	bool IsFading()
	{
		return ( m_flCurrent != m_flTarget ) ? true : false;
	}

	void FadeToValue( float flTarget, float flRate, soundfadestyle_t fadeType )
	{
		m_flStart = m_flCurrent;
		m_flFadeT = 0;
		m_flTarget = flTarget;
		m_flRate = flRate;
		m_nType = fadeType;
	}

	void ForceToTargetValue( float flTarget )
	{
		m_flFadeT = 1.0f;
		m_flCurrent = m_flTarget = flTarget;
		m_flRate = 0;
	}

	void UpdateFade( float flDt )
	{
		m_flFadeT += flDt * m_flRate;
		if ( m_flFadeT >= 1.0f )
		{
			ForceToTargetValue( m_flTarget );
			return;
		}
		float flFactor = m_flFadeT;
		float flDelta = m_flTarget - m_flStart;
		switch ( m_nType )
		{
		case FADE_VOLUME_LINEAR:
			break;
		case FADE_VOLUME_SINE:
			if ( flDelta >= 0 )
			{
				flFactor = std::sin( m_flFadeT * std::numbers::pi * 0.5f );
			}
			else
			{
				flFactor = 1.0f - std::cos( m_flFadeT * std::numbers::pi * 0.5f );
			}
			break;
		}
		m_flCurrent = m_flStart + flDelta * flFactor;
	}
};

struct subsoundscapeparams_t
{
	Vector  vForcedTextOriginAmbient;
	int		recurseLevel;		// test for infinite loops in the script / circular refs
	float	masterVolume;
	float	flFadeRate;
	int		startingPosition;
	int		positionOverride;	// forces all sounds to this position
	int		ambientPositionOverride;	// forces all ambient sounds to this position
	bool	allowDSP;
	bool	wroteSoundMixer;
	bool	wroteDSPVolume;
	bool	bForceTextOriginAmbient;
};

class CSoundEmitterSystem : public CBaseGameSystem
{
public:
	char const *Name_Impl();

	CSoundEmitterSystem( char const *name );

	bool Init_Impl();

	void Shutdown_Impl();

	void Flush();

	void TraceEmitSound( int originEnt, char const *fmt, ... );

	void LevelInitPreEntity_Impl();

	void PreloadSounds( void );

	void LevelInitPostEntity_Impl();

	void LevelShutdownPostEntity_Impl();
		
	void InternalPrecacheWaves( int soundIndex );

	void InternalPrefetchWaves( int soundIndex );

	void PrecacheSOSScriptSounds( KeyValues *pRootKV );

	HSOUNDSCRIPTHASH PrecacheScriptSound( const char *soundname );

	void PrefetchScriptSound( const char *soundname );
public:

	bool GetSoundEntryParameters( int entindex,  const EmitSound_t & ep, CSoundParameters & params, HSOUNDSCRIPTHASH& handle );

	void TraceEmitSoundEntry( int handle, const char *pSoundEntryName, CSoundParameters &pSoundParams, int nSeed );
	void TraceEmitSoundEntry( HSOUNDSCRIPTHASH handle, const char *pSoundEntryName, const char *pSoundFileName );

	int EmitSoundByHandle( IRecipientFilter& filter, int entindex, const EmitSound_t & ep, HSOUNDSCRIPTHASH& handle );

	int EmitSoundBySoundFile( IRecipientFilter& filter, int entindex, const EmitSound_t & ep );

	int EmitSound( IRecipientFilter& filter, int entindex, const EmitSound_t & ep );

	void EmitCloseCaption( IRecipientFilter& filter, int entindex, bool fromplayer, char const *token, std::vector< Vector >& originlist, float duration, bool warnifmissing /*= false*/, bool bForceSubtitle = false );

	void EmitCloseCaption( IRecipientFilter& filter, int entindex, const CSoundParameters & params, const EmitSound_t & ep );

	void EmitAmbientSoundAsEntry(CSoundParameters &params, int entindex, const Vector& origin, const char *soundname, float flVolume, int iFlags, int iPitch, float soundtime /*= 0.0f*/, float *duration /*=NULL*/ );

	void EmitAmbientSound( int entindex, const Vector& origin, const char *soundname, float flVolume, int iFlags, int iPitch, float soundtime /*= 0.0f*/, float *duration /*=NULL*/ );

	void StopSoundByHandle( int entindex, const char *soundname, HSOUNDSCRIPTHASH& handle, bool bIsStoppingSpeakerSound = false );

	void StopSound( int entindex, const char *soundname );

	void StopSound( int iEntIndex, int iChannel, const char *pSample, bool bIsStoppingSpeakerSound = false );

	void EmitAmbientSound( int entindex, const Vector &origin, const char *pSample, float volume, soundlevel_t soundlevel, int flags, int pitch, float soundtime /*= 0.0f*/, float *duration /*=NULL*/ );

};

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

struct loopingsound_t
{
	Vector		position;		// position (if !isAmbient)
	const char *pWaveName;		// name of the wave file
	soundfader_t m_volume;
	soundlevel_t soundlevel;	// sound level (if !isAmbient)
	int			pitch;			// pitch shift
	int			id;				// Used to fade out sounds that don't belong to the most current setting
	int			engineGuid;
	float		radius;			// if set, sound plays at full volume inside the radius and fallsoff as you move out of the radius.  Sound will lose directionality as you move inside the radius
	bool		isAmbient;		// Ambient sounds have no spatialization - they play from everywhere
};

struct randomsound_t
{
	Vector		position;
	float		nextPlayTime;	// time to play a sound from the set
	interval_t	time;
	interval_t	volume;
	interval_t	pitch;
	interval_t	soundlevel;
	float		masterVolume;
	int			waveCount;
	bool		isAmbient;
	bool		isRandom;
	KeyValues	*pWaves;

	void Init()
	{
		memset( this, 0, sizeof(*this) );
	}
};

// The sound envelope controller: plays looping sounds and runs pitch/volume envelopes on them.
class CSoundEnvelopeController : public CAutoGameSystemPerFrame
{
public:
	CSoundEnvelopeController( void );

	static CSoundEnvelopeController &GetController( void );

	void ProcessCommand( SoundCommand_t *pCmd );
	void RemoveFromList( CSoundPatch *pSound );

	void	OnRestore_Impl();

public:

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
	float			SoundGetElapsedTime( CSoundPatch *pSound );
	bool			SoundIsStillPlaying( CSoundPatch *pSound );
	int				SoundGetGuid( CSoundPatch *pSound );

	string_t		SoundGetName( CSoundPatch *pSound );
	string_t		SoundGetScriptName( CSoundPatch *pSound );
	void			SoundSetCloseCaptionDuration( CSoundPatch *pSound, float flDuration );

	float			SoundPlayEnvelope( CSoundPatch *pSound, soundcommands_t soundCommand, envelopePoint_t *points, int numPoints );
	float			SoundPlayEnvelope( CSoundPatch *pSound, soundcommands_t soundCommand, envelopeDescription_t *envelope );

	void			CheckLoopingSoundsForPlayer( CBasePlayer *pPlayer );

	// Inserts the command into the list, sorted by time
	void			CommandInsert( SOUNDCOMMANDPTR pCommand );

	void Update_Impl( float frametime );

	void LevelShutdownPreEntity_Impl();
	
private:
	std::vector< CSoundPatch * >			m_soundList;
	std::vector< SOUNDCOMMANDPTR >		m_commandList;	// heap by SoundCommandLessFunc (ks::heap_*)
	float				m_flLastTime;
};

class CSoundscapeSystem : public CBaseGameSystemPerFrame
{
public:
	char const *Name_Impl();

	CSoundscapeSystem();

	~CSoundscapeSystem() noexcept;

	void OnStopAllSounds();

	void LevelInitPreEntity_Impl();

	void LevelInitPostEntity_Impl();

	void LevelShutdownPreEntity_Impl();
	void LevelShutdownPostEntity_Impl();

	void OnSave_Impl();
	void OnRestore_Impl();
	void SafeRemoveIfDesired_Impl();

	void PreRender_Impl();

	void PostRender_Impl();

	// IClientSystem hooks used
	bool Init_Impl();
	void Shutdown_Impl();
	// Gets called each frame
	void Update_Impl( float frametime );

	void PrintDebugInfo();

	// local functions
	void UpdateAudioParams( audioparams_t &audio );
	void GetAudioParams( audioparams_t &out ) const;
	int GetCurrentSoundscape();
	void DevReportSoundscapeName( int index );
	void UpdateLoopingSounds( float frametime );
	int AddLoopingAmbient( const char *pSoundName, float volume, int pitch, float radius, float flFadeRate );
	void UpdateLoopingSound( loopingsound_t &loopSound );
	void StopLoopingSound( loopingsound_t &loopSound );
	int AddLoopingSound( const char *pSoundName, bool isAmbient, float volume, 
		soundlevel_t soundLevel, int pitch, const Vector &position, float radius, float flFadeRate );
	int AddRandomSound( const randomsound_t &sound );
	void PlayRandomSound( randomsound_t &sound );
	void UpdateRandomSounds( float gameClock );
	Vector GenerateRandomSoundPosition();

	void ForceSoundscape( const char *pSoundscapeName, float radius );

	int FindSoundscapeByName( const char *pSoundscapeName );
	const char *SoundscapeNameByIndex( int index );
	KeyValues *SoundscapeByIndex( int index );

	// main-level soundscape processing, called on new soundscape
	void StartNewSoundscape( KeyValues *pSoundscape );
	void StartSubSoundscape( KeyValues *pSoundscape, subsoundscapeparams_t &params );

	// root level soundscape keys
	// add a process for each new command here
	// "dsp"
	void ProcessDSP( KeyValues *pDSP );
	// "dsp_player"
	void ProcessDSPPlayer( KeyValues *pDSPPlayer );
	// "fadetime"
	void ProcessSoundscapeFadetime( KeyValues *pKey, subsoundscapeparams_t &params );
	// "playlooping"
	void ProcessPlayLooping( KeyValues *pPlayLooping, const subsoundscapeparams_t &params );	
	// "playrandom"
	void ProcessPlayRandom( KeyValues *pPlayRandom, const subsoundscapeparams_t &params );
	// "playsoundscape"
	void ProcessPlaySoundscape( KeyValues *pPlaySoundscape, subsoundscapeparams_t &params );
	// "soundmixer"
	void ProcessSoundMixer( KeyValues *pSoundMixer, subsoundscapeparams_t &params );
	// "dsp_volume"
	void ProcessDSPVolume( KeyValues *pKey, subsoundscapeparams_t &params );

private:

	bool	IsBeingRestored() const;

	void	AddSoundScapeFile( const char *filename );

	void		TouchPlayLooping( KeyValues *pAmbient );
	void		TouchPlayRandom( KeyValues *pPlayRandom );
	void		TouchWaveFiles( KeyValues *pSoundScape );
	void		TouchSoundFile( char const *wavefile );

	void		TouchSoundFiles();

	int							m_nRestoreFrame;

	std::vector< KeyValues * >	m_SoundscapeScripts;	// The whole script file in memory
	std::vector< KeyValues * >		m_soundscapes;			// Lookup by index of each root section
	struct Split_t
	{
		audioparams_t				m_params;				// current player audio params
		std::vector< loopingsound_t >	m_loopingSounds;		// list of currently playing sounds
		std::vector< randomsound_t >	m_randomSounds;			// list of random sound commands
		float						m_nextRandomTime;		// next time to play a random sound
		int							m_loopingSoundId;		// marks when the sound was issued
		int							m_forcedSoundscapeIndex;// >= 0 if this a "forced" soundscape? i.e. debug mode?
		float						m_forcedSoundscapeRadius;// distance to spatialized sounds
	};

	Split_t						m_PerUser[ MAX_SPLITSCREEN_PLAYERS ];

	Split_t						&GetPerUser( int nSlot );

	const Split_t						&GetPerUser( int nSlot ) const;

	static ConVar *m_pDSPVolumeVar;
	static ConVar *m_pSoundMixerVar;

};
