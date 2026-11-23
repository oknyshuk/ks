// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2007 Valve Corporation

module;
#include "dt_recv.h"
#include "iservernetworkable.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "server_class.h"
#include "string_t.h"
#include "predictable_entity.h"
#include "eiface.h"
#include "worldsize.h"
#include "baseentity.h"
#include "studio.h"
#include "vphysics/constraints.h"
#include "basecombatweapon_shared.h"
#include "dt_send.h"
#include "env_debughistory.h"
#include "declare_class.h"
#include "soundflags.h"
#include "eventlist.h"
#include "igameevents.h"
#include "datamap.h"
#include "bspflags.h"
#include "networkstringtabledefs.h"
#include "bspfile.h"
#include "ispsharedmemory.h"
#include "edict.h"
#include "vcollide_parse.h"
#include "irecipientfilter.h"
#include "stringregistry.h"
#include "vphysics_interface.h"
#include "vphysics/vehicles.h"
#include "tier2/resourceprecacher.h"
#include "vscript/ivscript.h"
#include "trains.h"
#include "vscript_game.h"
#include <ihltv.h>
#include <ihltvdirector.h>
#include "../../public/responserules/response_types.h"
#include "ai_criteria.h"
#include "responserules/rr_speechconcept.h"
#include "responserules/response_types.h"
#include "ai_speech.h"
#include "const.h"
#include "baseentity_shared.h"
#include "shattersurfacetypes.h"
#include "game/server/iplayerinfo.h"
#include "input_device.h"
#include "vphysics/player_controller.h"
#include "shareddefs.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "bone_setup.h"
#include "gamestringpool.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "materialsystem/imaterial.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "util.h"
#include "engine/ivdebugoverlay.h"
#include "reflect_sendtable.h"
#include "model_types.h"

module ks.server:sound;

import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.core.basetypes;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.tier1.playerid;
import ks.game.ai_activity;
import ks.game.shareddefs;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.types;
import ks.game.beam_flags;
import ks.core.threadtools;
import ks.tier1.createinterface;
import ks.core.random;
import ks.tier1.fixed_pool;
import ks.core.wchartypes;
import ks.math.mathlib;
import ks.tier1.convar;
import ks.tier1.envelope;
import ks.tier1.keyvalues;
import ks.core.platform;
import ks.core.tslist;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import ks.math.ssequaternion;
import ks.tier1.map_ops;
import ks.core.numeric;
import ks.tier1.interfaces;
import ks.tier1.exprevaluator;
import ks.tier1.icvar;
import ks.game.igamemovement;
import ks.core.vprof;
import ks.math.vector2d;
import ks.game.entitycore;
import ks.tier1.strtools;
import :combat_character;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :flex;
import :game_system;
import :player;
import :shared_defs;
import :triggers;

using namespace ::ks::reflect;

// Defined later in this partition, named earlier through pointers.
class CSound;
class CEnvSoundscape;
class CEnvSoundscapeTriggerable;

class CTriggerSoundscape;

// declarations / purview macros repeated from their home partition

// Return codes from SoundPlayed
enum MicrophoneResult_t
{
    MicrophoneResult_Ok = 0,
    MicrophoneResult_Swallow,       // The microphone swallowed the sound. Don't play it.
    MicrophoneResult_Remove,        // The microphone should be removed from the list of microphones.
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CEnvMicrophone : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvMicrophone > m_kindStamp{ this };
	DECLARE_CLASS( CEnvMicrophone, CPointEntity );

public:
	~CEnvMicrophone();

	void Spawn_Impl(void);
	void Activate_Impl(void);
	void OnRestore_Impl( void );
	void ActivateSpeaker( void );
	void Think_Impl(void);
	bool CanHearSound(CSound *pSound, float &flVolume);
	bool CanHearSound( int entindex, soundlevel_t soundlevel, float &flVolume, const Vector *pOrigin );

	void SetSensitivity( float flSensitivity );
	void SetMaxRange( float flMaxRange );
	void SetSpeakerName( string_t iszSpeakerName );
	void SetSpeaker( string_t iszSpeakerName, EHANDLE hSpeaker );

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetSpeakerName", .type = FIELD_STRING } ]] void InputSetSpeakerName( inputdata_t &inputdata );

	DECLARE_DATADESC();

	// Hook for the sound system to tell us when a sound's been played. Returns true if it's to swallow the passed in sound.
	static bool OnSoundPlayed( int entindex, const char *soundname, soundlevel_t soundlevel, 
		float flVolume, int iFlags, int iPitch, const Vector *pOrigin, float soundtime, std::vector< Vector >& soundorigins );

	static void OnSoundStopped( const char *soundname );

private:

	// Per-microphone notification that a sound has played.
	MicrophoneResult_t SoundPlayed( int entindex, const char *soundname, soundlevel_t soundlevel, 
		float flVolume, int iFlags, int iPitch, const Vector *pOrigin, float soundtime, std::vector< Vector >& soundorigins );

	void SoundStopped( const char *soundname );

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool		m_bDisabled;			// If true, the microphone will not measure sound.
	EHANDLE		m_hMeasureTarget;		// Point at which to measure sound level.
	[[= ks::reflect::Key{ .name = "SoundMask" } ]] int			m_nSoundMask;			// Which sound types we are interested in.
	[[= ks::reflect::Key{ .name = "Sensitivity" } ]] float		m_flSensitivity;		// 0 = deaf, 1 = default, 10 = maximum sensitivity
	[[= ks::reflect::Key{ .name = "SmoothFactor" } ]] float		m_flSmoothFactor;		// 0 = no smoothing of samples, 0.9 = maximum smoothing
	[[= ks::reflect::Key{ .name = "MaxRange" } ]] float		m_flMaxRange;			// Maximum sound hearing range, irrelevant of attenuation
	[[= ks::reflect::Key{ .name = "SpeakerName" } ]] string_t	m_iszSpeakerName;		// Name of a speaker to output any heard sounds through
	EHANDLE		m_hSpeaker;				// Speaker to output any heard sounds through
	bool		m_bAvoidFeedback;
	[[= ks::reflect::Key{ .name = "speaker_dsp_preset" } ]] int			m_iSpeakerDSPPreset;	// Speaker DSP preset to use when this microphone is enabled
	[[= ks::reflect::Key{ .name = "ListenFilter" } ]] string_t	m_iszListenFilter;
	CHandle<CBaseFilter>	m_hListenFilter;

	[[= ks::reflect::Key{ .name = "SoundLevel" } ]] COutputFloat m_SoundLevel;			// Fired when the sampled volume level changes.
	[[= ks::reflect::Key{ .name = "OnRoutedSound" } ]] COutputEvent m_OnRoutedSound;		// Fired when a sound has been played through our speaker
	[[= ks::reflect::Key{ .name = "OnHeardSound" } ]] COutputEvent m_OnHeardSound;		// Heard sound.

	char		m_szLastSound[256];
};





//=========================================================
// CSound - an instance of a sound in the world.
//=========================================================
class CSound
{
	DECLARE_SIMPLE_DATADESC();

public:
	bool	DoesSoundExpire() const;
	float	SoundExpirationTime() const;
	void	SetSoundOrigin( const Vector &vecOrigin ) { m_vecOrigin = vecOrigin; }
	const	Vector& GetSoundOrigin( void );
	const	Vector& GetSoundReactOrigin( void );
	bool	FIsSound( void );
	bool	FIsScent( void );
	bool	IsSoundType( int nSoundFlags ) const;
	int		SoundType( ) const;
	int		SoundContext() const;
	int		SoundTypeNoContext( ) const;
	int		Volume( ) const;
	float	OccludedVolume() { return m_iVolume * m_flOcclusionScale; }
	int		NextSound() const;
	void	Reset ( void );
	int		SoundChannel( void ) const;
	bool	ValidateOwner() const;

	EHANDLE	m_hOwner;				// sound's owner
	EHANDLE	m_hTarget;				// Sounds's target - an odd concept. For a gunfire sound, the target is the entity being fired at
	int		m_iVolume;				// how loud the sound is
	float	m_flOcclusionScale;		// How loud the sound is when occluded by the world. (volume * occlusionscale)
	int		m_iType;				// what type of sound this is
	int		m_iNextAudible;			// temporary link that NPCs use to build a list of audible sounds

private:
	void	Clear ( void );

	float	m_flExpireTime;	// when the sound should be purged from the list
	short	m_iNext;		// index of next sound in this list ( Active or Free )
	bool	m_bNoExpirationTime;
	int		m_ownerChannelIndex;

	Vector	m_vecOrigin;	// sound's location in space

	bool	m_bHasOwner;	// Lets us know if this sound was created with an owner. In case the owner goes null.

#ifdef DEBUG
	int		m_iMyIndex;		// debugging
#endif

	friend class CSoundEnt;
};

//=========================================================
// CSoundEnt - a single instance of this entity spawns when
// the world spawns. The SoundEnt's job is to update the 
// world's Free and Active sound lists.
//=========================================================
class CSoundEnt : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CSoundEnt > m_kindStamp{ this };

public:
	DECLARE_CLASS( CSoundEnt, CPointEntity );

	// Construction, destruction
	static bool InitSoundEnt();
	static void ShutdownSoundEnt();

	CSoundEnt();
	~CSoundEnt();

	void OnRestore_Impl();
	void Precache_Impl ( void );
	void Spawn_Impl( void );
	void Think_Impl( void );
	void Initialize ( void );
	int ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }

	static int		InsertSound ( int iType, const Vector &vecOrigin, int iVolume, float flDuration, CBaseEntity *pOwner = nullptr, int soundChannelIndex = SOUNDENT_CHANNEL_UNSPECIFIED, CBaseEntity *pSoundTarget = nullptr );
	static int		ActiveList( void );// return the head of the active list
	static CSound*	SoundPointerForIndex( int iIndex );// return a pointer for this index in the sound list
	static CSound*	GetLoudestSoundOfType( int iType, const Vector &vecEarPosition );
	static int		ClientSoundIndex ( edict_t *pClient );
	static void		FreeSound( int iSound );

	bool	IsEmpty( void );
	int		ISoundsInList ( int iListType );
	int		IAllocSound ( void );
	int		FindOrAllocateSound( CBaseEntity *pOwner, int soundChannelIndex );
	
private:
	static void		FreeSound ( int iSound, int iPrevious );
	static int		FreeList( void );// return the head of the free list

	int		m_iFreeSound;	// index of the first sound in the free sound list
	int		m_iActiveSound; // indes of the first sound in the active sound list
	int		m_cLastActiveSounds; // keeps track of the number of active sounds at the last update. (for diagnostic work)
	CSound	m_SoundPool[ MAX_WORLD_SOUNDS_MP ];
};




struct ss_update_t
{
	CBasePlayer *pPlayer;
	CEnvSoundscape	*pCurrentSoundscape;
	Vector		playerPosition;
	float		currentDistance;
	int			traceCount;
	bool		bInRange;
};

class CEnvSoundscape : public CServerOnlyEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvSoundscape > m_kindStamp{ this };
public:
	DECLARE_CLASS( CEnvSoundscape, CServerOnlyEntity );
	DECLARE_DATADESC();

	CEnvSoundscape();
	~CEnvSoundscape();

	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void Spawn_Impl( void );
	void Precache_Impl( void );
	void UpdateForPlayer( ss_update_t &update );
	void WriteAudioParamsTo( audioparams_t &audio );
	bool InRangeOfPlayer( CBasePlayer *pPlayer );
	void DrawDebugGeometryOverlays_Impl( void );

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ToggleEnabled", .type = FIELD_VOID } ]] void InputToggleEnabled( inputdata_t &inputdata );

	string_t GetSoundscapeName() const {return m_soundscapeName;}

private:

	bool IsEnabled( void ) const;
	void Disable( void );
	void Enable( void );

public:
	[[= ks::reflect::Key{ .name = "OnPlay" } ]] COutputEvent	m_OnPlay;
	[[= ks::reflect::Key{ .name = "radius" } ]] float	m_flRadius;
	string_t m_soundscapeName;
	int		m_soundscapeIndex;
	int		m_soundscapeEntityId;
	[[= ks::reflect::Key{ .name = "position7", .index = 7 } ]] [[= ks::reflect::Key{ .name = "position6", .index = 6 } ]] [[= ks::reflect::Key{ .name = "position5", .index = 5 } ]] [[= ks::reflect::Key{ .name = "position4", .index = 4 } ]] [[= ks::reflect::Key{ .name = "position3", .index = 3 } ]] [[= ks::reflect::Key{ .name = "position2", .index = 2 } ]] [[= ks::reflect::Key{ .name = "position1", .index = 1 } ]] [[= ks::reflect::Key{ .name = "position0", .index = 0 } ]] string_t m_positionNames[NUM_AUDIO_LOCAL_SOUNDS];
	
	// If this is set, then this soundscape ignores all its parameters and uses
	// those of this soundscape.
	CHandle<CEnvSoundscape> m_hProxySoundscape;

private:

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool	m_bDisabled;
};

class CEnvSoundscapeProxy : public CEnvSoundscape
{
	[[no_unique_address]] ks::kind_stamp< CEnvSoundscapeProxy > m_kindStamp{ this };
public:
	DECLARE_CLASS( CEnvSoundscapeProxy, CEnvSoundscape );
	DECLARE_DATADESC();

	CEnvSoundscapeProxy();
	void Activate_Impl();

	// Here just to stop it falling back to CEnvSoundscape's, and
	// printing bogus errors about missing soundscapes.
	void Precache_Impl() { return; }

private:
	[[= ks::reflect::Key{ .name = "MainSoundscapeName" } ]] string_t m_MainSoundscapeName;
};

class CTriggerSoundscape : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerSoundscape > m_kindStamp{ this };
public:
	~CTriggerSoundscape();
private:
public:
	DECLARE_CLASS( CTriggerSoundscape, CBaseTrigger );
	DECLARE_DATADESC();

	CTriggerSoundscape();

	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );

	void Spawn_Impl();
	void Activate_Impl();

	void PlayerUpdateThink();

private:
	CHandle<CEnvSoundscapeTriggerable> m_hSoundscape;
	[[= ks::reflect::Key{ .name = "soundscape" } ]] string_t m_SoundscapeName;

	std::vector< CBasePlayerHandle > m_spectators; // spectators in our volume
};

class CEnvSoundscapeTriggerable : public CEnvSoundscape
{
	[[no_unique_address]] ks::kind_stamp< CEnvSoundscapeTriggerable > m_kindStamp{ this };
friend class CTriggerSoundscape;

public:
	DECLARE_CLASS( CEnvSoundscapeTriggerable, CEnvSoundscape );

	CEnvSoundscapeTriggerable();
	
	// Overrides the base class's think and prevents it from running at all.
	void Think_Impl();

private:

	// Passed through from CTriggerSoundscape.
	void DelegateStartTouch( CBaseEntity *pEnt );
	void DelegateEndTouch( CBaseEntity *pEnt );
};


struct clusterSoundscapeList_t
{
	unsigned short	soundscapeCount;
	unsigned short	firstSoundscape;
};

class CSoundscapeSystem : public CAutoGameSystemPerFrame
{
public:
	CSoundscapeSystem( char const *name );

	// game system
	bool Init_Impl( void );
	void Shutdown_Impl( void );
	void FrameUpdatePostEntityThink_Impl( void );
	void LevelInitPreEntity_Impl( void );
	void LevelInitPostEntity_Impl();

	void AddSoundscapeFile( const char *filename );
	int	GetSoundscapeIndex( const char *pName );
	bool IsValidIndex( int index );

	void FlushSoundscapes( void );
	void AddSoundscapeEntity( CEnvSoundscape *pSoundscape );
	void RemoveSoundscapeEntity( CEnvSoundscape *pSoundscape );
	void PrintDebugInfo( void );

	void AddSoundscapeSounds( KeyValues *pSoundscape, int soundscapeIndex );
	void PrecacheSounds( int soundscapeIndex );

private:
	CStringRegistry							m_soundscapes;
	int										m_soundscapeCount;
	std::vector< CEnvSoundscape * >			m_soundscapeEntities;
	std::vector< clusterSoundscapeList_t >		m_soundscapesInCluster;
	std::vector< unsigned short >				m_soundscapeIndexList;
	int										m_activeIndex;
	std::vector< std::vector< std::string > >	m_soundscapeSounds;
};

extern CSoundscapeSystem g_SoundscapeSystem;


void DoSpark( CBaseEntity *ent, const Vector &location, int nMagnitude, int nTrailLength, bool bPlaySound, const Vector &vecDir );

class CAmbientGeneric : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CAmbientGeneric > m_kindStamp{ this };
public:
	DECLARE_CLASS( CAmbientGeneric, CPointEntity );

	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void Spawn_Impl( void );
	void Precache_Impl( void );
	void Activate_Impl( void );
	void RampThink( void );
	void InitModulationParms(void);
	void ComputeMaxAudibleDistance( );

	// Rules about which entities need to transmit along with me
	void SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );
	void UpdateOnRemove_Impl( void );

	void ToggleSound();
	void SendSound( SoundFlags_t flags );

	// Input handlers
	[[= ks::reflect::Input{ .name = "PlaySound", .type = FIELD_VOID } ]] void InputPlaySound( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StopSound", .type = FIELD_VOID } ]] void InputStopSound( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ToggleSound", .type = FIELD_VOID } ]] void InputToggleSound( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Pitch", .type = FIELD_FLOAT } ]] void InputPitch( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Volume", .type = FIELD_FLOAT } ]] void InputVolume( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FadeIn", .type = FIELD_FLOAT } ]] void InputFadeIn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FadeOut", .type = FIELD_FLOAT } ]] void InputFadeOut( inputdata_t &inputdata );

	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "radius" } ]] float m_radius;
	float m_flMaxRadius;
	soundlevel_t m_iSoundLevel;		// dB value
	dynpitchvol_t m_dpv;	

	bool m_fActive;		// only true when the entity is playing a looping sound
	bool m_fLooping;		// true when the sound played will loop

	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "message" } ]] string_t m_iszSound;			// Path/filename of WAV file to play.
	[[= ks::reflect::Key{ .name = "SourceEntityName" } ]] string_t m_sSourceEntName;
	EHANDLE m_hSoundSource;	// entity from which the sound comes
	int		m_nSoundSourceEntIndex; // In case the entity goes away before we finish stopping the sound...
};


