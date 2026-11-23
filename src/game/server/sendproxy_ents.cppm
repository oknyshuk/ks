// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "dt_send.h"
#include "edict.h"
#include "networkvar.h"
#include "studio.h"
#include "server_class.h"
#include "declare_class.h"
#include "eiface.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "closedcaptions.h"
#include "filesystem.h"
#include "irecipientfilter.h"
#include "soundchars.h"
#include "tier2/tier2_logging.h"
#include "usermessages_schema.h"
module ks.server:sendproxy_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.math.mathlib;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.vprof;
import ks.game.entity_cast;
import ks.math.compressed_vector;
import ks.math.ssemath;
import ks.math.vector;
import ks.tier1.strtools;
import ks.tier1.convar;
import ks.core.dbg;
import ks.core.platform;
import ks.math.vmatrix;
import ks.tier1.keyvalues;
import ks.math.vector2d;
import ks.core.cmdline;
import ks.core.color;
import ks.core.logging;
import ks.core.scratcharena;
import ks.tier1.cvar;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.intern_pool;
import ks.tier1.registry;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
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

struct SlideKeywordList_t
{
	char	szSlideKeyword[64];
};

bool AttenuateCaption( const char *token, const Vector& listener, std::vector< Vector >& soundorigins );

extern ConVar cc_showmissing;

extern bool g_bPermitDirectSoundPrecache;

class CCaptionRepeatMgr;
extern CCaptionRepeatMgr g_CaptionRepeats;

extern ConVar *g_pClosecaption;

void Hack_FixEscapeChars( char *str );

extern LoggingChannelID_t LOG_SND_EMITTERSYSTEM;

extern ConVar snd_sos_show_server_xmit;

extern ISoundEmitterSystemBase *soundemitterbase;

extern ConVar sv_soundemitter_trace;

extern ConVar sv_soundemitter_version;

void WaveTrace( char const *wavname, char const *funcname );

// The entity classes of sendproxy.cpp (their members are defined there), visible to :entity_kinds.
class CCaptionRepeatMgr
{
public:
	~CCaptionRepeatMgr();
private:
public:

	CCaptionRepeatMgr()
	{
	}

	bool CanEmitCaption( unsigned int hash );

	void Clear();

private:

	void RemoveCaptionsBefore( float t );

	struct CaptionItem_t
	{
		unsigned int	hash;
		float			realtime;

		static bool Less( const CaptionItem_t &lhs, const CaptionItem_t &rhs )
		{
			return lhs.hash < rhs.hash;
		}
	};

	std::map< unsigned int, float > m_rbCaptionHistory;
};


class CShadowControl : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CShadowControl > m_kindStamp{ this };
public:
	~CShadowControl();
private:
	[[= ks::reflect::NetTable{ .name = "DT_ShadowControl", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CShadowControl, CBaseEntity );

	CShadowControl();

	void Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	int  UpdateTransmitState_Impl();
	[[= ks::reflect::Input{ .name = "SetAngles", .type = FIELD_STRING } ]] void InputSetAngles( inputdata_t &inputdata );

	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

private:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] [[= ks::reflect::Key{ .name = "direction", .input = true } ]] ks::net::vec< Vector > m_shadowDirection{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Key{ .name = "color", .input = true } ]] ks::net::color<> m_shadowColor{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "distance" } ]] [[= ks::reflect::Key{ .name = "SetDistance", .input = true } ]] ks::net::var< float > m_flShadowMaxDist{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "disableallshadows" } ]] [[= ks::reflect::Key{ .name = "SetShadowsDisabled", .input = true } ]] ks::net::var< bool > m_bDisableShadows{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "enableshadowsfromlocallights" } ]] [[= ks::reflect::Key{ .name = "SetShadowsFromLocalLightsEnabled", .input = true } ]] ks::net::var< bool > m_bEnableLocalLightShadows{ this };
};

class CSkyboxSwapper : public CServerOnlyPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CSkyboxSwapper > m_kindStamp{ this };
public:
	~CSkyboxSwapper();
private:
	DECLARE_CLASS( CSkyboxSwapper, CServerOnlyPointEntity );
public:
	DECLARE_DATADESC();

	void Spawn_Impl( void );
	void Precache_Impl( void );

	[[= ks::reflect::Input{ .name = "Trigger", .type = FIELD_VOID } ]] void InputTrigger( inputdata_t &inputdata );

protected:
	[[= ks::reflect::Key{ .name = "SkyboxName" } ]] string_t m_iszSkyboxName;
};

class CSlideshowDisplay : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSlideshowDisplay > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CSlideshowDisplay();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SlideshowDisplay" } ]]
	static constexpr bool ks_class = true;

public:

	DECLARE_CLASS( CSlideshowDisplay, CBaseEntity );
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	~CSlideshowDisplay();

	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );

	int  UpdateTransmitState_Impl();
	void SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );

	void Spawn_Impl( void );
	void Precache_Impl( void );
	void OnRestore_Impl( void );

	void	ScreenVisible( bool bVisible );

	void	Disable( void );
	void	Enable( void );

	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetDisplayText", .type = FIELD_STRING } ]] void	InputSetDisplayText( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RemoveAllSlides", .type = FIELD_VOID } ]] void	InputRemoveAllSlides( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AddSlides", .type = FIELD_STRING } ]] void	InputAddSlides( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetMinSlideTime", .type = FIELD_FLOAT } ]] void	InputSetMinSlideTime( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetMaxSlideTime", .type = FIELD_FLOAT } ]] void	InputSetMaxSlideTime( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetCycleType", .type = FIELD_INTEGER } ]] void	InputSetCycleType( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetNoListRepeats", .type = FIELD_BOOLEAN } ]] void	InputSetNoListRepeats( inputdata_t &inputdata );

private:

	// Control panel
	void GetControlPanelInfo( int nPanelIndex, const char *&pPanelName );
	void GetControlPanelClassName( int nPanelIndex, const char *&pPanelName );
	void SpawnControlPanels( void );
	void RestoreControlPanels( void );
	void BuildSlideShowImagesList( void );

private:

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bEnabled{ this };

	[[= ks::reflect::Net{} ]] ks::net::string< 128 > m_szDisplayText{ this };

	[[= ks::reflect::Net{} ]] ks::net::string< 128 > m_szSlideshowDirectory{ this };
	[[= ks::reflect::Key{ .name = "directory" } ]] string_t	m_String_tSlideshowDirectory;

	std::vector< SlideKeywordList_t* >		m_SlideKeywordList;
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::array< unsigned char, 16 > m_chCurrentSlideLists{ this };

	[[= ks::reflect::Net{ .bits = 11, .low = 0.0f, .high = 20.0f } ]] [[= ks::reflect::Key{ .name = "minslidetime" } ]] ks::net::var< float > m_fMinSlideTime{ this };
	[[= ks::reflect::Net{ .bits = 11, .low = 0.0f, .high = 20.0f } ]] [[= ks::reflect::Key{ .name = "maxslidetime" } ]] ks::net::var< float > m_fMaxSlideTime{ this };

	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "cycletype" } ]] ks::net::var< int > m_iCycleType{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "nolistrepeats" } ]] ks::net::var< bool > m_bNoListRepeats{ this };

	[[= ks::reflect::Key{ .name = "width" } ]] int		m_iScreenWidth;
	[[= ks::reflect::Key{ .name = "height" } ]] int		m_iScreenHeight;

	bool	m_bDoFullTransmit;
};

class CSoundEmitterSystem : public CBaseGameSystem
{
public:
	~CSoundEmitterSystem();
private:
public:
	char const *Name_Impl() { return "CSoundEmitterSystem"; }

	bool			m_bLogPrecache;
	FileHandle_t	m_hPrecacheLogFile;
	ks::intern_pool m_PrecachedScriptSounds;
	std::vector< AsyncCaption_t > m_ServerCaptions;

public:
	CSoundEmitterSystem( char const *pszName );

	void LogPrecache( char const *soundname )
	{
		if ( !m_bLogPrecache )
			return;

		// Make sure we only show the message once
		if ( m_PrecachedScriptSounds.contains( soundname ) )
			return;

		if (m_hPrecacheLogFile == FILESYSTEM_INVALID_HANDLE)
		{
			StartLog();
		}

		m_PrecachedScriptSounds.intern( soundname );

		if (m_hPrecacheLogFile != FILESYSTEM_INVALID_HANDLE)
		{
			filesystem->Write("\"", 1, m_hPrecacheLogFile);
			filesystem->Write(soundname, V_strlen(soundname), m_hPrecacheLogFile);
			filesystem->Write("\"\n", 2, m_hPrecacheLogFile);
		}
		else
		{
			Warning( "Disabling precache logging due to file i/o problem!!!\n" );
			m_bLogPrecache = false;
		}
	}

	void StartLog()
	{
		m_PrecachedScriptSounds.clear();

		if ( !m_bLogPrecache )
			return;

		if ( FILESYSTEM_INVALID_HANDLE != m_hPrecacheLogFile )
		{
			return;
		}

		filesystem->CreateDirHierarchy("reslists", "DEFAULT_WRITE_PATH");

		// open the new level reslist
		char path[k_cMaxPath];
		V_snprintf(path, sizeof(path), "reslists\\%s.snd", gpGlobals->mapname.ToCStr() );
		m_hPrecacheLogFile = filesystem->Open(path, "wt", "MOD");
		if (m_hPrecacheLogFile == FILESYSTEM_INVALID_HANDLE)
		{
			Warning( "Unable to open %s for precache logging\n", path );
		}
	}

	void FinishLog()
	{
		if ( FILESYSTEM_INVALID_HANDLE != m_hPrecacheLogFile )
		{
			filesystem->Close( m_hPrecacheLogFile );
			m_hPrecacheLogFile = FILESYSTEM_INVALID_HANDLE;
		}

		m_PrecachedScriptSounds.clear();
	}

	void LoadServerCaptions()
	{
		m_ServerCaptions.clear(); m_ServerCaptions.shrink_to_fit();

		// Server keys off of english file!!!
		AddCaptionFile( "resource/closecaption_english.dat" );
		AddCaptionFile( "resource/subtitles_english.dat" );
	}

	// IServerSystem stuff
	bool Init_Impl()
	{
		contract_assert( soundemitterbase );
		m_bLogPrecache = CommandLine()->CheckParm( "-makereslists" ) ? true : false;
		g_pClosecaption = cvar->FindVar("closecaption");
		contract_assert( g_pClosecaption );

		LoadServerCaptions();

		return true;
	}

	void AddCaptionFile( const char *filename )
	{
		int searchPathLen = filesystem->GetSearchPath( "GAME", true, nullptr, 0 );
		ks::ScratchArena<> scratch;
		char *searchPaths = (char *)scratch.AllocBytes( searchPathLen + 1 );
		filesystem->GetSearchPath( "GAME", true, searchPaths, searchPathLen );

		for ( char *path = std::strtok( searchPaths, ";" ); path; path = strtok( nullptr, ";" ) )
		{

			char fullpath[MAX_PATH];
			V_snprintf( fullpath, sizeof( fullpath ), "%s%s", path, filename );
			V_FixSlashes( fullpath );
			V_strlower( fullpath );

			int idx = std::ssize( m_ServerCaptions ); m_ServerCaptions.emplace_back();
			AsyncCaption_t& entry = m_ServerCaptions[ idx  ];
			if ( !entry.LoadFromFile( fullpath ) )
			{
				m_ServerCaptions.erase( m_ServerCaptions.begin() + idx );
			}
			else
			{
				DevMsg( "Server: added caption file: %s\n", fullpath );
			}
		}
	}

	void Shutdown_Impl()
	{
		contract_assert( soundemitterbase );
		FinishLog();
	}

	void Flush()
	{
		Shutdown();
		soundemitterbase->Flush();
		Init();
	}

	void TraceEmitSound( int originEnt, char const *fmt, ... )
	{
		if ( sv_soundemitter_trace.GetInt() == -1 )
			return;

		if ( sv_soundemitter_trace.GetInt() != 0 && sv_soundemitter_trace.GetInt() != originEnt )
			return;

		std::va_list	argptr;
		char string[256];
		__builtin_va_start (argptr, fmt);
		V_vsnprintf( string, sizeof( string ), fmt, argptr );
		__builtin_va_end (argptr);

		// Spew to console
		Msg( "%s %s", CBaseEntity::IsServer() ? "(sv)" : "(cl)", string );
	}

	// Precache all wave files referenced in wave or rndwave keys
	void LevelInitPreEntity_Impl()
	{

		PreloadSounds();
		
		g_CaptionRepeats.Clear();
	}

	void PreloadSounds( void )
	{
		for ( int i=soundemitterbase->First(); i != soundemitterbase->InvalidIndex(); i=soundemitterbase->Next( i ) )
		{
			CSoundParametersInternal *pParams = soundemitterbase->InternalGetParametersForSound( i );
			if ( pParams->ShouldPreload() )
			{
				InternalPrecacheWaves( i );
			}
			if ( pParams->ShouldAutoCache() )
			{
				PrecacheScriptSound( soundemitterbase->GetSoundName( i ) );
			}
		}

		g_CaptionRepeats.Clear();
	}

	void LevelInitPostEntity_Impl()
	{
	}

	void LevelShutdownPostEntity_Impl()
	{

		FinishLog();

		g_CaptionRepeats.Clear();
	}
		
	void InternalPrecacheWaves( int soundIndex )
	{
		CSoundParametersInternal *internal = soundemitterbase->InternalGetParametersForSound( soundIndex );
		if ( !internal )
			return;

		int waveCount = internal->NumSoundNames();
		if ( !waveCount )
		{
			DevMsg( "CSoundEmitterSystem:  sounds.txt entry '%s' has no waves listed under 'wave' or 'rndwave' key!!!\n",
				soundemitterbase->GetSoundName( soundIndex ) );
		}
		else
		{
			g_bPermitDirectSoundPrecache = true;

			for( int wave = 0; wave < waveCount; wave++ )
			{
				CBaseEntity::PrecacheSound( soundemitterbase->GetWaveName( internal->GetSoundNames()[ wave ].symbol ) );
			}

			g_bPermitDirectSoundPrecache = false;
		}
	}

	void InternalPrefetchWaves( int soundIndex )
	{
		CSoundParametersInternal *internal = soundemitterbase->InternalGetParametersForSound( soundIndex );
		if ( !internal )
			return;

		int waveCount = internal->NumSoundNames();
		if ( !waveCount )
		{
			DevMsg( "CSoundEmitterSystem:  sounds.txt entry '%s' has no waves listed under 'wave' or 'rndwave' key!!!\n",
				soundemitterbase->GetSoundName( soundIndex ) );
		}
		else
		{
			for( int wave = 0; wave < waveCount; wave++ )
			{
				CBaseEntity::PrefetchSound( soundemitterbase->GetWaveName( internal->GetSoundNames()[ wave ].symbol ) );
			}
		}
	}

	void PrecacheSOSScriptSounds( KeyValues *pRootKV )
	{
		if ( !pRootKV )
			return;

		// iterate through all values
		for ( KeyValues *pValue = pRootKV->GetFirstValue(); pValue; pValue = pValue->GetNextValue() )
		{
			const char *pName = pValue->GetName();
			if ( pName && !V_stricmp( pName, "entry_name" ) )
			{
				const char *pScriptName = pValue->GetString();
				if ( pScriptName && pScriptName[0] )
				{
					PrecacheScriptSound( pScriptName );
				}
			}
		}

		// iterate and recurse into each true subkey
		for ( KeyValues *pSubKey = pRootKV->GetFirstTrueSubKey(); pSubKey; pSubKey = pSubKey->GetNextTrueSubKey() )
		{
			PrecacheSOSScriptSounds( pSubKey );
		}
	}

	HSOUNDSCRIPTHASH PrecacheScriptSound( const char *soundname )
	{
		HSOUNDSCRIPTHASH hash = soundemitterbase->HashSoundName( soundname );
		int soundIndex = soundemitterbase->GetSoundIndexForHash( hash );
		if ( !soundemitterbase->IsValidIndex( soundIndex ) )
		{
			if ( V_stristr( soundname, ".wav" ) || V_strstr( soundname, ".mp3" ) )
			{
				g_bPermitDirectSoundPrecache = true;
	
				CBaseEntity::PrecacheSound( soundname );
	
				g_bPermitDirectSoundPrecache = false;
				return SOUNDEMITTER_INVALID_HASH;
			}

			if ( soundname[ 0 ] )
			{
				static ks::intern_pool s_PrecacheScriptSoundFailures;

				// Make sure we only show the message once
				if ( !s_PrecacheScriptSoundFailures.contains( soundname ) )
				{
					Warning( "PrecacheScriptSound '%s' failed, no such sound script entry\n", soundname );
					s_PrecacheScriptSoundFailures.intern( soundname );
				}
			}
			return SOUNDEMITTER_INVALID_HASH;
		}

		LogPrecache( soundname );

		// recursively descend into possible operator stacks to precache all their script sounds
		CSoundParametersInternal *pInternal = soundemitterbase->InternalGetParametersForSound( soundIndex );
		if ( pInternal && !pInternal->HasCached() )
		{
			pInternal->SetCached( true );
			PrecacheSOSScriptSounds( pInternal->GetOperatorsKV() );
		}

		InternalPrecacheWaves( soundIndex );
		return hash;	
	}

	void PrefetchScriptSound( const char *soundname )
	{
		int soundIndex = soundemitterbase->GetSoundIndex( soundname );
		if ( !soundemitterbase->IsValidIndex( soundIndex ) )
		{
			if ( V_stristr( soundname, ".wav" ) || V_strstr( soundname, ".mp3" ) )
			{
				CBaseEntity::PrefetchSound( soundname );
			}
			return;
		}

		InternalPrefetchWaves( soundIndex );
	}
public:

	// utility for cracking parameters
	bool GetSoundEntryParameters( int entindex,  const EmitSound_t & ep, CSoundParameters & params, HSOUNDSCRIPTHASH& handle )
	{
		// Try to deduce the actor's gender
		gender_t gender = GENDER_NONE;
		CBaseEntity *ent = CBaseEntity::Instance( entindex );
		if ( ent )
		{
			char const *actorModel = STRING( ent->GetModelName() );
			gender = soundemitterbase->GetActorGender( actorModel );
		}

		if ( !soundemitterbase->GetParametersForSoundEx( ep.m_pSoundName, handle, params, gender, true ) )
		{
			return false;
		}

		if ( !params.soundname[0] )
			return false;

		if ( !V_strncasecmp( params.soundname, "vo", 2 ) &&
			!( params.channel == CHAN_STREAM ||
			params.channel == CHAN_VOICE ) &&
			params.m_nSoundEntryVersion < 2 )
		{
			DevMsg( "EmitSound:  Voice wave file %s doesn't specify CHAN_VOICE or CHAN_STREAM for sound %s\n",
				params.soundname, ep.m_pSoundName );
		}

		// handle SND_CHANGEPITCH/SND_CHANGEVOL and other sound flags.etc.
		if( ( ep.m_nFlags & SND_CHANGE_PITCH ) || ( ep.m_nFlags & SND_OVERRIDE_PITCH ) )
		{
			params.pitch = ep.m_nPitch;
		}

		if( ep.m_nFlags & SND_CHANGE_VOL )
		{
			params.volume = ep.m_flVolume;
		}

		bool bSwallowed = CEnvMicrophone::OnSoundPlayed( 
			entindex, 
			params.soundname, 
			params.soundlevel, 
			params.volume, 
			ep.m_nFlags, 
			params.pitch, 
			ep.m_pOrigin, 
			ep.m_flSoundTime,
			ep.m_UtlVecSoundOrigin );

		if ( bSwallowed )
			return false;
		return true;
	}

	// spew utility
	void TraceEmitSoundEntry( int handle, const char *pSoundEntryName, CSoundParameters &pSoundParams, int nSeed )
	{

		if( !snd_sos_show_server_xmit.GetInt() )
		{
			return;
		}

		Log_Msg( LOG_SND_EMITTERSYSTEM, Color( 180, 180, 256, 255 ), "Server: Emitting SoundEntry: %i : %s : %s : operators: %s : seed: %i\n", handle, pSoundEntryName, pSoundParams.soundname, pSoundParams.m_pOperatorsKV ? "true" : "false", nSeed );

	}
	// spew utility
	void TraceEmitSoundEntry( HSOUNDSCRIPTHASH handle, const char *pSoundEntryName, const char *pSoundFileName )
	{

		if( !snd_sos_show_server_xmit.GetInt() )
		{
			return;
		}
		Log_Msg( LOG_SND_EMITTERSYSTEM, Color( 180, 180, 256, 255 ), "Server: Emitting SoundEntry: %i : %s : %s\n", handle, pSoundEntryName, pSoundFileName );

	}

	//
	// emitting via a "SoundEntry" as opposed to the actual "SoundFile"
	// ep.m_pSoundName = a "SoundEntry" string
	//
	int EmitSoundByHandle( IRecipientFilter& filter, int entindex, const EmitSound_t & ep, HSOUNDSCRIPTHASH& handle )
	{
		// Whether the important params have come from code, defaults or the
		// script, we emit using them to stay backwards compatible.
		// It is possible, however, to override these values via the script
		// entries.

		CSoundParameters params;
		if( !GetSoundEntryParameters( entindex, ep, params, handle ) )
		{
			return 0;
		}

		// NOTE: This is probably 

		// sound precaching? 
		// NOTE: do something about this, should be irrelevant here
		// because we'll select our actual sound on the other side

		// calculating start time from param.delay_msec
		// does this get moved or just replicated on client?
		float st = ep.m_flSoundTime;
		if ( !st && 
			params.delay_msec != 0 )
		{
			st = gpGlobals->curtime + (float)params.delay_msec / 1000.f;
		}

		// TERROR:
		double startTime = Plat_FloatTime();

		// are we actually treating as a "SoundEntry"?
		int nFlags = ep.m_nFlags;
		if(sv_soundemitter_version.GetInt() > 1 && params.m_nSoundEntryVersion > 1)
		{
			 nFlags |= SND_IS_SCRIPTHANDLE;
			
			 TraceEmitSoundEntry( handle, ep.m_pSoundName, params, params.m_nRandomSeed );

		}

		// Emit via server or client engine call

		// NOTE:  We must make a copy or else if the filter is owned by a SoundPatch, we'll end up destructively removing
		//  all players from it!!!!
		CRecipientFilter filterCopy;
		filterCopy.CopyFrom( (CRecipientFilter &)filter );
		
		// use the cracked script params
		int guid = enginesound->EmitSound( 
			filterCopy, 
			entindex, 
			params.channel,
			ep.m_pSoundName,    // gamesound
			handle,				// gamesound handle
			params.soundname,   // soundfile
			params.volume,
			(soundlevel_t)params.soundlevel,
			params.m_nRandomSeed,
			nFlags,
			params.pitch,
			ep.m_pOrigin,
			nullptr,
			&ep.m_UtlVecSoundOrigin,
			true,
			st,
			ep.m_nSpeakerEntity );

		// handle duration query
		// NOTE: This needs to be addressed for soundentry emission
		//
		if ( ep.m_pflSoundDuration )
		{
			double startTime = Plat_FloatTime();
			*ep.m_pflSoundDuration = enginesound->GetSoundDuration( params.soundname );
			float timeSpent = ( Plat_FloatTime() - startTime ) * 1000.0f;
			const float thinkLimit = 10.0f;
			if ( timeSpent > thinkLimit )
			{
				UTIL_LogPrintf( "getting sound duration for %s took %f milliseconds\n", params.soundname, timeSpent );
			}
		}
		
		//// --------------------------------------------------------
		// MattC?
		// TERROR:
		float timeSpent = ( Plat_FloatTime() - startTime ) * 1000.0f;
		const float thinkLimit = 50.0f;
		if ( timeSpent > thinkLimit )
		{
			UTIL_LogPrintf( "EmitSoundByHandle(%s) took %f milliseconds (server)\n",
				ep.m_pSoundName, timeSpent );
		}

		// Debug spew
		TraceEmitSound( entindex, "EmitSound:  '%s' emitted as '%s' (ent %i)\n",
			ep.m_pSoundName, params.soundname, entindex );

		// Don't caption modulations to the sound
		if ( !( ep.m_nFlags & ( SND_CHANGE_PITCH | SND_CHANGE_VOL ) ) )
		{
			EmitCloseCaption( filter, entindex, params, ep );
		}
		return guid;
	}

	//---------------------------------------------------------------------
	// Emits sound via a direct sound file reference, 
	//---------------------------------------------------------------------
	int EmitSoundBySoundFile( IRecipientFilter& filter, int entindex, const EmitSound_t & ep )
	{

		bool bSwallowed = CEnvMicrophone::OnSoundPlayed( 
			entindex, 
			ep.m_pSoundName, 
			ep.m_SoundLevel, 
			ep.m_flVolume, 
			ep.m_nFlags, 
			ep.m_nPitch, 
			ep.m_pOrigin, 
			ep.m_flSoundTime,
			ep.m_UtlVecSoundOrigin );
		if ( bSwallowed )
			return 0;

		// Emission by soundfile is typically because the calling code has 
		// already cracked the soundscript, loaded it's parameters and altered some.
		// However, we want to retain BOTH the calling code's parameters
		// AND the soundscript handle so that we have ALL the data for processing.
		//
		// if this has been updated to include soundscript handle, we can tell
		// by the soundentry version and a valid soundscript handle. We flag it
		// and add the data to transmission.
		//
		int nFlags = ep.m_nFlags;
		const char *pSoundEntryName = ep.m_pSoundName;
		if( ep.m_hSoundScriptHash != SOUNDEMITTER_INVALID_HASH &&
			ep.m_nSoundEntryVersion > 1 &&
			sv_soundemitter_version.GetInt() > 1 )
		{
			// reget original soundentry name
			pSoundEntryName = soundemitterbase->GetSoundName( ep.m_hSoundScriptHash );
			nFlags |= SND_IS_SCRIPTHANDLE;
			TraceEmitSoundEntry( ep.m_hSoundScriptHash, pSoundEntryName, ep.m_pSoundName );

		}

		// TERROR:
		double startTime = Plat_FloatTime();
		if ( ep.m_bWarnOnDirectWaveReference && 
			V_stristr( ep.m_pSoundName, ".wav" ) )
		{
			WaveTrace( ep.m_pSoundName, "Emitsound" );
		}

		// NOTE:  We must make a copy or else if the filter is owned by a SoundPatch, we'll end up destructively removing
		//  all players from it!!!!
		CRecipientFilter filterCopy;
		filterCopy.CopyFrom( (CRecipientFilter &)filter );

		// THIS FUNCTION IS SUFFICIENT FOR PORTAL2 SPECIFIC CIRCUMSTANCES
		// AND MAY OR MAY NOT FUNCTION AS EXPECTED WHEN USED WITH MULTIPLE
		// SPLITSCREEN CLIENTS NETWORKED TOGETHER, ETC.
		
		// Emit sound via direct soundfile reference, unless tagged as a soundentry
		int nGuid = enginesound->EmitSound( 
			filterCopy, 
			entindex, 
			ep.m_nChannel,
			pSoundEntryName,
			ep.m_hSoundScriptHash,
			ep.m_pSoundName, 
			ep.m_flVolume, 
			ep.m_SoundLevel, 
			0 ,
			nFlags, 
			ep.m_nPitch, 
			ep.m_pOrigin,
			nullptr, 
			&ep.m_UtlVecSoundOrigin,
			true, 
			ep.m_flSoundTime,
			ep.m_nSpeakerEntity );

		//// -------------------------------------------------------------------
		if ( ep.m_pflSoundDuration )
		{
			// TERROR:
			UTIL_LogPrintf( "getting wav duration for %s\n", ep.m_pSoundName );
			CVProfScope _( "CSoundEmitterSystem::EmitSound GetSoundDuration (calls engine)", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
			*ep.m_pflSoundDuration = enginesound->GetSoundDuration( ep.m_pSoundName );
		}

		TraceEmitSound( entindex, "%f EmitSound:  Raw wave emitted '%s' (ent %i) (vol %f)\n",
			gpGlobals->curtime, ep.m_pSoundName, entindex, ep.m_flVolume );

		// TERROR:
		float timeSpent = ( Plat_FloatTime() - startTime ) * 1000.0f;
		const float thinkLimit = 50.0f;
		if ( timeSpent > thinkLimit )
		{
			UTIL_LogPrintf( "CSoundEmitterSystem::EmitSound(%s) took %f milliseconds (server)\n",
				ep.m_pSoundName, timeSpent );
		}
		return nGuid;
	}

	//
	// Checks for direct soundfile reference and splits to either gamesound handle
	// based emission or direct soundfile emission
	//
	int EmitSound( IRecipientFilter& filter, int entindex, const EmitSound_t & ep )
	{
		CVProfScope _( "CSoundEmitterSystem::EmitSound (calls engine)", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

		// Is this a direct soundfile reference or pre-parameterized call?
		if ( ep.m_pSoundName && 
			( V_stristr( ep.m_pSoundName, ".wav" ) || 
			  V_stristr( ep.m_pSoundName, ".mp3" ) || 
			  ep.m_pSoundName[0] == '!' ))
		{
			return EmitSoundBySoundFile(filter, entindex, ep);
		}
		
		// handle as a script sound entry
		if ( ep.m_hSoundScriptHash == SOUNDEMITTER_INVALID_HASH )
		{
			ep.m_hSoundScriptHash = soundemitterbase->HashSoundName( ep.m_pSoundName );
		}

		return EmitSoundByHandle( filter, entindex, ep, ep.m_hSoundScriptHash );
	}

	void EmitCloseCaption( IRecipientFilter& filter, int entindex, bool fromplayer, char const *token, std::vector< Vector >& originlist, float duration, bool warnifmissing /*= false*/, bool bForceSubtitle = false )
	{
		// Don't use dedicated closecaption ConVar since it will prevent remote clients from getting captions.
		// Okay to use it in SP, since it's the same ConVar, not the FCVAR_USERINFO one
		if ( gpGlobals->maxClients == 1 &&
			!g_pClosecaption->GetBool())
		{
			return;
		}

		// A negative duration means fill it in from the wav file if possible
		if ( duration < 0.0f )
		{
			char const *wav = soundemitterbase->GetWavFileForSound( token, GENDER_NONE );
			if ( wav )
			{
				duration = enginesound->GetSoundDuration( wav );
			}
			else
			{
				duration = 2.0f;
			}
		}

		char lowercase[ 256 ];
		V_strncpy( lowercase, token, sizeof( lowercase ) );
		V_strlower( lowercase );
		if ( V_strstr( lowercase, "\\" ) )
		{
			Hack_FixEscapeChars( lowercase );
		}

		// NOTE:  We must make a copy or else if the filter is owned by a SoundPatch, we'll end up destructively removing
		//  all players from it!!!!
		CRecipientFilter filterCopy;
		filterCopy.CopyFrom( (CRecipientFilter &)filter );

		// Captions only route to host player (there is only one closecaptioning HUD)
		filterCopy.RemoveSplitScreenPlayers();

		if ( !bForceSubtitle )
		{
			// Remove any players who don't want close captions
			CBaseEntity::RemoveRecipientsIfNotCloseCaptioning( (CRecipientFilter &)filterCopy );
		}

		{
			if ( filterCopy.GetRecipientCount() > 0 )
			{
				int c = filterCopy.GetRecipientCount();
				for ( int i = c - 1 ; i >= 0; --i )
				{
					CBasePlayer *player = UTIL_PlayerByIndex( filterCopy.GetRecipientIndex( i ) );
					if ( !player )
						continue;

					Vector playerOrigin = player->GetAbsOrigin();
					soundlevel_t iSoundlevel = soundemitterbase->LookupSoundLevel( lowercase );

					if ( !bForceSubtitle && ( iSoundlevel != SNDLVL_NONE ) && AttenuateCaption( lowercase, playerOrigin, originlist ) )
					{
						filterCopy.RemoveRecipient( player );
					}
				}
			}
		}
		// Anyone left?
		if ( filterCopy.GetRecipientCount() > 0 )
		{

			char lowercase_nogender[ 256 ];
			V_strncpy( lowercase_nogender, lowercase, sizeof( lowercase_nogender ) );
			bool bTriedGender = false;

			CBaseEntity *pActor = CBaseEntity::Instance( entindex );
			if ( pActor )
			{
				char const *pszActorModel = STRING( pActor->GetModelName() );
				gender_t gender = soundemitterbase->GetActorGender( pszActorModel );

				if ( gender == GENDER_MALE )
				{
					V_strncat( lowercase, "_male", sizeof( lowercase ), COPY_ALL_CHARACTERS );
					bTriedGender = true;
				}
				else if ( gender == GENDER_FEMALE )
				{ 
					V_strncat( lowercase, "_female", sizeof( lowercase ), COPY_ALL_CHARACTERS );
					bTriedGender = true;
				}
			}

			unsigned int hash = 0u;
			bool bFound = GetCaptionHash( lowercase, true, hash );

			// if not found, try the no-gender version
			if ( !bFound && bTriedGender )
			{
				bFound = GetCaptionHash( lowercase_nogender, true, hash );
			}

			if ( bFound )
			{
				if ( g_CaptionRepeats.CanEmitCaption( hash ) )
				{
					if ( bForceSubtitle )
					{
						ks::net::CCSUsrMsg_CloseCaptionDirect msg;
						msg.hash = hash;
						msg.duration = clamp( (int)( duration * 10.0f ), 0, 65535 );
						msg.from_player = fromplayer ? 1 : 0;

						// Send forced caption and duration hint down to client
						SendUserMessage( filterCopy, ks::net::CS_UM_CloseCaptionDirect, msg );						
					}
					else
					{
						ks::net::CCSUsrMsg_CloseCaption msg;
						msg.hash = hash;
						msg.duration = clamp( (int)( duration * 10.0f ), 0, 65535 );
						msg.from_player = fromplayer ? 1 : 0;

						// Send caption and duration hint down to client						
						SendUserMessage( filterCopy, ks::net::CS_UM_CloseCaption, msg );
					}
				}
			}
		}
	}

	void EmitCloseCaption( IRecipientFilter& filter, int entindex, const CSoundParameters & params, const EmitSound_t & ep )
	{
		// Don't use dedicated closecaption ConVar since it will prevent remote clients from getting captions.
		// Okay to use it in SP, since it's the same ConVar, not the FCVAR_USERINFO one
		if ( gpGlobals->maxClients == 1 &&
			!g_pClosecaption->GetBool())
		{
			return;
		}

		bool bForceSubtitle = false;

		if ( TestSoundChar( params.soundname, CHAR_SUBTITLED ) )
		{
			bForceSubtitle = true;
		}

		if ( !bForceSubtitle && !ep.m_bEmitCloseCaption )
		{
			return;
		}

		// NOTE:  We must make a copy or else if the filter is owned by a SoundPatch, we'll end up destructively removing
		//  all players from it!!!!
		CRecipientFilter filterCopy;
		filterCopy.CopyFrom( (CRecipientFilter &)filter );

		if ( !bForceSubtitle )
		{
			// Remove any players who don't want close captions
			CBaseEntity::RemoveRecipientsIfNotCloseCaptioning( (CRecipientFilter &)filterCopy );
		}

		// Anyone left?
		if ( filterCopy.GetRecipientCount() <= 0 )
		{
			return;
		}

		float duration = 0.0f;
		if ( ep.m_pflSoundDuration )
		{
			duration = *ep.m_pflSoundDuration;
		}
		else
		{
			duration = enginesound->GetSoundDuration( params.soundname );
		}

		bool fromplayer = false;
		CBaseEntity *ent = CBaseEntity::Instance( entindex );
		if ( ent )
		{
			while ( ent )
			{
				if ( ent->IsPlayer() )
				{
					fromplayer = true;
					break;
				}

				ent = ent->GetOwnerEntity();
			}
		}
		EmitCloseCaption( filter, entindex, fromplayer, ep.m_pSoundName, ep.m_UtlVecSoundOrigin, duration, ep.m_bWarnOnMissingCloseCaption, bForceSubtitle );
	}

	void EmitAmbientSoundAsEntry(CSoundParameters &params, int entindex, const Vector& origin, const char *soundname, float flVolume, int iFlags, int iPitch, float soundtime /*= 0.0f*/, float *duration /*=NULL*/ )
	{
		EmitSound_t ep ;
		ep.m_nChannel = CHAN_STATIC;
		ep.m_pSoundName = soundname;
		ep.m_flVolume = flVolume;
		ep.m_SoundLevel = params.soundlevel;
		ep.m_nFlags = iFlags;
		ep.m_nPitch = iPitch;
		ep.m_pOrigin = &origin;
		ep.m_flSoundTime = soundtime;
		ep.m_pflSoundDuration = duration;
//		ep.	m_bEmitCloseCaption = true;
//			m_bWarnOnMissingCloseCaption = false;
//			m_bWarnOnDirectWaveReference = false;
//			m_nSpeakerEntity = -1;
			// if sound is tagged as version 2 or higher this will be treated as a soundentry!
		ep.m_hSoundScriptHash = params.m_hSoundScriptHash;
		ep.m_nSoundEntryVersion = params.m_nSoundEntryVersion;

		// send sound to all active players
		CReliableBroadcastRecipientFilter filter;

		EmitSoundByHandle( filter, entindex, ep, params.m_hSoundScriptHash );
	}

	void EmitAmbientSound( int entindex, const Vector& origin, const char *soundname, float flVolume, int iFlags, int iPitch, float soundtime /*= 0.0f*/, float *duration /*=NULL*/ )
	{
		// Pull data from parameters
		CSoundParameters params;

		if ( !soundemitterbase->GetParametersForSound( soundname, params, GENDER_NONE ) )
		{
			return;
		}

		// hijack if it's a new style sound
		if( params.m_hSoundScriptHash != SOUNDEMITTER_INVALID_HASH && params.m_nSoundEntryVersion > 1 )
		{
			EmitAmbientSoundAsEntry( params, entindex, origin, soundname, flVolume, iFlags, iPitch, soundtime, duration );
			return;
		}

		if( iFlags & SND_CHANGE_PITCH )
		{
			params.pitch = iPitch;
		}

		if( iFlags & SND_CHANGE_VOL )
		{
			params.volume = flVolume;
		}

		engine->EmitAmbientSound(entindex, origin, params.soundname, params.volume, params.soundlevel, iFlags, params.pitch, soundtime );

		bool needsCC = !( iFlags & ( SND_STOP | SND_CHANGE_VOL | SND_CHANGE_PITCH ) );

		float soundduration = 0.0f;
		
		if ( duration
			)
		{
			soundduration = enginesound->GetSoundDuration( params.soundname );
			if ( duration )
			{
				*duration = soundduration;
			}
		}

		TraceEmitSound( entindex, "EmitAmbientSound:  '%s' emitted as '%s' (ent %i)\n",
			soundname, params.soundname, entindex );

		// We only want to trigger the CC on the start of the sound, not on any changes or halting of the sound
		if ( needsCC )
		{
			CRecipientFilter filter;
			filter.AddAllPlayers();
			filter.MakeReliable();

			std::vector< Vector > dummy;
			EmitCloseCaption( filter, entindex, false, soundname, dummy, soundduration, false );
		}

	}

	void StopSoundByHandle( int entindex, const char *soundname, HSOUNDSCRIPTHASH& handle, bool bIsStoppingSpeakerSound = false )
	{
		if ( handle == SOUNDEMITTER_INVALID_HASH )
		{
			handle = soundemitterbase->HashSoundName( soundname );
		}

		int index = soundemitterbase->GetSoundIndexForHash( handle );

		CSoundParametersInternal *params = soundemitterbase->InternalGetParametersForSound( index );
		if ( !params )
		{
			return;
		}

		const char *pSoundEntryName = nullptr;
		if( params->GetSoundEntryVersion() > 1 &&
			sv_soundemitter_version.GetInt() > 1 )
		{
			// reget original soundentry name
			pSoundEntryName = soundemitterbase->GetSoundName( index );
			enginesound->StopSound( 
				entindex, 
				params->GetChannel(), 
				pSoundEntryName,
				handle );
			TraceEmitSoundEntry( handle, pSoundEntryName, soundname );
		}

		// HACK:  we have to stop all sounds if there are > 1 in the rndwave section...
		int c = params->NumSoundNames();
		for ( int i = 0; i < c; ++i )
		{
			char const *wavename = soundemitterbase->GetWaveName( params->GetSoundNames()[ i ].symbol );
			contract_assert( wavename );

			enginesound->StopSound( 
				entindex, 
				params->GetChannel(), 
				wavename );

			TraceEmitSound( entindex, "StopSound:  '%s' stopped as '%s' (ent %i)\n",
				soundname, wavename, entindex );

			if ( bIsStoppingSpeakerSound == false )
			{
				StopSpeakerSounds( wavename );
			}
		}

	}

	void StopSound( int entindex, const char *soundname )
	{
		HSOUNDSCRIPTHASH hash = SOUNDEMITTER_INVALID_HASH;
		StopSoundByHandle( entindex, soundname, hash );
	}

	void StopSound( int iEntIndex, int iChannel, const char *pSample, bool bIsStoppingSpeakerSound = false )
	{
		if ( pSample && ( V_stristr( pSample, ".wav" ) || V_stristr( pSample, ".mp3" ) || pSample[0] == '!' ) )
		{
			enginesound->StopSound( iEntIndex, iChannel, pSample );

			TraceEmitSound( iEntIndex, "StopSound:  Raw wave stopped '%s' (ent %i)\n",
				pSample, iEntIndex );
			if ( bIsStoppingSpeakerSound == false )
			{
				StopSpeakerSounds( pSample );
			}
		}
		else
		{
			// Look it up in sounds.txt and ignore other parameters
			StopSound( iEntIndex, pSample );
		}
	}

	void EmitAmbientSound( int entindex, const Vector &origin, const char *pSample, float volume, soundlevel_t soundlevel, int flags, int pitch, float soundtime /*= 0.0f*/, float *duration /*=NULL*/ )
	{
		std::vector< Vector > dummyorigins;

		// Loop through all registered microphones and tell them the sound was just played
		// NOTE: This means that pitch shifts/sound changes on the original ambient will not be reflected in the re-broadcasted sound
		bool bSwallowed = CEnvMicrophone::OnSoundPlayed( 
							entindex, 
							pSample, 
							soundlevel, 
							volume, 
							flags, 
							pitch, 
							&origin, 
							soundtime,
							dummyorigins );
		if ( bSwallowed )
			return;

		if ( pSample && ( V_stristr( pSample, ".wav" ) || V_stristr( pSample, ".mp3" )) )
		{
			engine->EmitAmbientSound( entindex, origin, pSample, volume, soundlevel, flags, pitch, soundtime );

			if ( duration )
			{
				*duration = enginesound->GetSoundDuration( pSample );
			}

			TraceEmitSound( entindex, "EmitAmbientSound:  Raw wave emitted '%s' (ent %i)\n",
				pSample, entindex );
		}
		else
		{
			EmitAmbientSound( entindex, origin, pSample, volume, flags, pitch, soundtime, duration );
		}
	}

	bool GetCaptionHash( char const *pchStringName, bool bWarnIfMissing, unsigned int &hash )
	{
		// hash the string, find in dictionary or return 0u if not there!!!
		std::vector< AsyncCaption_t >& directories = m_ServerCaptions;

		CaptionLookup_t search;
		search.SetHash( pchStringName );
		hash = search.hash;

		const CaptionLookup_t *pEntry = nullptr;
		for ( const AsyncCaption_t &directory : directories )
		{
			auto it = directory.m_CaptionDirectory.find( search );
			if ( it != directory.m_CaptionDirectory.end() )
			{
				pEntry = &*it;
				break;
			}
		}

		if ( !pEntry )
		{
			if ( bWarnIfMissing && cc_showmissing.GetBool() )
			{
				static std::set< unsigned int > s_MissingHashes;
				if ( s_MissingHashes.insert( hash ).second )
				{
					Msg( "Missing caption for %s\n", pchStringName );
				}
			}
			return false;
		}

		// Anything marked as L"" by content folks doesn't need to transmit either!!!
		if ( pEntry->length <= sizeof( wchar_t ) )
		{
			return false;
		}

		return true;
	}
	void StopSpeakerSounds( const char *wavename )	
	{
		// Stop sound on any speakers playing this wav name
		// but don't recurse in if this stopsound is happening on a speaker
		CEnvMicrophone::OnSoundStopped( wavename );
	}
};

