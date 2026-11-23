// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

module;
#include "bone_setup.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "server_class.h"
#include "BaseAnimatingOverlay.h"
#include "predictable_entity.h"
#include "studio.h"
#include "declare_class.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "irecipientfilter.h"
#include "responserules/response_types.h"
#include "vscript/ivscript.h"
#include "vscript_game.h"
#include "engine/IEngineTrace.h"
#include "iservernetworkable.h"
#include "string_t.h"
#include "vphysics_interface.h"
#include "baseplayer_shared.h"
#include "edict.h"
#include "datamap.h"
#include "dt_send.h"
#include "igameevents.h"
#include "localflexcontroller.h"
#include "eiface.h"
#include "shattersurfacetypes.h"
#include "modelentities.h"
#include "cached_file_data.h"
#include "ihandleentity.h"
#include "datamodel/dmattributetypes.h"
#include "vote_controller.h"
#include <ihltv.h>
#include <ihltvdirector.h>
#include "../../public/responserules/response_types.h"
#include "ai_criteria.h"
#include "responserules/rr_speechconcept.h"
#include "ai_speech.h"
#include "soundflags.h"
#include "const.h"
#include "baseentity_shared.h"
#include "game/server/iplayerinfo.h"
#include "input_device.h"
#include "vphysics/player_controller.h"
#include "baseentity.h"
#include "shareddefs.h"
#include "dt_recv.h"
#include "cmodel.h"
#include "bspfile.h"
#include "ispatialpartition.h"
#include "filesystem.h"
#include "vcollide_parse.h"
#include "vphysics/object_hash.h"
#include "vphysics/constraints.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "rope_shared.h"
#include "videocfg/videocfg.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "gamestringpool.h"
#include "props_shared.h"
#include "bone_accessor.h"

module ks.server:flex;

import std;
import ks.tier1.closed_set;
import ks.core.basetypes;
import ks.core.wchartypes;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.iplayeranimstate;
import ks.math.compressed_vector;
import ks.math.vector2d;
import ks.core.threadtools;
import ks.core.types;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.math.mathlib;
import ks.game.entitycore;
import ks.tier1.keyvalues;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.game.igamemovement;
import ks.core.vprof;
import ks.math.vmatrix;
import ks.game.postprocess_shared;
import ks.core.platform;
import std.compat;
import ks.math.ssequaternion;
import ks.tier1.map_ops;
import ks.core.numeric;
import ks.tier1.interfaces;
import ks.tier1.exprevaluator;
import ks.tier1.icvar;
import ks.tier1.playerid;
import ks.tier1.envelope;
import ks.tier1.strtools;
import ks.core.color;
import ks.core.dbg;
import ks.tier1.memstack;
import ks.core.random;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.tier1.bitbuf;
import ks.tier1.registry;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import :animating;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :game_system;
import :shared_defs;

using namespace ::ks::reflect;


// declarations / purview macros repeated from their home partition

//-----------------------------------------------------------------------------
// Purpose:  A .vfe referenced by a scene during .vcd playback
//-----------------------------------------------------------------------------
class CFlexSceneFile
{
public:
	enum
	{
		MAX_FLEX_FILENAME = 128,
	};

	char			filename[ MAX_FLEX_FILENAME ];
	void			*buffer;
};

EXTERN_SEND_TABLE(DT_BaseFlex);











//
// we should get rid of all the other cyclers and replace them with this.
//
class CGenericFlexCycler : public CFlexCycler
{
	[[no_unique_address]] ks::kind_stamp< CGenericFlexCycler > m_kindStamp{ this };
public:
	DECLARE_CLASS( CGenericFlexCycler, CFlexCycler );

	void Spawn_Impl( void ) { GenericCyclerSpawn( (char *)STRING( GetModelName() ), Vector(-16, -16, 0), Vector(16, 16, 72) ); }
};







bool GetWorldFogParams( CBaseCombatCharacter *character, fogparams_t &fog );




// Purpose: An event queue of AI concepts that dispatches them to appropriate characters.

inline constexpr auto AI_RESPONSE_QUEUE_SIZE = 64;

void CResponseQueue::CDeferredResponse::Init(const AIConcept_t &conc, const AI_CriteriaSet * __restrict__ contexts, float dtime, const CFollowupTargetSpec_t &target, CBaseEntity *pIssuer )
{
	m_concept = conc;
	m_fDispatchTime = dtime;
	/*
	m_iTargetType = targetType;
	m_hTarget =  handle ;
	*/
	m_Target = target;
	m_hIssuer = pIssuer;
	DeferContextsFromCriteriaSet(m_contexts, contexts);
}

// The wrapper game system that contains a response queue, and ticks it each frame.

class CResponseQueueManager : public CAutoGameSystemPerFrame
{
public:
	CResponseQueueManager(char const *name);
	~CResponseQueueManager(void);
	void Shutdown_Impl();
	void FrameUpdatePostEntityThink_Impl( void );
	void LevelInitPreEntity_Impl( void );

	inline CResponseQueue *GetQueue(void) { contract_assert( m_pQueue ); return m_pQueue; }

protected:
	CResponseQueue *m_pQueue;
};

// Valid if the target type enum is within bounds. Furthermore if it 
// specifies a specific entity, that handle must be valid.
bool CResponseQueue::CFollowupTargetSpec_t::IsValid( void ) const
{
	if (m_iTargetType >= kDRT_MAX) 
		return false;
	if (m_iTargetType < 0) 
		return false;
	if (m_iTargetType == kDRT_SPECIFIC && !m_hHandle.IsValid())
		return false;

	return true;
}

extern CResponseQueueManager g_ResponseQueueManager;

// Handy global helper funcs

/// Automatically queue up speech to happen immediately -- calls straight through to response rules add
inline void QueueSpeak( const AIConcept_t &conc,					///< concept name to say
					    const CResponseQueue::CFollowupTargetSpec_t& targetspec,	///< kDRT_ANY, kDRT_ALL, etc
						CBaseEntity *pIssuer = nullptr					///< if specifying ANY or ALL, use this to specify the one you *don't* want to speak
						)
{
	return g_ResponseQueueManager.GetQueue()->Add( conc, nullptr, 0.0f, targetspec, pIssuer );
}

/// Automatically queue up speech to happen immediately -- calls straight through to response rules add
inline void QueueSpeak( const AIConcept_t &conc,					///< concept name to say
					    const CResponseQueue::CFollowupTargetSpec_t& targetspec,	///< kDRT_ANY, kDRT_ALL, etc
						const AI_CriteriaSet &criteria,				///< criteria to pass in
					    CBaseEntity *pIssuer = nullptr					///< if specifying ANY or ALL, use this to specify the one you *don't* want to speak
					   )
{
	return g_ResponseQueueManager.GetQueue()->Add( conc, &criteria, 0.0f, targetspec, pIssuer );
}

/// Automatically queue up speech to happen immediately -- calls straight through to response rules add
inline void QueueSpeak( const AIConcept_t &conc,					///< concept name to say
					   const EHANDLE &target,						///< which entity shall speak
					   float delay,									///< how far in the future to speak
					   const AI_CriteriaSet &criteria,				///< criteria to pass in
					   CBaseEntity *pIssuer = nullptr )
{
	return g_ResponseQueueManager.GetQueue()->Add( conc, &criteria, gpGlobals->curtime + delay,
		CResponseQueue::CFollowupTargetSpec_t(target), pIssuer );
}

//-----------------------------------------------------------------------------

extern CAI_TimedSemaphore g_AIFriendliesTalkSemaphore;

extern CAI_TimedSemaphore g_AIFoesTalkSemaphore;

//-----------------------------------------------------------------------------
// Basic speech system types
//-----------------------------------------------------------------------------

//-------------------------------------
// Constants

const float AIS_NO_DELAY  		= 0;

const soundlevel_t AIS_DEF_SNDLVL 	 	= SNDLVL_TALKING;

inline constexpr auto AI_NULL_CONCEPT = nullptr;

inline constexpr auto AI_NULL_SENTENCE = nullptr;

// Sentence prefix constants
inline constexpr auto AI_SP_SPECIFIC_SENTENCE = '!';

inline constexpr auto AI_SP_WAVFILE = '^';

inline constexpr auto AI_SP_SCENE_GROUP = '=';

inline constexpr auto AI_SP_SPECIFIC_SCENE = '?';

// @Note (toml 09-12-02): as scene groups are not currently implemented, the string is a semi-colon delimited list

// Designer overriding modifiers

//-------------------------------------

//-------------------------------------
// An id that represents the core meaning of a spoken phrase,
// eventually to be mapped to a sentence group or scene

inline bool CompareConcepts( AIConcept_t c1, AIConcept_t c2 )
{
	return c1.m_iConcept == c2.m_iConcept;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
extern ResponseRules::IResponseSystem *g_pResponseSystem;

template <class BASE_NPC>
inline ResponseRules::IResponseSystem *CAI_ExpresserHost<BASE_NPC>::GetResponseSystem_Impl()
{
	// Expressive NPC's use the general response system
	return g_pResponseSystem;
}

//-----------------------------------------------------------------------------

/// A shim under CAI_ExpresserHost you can use when deriving a new expresser
/// host type under CAI_BaseNPC. This does the extra step of declaring an m_pExpresser
/// member and initializing it from CreateComponents(). If your BASE_NPC class isn't
/// actually an NPC, then CreateComponents() never gets called and you won't have
/// an expresser created.
/// Note: you still need to add m_pExpresser to the Datadesc for your derived type.
/// This is because I couldn't figure out how to make a templatized datadesc declaration
/// that works generically on the template type.
template <class BASE_NPC, class EXPRESSER_TYPE>
class CAI_ExpresserHostWithData : public CAI_ExpresserHost<BASE_NPC>
{
	DECLARE_CLASS_NOFRIEND( CAI_ExpresserHostWithData, CAI_ExpresserHost<BASE_NPC> );

public:
	CAI_ExpresserHostWithData( ) : m_pExpresser(nullptr) {};

	CMultiplayer_Expresser *GetExpresser_Impl() { return m_pExpresser; }
	const CMultiplayer_Expresser *GetExpresser() const { return m_pExpresser; }

	bool 			CreateComponents()
	{
		return BaseClass::CreateComponents() &&	( CreateExpresser() != nullptr );
	}

protected:
	EXPRESSER_TYPE *CreateExpresser( void )
	{
		contract_assert( ( m_pExpresser == nullptr ) && "Tried to double-initialize expresser in %s\n" );
		m_pExpresser = new EXPRESSER_TYPE(this);
		if ( !m_pExpresser)
		{
			contract_assert( false && "Creating an expresser failed in %s\n" );
			return nullptr;
		}

		m_pExpresser->Connect(this);
		return m_pExpresser;
	}

	~CAI_ExpresserHostWithData( void )
	{
		delete m_pExpresser;
		m_pExpresser = nullptr;
	}

	EXPRESSER_TYPE *m_pExpresser;
};

/// response rules
namespace RR
{
	/// some applycontext clauses have operators preceding them,
	/// like ++1 which means "take the current value and increment it
	/// by one". These classes detect these cases and do the appropriate
	/// thing.
	class CApplyContextOperator
	{
	public:
		// the operators (one subclass each, the singletons below); Apply dispatches on it
		enum class Kind : unsigned char { Copy, Increment, Decrement, Toggle };

		inline CApplyContextOperator( int nSkipChars, Kind kind = Kind::Copy ) : m_nSkipChars(nSkipChars), m_kind(kind) {};

		/// perform whatever this operator does upon the given context value.
		/// Default op is simply to copy old to new.
		/// pOldValue should be the currently set value of the context. May be NULL meaning no prior value.
		/// pOperator the value that applycontext says to set
		/// pNewValue a pointer to a buffer where the real new value will be writ.
		/// returns true on success; false on failure (eg, tried to increment a
		/// non-numeric value).
		bool Apply( const char *pOldValue, const char *pOperator, char *pNewValue, int pNewValBufSize );
		bool Apply_Impl( const char *pOldValue, const char *pOperator, char *pNewValue, int pNewValBufSize );

		/// This is the function that should be called from outside,
		/// fed the input string, it'll select the right operator
		/// to apply.
		static CApplyContextOperator *FindOperator( const char *pContextString );

	protected:
		int m_nSkipChars; // how many chars to "skip" in the value string to get past the op specifier to the actual value
						  // eg, "++3" has a m_nSkipChars of 2, because the op string "++" is two characters.
		Kind m_kind;
	};

	class CIncrementOperator : public CApplyContextOperator
	{
	public:
		inline CIncrementOperator( int nSkipChars ) : CApplyContextOperator(nSkipChars, Kind::Increment) {};
		bool Apply_Impl( const char *pOldValue, const char *pOperator, char *pNewValue, int pNewValBufSize );
	};

	class CDecrementOperator : public CApplyContextOperator
	{
	public:
		inline CDecrementOperator( int nSkipChars ) : CApplyContextOperator(nSkipChars, Kind::Decrement) {};
		bool Apply_Impl( const char *pOldValue, const char *pOperator, char *pNewValue, int pNewValBufSize );
	};

	class CToggleOperator : public CApplyContextOperator
	{
	public:
		inline CToggleOperator( int nSkipChars ) : CApplyContextOperator(nSkipChars, Kind::Toggle) {};
		bool Apply_Impl( const char *pOldValue, const char *pOperator, char *pNewValue, int pNewValBufSize );
	};

	// the singleton operators
	extern CApplyContextOperator sm_OpCopy;

	extern CIncrementOperator sm_OpIncrement;

	extern CDecrementOperator sm_OpDecrement;

	extern CToggleOperator	  sm_OpToggle;
};




// runtime pitch shift and volume fadein/out structure

// NOTE: IF YOU CHANGE THIS STRUCT YOU MUST CHANGE THE SAVE/RESTORE VERSION NUMBER
// SEE BELOW (in the typedescription for the class)
typedef struct dynpitchvol
{
	// NOTE: do not change the order of these parameters 
	// NOTE: unless you also change order of rgdpvpreset array elements!
	int preset;

	int pitchrun;		// pitch shift % when sound is running 0 - 255
	int pitchstart;		// pitch shift % when sound stops or starts 0 - 255
	int spinup;			// spinup time 0 - 100
	int spindown;		// spindown time 0 - 100

	int volrun;			// volume change % when sound is running 0 - 10
	int volstart;		// volume change % when sound stops or starts 0 - 10
	int fadein;			// volume fade in time 0 - 100
	int fadeout;		// volume fade out time 0 - 100

	// Low Frequency Oscillator
	int	lfotype;		// 0) off 1) square 2) triangle 3) random
	int lforate;		// 0 - 1000, how fast lfo osciallates

	int lfomodpitch;	// 0-100 mod of current pitch. 0 is off.
	int lfomodvol;		// 0-100 mod of current volume. 0 is off.

	int cspinup;		// each trigger hit increments counter and spinup pitch

	int	cspincount;

	int pitch;			
	int spinupsav;
	int spindownsav;
	int pitchfrac;

	int vol;
	int fadeinsav;
	int fadeoutsav;
	int volfrac;

	int	lfofrac;
	int	lfomult;

} dynpitchvol_t;

inline constexpr auto SF_AMBIENT_SOUND_EVERYWHERE = 1;

inline constexpr auto SF_AMBIENT_SOUND_START_SILENT = 16;

inline constexpr auto SF_AMBIENT_SOUND_NOT_LOOPING = 32;

struct recentNPCSpeech_t
{
	float	time;
	char	name[ 512 ];
	char	sceneName[ 128 ];
};

int GetRecentNPCSpeech( recentNPCSpeech_t speech[ SPEECH_LIST_MAX_SOUNDS ] );

float InstancedScriptedScene( CBaseFlex *pActor, const char *pszScene,  EHANDLE *phSceneEnt = nullptr, float flPostDelay = 0.0f, bool bIsBackground = false, AI_Response *response = nullptr, bool bMultiplayer = false, IRecipientFilter *filter = nullptr );

float InstancedAutoGeneratedSoundScene( CBaseFlex *pActor, char const *soundname, EHANDLE *phSceneEnt = nullptr );

void StopScriptedScene( CBaseFlex *pActor, EHANDLE hSceneEnt );

void RemoveActorFromScriptedScenes( CBaseFlex *pActor, bool instancedscenesonly, bool nonidlescenesonly = false, const char *pszThisSceneOnly = nullptr );

void PauseActorsScriptedScenes( CBaseFlex *pActor, bool instancedscenesonly );

void ResumeActorsScriptedScenes( CBaseFlex *pActor, bool instancedscenesonly );

void QueueActorsScriptedScenesToResume( CBaseFlex *pActor, bool instancedscenesonly );

float GetSceneDuration( char const *pszScene );

int GetSceneSpeechCount( char const *pszScene );

void PrecacheInstancedScene( char const *pszScene );

HSCRIPT ScriptCreateSceneEntity( char const *pszScene );

char const *GetSceneFilename( CBaseEntity *ent );

void ReloadSceneFromDisk( CBaseEntity *ent );



