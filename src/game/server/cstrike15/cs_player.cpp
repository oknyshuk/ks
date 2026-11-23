// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "engine/IEngineTrace.h"
#include "game/client/viewport_panel_names.h"
#include "igameevents.h"
#include "irecipientfilter.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "shake.h"
#include "studio.h"
#include "tier2/resourceprecacher.h"
#include "usermessages_schema.h"
#include "vphysics/player_controller.h"
#include "vphysics_interface.h"
#include "../ai_activity.h"
#include "../ai_criteria.h"
#include "../baseentity.h"
#include "cs_gamerules.h"
#include "../reflect_datamap.h"
#include "../reflect_sendtable.h"
#include "../shareddefs.h"
#include "../util.h"
#include "csgo_limits.h"
#include "reflect_annotations.h"
#include "../predictable_entity.h"
module ks.server;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.platform;
import ks.core.random;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.game.cstrike15.cs_achievement_constants;
import ks.game.cstrike15.cs_achievementdefs;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.game.cstrike15.cstrike15_gcconstants;
import ks.game.cstrike15.playerdecals_signature;
import ks.game.in_buttons;
import ks.game.iplayeranimstate;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.bit_ops;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.exprevaluator;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.playerid;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import :shared_defs;
import :game_system;
import :entity_handle;
import :entity_io;
import :physics;
import :animating;
import :flex;
import :combat_character;
import :breakable;
import :brush;
import :env;
import :effects;
import :tempent;
import :logic;
import :player;
import :gamerules;
import :nav;
import :vscript_glue;
import :weapon_info;
import :entity_list;
import :props;
import :triggers;
import :entity;
import :sound;
import ks.game.ai_activity;
import :sharedvar;
import :reflect_fields;
import :cstrike15.Effects.chicken;
import :cstrike15.weapons;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.hostage.cs_simple_hostage;
import :phys_objects;
import :econ.econ_item_schema_minimal;
import :functors;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.map_ops;
import :cs_player_state;
import :entity_kinds;
import :cstrike15.cs_player_ents;
import :tempent_kinds;

CCSPlayer *ToCSPlayer( CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return nullptr;

	return entity_cast< CCSPlayer >( pEntity );
}

class BotProfile;
class CAnimationLayer;
class CBaseAnimating;
class CBaseAnimatingOverlay;
class CBaseCombatCharacter;
class CBaseCombatWeapon;
class CBaseEntity;
class CBasePlayer;
class CBaseTempEntity;
class CBaseViewModel;
class CCSBot;
class CCSBotManager;
class CCSPlayer;
class CCSWeaponInfo;
class CConfigurationForHighPriorityUseEntity_t;
class CEconItemAttributeDefinition;
class CEconItemDefinition;
class CEconItemView;
class CEconPersonaDataPublic;
class CEffectData;
class CHintMessageQueue;
class CHostage;
class CItem;
class CNavArea;
class CPaintKit;
class CRecipientFilter;
class CTakeDamageInfo;
class CTeam;
class CUserCmd;
class CWeaponCSBase;
class CWorld;
struct animevent_t;
struct inputdata_t;

using namespace ::ks::reflect;

// Purpose: Player for HL1.

//#include "weapon_carriable_item.h"
//#include "particle_parse.h"

// HPE TEMP - REMOVE WHEN DONE TESTING

// Minimum interval between rate-limited commands that players can run.

void TE_RadioIcon( IRecipientFilter& filter, float delay, CBaseEntity *pPlayer );

// -------------------------------------------------------------------------------- //
// Classes
// -------------------------------------------------------------------------------- //

class CPhysicsPlayerCallback
{
public:
	int ShouldMoveTo( IPhysicsObject *pObject, const Vector &position )
	{
		CCSPlayer *pPlayer = (CCSPlayer * )pObject->GetGameData();
		if ( pPlayer )
		{
			if ( pPlayer->TouchedPhysics() )
			{
				return 0;
			}
		}
		return 1;
	}
};

static CPhysicsPlayerCallback playerCallback;

// -------------------------------------------------------------------------------- //
// Ragdoll entities.
// -------------------------------------------------------------------------------- //


// -------------------------------------------------------------------------------- //
// Player animation event. Sent to the client when a player fires, jumps, reloads, etc..
// -------------------------------------------------------------------------------- //


CTEPlayerAnimEvent::CTEPlayerAnimEvent( const char *name ) : CBaseTempEntity( name )
{
	m_kind = TempEntKinds::kind_of< CTEPlayerAnimEvent >;
}

IMPLEMENT_REFLECT_SERVERCLASS( CTEPlayerAnimEvent, DT_TEPlayerAnimEvent )

static CTEPlayerAnimEvent g_TEPlayerAnimEvent( "PlayerAnimEvent" );


void TE_PlayerAnimEvent( CBasePlayer *pPlayer, PlayerAnimEvent_t event, int nData )
{
	CPVSFilter filter( (const Vector& )pPlayer->EyePosition() );

	g_TEPlayerAnimEvent.m_hPlayer = pPlayer;
	g_TEPlayerAnimEvent.m_iEvent = event;
	g_TEPlayerAnimEvent.m_nData = nData;
	g_TEPlayerAnimEvent.Create( filter, 0 );
}

// -------------------------------------------------------------------------------- //
// Tables.
// -------------------------------------------------------------------------------- //

LINK_ENTITY_TO_CLASS( cs_ragdoll, CCSRagdoll );
LINK_ENTITY_TO_CLASS( player, CCSPlayer );
PRECACHE_REGISTER( SERVERGLOBAL, player );

IMPLEMENT_REFLECT_TABLE_IN( CCSPlayer, DT_CSLocalPlayerExclusive );

IMPLEMENT_REFLECT_TABLE_IN( CCSPlayer, DT_CSNonLocalPlayerExclusive );

IMPLEMENT_REFLECT_SERVERCLASS( CCSPlayer, DT_CSPlayer )

IMPLEMENT_REFLECT_DATAMAP( CCSPlayer )

// has to be included after above macros

// -------------------------------------------------------------------------------- //

void cc_CreatePredictionError_f( const CCommand &args )
{
	float distance = 32;

	if ( args.ArgC() >= 2 )
	{
		distance = std::atof(args[1] );
	}

	CBaseEntity *pEnt = CBaseEntity::Instance( 1 );
	pEnt->SetAbsOrigin( pEnt->GetAbsOrigin() + Vector( distance, 0, 0 ) );
}

ConCommand cc_CreatePredictionError( side_registry(), "CreatePredictionError", cc_CreatePredictionError_f, "Create a prediction error", FCVAR_CHEAT );

// -------------------------------------------------------------------------------- //
// CCSPlayer implementation.
// -------------------------------------------------------------------------------- //
CCSPlayer::CCSPlayer()
{
	m_PlayerAnimState = CreatePlayerAnimState( this, this, LEGANIM_9WAY, true );
	m_PlayerAnimStateCSGO = CreateCSGOPlayerAnimstate( this );

	UseClientSideAnimation();
	m_numRoundsSurvived = m_maxNumRoundsSurvived = 0;

	m_bCanMoveDuringFreezePeriod = false;

	m_isCurrentGunGameLeader = false;
	m_isCurrentGunGameTeamLeader = false;

	m_iLastWeaponFireUsercmd = 0;
	m_iAddonBits = 0;
	m_bEscaped = false;
	m_iAccount = 0;
	m_iAccountMoneyEarnedForNextRound = 0;
	m_iStartAccount = 0;
	m_iTotalCashSpent = 0;
	m_iCashSpentThisRound = 0;

	m_nEndMatchNextMapVote = -1;

	m_bIsVIP = false;
	m_iClass = (int )CS_CLASS_NONE;
	m_angEyeAngles.Init();

	m_flThirdpersonRecoil = 0;

	SetViewOffset( VEC_VIEW );

	m_pCurStateInfo = nullptr;	// no state yet
	m_iThrowGrenadeCounter = 0;
	m_bWaitForNoAttack = true;

	m_bIsSpawning = false;

	m_lifeState = LIFE_DEAD; // Start "dead".
	m_bWasInBombZoneTrigger = false;
	m_bInBombZoneTrigger = false;
	m_bInBombZone = false;
	m_bWasInBuyZone = false;
	m_bInBuyZone = false;
	m_bInNoDefuseArea = false;
	m_bWasInHostageRescueZone = false;
	m_bInHostageRescueZone = false;
	m_flDeathTime = 0.0f;
	m_fForceTeam = -1.0f;
	m_iHostagesKilled = 0;
	iRadioMenu = -1;
	m_bTeamChanged = false;
	m_iShotsFired = 0;
	m_bulletsFiredSinceLastSpawn = 0;
	m_iDirection = 0;
	m_receivesMoneyNextRound = true;
	m_bIsBeingGivenItem = false;
	m_isVIP = false;
	m_bIsRespawningForDMBonus = false;
	m_bHasUsedDMBonusRespawn = false;

	m_nQuestProgressReason = QuestProgress::QUEST_NONOFFICIAL_SERVER;

	m_unCurrentEquipmentValue = 0;
	m_unRoundStartEquipmentValue = 0;
	m_unFreezetimeEndEquipmentValue = 0;

	m_nLastKillerIndex = 0;
	m_nLastConcurrentKilled = 0;
	m_nDeathCamMusic = 0;
	m_bJustBecameSpectator = false;

	m_bJustKilledTeammate = false;
	m_bPunishedForTK = false;
	m_iTeamKills = 0;
	m_flLastAction = gpGlobals->curtime;
	m_iNextTimeCheck = 0;

	m_szNewName[0] = 0;
	m_szClanTag[0] = 0;
	m_szClanName[0] = 0;

	m_iTeammatePreferredColor = -1;

	for ( int i=0; i<NAME_CHANGE_HISTORY_SIZE; i++ )
	{
		m_flNameChangeHistory[i] = -NAME_CHANGE_HISTORY_INTERVAL;
	}

	m_iIgnoreGlobalChat = 0;
	m_bIgnoreRadio = false;

	m_pHintMessageQueue = new CHintMessageQueue(this );
	m_iDisplayHistoryBits = 0;
	m_bShowHints = true;
	m_flNextMouseoverUpdate = gpGlobals->curtime;

	m_lastDamageHealth = 0;
	m_lastDamageArmor = 0;

	m_nTeamDamageGivenForMatch = 0;
	m_bTDGaveProtectionWarning = false;
	m_bTDGaveProtectionWarningThisRound = false;

	m_flLastTHWarningTime = 0.0f;

	m_applyDeafnessTime = 0.0f;

	m_cycleLatch = 0;
	m_cycleLatchTimer.Invalidate();

	m_iShouldHaveCash = 0;

	m_lastNavArea = nullptr;

	// [menglish] Init achievement variables
	// [menglish] Init bullet collision variables
	m_NumEnemiesKilledThisRound = 0;
	m_NumEnemiesKilledThisSpawn = 0;
	m_maxNumEnemiesKillStreak = 0;
	m_NumEnemiesAtRoundStart = 0;

	m_NumChickensKilledThisSpawn = 0;

	m_bLastKillUsedUniqueWeapon = false;
	m_bLastKillUsedUniqueWeaponMatch = false;

	m_KillingSpreeStartTime = -1;
	m_firstKillBlindStartTime = -1;
	m_killsWhileBlind = 0;
	m_bombCarrierkills = 0;
	m_knifeKillBombPlacer = false;
	m_bSurvivedHeadshotDueToHelmet = false;
	m_pGooseChaseDistractingPlayer = nullptr;
	m_gooseChaseStep = GC_NONE;
	m_defuseDefenseStep = DD_NONE;
	m_lastRoundResult = Invalid_Round_End_Reason;
	m_bMadeFootstepNoise = false;
	m_bombPickupTime = -1.0f;
	m_knifeKillsWhenOutOfAmmo = 0;
	m_attemptedBombPlace = false;
	m_bombPlacedTime = -1.0f;
	m_bombDroppedTime = -1.0f;
	m_killedTime = -1.0f;
	m_spawnedTime = -1.0f;
	m_longestLife = -1.0f;
	m_triggerPulled = false;
	m_triggerPulls = 0;
	m_bMadePurchseThisRound = false;
	m_roundsWonWithoutPurchase = 0;
	m_iDeathFlags = 0;
	m_lastWeaponBeforeC4AutoSwitch = nullptr;
	m_lastFlashBangAttacker = nullptr;
	m_iMVPs = 0;
	m_iEnemyKills = 0;
	m_iEnemyKillHeadshots = 0;
	m_iEnemy3Ks = 0;
	m_iEnemy4Ks = 0;
	m_iEnemy5Ks = 0;
	m_iEnemyKillsAgg = 0;
	m_numFirstKills = 0;
	m_numClutchKills = 0;
	m_numPistolKills = 0;
	m_numSniperKills = 0;
// 	m_iQuestEnemyKills = 0;
// 	m_iQuestEnemyKillHeadshots = 0;
	m_iRoundsWon = 0;
// 	m_iQuestDMBonusPoints = 0;
// 	m_iQuestChickenKills = 0;
	m_uiAccountId = 0;
	m_bKilledDefuser = false;
	m_bKilledRescuer = false;
	m_maxGrenadeKills = 0;
	m_grenadeDamageTakenThisRound = 0;
	m_firstShotKills = 0;
	m_hasReloaded = false;
	m_flNextAutoBuyAmmoTime = 0;
	m_flGotHostageTalkTimer = 0;
	m_flDefusingTalkTimer = 0;
	m_flC4PlantTalkTimer = 0;
	m_flFlinchStack = 1.0;

	m_iTotalCashSpent = 0;
	m_iCashSpentThisRound = 0;

	// setting this to the current time prevents late-joining players from getting prioritized for receiving the defuser/bomb
	m_fLastGivenDefuserTime = gpGlobals->curtime;
	m_fLastGivenBombTime = gpGlobals->curtime;

	m_wasNotKilledNaturally = false;

	m_iGunGameProgressiveWeaponIndex = 0;
	m_bRespawning = false;
	m_bMadeFinalGunGameProgressiveKill = false;
	m_LastDamageType = 0;
	m_fImmuneToGunGameDamageTime = 0.0f;
	m_fJustLeftImmunityTime = 0.0f;
	m_lowHealthGoalTime = 0.0f;
	m_bGunGameImmunity = false;
	m_bHasMovedSinceSpawn = false;
	m_iNumGunGameKillsWithCurrentWeapon = 0;
	m_iNumGunGameTRKillPoints = 0;
	m_iNumGunGameTRBombTotalPoints = 0;
	m_iNumRoundKills = 0;
	m_iNumRoundKillsHeadshots = 0;
	m_iNumRoundTKs = 0;
	m_bShouldProgressGunGameTRBombModeWeapon = false;
	m_switchTeamsOnNextRoundReset = false;
	m_bGunGameTRModeHasHEGrenade = false;
	m_bGunGameTRModeHasFlashbang = false;
	m_bGunGameTRModeHasMolotov = false;
	m_bGunGameTRModeHasIncendiary = false;
	m_fMolotovUseTime = 0.0f;
	m_fMolotovDamageTime = 0.0f;
	m_flGuardianTooFarDistFrac = 0.0f;
	m_flNextGuardianTooFarHurtTime = 0.0f;
	m_flDetectedByEnemySensorTime = 0.0f;
	m_bIsControllingBot = false;
	m_bCanControlObservedBot = false;
	m_iControlledBotEntIndex = -1;
	m_botsControlled = 0;
	m_iFootsteps = 0;
	m_iMediumHealthKills = 0;

	m_bHud_MiniScoreHidden = false;
	m_bHud_RadarHidden = false;

	m_iMoveState = MOVESTATE_IDLE;

	m_iLastTeam = TEAM_UNASSIGNED;
	m_bHasSeenJoinGame = false;

	m_iPlayerState = -1;
	m_storedSpawnPosition = vec3_origin;
	m_storedSpawnAngle.Init( );

	m_flDominateEffectDelayTime = -1;
	m_hDominateEffectPlayer = nullptr;

	m_nPreferredGrenadeDrop = 0;

	V_memset( (void*)m_rank.Base(), 0, sizeof( m_rank.m_Value ) );
	m_bNeedToUpdateCoinFromInventory = true;

	SetMusicID( 0 );
	m_bNeedToUpdateMusicFromInventory = true;

	V_memset( m_unEquippedPlayerSprayIDs, 0, sizeof( m_unEquippedPlayerSprayIDs ) );
	m_bNeedToUpdatePlayerSprayFromInventory = true;

	m_pPersonaDataPublic = nullptr;
	m_bNeedToUpdatePersonaDataPublicFromInventory = true;

	m_duckUntilOnGround = false;

	ClearScore();
	ClearContributionScore();

	SetSpotRules( CCSEntitySpotting::SPOT_RULE_ENEMY | CCSEntitySpotting::SPOT_RULE_ALWAYS_SEEN_BY_FRIEND );
}

void CCSPlayer::ClearScore( void )
{
	// give us some points to start a round, to keep us from going negative
	ConVarRef matchStartScore( "score_default" );
	m_iScore = matchStartScore.GetInt();

	ClearRoundContributionScore();
	ClearRoundProximityScore();
}

CCSPlayer::~CCSPlayer()
{
	delete m_pHintMessageQueue;
	m_pHintMessageQueue = nullptr;

	// delete the records of damage taken and given
	ResetDamageCounters();

	if ( m_PlayerAnimState )
		m_PlayerAnimState->Release();

	if ( m_PlayerAnimStateCSGO )
		m_PlayerAnimStateCSGO->Release();

	delete m_pPersonaDataPublic;
	m_pPersonaDataPublic = nullptr;
}

CCSPlayer *CCSPlayer::CreatePlayer( const char *className, edict_t *ed )
{
	CCSPlayer::s_PlayerEdict = ed;
	return (CCSPlayer* )CreateEntityByName( className );
}

void CCSPlayer::Precache_Impl()
{
	Vector mins( -13, -13, -10 );
	Vector maxs( 13, 13, 75 );
	bool bPreload = true;

	// Precache all item definition models (view/world/dropped) from the schema
	GetItemSchema()->PrecacheItemDefinitionModels();

	PlayerModelInfo::GetPtr()->InitializeForCurrentMap();

	// The following code is allowed to load non-existant .phy files due to the nested nature of the loads.
	// Tell the cache system not to worry if file are not found.

	const PlayerViewmodelArmConfig *pViewmodelArmConfig = nullptr;

	// Only precache the models that are referenced by the map.
	for ( int classID=PlayerModelInfo::GetPtr()->GetFirstClass(); classID<=PlayerModelInfo::GetPtr()->GetLastClass(); ++classID )
	{

		g_pMDLCache->DisableFileNotFoundWarnings();

		engine->PrecacheModel( PlayerModelInfo::GetPtr()->GetClassModelPath(classID ), bPreload );
		engine->ForceModelBounds( PlayerModelInfo::GetPtr()->GetClassModelPath(classID ), mins, maxs );

		g_pMDLCache->EnableFileNotFoundWarnings();

		// non-econ viewmodel arms and gloves get precached here
		pViewmodelArmConfig = GetPlayerViewmodelArmConfigForPlayerModel( PlayerModelInfo::GetPtr()->GetClassModelPath(classID ) );

		if ( pViewmodelArmConfig )
		{
			g_pMDLCache->DisableVCollideLoad();

			if ( pViewmodelArmConfig->szAssociatedGloveModel && pViewmodelArmConfig->szAssociatedGloveModel[0] != '\0' )
				PrecacheModel( pViewmodelArmConfig->szAssociatedGloveModel );

			if ( pViewmodelArmConfig->szAssociatedSleeveModel && pViewmodelArmConfig->szAssociatedSleeveModel[0] != '\0' )
				PrecacheModel( pViewmodelArmConfig->szAssociatedSleeveModel );

			if ( pViewmodelArmConfig->szAssociatedSleeveModelEconOverride && pViewmodelArmConfig->szAssociatedSleeveModelEconOverride[0] != '\0' )
				PrecacheModel( pViewmodelArmConfig->szAssociatedSleeveModelEconOverride );

			g_pMDLCache->EnableVCollideLoad();
		}

	}

	PrecacheScriptSound( "Player.DeathHeadShot" );
	PrecacheScriptSound( "Player.Death" );
	PrecacheScriptSound( "Player.DamageHelmet" );
	//PrecacheScriptSound( "Player.DamageHelmetOtherFar" );
	PrecacheScriptSound( "Player.DamageHeadShot" );
	//PrecacheScriptSound( "Player.DamageHeadShotOtherFar" );
	PrecacheScriptSound( "Flesh.BulletImpact" );
	PrecacheScriptSound( "Player.DamageKevlar" );
	PrecacheScriptSound( "Player.PickupWeapon" );
	PrecacheScriptSound( "Player.PickupWeaponSilent" );
	PrecacheScriptSound( "Player.Dominate" );
	PrecacheScriptSound( "Default.Land" );
	PrecacheScriptSound( "HealthShot.Pickup" );

	PrecacheScriptSound( "Music.Kill_01" );
	PrecacheScriptSound( "Music.Kill_02" );
	PrecacheScriptSound( "Music.Kill_03" );
	PrecacheScriptSound( "Music.GG_DeathCam_01" );
	PrecacheScriptSound( "Music.GG_DeathCam_02" );
	PrecacheScriptSound( "Music.GG_DeathCam_03" );
	PrecacheScriptSound( "Music.Final_Round_Stinger" );
	PrecacheScriptSound( "Music.Match_Point_Stinger" );
	PrecacheScriptSound( "Music.GG_Nemesis" );
	PrecacheScriptSound( "Music.GG_Revenge" );
	PrecacheScriptSound( "Music.GG_Dominating" );
	PrecacheScriptSound( "Player.Respawn" );
	PrecacheScriptSound( "UI.DeathMatchBonusKill" );

	PrecacheScriptSound( "UI.ArmsRace.BecomeMatchLeader" );
	PrecacheScriptSound( "UI.ArmsRace.BecomeTeamLeader" );
	PrecacheScriptSound( "UI.ArmsRace.Demoted" );
	PrecacheScriptSound( "UI.ArmsRace.LevelUp" );
	PrecacheScriptSound( "UI.Guardian.TooFarWarning" );
	PrecacheScriptSound( "UI.DeathMatchBonusAlertEnd" );
	PrecacheScriptSound( "UI.DeathMatchBonusAlertStart" );
	PrecacheScriptSound( "UI.DeathNotice" );

	PrecacheScriptSound( "Hostage.Breath" );

	PrecacheScriptSound( "SprayCan.Shake" );
	PrecacheScriptSound( "SprayCan.Paint" );

	// CS Bot sounds
	PrecacheScriptSound( "Bot.StuckSound" );
	PrecacheScriptSound( "Bot.StuckStart" );
	PrecacheScriptSound( "Bot.FellOff" );

	UTIL_PrecacheOther( "item_kevlar" );
	UTIL_PrecacheOther( "item_assaultsuit" );
	UTIL_PrecacheOther( "item_heavyassaultsuit" );
	UTIL_PrecacheOther( "item_defuser" );

	PrecacheModel( "sprites/glow01.vmt" );

	PrecacheEffect( "csblood" );
	PrecacheEffect( "gunshotsplash" );

	PrecacheParticleSystem( "speech_voice" );
	PrecacheParticleSystem( "impact_helmet_headshot" );
	PrecacheParticleSystem( "ar_screenglow_leader_red" );

	PrecacheModel( "models/player/holiday/santahat.mdl" );
	PrecacheModel( "models/ghost/ghost.mdl" ); // halloween
	PrecacheModel( "models/player/holiday/facemasks/facemask_battlemask.mdl" );

	if ( CSGameRules()->IsPlayingCooperativeGametype() )
		PrecacheModel( g_pszHeavyPhoenixModel );

	PrecacheModel( "models/weapons/w_muzzlefireshape.mdl" );

	PrecacheModel( "models/tools/bullet_hit_marker.mdl" );

	// Not shipping loot quests this operation, don't precache the model
	PrecacheModel( "models/matlibrary/matlibrary_default.mdl" );
	//PrecacheModel( g_pszLootModelName );

	PrecacheModel( "models/player/contactshadow/contactshadow_leftfoot.mdl" );
	PrecacheModel( "models/player/contactshadow/contactshadow_rightfoot.mdl" );

	BaseClass::Precache_Impl();
}

//-----------------------------------------------------------------------------
// Purpose: Allow pre-frame adjustments on the player
//-----------------------------------------------------------------------------
void CCSPlayer::PlayerRunCommand_Impl( CUserCmd *ucmd, IMoveHelper *moveHelper )
{
	CVProfScope _( "CCSPlayer::PlayerRunCommand", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	if ( !sv_runcmds.GetInt() )
		return;

	// don't run commands in the future
	if ( !IsEngineThreaded() &&
		( ucmd->tick_count > (gpGlobals->tickcount + sv_max_usercmd_future_ticks.GetInt() ) ) )
	{
		DevMsg( "Client cmd out of sync (delta %i).\n", ucmd->tick_count - gpGlobals->tickcount );
		return;
	}

	// If they use a negative bot_mimic value, then don't process their usercmds, but have
	// bots process them instead (so they can stay still and have the bot move around ).
	CUserCmd tempCmd;
	if ( -bot_mimic.GetInt() == entindex() )
	{
		tempCmd = *ucmd;
		ucmd = &tempCmd;

		ucmd->forwardmove = ucmd->sidemove = ucmd->upmove = 0;
		ucmd->buttons = 0;
		ucmd->impulse = 0;
	}

	if ( IsBot() && bot_crouch.GetInt() )
	{
		ucmd->buttons |= IN_DUCK;
	}

	if ( ( IsTaunting() && !IsThirdPersonTaunt() ) || IsLookingAtWeapon() )
	{
		if ( ( ucmd->buttons & ( IN_ATTACK | IN_ATTACK2 | IN_RELOAD ) ) != 0 /*|| ucmd->forwardmove || ucmd->sidemove || ucmd->upmove*/ )
		{
			StopTaunting();
			StopLookingAtWeapon();

			if ( ( ucmd->buttons & IN_ATTACK2 ) != 0 && ( ucmd->buttons & ( IN_ATTACK | IN_RELOAD ) ) == 0 )
			{
				CWeaponCSBase *pWeapon = GetActiveCSWeapon();
				if ( pWeapon && pWeapon->HasZoom() )
				{
					// Force the animation back to idle since changing zoom has no specific animation
					CBaseViewModel *pViewModel = GetViewModel();
					if ( pViewModel )
					{
						int nSequence = pViewModel->LookupSequence( "idle" );

						if ( nSequence != ACTIVITY_NOT_AVAILABLE )
						{
							pViewModel->ForceCycle( 0 );
							pViewModel->ResetSequence( nSequence );
						}
					}
				}
			}
		}
	}

	if ( IsTaunting() && IsThirdPersonTaunt() )
	{
		// For some taunts, it is critical that the player not move once they start
		if ( m_bMustNotMoveDuringTaunt )
		{
			ucmd->forwardmove = 0;
			ucmd->upmove = 0;
			ucmd->sidemove = 0;
			ucmd->viewangles = pl.v_angle;
		}
	}

	BaseClass::PlayerRunCommand_Impl( ucmd, moveHelper );
}

bool CCSPlayer::RunMimicCommand( CUserCmd& cmd )
{
	if ( !IsBot() )
		return false;

	int iMimic = abs( bot_mimic.GetInt() );
	if ( iMimic > gpGlobals->maxClients )
		return false;

	CBasePlayer *pPlayer = UTIL_PlayerByIndex( iMimic );
	if ( !pPlayer )
		return false;

	if ( !pPlayer->GetLastUserCommand() )
		return false;

	cmd = *pPlayer->GetLastUserCommand();
	cmd.viewangles[YAW] += bot_mimic_yaw_offset.GetFloat();

	pl.fixangle = FIXANGLE_NONE;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Simulates a single frame of movement for a player
//-----------------------------------------------------------------------------
void CCSPlayer::RunPlayerMove( const QAngle& viewangles, float forwardmove, float sidemove, float upmove, unsigned short buttons, byte impulse, float frametime )
{
	CUserCmd cmd;

	// Store off the globals.. they're gonna get whacked
	float flOldFrametime = gpGlobals->frametime;
	float flOldCurtime = gpGlobals->curtime;

	float flTimeBase = gpGlobals->curtime + gpGlobals->frametime - frametime;
	this->SetTimeBase( flTimeBase );

	CUserCmd lastUserCmd = *GetLastUserCommand();
	cmd.Reset();

	if ( !RunMimicCommand( cmd ) )
	{
		cmd.forwardmove = forwardmove;
		cmd.sidemove = sidemove;
		cmd.upmove = upmove;
		cmd.buttons = buttons;
		cmd.impulse = impulse;

		VectorCopy( viewangles, cmd.viewangles );
		cmd.random_seed = random_valve->RandomInt( 0, 0x7fffffff );
	}

	MoveHelperServer()->SetHost( this );
	PlayerRunCommand( &cmd, MoveHelperServer() );

	// save off the last good usercmd
	if ( -bot_mimic.GetInt() == entindex() )
	{
		CUserCmd lastCmd = *GetLastUserCommand();
		lastCmd.command_number = cmd.command_number;
		lastCmd.tick_count = cmd.tick_count;
		SetLastUserCommand( lastCmd );
	}
	else
	{
		SetLastUserCommand( cmd );
	}

	// Clear out any fixangle that has been set
	pl.fixangle = FIXANGLE_NONE;

	// Restore the globals..
	gpGlobals->frametime = flOldFrametime;
	gpGlobals->curtime = flOldCurtime;

	MoveHelperServer()->SetHost( nullptr );
}

void CCSPlayer::InitialSpawn_Impl( void )
{

	BaseClass::InitialSpawn_Impl();

	// we're going to give the bots money here instead of FinishClientPutInServer()
	// because of the bots' timing for purchasing weapons/items.
	if ( IsBot() )
	{
		m_iAccount = CSGameRules()->GetStartMoney();
		m_iAccountMoneyEarnedForNextRound = 0;

		if ( CSGameRules()->ShouldRecordMatchStats() )
		{
			m_iMatchStats_CashEarned.GetForModify( CSGameRules()->GetTotalRoundsPlayed() ) = m_iAccount;
		}

		// Keep track in QMM data
		if ( m_uiAccountId && CSGameRules() )
		{
			if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
			{
				pQMM->m_cash = m_iAccount;

				if ( CSGameRules()->ShouldRecordMatchStats() )
				{
					pQMM->m_iMatchStats_CashEarned[ CSGameRules()->GetTotalRoundsPlayed() ] = m_iMatchStats_CashEarned.Get( CSGameRules()->GetTotalRoundsPlayed() );
				}
			}
		}
	}

	if ( !engine->IsDedicatedServer() && TheNavMesh->IsOutOfDate() && this == UTIL_GetListenServerHost() )
	{
		ClientPrint( this, HUD_PRINTCENTER, "The Navigation Mesh was built using a different version of this map." );
	}

	contract_assert( GetAbsVelocity().Length() == 0.0f );
	State_Enter( STATE_WELCOME );
	UpdateInventory( true );

	// [tj] We reset the stats at the beginning of the map (including domination tracking )
	CCS_GameStats.ResetPlayerStats(this );
	RemoveNemesisRelationships();

	// for late joiners, we want to give them a fighting chance in gun game so, give them the lowest level reached by a player already
	int nMinWep = 0;
	for ( int i = 1; i <= MAX_PLAYERS; i++ )
	{
		CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i ) );
		if ( pPlayer )
		{
			int nCurWep = pPlayer->GetPlayerGunGameWeaponIndex();
			if ( nCurWep < nMinWep )
				nMinWep = nCurWep;
		}
	}

	if ( nMinWep > 0 )
	{
		// +1 because when they select a team, we reduce their level by 1
		m_iGunGameProgressiveWeaponIndex = nMinWep + 1;
	}
}

void CCSPlayer::SetModelFromClass( void )
{

	if ( GetTeamNumber() == TEAM_TERRORIST )
	{
		if (  !PlayerModelInfo::GetPtr()->IsTClass( m_iClass ) )
		{
			m_iClass = PlayerModelInfo::GetPtr()->GetNextClassForTeam( GetTeamNumber() );
		}
	}
	else if ( GetTeamNumber() == TEAM_CT )
	{
		if ( !PlayerModelInfo::GetPtr()->IsCTClass( m_iClass ) )
		{
			m_iClass = PlayerModelInfo::GetPtr()->GetNextClassForTeam( GetTeamNumber() );
		}
	}
	else
	{
		// Default model / class if we are not on a team.
		SetModel( PlayerModelInfo::GetPtr()->GetClassModelPath( PlayerModelInfo::GetPtr()->GetFirstTClass() ) );
		return;
	}

	SetModel( PlayerModelInfo::GetPtr()->GetClassModelPath( m_iClass ) );
}
void CCSPlayer::SetCSSpawnLocation( Vector position, QAngle angle )
{
	m_storedSpawnPosition = position;
	m_storedSpawnAngle = angle;
}

extern ConVar mp_guardian_special_weapon_needed;
void CCSPlayer::Spawn_Impl()
{
	m_RateLimitLastCommandTimes.clear();

	// Get rid of the progress bar...
	SetProgressBarTime( 0 );

	CreateViewModel();

	// Set their player model.

	bool bStartsWithHeavyArmorThisRound = false;
	// Sometimes spawn a heavy in guardian mode, don't pick model based on player class
	if ( GetTeamNumber() == TEAM_TERRORIST && CSGameRules()->IsPlayingCoopGuardian() && IsBot() &&
		(
			(
			CSGameRules()->GetCoopWaveNumber() >= sv_guardian_min_wave_for_heavy.GetInt() &&
			CSGameRules()->GetCoopWaveNumber() <= sv_guardian_max_wave_for_heavy.GetInt() &&
			CSGameRules()->m_nNumHeaviesToSpawn > 0 && !CSGameRules()->IsWarmupPeriod()
			)
			||
			sv_guardian_heavy_all.GetBool()
		)
		)
	{
		//
		// Also see cs_bot_manager.cpp that manages spawning sniper bots
		// Ensure that we have a sniper profile on the bot team for cooperative game
		//
		// Check my bot profile if I am a sniper?
		bool bThisCanBeHeavyBot = true;
		if ( CCSBot *pMyBot = entity_cast<CCSBot>( this ) )
		{
			const BotProfile *pExistingBotProfile = pMyBot->GetProfile();
			if ( pExistingBotProfile && pExistingBotProfile->GetWeaponPreferenceCount() && WeaponClassFromWeaponID( pExistingBotProfile->GetWeaponPreference( 0 ) ) == WEAPONTYPE_SNIPER_RIFLE )
			{	// found a bot who will buy a sniper rifle guaranteed
				bThisCanBeHeavyBot = false;
			}
		}

		for ( int i = 1; i <= gpGlobals->maxClients; ++i )
		{
			CCSPlayer *player = static_cast< CCSPlayer* >( UTIL_PlayerByIndex( i ) );

			if ( player == nullptr )
				continue;

			// skip players on other teams
			if ( player->GetTeamNumber() != GetTeamNumber() )
				continue;

			// if not a bot, fail the test
			if ( !player->IsBot() )
				continue ;

			if ( player->HasHeavyArmor() )
			{
				bThisCanBeHeavyBot = false;
				break;
			}
		}

		int minNumSniperBots = 1;
		char const *szWepShortName = mp_guardian_special_weapon_needed.GetString();
		if ( szWepShortName && *szWepShortName && V_strcmp( szWepShortName, "any" ) )
		{
			CSWeaponID csWeaponIdGuardianRequired = AliasToWeaponID( szWepShortName );
			if ( ( csWeaponIdGuardianRequired != WEAPON_NONE ) &&
				( WeaponClassFromWeaponID( csWeaponIdGuardianRequired ) == WEAPONTYPE_SNIPER_RIFLE ) )
			{
				++minNumSniperBots;
			}
		}
		//
		// End of code that is matching cs_bot_manager.cpp for enumerating guardian sniper bots
		//

		if ( sv_guardian_heavy_all.GetBool() )
		{
			bStartsWithHeavyArmorThisRound = true;
		}
		else if ( bThisCanBeHeavyBot )
		{
			// Each bot has an equal chance of being heavy distributed across all rounds where heavies are possible, except last round where we slam odds to 100% if any unspawned heavies remain.
			int iNumWavesTillMax = sv_guardian_max_wave_for_heavy.GetInt() - CSGameRules()->GetCoopWaveNumber();
			float flHeavyChance = 1.0f;
			if ( iNumWavesTillMax >= CSGameRules()->m_nNumHeaviesToSpawn )
			{
				flHeavyChance = 1 / ( float ) ( iNumWavesTillMax - CSGameRules()->m_nNumHeaviesToSpawn + 2 );
			}
			if ( RandomFloat() < flHeavyChance )
			{
				CSGameRules()->m_nNumHeaviesToSpawn--;
				bStartsWithHeavyArmorThisRound = true;
			}
		}
	}

	if ( bStartsWithHeavyArmorThisRound )
	{
		SetModel( g_pszHeavyPhoenixModel );
		GiveNamedItem( "item_heavyassaultsuit" );
		m_iClass = 1; // Set some valid class, doesn't matter which.
	}
	else
	{
		SetModelFromClass();
	}

	if ( GetTeamNumber() == TEAM_TERRORIST && CSGameRules()->IsPlayingCoopGuardian() && IsBot() )
	{
		CCSBot *pMyBot = entity_cast<CCSBot>( this );
		const BotProfile *pExistingBotProfile = pMyBot ? pMyBot->GetProfile() : nullptr;
		if ( pExistingBotProfile )
		{
			// Mimic cs_bot_init.cpp that is naming bots for coop missions
			char const *szHeavy = bStartsWithHeavyArmorThisRound ? "Heavy Phoenix " : "Attacker ";
			char szName[ 128 ] = {};
			V_sprintf_safe( szName, "%s%s", szHeavy, pExistingBotProfile->GetName() );
			// Override the player name
			SetPlayerName( szName );
			// have to inform the engine that the bot name has been updated
			engine->SetFakeClientConVarValue( edict(), "name", szName );
		}
	}

	m_bCanMoveDuringFreezePeriod = false;

//	m_isCurrentGunGameLeader = false;
//	m_isCurrentGunGameTeamLeader = false;

	if ( GetParent() )
		SetParent( nullptr );

	BaseClass::Spawn_Impl();

	// After base class spawn strips our last-round items and grants defaults, give us our heavy armor if we've been chosen this round
	if ( bStartsWithHeavyArmorThisRound )
	{
		m_bHasHeavyArmor = true;
		GiveNamedItem( "item_heavyassaultsuit" );
	}
	UpdateInventory( false );

	// [pfreese] Clear the last known nav area (used to be done by CBasePlayer )
	m_lastNavArea = nullptr;

	AddFlag(FL_ONGROUND ); // set the player on the ground at the start of the round.

	// Override what CBasePlayer set for the view offset.
	SetViewOffset( VEC_VIEW );

	//
	// Our player movement speed is set once here. This will override the cl_xxxx
	// cvars unless they are set to be lower than this.
	//
	SetMaxSpeed( CS_PLAYER_SPEED_RUN );

	SetFOV( this, 0 );

	m_bIsDefusing = false;
	m_bIsGrabbingHostage = false;

	m_bIsWalking = false;

	// [jpaquin] variable to keep entities for checking to refil ammo every tick
	m_flNextAutoBuyAmmoTime = gpGlobals->curtime + RandomFloat( 0, SECONDS_BETWEEN_AUTOAMMOBUY_CHECKS );

	// [dwenger] Reset hostage-related variables
	m_bIsRescuing = false;
	m_bInjuredAHostage = false;
	m_iNumFollowers = 0;

	// [tj] Reset this flag if the player is not in observer mode (as happens when a player spawns late )
	if (m_iPlayerState != STATE_OBSERVER_MODE )
	{
		m_wasNotKilledNaturally = false;
	}
	m_bulletsFiredSinceLastSpawn = 0;
	m_iShotsFired = 0;
	m_iDirection = 0;
	m_bWaitForNoAttack = true;

	if ( m_pHintMessageQueue )
	{
		m_pHintMessageQueue->Reset();
	}
	m_iDisplayHistoryBits &= ~DHM_ROUND_CLEAR;

	// Special-case here. A bunch of things happen in CBasePlayer::Spawn(), and we really want the
	// player states to control these things, so give whatever player state we're in a chance
	// to reinitialize itself.
	State_Transition( m_iPlayerState );

	ClearFlashbangScreenFade();

	m_flVelocityModifier = 1.0f;
	m_flGroundAccelLinearFracLastTime = 0.0f;

	ResetStamina();

	m_fNextRadarUpdateTime = 0.0f;
	m_flLastMoneyUpdateTime = 0.0f;
	m_fMolotovDamageTime = 0.0f;
	m_iLastWeaponFireUsercmd = 0;

	m_iNumSpawns++;

	if ( !engine->IsDedicatedServer() && CSGameRules()->m_iTotalRoundsPlayed < 2 && TheNavMesh->IsOutOfDate() && this == UTIL_GetListenServerHost() )
	{
		ClientPrint( this, HUD_PRINTCENTER, "The Navigation Mesh was built using a different version of this map." );
	}

	m_bTeamChanged	= false;
	m_iOldTeam = TEAM_UNASSIGNED;

	m_bHasMovedSinceSpawn = false;

	m_iRadioMessages = 60;
	m_flRadioTime = gpGlobals->curtime;

	if ( m_hRagdoll )
	{
		UTIL_Remove( m_hRagdoll );
	}

	m_hRagdoll = nullptr;

	// did we change our name while we were dead?
	if ( m_szNewName[0] != 0 )
	{
		ChangeName( m_szNewName );
		m_szNewName[0] = 0;
	}

	if ( m_bIsVIP )
	{
		HintMessage( "#Hint_you_are_the_vip", true, true );
	}

	m_bIsInAutoBuy = false;
	m_bIsInRebuy = false;
	m_bAutoReload = false;

	// reset the number of enemies killed this round only we're not respawning to get the bonus weapon.
	if ( !m_bIsRespawningForDMBonus )
	{
		m_NumEnemiesKilledThisSpawn = 0;
		m_NumChickensKilledThisSpawn = 0;
	}

	SetContextThink( &CCSPlayer::PushawayThink, gpGlobals->curtime + PUSHAWAY_THINK_INTERVAL, CS_PUSHAWAY_THINK_CONTEXT );

	if ( GetActiveWeapon() && !IsObserver() )
	{
		GetActiveWeapon()->Deploy();
		m_flNextAttack = gpGlobals->curtime; // Allow reloads to finish, since we're playing the deploy anim instead.  This mimics goldsrc behavior, anyway.
	}

	m_flLastTHWarningTime = 0.0f;

	m_applyDeafnessTime = 0.0f;
	m_lowHealthGoalTime = 0.0f;

	m_cycleLatch = 0;
	if ( !m_bUseNewAnimstate )
		m_cycleLatchTimer.Start( RandomFloat( 0.0f, CycleLatchInterval ) );

	StockPlayerAmmo();

	// Calculate timeout for gun game immunity
	ConVarRef mp_respawn_immunitytime( "mp_respawn_immunitytime" );
	float flImmuneTime = mp_respawn_immunitytime.GetFloat();

	if ( flImmuneTime > 0 || CSGameRules()->IsWarmupPeriod() )
	{
		//Make sure we can't move if we respawn in gun game after the rounds ends
		CCSMatch* pMatch = CSGameRules()->GetMatch();
		if ( pMatch && pMatch->GetPhase() == GAMEPHASE_MATCH_ENDED )
		{
			AddFlag( FL_FROZEN );
		}

		if ( CSGameRules()->IsPlayingGunGameDeathmatch() && !IsBot() )
		{
			// set immune time to super high and open the buy menu
			m_bInBuyZone = true;
		}
		else if ( CSGameRules()->IsWarmupPeriod() )
		{
			flImmuneTime = 3;
		}

		m_fImmuneToGunGameDamageTime = gpGlobals->curtime + flImmuneTime;
		m_bGunGameImmunity = true;
	}
	else
	{
		m_fImmuneToGunGameDamageTime = 0.0f;
		m_bGunGameImmunity = false;
	}

	m_knifeKillsWhenOutOfAmmo = 0;
	m_botsControlled = 0;
	m_iFootsteps = 0;
	m_iMediumHealthKills = 0;
	m_killedTime = -1.0f;
	m_spawnedTime = gpGlobals->curtime;
	m_bKilledByTaser = false;
	m_bHasBeenControlledByPlayerThisRound = false;
	m_bHasControlledBotThisRound = false;

	StopTaunting();
	m_bIsHoldingTaunt = false;
	StopLookingAtWeapon();
	m_bIsHoldingLookAtWeapon = false;

	m_bDuckOverride = false;

	// save off how much money we started with; OGS will want this later
	m_iStartAccount = m_iAccount;
	// reset the money that is being held until next round
	m_iAccountMoneyEarnedForNextRound = 0;

	for ( int i = 0; i < MAX_WEAPONS; ++i )
	{
		CBaseCombatWeapon *pWeapon = GetWeapon( i );
		if ( pWeapon )
		{
			CWeaponCSBase *pCSwep = entity_cast<CWeaponCSBase>( pWeapon );
			if ( pCSwep )
			{
				pCSwep->WeaponReset();
			}
		}
	}

	for ( int i = 0; i < m_iWeaponPurchasesThisRound.Count(); ++i )
	{
		m_iWeaponPurchasesThisRound.Set(i, 0);
	}

	if ( IsAbleToInstantRespawn() && !CSGameRules()->IsPlayingOffline() && IsBot() )
	{
		// Modify this bot's difficulty in Arms Race mode on respawn since arms race doesn't have a round end except at match end
		CSGameRules()->ModifyRealtimeBotDifficulty( this );
	}

	if ( IsAbleToInstantRespawn() )
	{
		if ( CSGameRules()->IsPlayingGunGameProgressive() )
		{
			int nCurWepKills = GetNumGunGameKillsWithCurrentWeapon();
			m_iNumRoundKills = std::min( nCurWepKills, m_iNumRoundKills.Get() );
			m_iNumRoundKillsHeadshots = std::min( nCurWepKills, m_iNumRoundKillsHeadshots.Get() );
		}
		else
		{
			m_iNumRoundKills = 0;
			m_iNumRoundKillsHeadshots = 0;
		}
		m_iNumRoundTKs = 0;
	}

// 	if( IsBot() )
// 	{
// 		SetDeathCamMusicIndex( RandomInt(1, 8) );
// 	}

	//
	// Transfer all parameters that we know about
	//
	CPlayerId const *pThisPlayerId = engine->GetClientPlayerID( this->edict() );
	if ( pThisPlayerId && pThisPlayerId->IsValid() && pThisPlayerId->GetAccountID() && !IsBot() && CSGameRules() )
	{
		SetHumanPlayerAccountID( pThisPlayerId->GetAccountID() );
	}

	// If we're constantly respawning then reset damage stats on spawn. Otherwise this'll happen on roundrespawn after damage is reported.
	if ( IsAbleToInstantRespawn() )
	{
		ResetDamageCounters();
		RemoveSelfFromOthersDamageCounters();

		if ( cash_player_respawn_amount.GetInt() > 0 )
		{
			AddAccountAward( PlayerCashAward::RESPAWN );
		}
	}

	// clear out and carried hostage stuff
	RemoveCarriedHostage();

	ResetKillStreak();

	// play a respawn sound if you're in deathmatch
	//	TODO: turn this into a convar and put it inside the above IsAbleToInstantRespawn check
	if ( State_Get() == STATE_ACTIVE )
	{
		bool bPlaySound = false;

		int nTeam = CSGameRules()->IsHostageRescueMap() ? TEAM_TERRORIST : TEAM_CT;
		if ( CSGameRules()->IsPlayingCoopMission() )
		{
			if ( GetTeamNumber() == TEAM_CT )
				bPlaySound = true;
		}
		else if ( (CSGameRules()->IsPlayingGunGameDeathmatch() && GetTeamNumber() >= TEAM_TERRORIST) ||
			 (CSGameRules()->IsPlayingCooperativeGametype() && GetTeamNumber() == nTeam) )
		{
			bPlaySound = true;
		}

		if ( bPlaySound )
			EmitSound( "Player.Respawn" );
	}

	if ( m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	{
		m_PlayerAnimStateCSGO->Reset();
		m_PlayerAnimStateCSGO->Update( EyeAngles()[YAW], EyeAngles()[PITCH], true );
		DoAnimationEvent( PLAYERANIMEVENT_DEPLOY ); // re-deploy default weapon when spawning
	}

	// if a player spawns with a smoke grenade in competitive, it counts as being "bought" so they can't end up with 2 per player that round
	if ( CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset() )
	{
		if ( GetAmmoCount( GetAmmoDef()->Index( AMMO_TYPE_SMOKEGRENADE ) ) )
			m_iWeaponPurchasesThisRound.GetForModify(WEAPON_SMOKEGRENADE)++;
	}

	engine->ClientResetReplayRequestTime( entindex() - 1 );

	// coop bots with custom models
	if ( CSGameRules()->IsPlayingCoopMission() && IsBot() )
	{
		if ( GetTeamNumber() == TEAM_TERRORIST )
		{
			CCSBot* pBot = static_cast< CCSBot* >( this );
			if ( pBot )
			{
				SpawnPointCoopEnemy* pSpawn = pBot->GetLastCoopSpawnPoint();
				if ( pSpawn )
				{
					if ( V_stricmp( pSpawn->GetPlayerModelToUse(), "" ) != 0 )
					{
						SetModel( pSpawn->GetPlayerModelToUse() );
						//SetViewModelArms( viewModelArms );
						return;
					}
				}
			}
		}
	}
}

void CCSPlayer::SetHumanPlayerAccountID( uint32 uiAccountId )
{
	m_uiAccountId = uiAccountId;
	if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
	{
		CCSGameRules::CQMMPlayerData_t &qmmPlayerData = *pQMM;
		this->m_iFrags = qmmPlayerData.m_numKills;
		this->m_iAssists = qmmPlayerData.m_numAssists;
		this->m_iDeaths = qmmPlayerData.m_numDeaths;
		this->m_iMVPs = qmmPlayerData.m_numMVPs;
		this->m_iContributionScore = qmmPlayerData.m_numScorePoints;
		this->m_iAccount = qmmPlayerData.m_cash;
		this->m_iTeamKills = qmmPlayerData.m_numTeamKills;
		this->m_nTeamDamageGivenForMatch = qmmPlayerData.m_numTeamDamagePoints;
		this->m_iHostagesKilled = qmmPlayerData.m_numHostageKills;

		this->m_iEnemyKills = qmmPlayerData.m_numEnemyKills;
		this->m_iEnemyKillHeadshots = qmmPlayerData.m_numEnemyKillHeadshots;
		this->m_iEnemy3Ks = qmmPlayerData.m_numEnemy3Ks;
		this->m_iEnemy4Ks = qmmPlayerData.m_numEnemy4Ks;
		this->m_iEnemy5Ks = qmmPlayerData.m_numEnemy5Ks;
		this->m_iEnemyKillsAgg = qmmPlayerData.m_numEnemyKillsAgg;
		this->m_numFirstKills = qmmPlayerData.m_numFirstKills;
		this->m_numClutchKills = qmmPlayerData.m_numClutchKills;
		this->m_numPistolKills = qmmPlayerData.m_numPistolKills;
		this->m_numSniperKills = qmmPlayerData.m_numSniperKills;

		this->m_iRoundsWon = qmmPlayerData.m_numRoundsWon;

		this->m_receivesMoneyNextRound = !qmmPlayerData.m_bReceiveNoMoneyNextRound;

		this->pl.frags = this->m_iFrags;
		this->pl.assists = this->m_iAssists;
		this->pl.deaths = this->m_iDeaths;
		this->pl.score = this->m_iContributionScore;

		for ( int i = 0; i < MAX_MATCH_STATS_ROUNDS; i ++ )
		{
			this->m_iMatchStats_Kills.GetForModify( i ) = qmmPlayerData.m_iMatchStats_Kills[ i ];
			this->m_iMatchStats_Damage.GetForModify( i ) = qmmPlayerData.m_iMatchStats_Damage[ i ];
			this->m_iMatchStats_MoneySaved.GetForModify( i ) = qmmPlayerData.m_iMatchStats_MoneySaved[ i ];
			this->m_iMatchStats_EquipmentValue.GetForModify( i ) = qmmPlayerData.m_iMatchStats_EquipmentValue[ i ];
			this->m_iMatchStats_KillReward.GetForModify( i ) = qmmPlayerData.m_iMatchStats_KillReward[ i ];
			this->m_iMatchStats_LiveTime.GetForModify( i ) = qmmPlayerData.m_iMatchStats_LiveTime[ i ];
			this->m_iMatchStats_Deaths.GetForModify( i ) = qmmPlayerData.m_iMatchStats_Deaths[ i ];
			this->m_iMatchStats_Assists.GetForModify( i ) = qmmPlayerData.m_iMatchStats_Assists[ i ];
			this->m_iMatchStats_HeadShotKills.GetForModify( i ) = qmmPlayerData.m_iMatchStats_HeadShotKills[ i ];
			this->m_iMatchStats_Objective.GetForModify( i ) = qmmPlayerData.m_iMatchStats_Objective[ i ];
			this->m_iMatchStats_CashEarned.GetForModify( i ) = qmmPlayerData.m_iMatchStats_CashEarned[ i ];
			this->m_iMatchStats_UtilityDamage.GetForModify( i ) = qmmPlayerData.m_iMatchStats_UtilityDamage[ i ];
			this->m_iMatchStats_EnemiesFlashed.GetForModify( i ) = qmmPlayerData.m_iMatchStats_EnemiesFlashed[ i ];
		}

		// Store last known player name
		V_strncpy( qmmPlayerData.m_chPlayerName, this->GetPlayerName(), std::size( qmmPlayerData.m_chPlayerName ) );
	}

	// In tournament mode force clan tags for the players according to the reservation
	if ( CCSGameRules::sm_QueuedServerReservation.tournament_event.has_value() )
	{
		for ( int32 iTeam = 0; iTeam < CCSGameRules::sm_QueuedServerReservation.tournament_teams.size(); ++ iTeam )
		{
			ks::net::TournamentTeam const &ttTeam = CCSGameRules::sm_QueuedServerReservation.tournament_teams[ iTeam ];
			for ( int32 iTeamPlayer = 0; iTeamPlayer < ttTeam.players.size(); ++ iTeamPlayer )
			{
				ks::net::TournamentPlayer const &ttPlayer = ttTeam.players[ iTeamPlayer ];
				if ( ttPlayer.account_id && ( ttPlayer.account_id == m_uiAccountId ) )
				{
					// Set the clan tag and full team name
					// SetClanTag( ttTeam.team_clantag().c_str() );
					SetClanTag( "" );
					SetClanName( ttTeam.team_name->c_str() );

					// Set the player name as well
					SetPlayerName( ttPlayer.player_nick->c_str() );

					// break out of all loops
					iTeam = CCSGameRules::sm_QueuedServerReservation.tournament_teams.size();
					iTeamPlayer = ttTeam.players.size();
				}
			}
		}
	}
}

void CCSPlayer::ShowViewPortPanel_Impl( const char * name, bool bShow, KeyValues *data )
{
	if ( CSGameRules()->IsLogoMap() )
		return;

	if ( CommandLine()->FindParm("-makedevshots" ) )
		return;

	BaseClass::ShowViewPortPanel_Impl( name, bShow, data );
}

void CCSPlayer::ClearFlashbangScreenFade( void )
{
	if( IsBlind() )
	{
		color32 clr = { 0, 0, 0, 0 };
		UTIL_ScreenFade( this, clr, 0.01, 0.0, FFADE_OUT | FFADE_PURGE );

		m_flFlashDuration = 0.0f;
		m_flFlashMaxAlpha = 255.0f;
	}

	// clear blind time (after screen fades are canceled )
	m_blindUntilTime = 0.0f;
	m_blindStartTime = 0.0f;
}

void CCSPlayer::GiveDefaultItems()
{
	if ( State_Get() != STATE_ACTIVE )
		return;

	GiveDefaultWearables();

	if ( CSGameRules()->IsPlayingCooperativeGametype() )
	{
		if ( IsBot() && GetTeamNumber() == TEAM_TERRORIST && CSGameRules()->IsPlayingCoopMission() )
		{
			RemoveAllItems( true );

			CCSBot* pBot = static_cast< CCSBot* >( this );
			if ( pBot )
			{
				SpawnPointCoopEnemy *pEnemySpawnSpot = pBot->GetLastCoopSpawnPoint();
				if ( pEnemySpawnSpot )
				{
					int nArmor = pEnemySpawnSpot->GetArmorToSpawnWith();
					if ( nArmor == 1 )
						GiveNamedItem( "item_assaultsuit" );
					else if ( nArmor == 2 )
						GiveNamedItem( "item_heavyassaultsuit" );

					const char *szWepsToGive = pEnemySpawnSpot->GetWeaponsToGive();
					std::vector< std::string > msgStrs;
					V_SplitString( szWepsToGive, ",", msgStrs );
					//run through and give all of the items specified
					for ( std::string &msgStr : msgStrs )
					{
						char* szWeapon = msgStr.data();	// stripped in place
						V_StripLeadingWhitespace( szWeapon );
						V_StripTrailingWhitespace( szWeapon );
						pBot->GiveWeapon( szWeapon );
					}
				}
			}

			// make sure they have a knife
			CBaseCombatWeapon *knife = Weapon_GetSlot( WEAPON_SLOT_KNIFE );
			if ( !knife )
			{
				GiveNamedItem( "weapon_knife_t" );
			}

			return;
		}
		else
		{
			// clear the player's items in case the round was lost
			// due to the terrorists planting or CTs reaching the hostage
			int nOtherTeam = CSGameRules()->IsHostageRescueMap() ? TEAM_CT : TEAM_TERRORIST;
			if ( IsAlive() && !IsBot() && GetTeamNumber() != nOtherTeam )
				RemoveAllItems( false );

			if ( IsBot() && GetTeamNumber() == nOtherTeam )
				CSGameRules()->GiveGuardianBotGrenades( this );

			if ( CSGameRules()->IsPlayingCoopMission() )
			{
				for ( int i = 0; i < 3; i++ )
					GiveNamedItem( "weapon_healthshot" );
			}
		}
	}

	if( CSGameRules()->IsBombDefuseMap() && mp_defuser_allocation.GetInt() == DefuserAllocation::All && GetTeamNumber() == TEAM_CT )
	{
		GiveDefuser( false );
	}

	if ( CSGameRules()->IsArmorFree() )
	{
		// Armor must be purchased in competitive mode
		if ( CSGameRules()->IsPlayingCoopMission() )
			GiveNamedItem( "item_heavyassaultsuit" );
		else
			GiveNamedItem( "item_assaultsuit" );
	}

	const char *pchTeamKnifeName = GetTeamNumber() == TEAM_TERRORIST ? "weapon_knife_t" : "weapon_knife";

	// don't give default items if the player is in a training map or deathmatch- we control weapon giving in the map for training and in DM, the player could get a random weapon
	if ( CSGameRules()->IsPlayingTraining() || CSGameRules()->IsPlayingGunGameDeathmatch() )
	{
		if ( CSGameRules()->IsPlayingGunGameDeathmatch() )
		{
			CBaseCombatWeapon *knife = Weapon_GetSlot( WEAPON_SLOT_KNIFE );
			// if the player doesn't have something in the melee slot, give them a knife
			if ( !knife )
				GiveNamedItem( pchTeamKnifeName );

			// if they don't have any pistol, give them the default pistol
			if ( !Weapon_GetSlot( WEAPON_SLOT_PISTOL ) )
			{
				const char *secondaryString = nullptr;
				if ( GetTeamNumber() == TEAM_CT )
					secondaryString = mp_ct_default_secondary.GetString();
				else if ( GetTeamNumber() == TEAM_TERRORIST )
					secondaryString = mp_t_default_secondary.GetString();

				CSWeaponID weaponId = WeaponIdFromString( secondaryString );
				if ( weaponId )
				{
					const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( weaponId );
					if ( pWeaponInfo && pWeaponInfo->GetWeaponType() == WEAPONTYPE_PISTOL )
					{
						GiveNamedItem( secondaryString );
						m_bUsingDefaultPistol = true;
					}
				}
			}
		}

		m_bPickedUpWeapon = false; // make sure this is set after getting default weapons
		return;
	}

	if ( CSGameRules()->IsPlayingGunGameProgressive() || CSGameRules()->IsPlayingGunGameTRBomb() )
	{
		// Single Player Progressive Gun Game, so give the current weapon
		GiveCurrentProgressiveGunGameWeapon();

		// Give each player the knife as well if they don't have it already
		if ( !Weapon_GetSlot( WEAPON_SLOT_KNIFE ) )
		{
			int thisWeaponID = CSGameRules()->GetCurrentGunGameWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() );

			if ( thisWeaponID != WEAPON_KNIFE_GG )
			{
				GiveNamedItem( pchTeamKnifeName );
			}
		}

		// Award grenades in TR Bomb mode
		if ( CSGameRules()->IsPlayingGunGameTRBomb() )
		{
			bool bGiveMolotov = false;
			bool bGiveFlashbang = false;
			bool bGiveHEGrenade = false;
			bool bGiveIncendiary = false;

			int nBonusGrenade = CSGameRules()->GetGunGameTRBonusGrenade( this );

			if ( nBonusGrenade == WEAPON_MOLOTOV && !m_bGunGameTRModeHasMolotov )
			{
				// Award a molotov cocktail
				bGiveMolotov = true;
				m_bGunGameTRModeHasMolotov = true;
			}
			else if ( nBonusGrenade == WEAPON_INCGRENADE && !m_bGunGameTRModeHasIncendiary )
			{
				// Award an incendiary grenade
				bGiveIncendiary = true;
				m_bGunGameTRModeHasIncendiary = true;
			}
			else if ( nBonusGrenade == WEAPON_FLASHBANG && !m_bGunGameTRModeHasFlashbang )
			{
				// Award a flash grenade
				bGiveFlashbang = true;
				m_bGunGameTRModeHasFlashbang = true;
			}
			else if ( nBonusGrenade == WEAPON_HEGRENADE && !m_bGunGameTRModeHasHEGrenade )
			{
				// Award an he grenade
				bGiveHEGrenade = true;
				m_bGunGameTRModeHasHEGrenade = true;
			}

			// Give grenades as necessary based on flags since we want unused grenades to persist between rounds
			if ( m_bGunGameTRModeHasMolotov && !HasWeaponOfType( WEAPON_MOLOTOV ) )
			{
				GiveWeaponFromID( WEAPON_MOLOTOV );
				m_bGunGameTRModeHasMolotov = true;
			}

			if ( m_bGunGameTRModeHasIncendiary && !HasWeaponOfType( WEAPON_INCGRENADE ) )
			{
				GiveWeaponFromID( WEAPON_INCGRENADE );
				m_bGunGameTRModeHasIncendiary = true;
			}

			if ( m_bGunGameTRModeHasFlashbang && !HasWeaponOfType( WEAPON_FLASHBANG ) )
			{
				GiveWeaponFromID( WEAPON_FLASHBANG );
				m_bGunGameTRModeHasFlashbang = true;
			}

			if ( m_bGunGameTRModeHasHEGrenade && !HasWeaponOfType( WEAPON_HEGRENADE ) )
			{
				GiveWeaponFromID( WEAPON_HEGRENADE );
				m_bGunGameTRModeHasHEGrenade = true;
			}

			if ( bGiveMolotov || bGiveFlashbang || bGiveHEGrenade || bGiveIncendiary)
			{
				IGameEvent * event = gameeventmanager->CreateEvent( "gg_bonus_grenade_achieved" );

				if ( event )
				{
					event->SetInt( "userid", GetUserID() );
					gameeventmanager->FireEvent( event );
				}

				//HintMessage( "BONUS GREANDE!", true, true );
			}
		}

		return;
	}

	CBaseCombatWeapon *knife = Weapon_GetSlot( WEAPON_SLOT_KNIFE );
	CBaseCombatWeapon *pistol = Weapon_GetSlot( WEAPON_SLOT_PISTOL );
	CBaseCombatWeapon *rifle = Weapon_GetSlot( WEAPON_SLOT_RIFLE );

	//If the player has the knife, then they survived the previous round and need to display their current inventrory
	//The only question is whether they got rid of their pistol.
	if ( knife )
	{
		if ( pistol )
		{
			CSingleUserRecipientFilter filter(this );
			filter.MakeReliable();
			ks::net::CCSUsrMsg_DisplayInventory msg;
			msg.display = true;
			msg.user_id = GetUserID();
			SendUserMessage( filter, ks::net::CS_UM_DisplayInventory, msg );
			return;
		}
		else
		{
			CSingleUserRecipientFilter filter(this );
			filter.MakeReliable();
			ks::net::CCSUsrMsg_DisplayInventory msg;
			msg.display = false;
			msg.user_id = GetUserID();
			SendUserMessage( filter, ks::net::CS_UM_DisplayInventory, msg );
		}
	}

	m_bUsingDefaultPistol = true;

	const char *meleeString = nullptr;
	if ( GetTeamNumber() == TEAM_CT )
		meleeString = mp_ct_default_melee.GetString();
	else if ( GetTeamNumber() == TEAM_TERRORIST )
		meleeString = mp_t_default_melee.GetString();

	if ( meleeString && *meleeString )
	{
		// remove everything in the melee slot
		while ( knife )
		{
			DestroyWeapon( knife );
			knife = Weapon_GetSlot( WEAPON_SLOT_KNIFE );
		}

		// always give them a knife (mainly because we don't have animations to support no weapons)
		GiveNamedItem( pchTeamKnifeName );

		char token[256];
		meleeString = engine->ParseFile( meleeString, token, sizeof( token ) );
		while (meleeString != nullptr )
		{
			// if it's not a knife, give it.  This is pretty much only going to be a taser, but we support anything
			if ( V_strcmp( token, "weapon_knife" ) )
			{
				CSWeaponID weaponId = WeaponIdFromString( token );
				if ( weaponId )
				{
					//TODO: NEED ECON ITEM
					const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( weaponId );
					if ( pWeaponInfo && pWeaponInfo->GetWeaponType() == WEAPONTYPE_KNIFE )
					{
						GiveNamedItem( token );
					}
				}
			}
			meleeString = engine->ParseFile( meleeString, token, sizeof( token ) );
		}
	}

	if ( !pistol )
	{
		const char *secondaryString = nullptr;
		if ( GetTeamNumber() == TEAM_CT )
			secondaryString = mp_ct_default_secondary.GetString();
		else if ( GetTeamNumber() == TEAM_TERRORIST )
			secondaryString = mp_t_default_secondary.GetString();

		CSWeaponID weaponId = WeaponIdFromString( secondaryString );
		if ( weaponId )
		{
			//TODO: NEED ECON ITEM
			const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( weaponId );
			if ( pWeaponInfo && pWeaponInfo->GetWeaponType() == WEAPONTYPE_PISTOL )
				GiveNamedItem( secondaryString );
		}
	}

	if ( !rifle )
	{
		const char *primaryString = nullptr;
		if ( GetTeamNumber() == TEAM_CT )
			primaryString = mp_ct_default_primary.GetString();
		else if ( GetTeamNumber() == TEAM_TERRORIST )
			primaryString = mp_t_default_primary.GetString();

		CSWeaponID weaponId = WeaponIdFromString( primaryString );
		if ( weaponId )
		{
			const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( weaponId );
			if ( pWeaponInfo && pWeaponInfo->GetWeaponType() != WEAPONTYPE_KNIFE && pWeaponInfo->GetWeaponType() != WEAPONTYPE_PISTOL && pWeaponInfo->GetWeaponType() != WEAPONTYPE_C4 && pWeaponInfo->GetWeaponType() != WEAPONTYPE_GRENADE && pWeaponInfo->GetWeaponType() != WEAPONTYPE_EQUIPMENT )
				GiveNamedItem( primaryString );
		}
	}

	// give the player grenades if he needs them
	const char *grenadeString = nullptr;
	if ( GetTeamNumber() == TEAM_CT )
		grenadeString = mp_ct_default_grenades.GetString();
	else if ( GetTeamNumber() == TEAM_TERRORIST )
		grenadeString = mp_t_default_grenades.GetString();

	if ( grenadeString && *grenadeString )
	{
		char token[256];
		grenadeString = engine->ParseFile( grenadeString, token, sizeof( token ) );
		while ( grenadeString != nullptr )
		{
			CSWeaponID weaponId = WeaponIdFromString( token );
			if ( weaponId )
			{
				const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( weaponId );
				if ( pWeaponInfo && pWeaponInfo->GetWeaponType() == WEAPONTYPE_GRENADE )
				{
					if ( !HasWeaponOfType( weaponId ) )
						GiveNamedItem( token );
				}
			}
			grenadeString = engine->ParseFile( grenadeString, token, sizeof( token ) );
		}
	}

	if ( Weapon_GetSlot( WEAPON_SLOT_PISTOL ) )
	{
		Weapon_GetSlot( WEAPON_SLOT_PISTOL )->GiveReserveAmmo( AMMO_POSITION_PRIMARY, 250 );
	}

	if ( Weapon_GetSlot( WEAPON_SLOT_RIFLE ) )
	{
		Weapon_GetSlot( WEAPON_SLOT_RIFLE )->GiveReserveAmmo( AMMO_POSITION_PRIMARY, 250 );
	}

	m_bPickedUpWeapon = false; // make sure this is set after getting default weapons

	if ( CSGameRules()->IsPlayingCoopMission() )
	{
		SelectItem( "weapon_healthshot" );
	}
}

bool IsWearableEnabled( loadout_positions_t iSlot )
{
	return iSlot == LOADOUT_POSITION_CLOTHING_HANDS;
}

void CCSPlayer::GiveDefaultWearables( void )
{
	// Must a living human player on a team
	if ( ( GetTeamNumber() != TEAM_CT && GetTeamNumber() != TEAM_TERRORIST ) )
		return;

	// Loop through our current wearables and ensure we're supposed to have them.
	ValidateWearables();

	if ( IsBot() || IsControllingBot() )
		return;

	// Now go through all our loadout slots and find any wearables that we should be wearing.

	for ( int i = LOADOUT_POSITION_FIRST_COSMETIC; i <= LOADOUT_POSITION_LAST_COSMETIC; i++ )
	{
		m_EquippedLoadoutItemIndices[i] = LOADOUT_SLOT_USE_BASE_ITEM;
	}

	for ( int i = LOADOUT_POSITION_FIRST_COSMETIC; i <= LOADOUT_POSITION_LAST_COSMETIC; i++ )
	{
		if ( !IsWearableEnabled( ( loadout_positions_t ) i ) )
			continue;

		GiveWearableFromSlot( ( loadout_positions_t ) i );
	}
}

void CCSPlayer::GiveWearableFromSlot( loadout_positions_t position )
{
	/** Removed for partner depot **/
}

void CCSPlayer::SetClanTag( const char *pTag )
{
	if ( pTag )
	{
		V_strncpy( m_szClanTag, pTag, sizeof( m_szClanTag ) );
	}
}

void CCSPlayer::SetClanName( const char *pName )
{
	if ( pName )
	{
		V_strncpy( m_szClanName, pName, sizeof( m_szClanName ) );
	}
}

void CCSPlayer::InitTeammatePreferredColor()
{
	const char *pColor = engine->GetClientConVarValue( entindex(), "cl_color" );
	int nColor = std::atoi( pColor ); // convar.cpp code parses strings wierdly and cannot enforce range on a value e.g. " 4343" with leading space
	// so we have to just assume that whatever string user supplied would parse as zero

	if ( nColor >= 0 && nColor <= 4 )
	{
		SetTeammatePreferredColor( nColor );
	}
	else
	{
		SetTeammatePreferredColor( 0 );
	}
}

void CCSPlayer::SetTeammatePreferredColor( int nColor )
{
	if ( nColor < 0 || nColor > 4 )
	{
		contract_assert( ( nColor >= 0 && nColor <= 4 ) && "SetTeammatePreferredColor called with an invalid color (outside the range of 0 and 4)" );
		return;
	}

	m_iTeammatePreferredColor = nColor;
}

void CCSPlayer::CreateRagdollEntity_Impl()
{
	// If we already have a ragdoll, don't make another one.
	CCSRagdoll *pRagdoll = entity_cast<CCSRagdoll>( m_hRagdoll.Get() );

	if ( !pRagdoll )
	{
		// create a new one
		pRagdoll = entity_cast<CCSRagdoll>( CreateEntityByName( "cs_ragdoll" ) );
	}

	if ( pRagdoll )
	{
		pRagdoll->m_vecRagdollVelocity = GetAbsVelocity();
		pRagdoll->m_vecForce = m_vecTotalBulletForce;
		pRagdoll->m_hPlayer = this;
		pRagdoll->m_vecRagdollOrigin = GetAbsOrigin();
		pRagdoll->m_nModelIndex = m_nModelIndex;
		pRagdoll->m_nForceBone = m_nForceBone;
		pRagdoll->m_iDeathPose = m_iDeathPose;
		pRagdoll->m_iDeathFrame = m_iDeathFrame;
		pRagdoll->m_flDeathYaw = m_flDeathYaw;
		pRagdoll->m_flAbsYaw = GetAbsAngles()[YAW];
		pRagdoll->Init();
	}

	// ragdolls will be removed on round restart automatically
	m_hRagdoll = pRagdoll;
}

int CCSPlayer::OnTakeDamage_Alive_Impl( const CTakeDamageInfo &info )
{
	if ( m_bGunGameImmunity )
	{
		// No damage if immune
		return 0;
	}

	// set damage type sustained
	m_bitsDamageType |= info.GetDamageType();

	if ( !CBaseCombatCharacter::OnTakeDamage_Alive_Impl( info ) )
		return 0;

	// don't apply damage forces in CS

	// fire global game event

	IGameEvent * event = gameeventmanager->CreateEvent( "player_hurt" );

	if ( event )
	{
		event->SetInt("userid", GetUserID() );
		event->SetInt("health", Max(0, m_iHealth.Get() ) );
		event->SetInt("armor", Max(0, ArmorValue() ) );

		event->SetInt( "dmg_health", m_lastDamageHealth );
		event->SetInt( "dmg_armor", m_lastDamageArmor );

		if ( info.GetDamageType() & DMG_BLAST )
		{
			event->SetInt( "hitgroup", HITGROUP_GENERIC );
		}
		else
		{
			event->SetInt( "hitgroup", m_LastHitGroup );
		}

		CBaseEntity * attacker = info.GetAttacker();
		const char *weaponName = "";

		// FIXME[pmf]: this could break with dynamic weapons
		if ( attacker->IsPlayer() )
		{
			CBasePlayer *player = ToBasePlayer( attacker );
			event->SetInt("attacker", player->GetUserID() ); // hurt by other player

			CBaseEntity *pInflictor = info.GetInflictor();
			if ( pInflictor )
			{
				if ( pInflictor == player )
				{
					// If the inflictor is the killer,  then it must be their current weapon doing the damage
					if ( player->GetActiveWeapon() )
					{
						weaponName = player->GetActiveWeapon()->GetClassname();
					}
				}
				else
				{
					weaponName = STRING( pInflictor->m_iClassname );  // it's just that easy
				}
			}
		}
		else
		{
			event->SetInt("attacker", 0 ); // hurt by "world"
		}

		if ( IsWeaponClassname( weaponName ) )
		{
			weaponName += WEAPON_CLASSNAME_PREFIX_LENGTH;
		}
		else if ( StringHasPrefixCaseSensitive( weaponName, "hegrenade" ) )	//"hegrenade_projectile"
		{
			// [tj] Handle grenade-surviving achievement
			if ( IsOtherEnemy( info.GetAttacker()->entindex() ) )
			{
				m_grenadeDamageTakenThisRound += info.GetDamage();
			}

			weaponName = "hegrenade";
		}
		else if ( StringHasPrefixCaseSensitive( weaponName, "flashbang" ) )	//"flashbang_projectile"
		{
			weaponName = "flashbang";
		}
		else if ( StringHasPrefixCaseSensitive( weaponName, "smokegrenade" ) )	//"smokegrenade_projectile"
		{
			weaponName = "smokegrenade";
		}

		event->SetString( "weapon", weaponName );
		event->SetInt( "priority", 6 ); // player_hurt

		gameeventmanager->FireEvent( event );
	}

	return 1;
}

// Returns the % of the enemies this player killed in the round
int CCSPlayer::GetPercentageOfEnemyTeamKilled()
{
	if ( m_NumEnemiesAtRoundStart > 0 )
	{
		if ( m_NumEnemiesKilledThisRound > m_NumEnemiesAtRoundStart )
		{
			DevMsg( "Invalid percentage of enemies killed\n" );
		}
		return RoundFloatToInt( (float )m_NumEnemiesKilledThisRound / (float)m_NumEnemiesAtRoundStart * 100.0f );
	}

	return 0;
}

void CCSPlayer::HandleOutOfAmmoKnifeKills( CCSPlayer* pAttackerPlayer, CWeaponCSBase* pAttackerWeapon )
{
	if ( pAttackerWeapon &&
		pAttackerWeapon->IsA( WEAPON_KNIFE ) )
	{
		// if they were out of ammo in their primary and secondary AND had a primary or secondary, log as an out of ammo knife kill

		bool hasValidPrimaryOrSecondary = false; // can't really be out of ammo on anything if we don't have either a primary or a secondary
		bool allPrimaryAndSecondariesOutOfAmmo = true;

		if(	pAttackerPlayer->HasPrimaryWeapon() )
		{
			hasValidPrimaryOrSecondary = true;

			CBaseCombatWeapon *pWeapon = pAttackerPlayer->Weapon_GetSlot( WEAPON_SLOT_RIFLE );
			if( !pWeapon || !pAttackerPlayer->DidPlayerEmptyAmmoForWeapon( pWeapon ) )
			{
				allPrimaryAndSecondariesOutOfAmmo = false;
			}
		}
		if(	pAttackerPlayer->HasSecondaryWeapon() )
		{
			hasValidPrimaryOrSecondary = true;

			CBaseCombatWeapon *pWeapon = pAttackerPlayer->Weapon_GetSlot( WEAPON_SLOT_PISTOL );
			if( !pWeapon || !pAttackerPlayer->DidPlayerEmptyAmmoForWeapon( pWeapon ) )
			{
				allPrimaryAndSecondariesOutOfAmmo = false;
			}
		}

		if( hasValidPrimaryOrSecondary && allPrimaryAndSecondariesOutOfAmmo )
		{
			pAttackerPlayer->IncrKnifeKillsWhenOutOfAmmo();
		}

	}
}

class CPlayerTrophy : public CPhysicsProp
{
public:
	void OnTouchLoot( CBaseEntity *other )
	{
	/** Removed for partner depot **/
	}
};

void CCSPlayer::Event_Killed_Impl( const CTakeDamageInfo &info )
{
	SetKilledTime( gpGlobals->curtime );

	// [pfreese] Process on-death achievements
	ProcessPlayerDeathAchievements(ToCSPlayer(info.GetAttacker() ), this, info );

	SetArmorValue( 0 );

	m_bIsRespawningForDMBonus = false;

	// [tj] Added a parameter so we know if it was death that caused the drop
	// [menglish] Keep track of what the player has dropped for the freeze panel callouts
	CBaseEntity* pAttacker = info.GetAttacker();
	bool friendlyFire = pAttacker && IsOtherSameTeam( pAttacker->GetTeamNumber() ) && !IsOtherEnemy( pAttacker->entindex() );

	CCSPlayer* pAttackerPlayer = ToCSPlayer( info.GetAttacker() );
	if ( pAttackerPlayer )
	{
		CWeaponCSBase* pAttackerWeapon = entity_cast<CWeaponCSBase>( info.GetWeapon() );	// this can be NULL if the kill is by HE/molly/impact/etc. (inflictor is non-NULL and points to grenade then)

		if ( CSGameRules()->IsPlayingGunGameProgressive() && gg_knife_kill_demotes.GetBool() )
		{
			if ( pAttackerWeapon && pAttackerWeapon->IsA( WEAPON_KNIFE ) )
			{
				if ( IsOtherEnemy( pAttackerPlayer->entindex() ) )	// Don't demote a team member
				{
					// Killed by a knife, so drop one weapon class
					SubtractProgressiveWeaponIndex();

					CRecipientFilter filter;
					filter.AddRecipient( this );
					filter.MakeReliable();
					CFmtStr fmtEntName( "#ENTNAME[%d]%s", pAttackerPlayer->entindex(), pAttackerPlayer->GetPlayerName() );
					UTIL_ClientPrintFilter( filter, HUD_PRINTTALK, "#Cstrike_TitlesTXT_Hint_lost_a_level", fmtEntName.Access() );
					// todo: play this sound: orch_hit_csharp_short?
				}
			}
		}

		// killed by a taser?
		if ( pAttackerWeapon && pAttackerWeapon->IsA( WEAPON_TASER ) )
		{
			m_bKilledByTaser = true;
		}

		if ( pAttackerPlayer != this && cash_player_get_killed.GetInt() != 0 )
		{
			AddAccountAward( PlayerCashAward::RESPAWN );
		}

		HandleOutOfAmmoKnifeKills( pAttackerPlayer, pAttackerWeapon );

		// here we figure out if the attacker saved another person
		Vector forward;
		AngleVectors( EyeAngles(), &forward, nullptr, nullptr);
		CTeam *pAttackerTeam = GetGlobalTeam( pAttackerPlayer->GetTeamNumber() );
		if ( pAttackerTeam && !( m_LastDamageType & DMG_FALL ) && !m_wasNotKilledNaturally )
		{
			for ( int iPlayer = 0; iPlayer < pAttackerTeam->GetNumPlayers(); iPlayer++ )
			{
				CCSPlayer *pPlayer = ToCSPlayer( pAttackerTeam->GetPlayer( iPlayer ) );
				if ( !pPlayer || pAttackerPlayer == this || pPlayer == this || pPlayer == pAttackerPlayer )
					continue;

				if ( pAttackerPlayer->IsOtherEnemy( pPlayer->entindex() ) )
					continue;

				contract_assert( pPlayer->GetTeamNumber() == pAttackerTeam->GetTeamNumber() );

				if ( pPlayer->m_lifeState == LIFE_ALIVE )
				{
					Vector toAimSpot = pPlayer->EyePosition() - EyePosition();
					toAimSpot.NormalizeInPlace();
					float flKillerCone = DotProduct( toAimSpot, forward );
					// aiming tolerance depends on how close the target is - closer targets subtend larger angles
					float aimTolerance = 0.8f;
					if ( flKillerCone >= aimTolerance )
					{
						// the target was aiming at this player, now do a quick trace to them to see if they could actually shoot them
						trace_t result;
						UTIL_TraceLine( EyePosition(), pPlayer->EyePosition(), MASK_SOLID, this, COLLISION_GROUP_NONE, &result );
						if ( !result.Ent<CBaseEntity>() || result.Ent<CBaseEntity>() != pPlayer )
							continue;

						if ( GetActiveCSWeapon() )
						{
							// if they are holding a grenade or the c4, don't count it
							if ( GetActiveCSWeapon()->GetWeaponType() == WEAPONTYPE_GRENADE || GetActiveCSWeapon()->GetWeaponType() == WEAPONTYPE_C4 )
								continue;

							Vector vecLength = (result.startpos - result.endpos);

							// if they are holding a knife or taser, check knife range
							if ( GetActiveCSWeapon()->GetWeaponType() == WEAPONTYPE_KNIFE && ( vecLength.Length() > 80.0f ) )
								continue;
							if ( GetActiveCSWeapon()->GetCSWeaponID() == WEAPON_TASER && ( vecLength.Length() > 200.0f ) )
								continue;
						}
						// now make sure that the "saved" player wasn't looking directly at the guy who was killed
						Vector vecAttackerFwd;
						AngleVectors( pPlayer->EyeAngles(), &vecAttackerFwd, nullptr, nullptr);
						Vector toKilledSpot = EyePosition() - pPlayer->EyePosition();
						toKilledSpot.NormalizeInPlace();
						float flKilledCone = DotProduct( toKilledSpot, vecAttackerFwd );
						if ( flKilledCone < 0.65f )
						{
							// we got it!  send a message to the "saved"
							CSingleUserRecipientFilter usersaved( pPlayer );
							usersaved.MakeReliable();
							CFmtStr fmtEntName( "#ENTNAME[%d]%s", entindex(), GetPlayerName() );
							UTIL_ClientPrintFilter( usersaved, HUD_PRINTTALK, "#Chat_SavePlayer_Saved",
								CFmtStr( "#ENTNAME[%d]%s", pAttackerPlayer->entindex(), pAttackerPlayer->GetPlayerName() ),
								CFmtStr( "#ENTNAME[%d]%s", entindex(), GetPlayerName() ) );

							// now send a message to the "savior"
							CSingleUserRecipientFilter usersavior( pAttackerPlayer );
							usersavior.MakeReliable();
							UTIL_ClientPrintFilter( usersavior, HUD_PRINTTALK, "#Chat_SavePlayer_Savior",
								CFmtStr( "#ENTNAME[%d]%s", pPlayer->entindex(), pPlayer->GetPlayerName() ),
								CFmtStr( "#ENTNAME[%d]%s", entindex(), GetPlayerName() ) );

							// now send a message to the "savior"
							CTeamRecipientFilter teamfilter( TEAM_SPECTATOR, true );
							UTIL_ClientPrintFilter( teamfilter, HUD_PRINTTALK, "#Chat_SavePlayer_Spectator",
								CFmtStr( "#ENTNAME[%d]%s", pAttackerPlayer->entindex(), pAttackerPlayer->GetPlayerName() ),
								CFmtStr( "#ENTNAME[%d]%s", pPlayer->entindex(), pPlayer->GetPlayerName() ),
								CFmtStr( "#ENTNAME[%d]%s", entindex(), GetPlayerName() ) );
							break;
						}
					}
				}
			}
		}
	}

	// if we died from killing ourself, check if we should lose a weapon in progressive
	DecrementProgressiveWeaponFromSuicide();

	//Only count the drop if it was not friendly fire
	DropWeapons(true, !friendlyFire );

	m_iNumFollowers = 0;

	// Just in case the progress bar is on screen, kill it.
	SetProgressBarTime( 0 );

	m_bIsDefusing = false;
	m_bIsGrabbingHostage = false;

	m_bHasNightVision = false;
	m_bNightVisionOn = false;

	// [dwenger] Added for fun-fact support
	m_bPickedUpDefuser = false;
	m_bDefusedWithPickedUpKit = false;
	m_bPickedUpWeapon = false;
	m_bAttemptedDefusal = false;
	m_nPreferredGrenadeDrop = 0;
	m_bIsSpawning = false;

	m_flDefusedBombWithThisTimeRemaining = 0;

	m_bHasHelmet = false;
	m_bHasHeavyArmor = false;

	m_flFlashDuration = 0.0f;
	if( FlashlightIsOn() )
		FlashlightTurnOff();

	// show killer in death cam mode
	if( IsValidObserverTarget( info.GetAttacker() ) )
	{
		SetObserverTarget( info.GetAttacker() );
	}
	else
	{
		ResetObserverMode();
	}

	//update damage info with our accumulated physics force
	CTakeDamageInfo subinfo = info;
	subinfo.SetDamageForce( m_vecTotalBulletForce );

	//Adrian: Select a death pose to extrapolate the ragdoll's velocity.
	SelectDeathPose( info );

	// See if there's a ragdoll magnet that should influence our force.
	CRagdollMagnet *pMagnet = CRagdollMagnet::FindBestMagnet( this );
	if( pMagnet )
	{
		m_vecTotalBulletForce += pMagnet->GetForceVector( this );
	}

	// Note: since we're dead, it won't draw us on the client, but we don't set EF_NODRAW
	// because we still want to transmit to the clients in our PVS.
	CreateRagdollEntity();

	State_Transition( STATE_DEATH_ANIM );	// Transition into the dying state.
	BaseClass::Event_Killed_Impl( subinfo );

	if ( IsAssassinationTarget() )
	{
		CPlayerTrophy *pLoot = (CPlayerTrophy*)CreateEntityByName( "prop_physics" );
		Vector vecDir = RandomVector( 0.0f, 25.0f );
		pLoot->SetAbsOrigin( GetAbsOrigin() + vecDir + Vector( 0.f, 0.f, 35.f ) );
		pLoot->KeyValue( "model", g_pszLootModelName );
		pLoot->SetAbsVelocity( vecDir );
		pLoot->SetLocalAngularVelocity( QAngle( RandomFloat( 50, 100 ), RandomFloat( 50, 100 ), RandomFloat( 50, 100 ) ) );
		pLoot->Spawn();
		pLoot->SetCollisionGroup( COLLISION_GROUP_INTERACTIVE );
		pLoot->SetTouch( &CPlayerTrophy::OnTouchLoot );
	}

	// [pfreese] If this kill ended the round, award the MVP to someone on the
	// winning team.
	// TODO - move this code somewhere else more MVP related

	if ( CSGameRules()->IsPlayingGunGameTRBomb() )
	{
		// Lose all awarded grenades on death
		m_bGunGameTRModeHasHEGrenade = false;
		m_bGunGameTRModeHasFlashbang = false;
		m_bGunGameTRModeHasMolotov = false;
		m_bGunGameTRModeHasIncendiary = false;
	}

	if ( CSGameRules()->IsPlayingGunGame() )
	{
		RecordRebuyStructLastRound();

		if ( pAttacker != this || !IsAbleToInstantRespawn() )
		{
			// Re-evaluate end-of-gun-game when a player is killed
			if ( CSGameRules()->CheckWinConditions() )
			{
				m_bMadeFinalGunGameProgressiveKill = false;
//				int nEntity2 = pAttackerPlayer ? pAttackerPlayer->entindex() : this->entindex();
//				CSGameRules()->StartSlomoDeathCam( this->entindex(), nEntity2 );
			}
		}
	}
	else
	{
		if ( CSGameRules()->CheckWinConditions() )
		{
//			int nEntity2 = pAttackerPlayer ? pAttackerPlayer->entindex() : this->entindex();
//			CSGameRules()->StartSlomoDeathCam( this->entindex(), nEntity2 );
		}
	}

	SendLastKillerDamageToClient( pAttackerPlayer );

	OutputDamageGiven();
	OutputDamageTaken();

	if ( m_bPunishedForTK )
	{
		m_bPunishedForTK = false;
		HintMessage( "#Hint_cannot_play_because_tk", true, true );
	}

	if ( CSGameRules()->ShouldRecordMatchStats() )
	{
		m_iMatchStats_LiveTime.GetForModify( CSGameRules()->GetRoundsPlayed() ) += CSGameRules()->GetRoundElapsedTime();

		// Keep track in QMM data
		if ( m_uiAccountId && CSGameRules() )
		{
			if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
			{
				pQMM->m_iMatchStats_LiveTime[ CSGameRules()->GetRoundsPlayed() ] = m_iMatchStats_LiveTime.Get( CSGameRules()->GetRoundsPlayed() );
			}
		}
	}

	if ( IsControllingBot() )	// Should this be here, or at the top?
	{
		ReleaseControlOfBot();
	}

	if ( pAttackerPlayer &&
		!CSGameRules()->IsWarmupPeriod() &&
		CSGameRules()->IsPlayingCooperativeGametype() )
	{
		int nTeamCheck = CSGameRules()->IsHostageRescueMap() ? TEAM_TERRORIST : TEAM_CT;
		if ( CSGameRules()->IsPlayingCoopMission() )
			nTeamCheck = TEAM_CT;

		if ( pAttacker->GetTeamNumber() == nTeamCheck )
		{
			CWeaponCSBase* pSpecialWeapon = entity_cast<CWeaponCSBase>( info.GetWeapon() );	// this can be NULL if the kill is by HE/molly/impact/etc. (inflictor is non-NULL and points to grenade then)
			if ( CSGameRules()->CheckGotGuardianModeSpecialKill( pSpecialWeapon ) )
			{
				CSingleUserRecipientFilter filter( pAttackerPlayer );
				EmitSound( filter, pAttackerPlayer->entindex(), "GunGameWeapon.ImpendingLevelUp" );
			}
		}

		if ( GetTeamNumber() == nTeamCheck )
		{
			CBroadcastRecipientFilter filtermsg;
			filtermsg.RemoveAllRecipients();

			//play a sound here for all players on the player team to indicate that someone died
			for ( int j = 1; j <= MAX_PLAYERS; j++ )
			{
				CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( j ) );
				if ( pPlayer && pPlayer->GetTeamNumber() == nTeamCheck )
				{
					if ( pPlayer != this )
						filtermsg.AddRecipient( pPlayer );

					CSingleUserRecipientFilter filter( pPlayer );
					pPlayer->EmitSound( filter, pPlayer->entindex(), "UI.ArmsRace.Demoted" );
				}
			}

			UTIL_ClientPrintFilter( filtermsg, HUD_PRINTCENTER, "#SFUI_Notice_Guardian_PlayerHasDied", GetPlayerName() );
		}
	}
}

bool CCSPlayer::IsCloseToActiveBomb( void )
{
	float bombCheckDistSq = AchievementConsts::KillEnemyNearBomb_MaxDistance * AchievementConsts::KillEnemyNearBomb_MaxDistance;
	for ( int i=0; i < std::ssize( g_PlantedC4s ); i++ )
	{
		CPlantedC4 *pC4 = g_PlantedC4s[i];

		if ( pC4 && pC4->IsBombActive() )
		{
			Vector bombPos = pC4->GetAbsOrigin();
			Vector distToBomb = this->GetAbsOrigin() - bombPos;
			if ( distToBomb.LengthSqr() < bombCheckDistSq )
			{
				return true;
			}
		}
	}

	return false;
}

bool CCSPlayer::IsCloseToHostage( void )
{
	float hostageCheckDistSq = AchievementConsts::KillEnemyNearHostage_MaxDistance * AchievementConsts::KillEnemyNearHostage_MaxDistance;
	for ( int i=0; i < std::ssize( g_Hostages ); i++ )
	{
		CHostage *pHostage = g_Hostages[i];
		if ( pHostage && pHostage->IsValid() )
		{
			Vector hostagePos = pHostage->GetAbsOrigin();
			Vector distToHostage = this->GetAbsOrigin() - hostagePos;
			if ( distToHostage.LengthSqr() < hostageCheckDistSq )
			{
				return true;
			}
		}
	}

	return false;
}

bool CCSPlayer::IsObjectiveKill( CCSPlayer* pCSVictim )
{
	// check all cases where this kill is 'objective' Based

	// Killing someone close to a hostage
	if ( ( pCSVictim && pCSVictim->IsCloseToHostage() ) ||
		this->IsCloseToHostage() )
		return true;

	switch ( GetTeamNumber() )
	{
	case TEAM_TERRORIST:
		// Terrorist kills CT in a bomb plant zone after a bomb is planted
		if ( ( pCSVictim && pCSVictim->IsCloseToActiveBomb() )
			|| this->IsCloseToActiveBomb() )
			return true;

		// Terrorist kills hostage rescuer
		if ( pCSVictim && ( pCSVictim->GetNumFollowers() > 0 ) )
			return true;

		break;

	case TEAM_CT:
		// killing someone WHILE guiding hostages
		if ( this->GetNumFollowers() > 0 )
			return true;

		break;
	}

	return false;
}

// [menglish, tj] Update and check any one-off achievements based on the kill
// Notify that I've killed some entity. (called from Victim's Event_Killed ).
// (dkorus:  This function appears to be misnamed, it also called for self kills/suicides )
void CCSPlayer::Event_KilledOther_Impl( CBaseEntity *pVictim, const CTakeDamageInfo &info )
{
	BaseClass::Event_KilledOther_Impl(pVictim, info );

	if ( !CSGameRules() )
		return;

	CCSPlayer *pCSVictim = ToCSPlayer( pVictim );
	CCSPlayer *pCSAttacker = ToCSPlayer( info.GetAttacker() );
	if ( pCSVictim == pCSAttacker )
	{
		// Bail if this was a suicide
		return;
	}

	if ( IsOtherSameTeam( pVictim->GetTeamNumber() ) && !IsOtherEnemy( pCSVictim )  && pVictim != pCSAttacker )
	{
		CSGameRules()->ScorePlayerTeamKill( pCSAttacker );
		UpdateTeamLeaderPlaySound( pCSAttacker->GetTeamNumber() );
	}
	else // on a different team from the attacker
	{

		// score kill
		if ( pCSAttacker && pCSVictim &&
			(pVictim->GetTeamNumber() == TEAM_CT || pVictim->GetTeamNumber() == TEAM_TERRORIST ) ) // this makes sure the victim is not a hostage before awarding a score
		{
			if ( pCSAttacker->IsObjectiveKill( pCSVictim ) )
				CSGameRules()->ScorePlayerObjectiveKill( pCSAttacker );
			else
				CSGameRules()->ScorePlayerKill( pCSAttacker );
		}
		else if ( pCSAttacker && pVictim && StringHasPrefixCaseSensitive( pVictim->GetClassname(), "chicken" ) )
		{
			CWeaponCSBase* pWeapon = entity_cast<CWeaponCSBase>( info.GetWeapon() );
			pCSAttacker->AddDeathmatchKillScore( 1, pWeapon ? pWeapon->GetCSWeaponID() : WEAPON_NONE,
				pWeapon ? pWeapon->GetDefaultLoadoutSlot() : LOADOUT_POSITION_INVALID );

			if ( IGameEvent *event = CSGameRules()->CreateWeaponKillGameEvent( "other_death", info ) )
			{
				event->SetInt("otherid", pVictim->entindex() );
				event->SetString("othertype", "chicken" );
				gameeventmanager->FireEvent( event );
			}

			m_NumChickensKilledThisSpawn++;
		}

		// Killed an enemy
		if ( CSGameRules()->IsPlayingGunGame() && pCSVictim && pCSAttacker )
		{
			bool bBonus = false;

			if ( !IsControllingBot() )
			{
				m_iNumGunGameKillsWithCurrentWeapon++;
			}

			IGameEvent * event = gameeventmanager->CreateEvent( "gg_killed_enemy" );

			if ( event )
			{
				event->SetInt("victimid", engine->GetPlayerUserId( pCSVictim->edict() ) );
				event->SetInt("attackerid", engine->GetPlayerUserId( pCSAttacker->edict() ) );
				if ( pCSVictim->GetDeathFlags() & CS_DEATH_DOMINATION )
				{
					event->SetInt( "dominated", 1 );
				}
				else if ( pCSVictim->GetDeathFlags() & CS_DEATH_REVENGE )
				{
					event->SetInt( "revenge", 1 );
				}

				if ( CSGameRules()->IsPlayingGunGameDeathmatch() && pCSAttacker->GetActiveCSWeapon() &&
					CSGameRules()->IsDMBonusActive() && ( CSGameRules()->GetDMBonusWeaponLoadoutSlot() == pCSAttacker->GetActiveCSWeapon()->GetDefaultLoadoutSlot() ) )
						bBonus = true;
				event->SetInt( "bonus", bBonus );

				gameeventmanager->FireEvent( event );

			}

			if ( CSGameRules()->IsPlayingGunGameTRBomb() )
			{
				// don't award if controlling a bot or in the warmup round
				if ( !IsControllingBot() && !CSGameRules()->IsWarmupPeriod() )
				{
					// Don't allow kill points for upgrades after a round has ended - (with some slack)
					// also don't upgrade if we hit the last round before half-time
					if ( CSGameRules()->GetRoundRestartTime() + 0.5f < gpGlobals->curtime && !CSGameRules()->IsLastRoundBeforeHalfTime() )
					{
						// Bump up the count of how many kills this player has in the current round
						m_iNumGunGameTRKillPoints++;
						m_iNumGunGameTRBombTotalPoints++;

						ConVarRef mp_ggtr_bomb_pts_for_upgrade(	"mp_ggtr_bomb_pts_for_upgrade" );
						if ( m_iNumGunGameTRKillPoints == mp_ggtr_bomb_pts_for_upgrade.GetInt() || CSGameRules()->GetGunGameTRBonusGrenade( this ) > 0 )
						{
							// Play client sound for impending weapon upgrade...
							SendGunGameWeaponUpgradeAlert();
						}
					}
				}

				// Test for end of round for gun game TR (ensure that the weapon that made the kill is the one that matches the last weapon in the progression )
				CWeaponCSBase* pWeapon = entity_cast<CWeaponCSBase>( info.GetWeapon() );
				CEconItemView* pItem = pWeapon ? pWeapon->GetEconItemView() : nullptr;
				int wID = WEAPON_NONE;
				if ( pItem != nullptr )
				{
					wID = pItem->GetItemIndex();
				}
				else
				{
					const CCSWeaponInfo* pDamageWeaponInfo = GetWeaponInfoFromDamageInfo( info );
					wID = pDamageWeaponInfo ? pDamageWeaponInfo->m_weaponId : WEAPON_NONE;
				}
				int curwID = CSGameRules()->GetCurrentGunGameWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() );
				if ( wID == curwID && CSGameRules()->IsFinalGunGameProgressiveWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() ) )
				{
					// Determine if current # kills with this weapon >= # kills necessary to level up the weapon
					if ( m_iNumGunGameKillsWithCurrentWeapon >= CSGameRules()->GetGunGameNumKillsRequiredForWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() ) )
					{
						// Made the proper number of kills with the final weapon so record this fact
						m_bMadeFinalGunGameProgressiveKill = true;

					}
				}
			}

			bool bKilledLeader = false;
			//bool bUpgradedWeapon = false;

			if ( CSGameRules()->IsPlayingGunGameProgressive() )
			{
				if ( pCSVictim != pCSAttacker )
				{
					// Test for end of round
					if ( CSGameRules()->IsFinalGunGameProgressiveWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() ) )
					{
						// Determine if current # kills with this weapon == # kills necessary to level up the weapon
						if ( m_iNumGunGameKillsWithCurrentWeapon == CSGameRules()->GetGunGameNumKillsRequiredForWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() ) )
						{
							// Made the proper number of kills with the final weapon so record this fact
							m_bMadeFinalGunGameProgressiveKill = true;
						}
					}
					else
					{
						int nOtherTeam = pCSVictim->GetTeamNumber();
						bool bIsCurrentLeader = entindex() == GetGlobalTeam( GetTeamNumber() )->GetGGLeader( GetTeamNumber() );
						bKilledLeader = pCSVictim->entindex() == GetGlobalTeam( nOtherTeam )->GetGGLeader( nOtherTeam );
						// send e message that you killed the enemy leader
						if ( bKilledLeader && !bIsCurrentLeader )
							ClientPrint( this, HUD_PRINTCENTER, "#Player_Killed_Enemy_Leader" );

						bool bWithKnife = false;
						if ( pCSAttacker == this )
						{
							CWeaponCSBase* pAttackerWeapon = entity_cast<CWeaponCSBase>( GetActiveWeapon() );
							if ( pAttackerWeapon && pAttackerWeapon->IsA( WEAPON_KNIFE ) )
								bWithKnife = true;
						}

						// Determine if current # kills with this weapon == # kills necessary to level up the weapon
						if ( bWithKnife || (!bIsCurrentLeader && bKilledLeader) || m_iNumGunGameKillsWithCurrentWeapon == CSGameRules()->GetGunGameNumKillsRequiredForWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() ) )
						{
							// Reset kill count with respect to new weapon
							m_iNumGunGameKillsWithCurrentWeapon = 0;

							m_iNumRoundKills = 0;
							m_iNumRoundKillsHeadshots = 0;
							m_iNumRoundTKs = 0;

							CSingleUserRecipientFilter filter( this );
							//bUpgradedWeapon = true;

							// emit the level up sound here because emily wants them
							// to overlap with the leader acquisition sound
							EmitSound( filter, entindex(), "UI.ArmsRace.LevelUp" );

							// Single Player Progressive Gun Game, so give the next weapon
							GiveNextProgressiveGunGameWeapon();
// 							if ( CSGameRules()->IsPlayingGunGameProgressive() )
// 							{
// 								int nRequiredKills = CSGameRules()->GetGunGameNumKillsRequiredForWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() );
// 								if ( m_iNumGunGameKillsWithCurrentWeapon >= nRequiredKills || m_iNumRoundKills >= nRequiredKills )
// 								{
// 									// if we hit the max for this weapon and
//
// 								}
// 							}

							// Alert everyone that this player has the final ggp weapon
							if ( CSGameRules()->IsFinalGunGameProgressiveWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() ) )
							{
								IGameEvent * eventGGFinalWeap = gameeventmanager->CreateEvent( "gg_final_weapon_achieved" );

								// Change the UI to reflect gun-game last weapon level reached
								//ConVarRef sf_ui_tint( "sf_ui_tint" );
								//sf_ui_tint.SetValue( g_KnifeLevelTint );

								if ( eventGGFinalWeap )
								{
									//CCSPlayer *pCSAchiever = ( CCSPlayer* )( info.GetAttacker() );

									eventGGFinalWeap->SetInt("playerid", pCSAttacker ? engine->GetPlayerUserId( pCSAttacker->edict() ) : -1 );

									gameeventmanager->FireEvent( eventGGFinalWeap );

									CRecipientFilter filterKnifeLevelNotification;
									for ( int i = 1; i <= gpGlobals->maxClients; i++ )
									{
										CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );

										if ( pPlayer && ( pPlayer->GetTeamNumber() == TEAM_SPECTATOR || pPlayer->GetTeamNumber() == TEAM_CT || pPlayer->GetTeamNumber() == TEAM_TERRORIST ) )
										{
											filterKnifeLevelNotification.AddRecipient( pPlayer );
										}
									}
									filterKnifeLevelNotification.MakeReliable();
									CFmtStr fmtEntName;
									if ( pCSAttacker )
										fmtEntName.AppendFormat( "#ENTNAME[%d]%s", pCSAttacker->entindex(), pCSAttacker->GetPlayerName() );
									UTIL_ClientPrintFilter( filterKnifeLevelNotification, HUD_PRINTTALK, "#SFUI_Notice_Knife_Level", fmtEntName.Access() );
								}
							}
						}
					}
				}
			}

			if ( this == pCSAttacker )
			{
				// force a sort right now
				GetGlobalTeam( GetTeamNumber() )->DetermineGGLeaderAndSort();

				bool bPlayedLeaderSound = UpdateTeamLeaderPlaySound( GetTeamNumber() );
				if ( !bPlayedLeaderSound )
				{
					int nConsecutiveKills = CCS_GameStats.FindPlayerStats( pCSVictim ).statsKills.iNumKilledByUnanswered[entindex()];

					CSingleUserRecipientFilter filter( this );
					// check if we got bonus points first and play that sound
					if ( 0/*bKilledLeader*/ )
					{
						EmitSound( filter, entindex(), "UI.DeathMatchBonusKill" );
					}
// 					else if ( bUpgradedWeapon )
// 					{
// 						EmitSound( filter, entindex(), "UI.ArmsRace.LevelUp" );
// 					}
					else if ( bBonus )
					{
						EmitSound( filter, entindex(), "UI.DeathMatchBonusKill" );
					}
					else if ( CSGameRules()->IsPlayingGunGameProgressive() == false )
					{
						if ( nConsecutiveKills < 2 )
						{
							//EmitSound( filter, entindex(), "Music.Kill_01" );
						}
						else if ( nConsecutiveKills < 3 )
						{
							//EmitSound( filter, entindex(), "Music.Kill_02" );
						}
						else if ( nConsecutiveKills < 4 )
						{
							//EmitSound( filter, entindex(), "Music.Kill_03" );
						}
					}
				}
			}
		}

		if ( pCSVictim && ( pCSVictim->GetDeathFlags() & CS_DEATH_DOMINATION || IsPlayerDominated( pCSVictim->entindex() ) ) )
		{
			m_hDominateEffectPlayer = pCSVictim;
			m_flDominateEffectDelayTime = gpGlobals->curtime + 1.0f;
		}
	}
}

void CCSPlayer::GiveCurrentProgressiveGunGameWeapon( void )
{
	int currentWeaponID = CSGameRules()->GetCurrentGunGameWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() );

	if ( currentWeaponID != -1 )
	{
		// Drop the current pistol
		CBaseCombatWeapon *pWeapon;

		pWeapon = Weapon_GetSlot( WEAPON_SLOT_PISTOL );
		DestroyWeapon( pWeapon );

		// Drop the current rifle
		pWeapon = Weapon_GetSlot( WEAPON_SLOT_RIFLE );
		DestroyWeapon( pWeapon );

		// Assign the weapon
		GiveWeaponFromID( currentWeaponID );
	}

	// Tell game rules to recalculate the current highest gun game index
	CSGameRules()->CalculateMaxGunGameProgressiveWeaponIndex();
}

void CCSPlayer::IncrementGunGameProgressiveWeapon( int nNumLevelsToIncrease )
{
	int newWeaponIndex = m_iGunGameProgressiveWeaponIndex + nNumLevelsToIncrease - 1;

	if ( newWeaponIndex >= CSGameRules()->GetNumProgressiveGunGameWeapons( GetTeamNumber() ) - 1 )
	{
		// Clamp weapon index to 2nd to last index
		newWeaponIndex = CSGameRules()->GetNumProgressiveGunGameWeapons( GetTeamNumber() ) - 2;
	}

	if ( newWeaponIndex >= m_iGunGameProgressiveWeaponIndex )
	{
		// Bump up the player's weapon level to the new weapon
		m_iGunGameProgressiveWeaponIndex = newWeaponIndex;

		GiveNextProgressiveGunGameWeapon();
	}
}

void CCSPlayer::GiveNextProgressiveGunGameWeapon( void )
{
	int nextWeaponID = CSGameRules()->GetNextGunGameWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() );

	if ( nextWeaponID != -1 )
	{
		// Assign the next weapon to use
		m_iGunGameProgressiveWeaponIndex++;

		// Drop the current pistol
		CBaseCombatWeapon *pWeapon;

		pWeapon = Weapon_GetSlot( WEAPON_SLOT_PISTOL );
		DestroyWeapon( pWeapon );

		// Drop the current rifle
		pWeapon = Weapon_GetSlot( WEAPON_SLOT_RIFLE );
		DestroyWeapon( pWeapon );

		if ( nextWeaponID == WEAPON_KNIFE || nextWeaponID == WEAPON_KNIFE_GG )
		{
			// Drop the knife so that when we re-give it it will be primary
			pWeapon = Weapon_GetSlot( WEAPON_SLOT_KNIFE );
			DestroyWeapon( pWeapon );
		}

		// Assign the new weapon
		GiveWeaponFromID( nextWeaponID );

		// Send a game event for leveling up
		if ( CSGameRules()->IsPlayingGunGameTRBomb() )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "ggtr_player_levelup" );
			if ( event )
			{
				const char* szName = WeaponIdAsString( static_cast<CSWeaponID>(nextWeaponID ) );

				event->SetInt( "userid", GetUserID() );
				event->SetInt( "weaponrank", m_iGunGameProgressiveWeaponIndex );
				event->SetString( "weaponname", szName );

				gameeventmanager->FireEvent( event );
			}
		}
		else if ( CSGameRules()->IsPlayingGunGameProgressive() )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "ggprogressive_player_levelup" );
			if ( event )
			{
				const char* szName = WeaponIdAsString( static_cast<CSWeaponID>(nextWeaponID ) );

				event->SetInt( "userid", GetUserID() );
				event->SetInt( "weaponrank", m_iGunGameProgressiveWeaponIndex );
				event->SetString( "weaponname", szName );

				gameeventmanager->FireEvent( event );
			}
		}

		UpdateLeader();

		// Tell game rules to recalculate the current highest gun game index
		CSGameRules()->CalculateMaxGunGameProgressiveWeaponIndex();
	}
}

void CCSPlayer::SubtractProgressiveWeaponIndex( void )
{
	int previousWeaponID = CSGameRules()->GetPreviousGunGameWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() );

	if ( previousWeaponID != -1 )
	{
		// Assign the previous weapon to use
		m_iGunGameProgressiveWeaponIndex--;
		// clear the number of kills with the current weapon
		m_iNumGunGameKillsWithCurrentWeapon = 0;

		// Destroy the gold knife if we are on that level so we get the regular knife when we spawn
		CBaseCombatWeapon *pWeapon = Weapon_GetSlot( WEAPON_SLOT_KNIFE );
		if ( pWeapon && pWeapon->GetWeaponID() == WEAPON_KNIFE_GG )
		{
			DestroyWeapon( pWeapon );
		}
	}
}

void CCSPlayer::GiveWeaponFromID ( int nWeaponID )
{
	const char *pchClassName = nullptr;

	const CEconItemDefinition *pDef = GetItemSchema()->GetItemDefinition( nWeaponID );
	if ( pDef && pDef->GetDefinitionIndex() != 0 )
	{
		pchClassName = pDef->GetDefinitionName();
	}
	else
	{
		pchClassName = WeaponIdAsString( (CSWeaponID)nWeaponID );
	}

	if ( !pchClassName )
		return;

	GiveNamedItem( pchClassName );
}

void CCSPlayer::DeathSound_Impl( const CTakeDamageInfo &info )
{
	if( m_LastHitGroup == HITGROUP_HEAD )
	{
		EmitSound( "Player.DeathHeadShot" );
	}
	else
	{
		EmitSound( "Player.Death" );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCSPlayer::InitVCollision_Impl( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity )
{
	if ( !cs_enable_player_physics_box.GetBool() )
	{
		VPhysicsDestroyObject();
		return;
	}
	BaseClass::InitVCollision_Impl( vecAbsOrigin, vecAbsVelocity );

	if ( sv_turbophysics.GetBool() )
		return;

	// Setup the HL2 specific callback.
	GetPhysicsController()->SetEventHandler( &playerCallback );
}

void CCSPlayer::VPhysicsShadowUpdate_Impl( IPhysicsObject *pPhysics )
{
	if ( !CanMove() )
		return;

	BaseClass::VPhysicsShadowUpdate_Impl( pPhysics );
}

bool CCSPlayer::HasShield() const
{
	return false;
}

bool CCSPlayer::IsShieldDrawn() const
{
	return false;
}

extern void FE_PlayerDecal( CCSGameRules::ServerPlayerDecalData_t const &data, std::string const &signature );
void CCSPlayer::SprayPaint( ks::net::CCSUsrMsg_PlayerDecalDigitalSignature const &msg )
{
	if ( !m_uiAccountId ) return;
	if ( !CSGameRules() ) return;
	if ( !msg.data.has_value() ) return;
	if ( !msg.data->trace_id ) return;

	if ( !msg.data->endpos.size() )
	{
		//
		// This is user's initial request for traces to be performed
		//

		if ( gpGlobals->curtime < m_flNextDecalTime ) return;
		PushAwayDecalPaintingTime( 0.2f );	// prevent trace spamming

		if ( int( msg.data->equipslot ) < 0 ) return;
		if ( msg.data->equipslot >= std::size( m_unEquippedPlayerSprayIDs ) ) return;
		if ( !m_unEquippedPlayerSprayIDs[ msg.data->equipslot ] ) return;

		// relax the server-side check, clients should just have a spray equipped and client message will
		// be authoritative about spraying
		// if ( m_unEquippedPlayerSprayIDs[ msg.data->equipslot ] != msg.data->tx_defidx ) return;
		if ( fabs( gpGlobals->curtime - msg.data->creationtime ) > 10 ) return;

		//
		// Perform all the traces to validate spray application
		//
		trace_t	tr;
		Vector forward, right;
		if ( char const *szError = IsAbleToApplySpray( &tr, &forward, &right ) )
		{
			ClientPrint( this, HUD_PRINTCENTER, szError );
			return;
		}

		// line hit something, so paint a decal
		PushAwayDecalPaintingTime( PLAYERDECALS_COOLDOWN_SECONDS );

		//
		// Ask the user to create a digital signature for this decal before it can be applied in the world
		//
		CCSGameRules::ServerPlayerDecalData_t data;
		data.m_unAccountID = m_uiAccountId;
		data.m_nTraceID = msg.data->trace_id;
		data.m_vecOrigin = tr.endpos;
		data.m_vecRight = right;
		data.m_vecNormal = tr.plane.normal;
		data.m_nEquipSlot = msg.data->equipslot;
		data.m_nPlayer = msg.data->tx_defidx;
		data.m_nEntity = tr.Ent<CBaseEntity>()->entindex();
		data.m_nHitbox = tr.hitbox;
		data.m_nTintID = msg.data->tint_id;
		data.m_flCreationTime = gpGlobals->curtime;
		data.m_rtGcTime = msg.data->rtime;

		// Always pretend the player was standing directly in front of the surface they hit.
		// Matches code in QcCreatePreviewDecal, update that if you touch this.
		data.m_vecStart = tr.endpos + tr.plane.normal;

		CSGameRules()->m_arrServerPlayerDecalData.push_back( data );

		CSingleUserRecipientFilter filter( this );
		ks::net::CCSUsrMsg_PlayerDecalDigitalSignature askuser;
		data.CopyToMsg( askuser );
		SendUserMessage( filter, ks::net::CS_UM_PlayerDecalDigitalSignature, askuser );

		CBroadcastRecipientFilter sprayCanFilter;
		EmitSound( sprayCanFilter, entindex(), "SprayCan.Shake" );	// start playing the spray sound when the server confirms the trace
		// it may take multiple seconds for the GC digital signature to come through from the client, so we'll
		// play another spray sound when we actually apply the spray decal image
	}
	else
	{
		// We should have this user's request in the vector
		CCSGameRules::ServerPlayerDecalData_t data;
		data.m_unAccountID = m_uiAccountId;
		data.InitFromMsg( msg );
		{
			int idx = ks::find_index( CSGameRules()->m_arrServerPlayerDecalData, data );
			if ( idx < 0 )
				return;
			ks::swap_remove( CSGameRules()->m_arrServerPlayerDecalData, idx );
		}

		// Verify the signature of the user's spray paint
		if ( !BValidateClientPlayerDecalSignature( msg.data ) )
			return;

		// Follow through and apply the decal
		CBroadcastRecipientFilter sprayCanFilter;
		EmitSound( sprayCanFilter, entindex(), "SprayCan.Paint" );
		FE_PlayerDecal( data, msg.data->signature );
	}

	// Expire any digital signature requests that are too old
	std::vector< CCSGameRules::ServerPlayerDecalData_t > &arrData = CSGameRules()->m_arrServerPlayerDecalData;
	for ( int i = 0; i < std::ssize( arrData ); i++ )
	{	// everything that is 5+ minutes old will never come back
		if ( arrData[ i ].m_flCreationTime + 5 * 60 < gpGlobals->curtime )
			ks::swap_remove( arrData, i-- );
	}

	//
	// old-style via TempEnts system
	// UTIL_PlayerDecalTrace( &tr, right, ( ( entindex() & 0x7F ) << 24 ) | uint32( unEquippedPlayerSprayID ) );
	// must be removed!
}

void CCSGameRules::ServerPlayerDecalData_t::CopyToMsg( ks::net::CCSUsrMsg_PlayerDecalDigitalSignature &msg ) const
{
	ks::net::PlayerDecalDigitalSignature &ddata = msg.data.mut();
	ddata.accountid = m_unAccountID;
	ddata.trace_id = m_nTraceID;
	ddata.rtime = m_rtGcTime;
	for ( int i = 0; i < 3; ++ i ) ddata.endpos.emplace_back( m_vecOrigin[i] );
	for ( int i = 0; i < 3; ++ i ) ddata.startpos.emplace_back( m_vecStart[i] );
	for ( int i = 0; i < 3; ++ i ) ddata.right.emplace_back( m_vecRight[i] );
	for ( int i = 0; i < 3; ++ i ) ddata.normal.emplace_back( m_vecNormal[i] );
	ddata.equipslot = m_nEquipSlot;
	ddata.tx_defidx = m_nPlayer;
	ddata.entindex = m_nEntity;
	ddata.hitbox = m_nHitbox;
	ddata.tint_id = m_nTintID;
	ddata.creationtime = m_flCreationTime;
}

void CCSGameRules::ServerPlayerDecalData_t::InitFromMsg( ks::net::CCSUsrMsg_PlayerDecalDigitalSignature const &msg )
{
	ks::net::PlayerDecalDigitalSignature const &ddata = msg.data;
	m_unAccountID = ddata.accountid;
	m_nTraceID = ddata.trace_id;
	m_rtGcTime = ddata.rtime;
	if ( ddata.endpos.size() == 3 ) m_vecOrigin.Init( ddata.endpos[ 0 ], ddata.endpos[ 1 ], ddata.endpos[ 2 ] );
	if ( ddata.startpos.size() == 3 ) m_vecStart.Init( ddata.startpos[ 0 ], ddata.startpos[ 1 ], ddata.startpos[ 2 ] );
	if ( ddata.right.size() == 3 ) m_vecRight.Init( ddata.right[ 0 ], ddata.right[ 1 ], ddata.right[ 2 ] );
	if ( ddata.normal.size() == 3 ) m_vecNormal.Init( ddata.normal[ 0 ], ddata.normal[ 1 ], ddata.normal[ 2 ] );
	m_nEquipSlot = ddata.equipslot;
	m_nPlayer = ddata.tx_defidx;
	m_nEntity = ddata.entindex;
	m_nHitbox = ddata.hitbox;
	m_nTintID = ddata.tint_id;
	m_flCreationTime = ddata.creationtime;
}

void CCSPlayer::ImpulseCommands_Impl()
{
	int iImpulse = ( int ) m_nImpulse;
	switch ( iImpulse )
	{
	case 111:	// CS:GO has 4 sprays
	case 112:
	case 113:
	case 114:
		// If this player doesn't have a spraycan equipped then swallow the spray request (this probably doesn't work)
		if ( sv_cheats->GetBool() )
		{
			ks::net::CCSUsrMsg_PlayerDecalDigitalSignature msg;
			msg.data.mut().equipslot = iImpulse - 111;
			SprayPaint( msg );
		}
		break;
	}

	// Fall through to generic implementation (and it resets the impulse state)
	BaseClass::ImpulseCommands_Impl();
}

extern int gEvilImpulse101;
void CCSPlayer::CheatImpulseCommands_Impl( int iImpulse )
{
	switch( iImpulse )
	{
		case 101:
		{
			if( sv_cheats->GetBool() )
			{
				gEvilImpulse101 = true;

				InitializeAccount( CSGameRules()->GetMaxMoney() );

				for ( int i = 0; i < MAX_WEAPONS; ++i )
				{
					CBaseCombatWeapon *pWeapon = GetWeapon( i );
					if ( pWeapon )
					{
						pWeapon->GiveReserveAmmo( AMMO_POSITION_PRIMARY, 999 );
						pWeapon->GiveReserveAmmo( AMMO_POSITION_SECONDARY, 999 );
					}
				}

				gEvilImpulse101 = false;
			}
		}
		break;

		default:
		{
			BaseClass::CheatImpulseCommands_Impl( iImpulse );
		}
	}
}

void CCSPlayer::SetupVisibility_Impl( CBaseEntity *pViewEntity, unsigned char *pvs, int pvssize )
{
	BaseClass::SetupVisibility_Impl( pViewEntity, pvs, pvssize );

	int area = pViewEntity ? pViewEntity->NetworkProp()->AreaNum() : NetworkProp()->AreaNum();
	PointCameraSetupVisibility( this, area, pvs, pvssize );
}

bool CCSPlayer::ShouldCheckOcclusion_Impl( CBasePlayer *pOtherPlayer )
{
	if ( BaseClass::ShouldCheckOcclusion_Impl( pOtherPlayer ) )
		return true;

	int nMyTeam = GetTeamNumber(), nOtherTeam = pOtherPlayer->GetTeamNumber();
	if ( nMyTeam <= TEAM_SPECTATOR || nOtherTeam <= TEAM_SPECTATOR )
		return false; // no need to check occlusion for spectators (or for active player looking at spectators), unless we really want to reduce network traffic a little bit

	contract_assert( nMyTeam == TEAM_CT || nMyTeam == TEAM_TERRORIST );
	contract_assert( nOtherTeam == TEAM_CT || nOtherTeam == TEAM_TERRORIST );

	if ( nMyTeam == nOtherTeam )
		return false; // no need to check occlusion between teammates

	if ( !IsAlive() || !pOtherPlayer->IsAlive() )
		return false; // no need to check occlusion when one of the players is dead

	contract_assert( ! static_cast< CCSPlayer* >( pOtherPlayer )->m_isCurrentGunGameTeamLeader ); // we should not even try to check occlusion for a gun game team leader;  CServerGameEnts::CheckTransmit() shouldn't even call us here

	return true;
}

bool CCSPlayer::IsValidObserverTarget_Impl(CBaseEntity * target )
{
	if ( target == nullptr )
		return false;

	if ( !target->IsPlayer() )
	{
		// [jason] If the target is planted C4, we allow that to be observed as well
		CPlantedC4* pPlantedC4 = entity_cast<CPlantedC4>(target );
		if ( pPlantedC4 )
			return true;

		// allow spectating grenades
		CBaseCSGrenadeProjectile* pGrenade = entity_cast<CBaseCSGrenadeProjectile>( target );
		if ( pGrenade )
			return true;

		return false;
	}

	// fall through to the base checks
	return BaseClass::IsValidObserverTarget_Impl( target );
}

CBaseEntity* CCSPlayer::FindNextObserverTarget_Impl( bool bReverse )
{
	CBaseEntity* pTarget = BaseClass::FindNextObserverTarget_Impl( bReverse );

	// [jason] If we have no valid targets left (eg. last teammate dies in competitive mode )
	//	then try to place the camera near any planted bomb
	if ( !pTarget )
	{
		if ( !g_PlantedC4s.empty() )
		{
			// Immediately change the observer target, so we can handle SetObserverMode appropriately
			SetObserverTarget( g_PlantedC4s[0] );

			// [mbooth] free roaming spectator is useful for testing
			if ( !spec_allow_roaming.GetBool() || GetObserverMode() != OBS_MODE_ROAMING )
			{
				// Allow the camera to pivot
				SetObserverMode( OBS_MODE_CHASE );
			}

			return g_PlantedC4s[0];
		}
	}

	return pTarget;
}

void CCSPlayer::UpdateAddonBits()
{

	int iNewBits = 0;

	//it's ok to show the active weapon as a holstered weapon if it's not yet visible (still deploying)
	CBaseCombatWeapon *pActiveWeapon = GetActiveWeapon();
	bool bActiveWeaponIsVisible = true;
	if ( pActiveWeapon && pActiveWeapon->GetWeaponWorldModel() )
	{
		bActiveWeaponIsVisible = !pActiveWeapon->GetWeaponWorldModel()->IsEffectActive( EF_NODRAW );
	}

	int nFlashbang = GetAmmoCount( GetAmmoDef()->Index( AMMO_TYPE_FLASHBANG ) );
	if ( entity_cast<CFlashbang>( GetActiveWeapon() ) && bActiveWeaponIsVisible )
	{
		--nFlashbang;
	}

	if ( nFlashbang >= 1 )
		iNewBits |= ADDON_FLASHBANG_1;

	if ( nFlashbang >= 2 )
		iNewBits |= ADDON_FLASHBANG_2;

	if ( GetAmmoCount( GetAmmoDef()->Index( AMMO_TYPE_HEGRENADE ) ) &&
		( !entity_cast<CHEGrenade>( GetActiveWeapon() ) || !bActiveWeaponIsVisible ) )
	{
		iNewBits |= ADDON_HE_GRENADE;
	}

	if ( GetAmmoCount( GetAmmoDef()->Index( AMMO_TYPE_SMOKEGRENADE ) ) &&
		( !entity_cast<CSmokeGrenade>( GetActiveWeapon() ) || !bActiveWeaponIsVisible ) )
	{
		iNewBits |= ADDON_SMOKE_GRENADE;
	}

	// [mlowrance] Molotov purposely left out

	if ( GetAmmoCount( GetAmmoDef()->Index( AMMO_TYPE_DECOY ) ) &&
		( !entity_cast<CDecoyGrenade>( GetActiveWeapon() ) || !bActiveWeaponIsVisible ) )
	{
		iNewBits |= ADDON_DECOY;
	}

	if ( GetAmmoCount( GetAmmoDef()->Index( AMMO_TYPE_TAGRENADE ) ) &&
		 ( !entity_cast<CSensorGrenade>( GetActiveWeapon() ) || !bActiveWeaponIsVisible ) )
	{
		iNewBits |= ADDON_TAGRENADE;
	}

	if ( HasC4() && ( !entity_cast<CC4>( GetActiveWeapon() ) || !bActiveWeaponIsVisible ) )
		iNewBits |= ADDON_C4;

	if ( HasDefuser() )
		iNewBits |= ADDON_DEFUSEKIT;

	CWeaponCSBase *weapon = entity_cast<CWeaponCSBase>(Weapon_GetSlot( WEAPON_SLOT_RIFLE ) );
	if ( weapon && ( weapon != GetActiveWeapon() || !bActiveWeaponIsVisible ) )
	{
		iNewBits |= ADDON_PRIMARY;
		m_iPrimaryAddon = weapon->GetCSWeaponID();
	}
	else
	{
		m_iPrimaryAddon = WEAPON_NONE;
	}

	weapon = entity_cast<CWeaponCSBase>(Weapon_GetSlot( WEAPON_SLOT_PISTOL ) );
	if ( weapon && ( weapon != GetActiveWeapon() || !bActiveWeaponIsVisible ) )
	{
		iNewBits |= ADDON_PISTOL;
		if ( weapon->GetCSWeaponID() == WEAPON_ELITE )
		{
			iNewBits |= ADDON_PISTOL2;
		}
		m_iSecondaryAddon = weapon->GetCSWeaponID();
	}
	else if ( weapon && weapon->GetCSWeaponID() == WEAPON_ELITE )
	{
		// The active weapon is weapon_elite.  Set ADDON_PISTOL2 without ADDON_PISTOL, so we know
		// to display the empty holster.
		iNewBits |= ADDON_PISTOL2;
		m_iSecondaryAddon = weapon->GetCSWeaponID();
	}
	else
	{
		m_iSecondaryAddon = WEAPON_NONE;
	}

	CWeaponCSBase *knife = entity_cast<CWeaponCSBase>(Weapon_GetSlot( WEAPON_SLOT_KNIFE ) );
	if ( knife && ( knife != GetActiveWeapon() || !bActiveWeaponIsVisible ) )
	{
		iNewBits |= ADDON_KNIFE;
	}

	m_iAddonBits = iNewBits;
}

void CCSPlayer::AppendSpottedEntityUpdateMessage( int entindex, bool bSpotted,
	ks::net::CCSUsrMsg_ProcessSpottedEntityUpdate::SpottedEntityUpdate *pMsg )
{
	CBaseEntity * pEntity = UTIL_EntityByIndex( entindex );

	if ( pEntity )
	{
		pMsg->entity_idx = entindex;

		// Entity may not yet exist on client so we need to pass the class ID
		pMsg->class_id = pEntity->GetServerClass()->m_ClassID;

		// generic entity data
		// write out position
		pMsg->origin_x = pEntity->GetAbsOrigin().x/4;
		pMsg->origin_y = pEntity->GetAbsOrigin().y/4;
		pMsg->origin_z = pEntity->GetAbsOrigin().z/4;
		pMsg->angle_y = AngleNormalize( pEntity->GetAbsAngles().y );

		// Clients are are unaware of the defuser class, so we need to flag defuse entities manually
		pMsg->defuser = FClassnameIs( pEntity, "item_defuser" ) || FClassnameIs( pEntity, "item_cutters" );

		// class specific data first
		CCSPlayer * pPlayer = ToCSPlayer( UTIL_PlayerByIndex( entindex ) );
		if ( pPlayer )
		{
			pMsg->player_has_defuser = pPlayer->HasDefuser();	// has defuser
			pMsg->player_has_c4 = pPlayer->HasC4();			// has bomb
		}
	}
}

void CCSPlayer::ProcessSpottedEntityUpdate()
{
	if ( gpGlobals->curtime < m_fNextRadarUpdateTime )
		return;

	m_fNextRadarUpdateTime = gpGlobals->curtime + SPOTTED_ENTITY_UPDATE_INTERVAL + RandomFloat( 0.f, SPOTTED_ENTITY_UPDATE_INTERVAL );

	// Determine which entities are outside of PVS and test their spot state
	GatherNonPVSSpottedEntitiesFunctor NonPVSSpottable( this );
	ForEachEntity( NonPVSSpottable );

	const std::bitset<MAX_EDICTS> & entities = NonPVSSpottable.GetSpotted( );

	int nIndex = ks::next_set_bit( entities, 0 );

	CSingleUserRecipientFilter user( this );
	ks::net::CCSUsrMsg_ProcessSpottedEntityUpdate msg;

	msg.new_update = true; // Start of a new update frame. Signals the client to reset its spotting data.

	int nMessageEntityCount = 0;	// The number of entities updated in this message

	while ( nIndex > -1 )
	{
		if ( this->entindex() != nIndex )
		{
			if ( nMessageEntityCount >= SPOTTED_ENTITY_COUNT_MESSAGE_MAX )
			{
				// We do not have enough space for this entity. Start a new message.
				SendUserMessage( user, ks::net::CS_UM_ProcessSpottedEntityUpdate, msg );
				msg = {};
				msg.new_update = false; // Start of a partial update. Clients do not need to clear their spotting data.
				nMessageEntityCount = 0;
				continue;
			}

			AppendSpottedEntityUpdateMessage( nIndex, true, &msg.entity_updates.emplace_back() );
			nMessageEntityCount++;
		}

		nIndex = ks::next_set_bit( entities, nIndex + 1 );
	}

	SendUserMessage( user, ks::net::CS_UM_ProcessSpottedEntityUpdate, msg );
}

void CCSPlayer::UpdateMouseoverHints()
{
	return;

	// these traces and checks existed to pop up hints telling the player what to do when they saw a friend or enemy
	// all of these hints are now handled by the game instructor and have time-outs, success limits, etc and this is no longer needed
	/*
	if ( IsBlind() || IsObserver() )
		return;

	// Exit out if hint has already been displayed or is not applicable
	if ( !CSGameRules()->IsHostageRescueMap() || m_iDisplayHistoryBits & DHF_HOSTAGE_SEEN_FAR )
	{
		return;
	}

	Vector forward, up;
	EyeVectors( &forward, NULL, &up );

	trace_t tr;
	// Search for objects in a sphere (tests for entities that are not solid, yet still useable )
	Vector searchStart = EyePosition();
	Vector searchEnd = searchStart + forward * 2048;

	int useableContents = MASK_NPCSOLID_BRUSHONLY | MASK_VISIBLE_AND_NPCS;

	UTIL_TraceLine( searchStart, searchEnd, useableContents, this, COLLISION_GROUP_NONE, &tr );

	if ( tr.fraction != 1.0f )
	{
		if (TraceDidHitNonWorldEntity( tr ) && tr.Ent<CBaseEntity>() )
		{
			CBaseEntity *pObject = tr.Ent<CBaseEntity>();
			switch ( pObject->Classify() )
			{

			case CLASS_PLAYER:
				{
					const float grenadeBloat = 1.2f; // Be conservative in estimating what a player can distinguish
					if ( !TheBots->IsLineBlockedBySmoke( EyePosition(), pObject->EyePosition(), grenadeBloat ) )
					{
						if ( g_pGameRules->PlayerRelationship( this, pObject ) == GR_TEAMMATE )
						{
							if ( !(m_iDisplayHistoryBits & DHF_FRIEND_SEEN ) )
							{
								m_iDisplayHistoryBits |= DHF_FRIEND_SEEN;
								HintMessage( "#Hint_spotted_a_friend", true );
							}
						}
						else
						{
							if ( !(m_iDisplayHistoryBits & DHF_ENEMY_SEEN ) )
							{
								m_iDisplayHistoryBits |= DHF_ENEMY_SEEN;
								HintMessage( "#Hint_spotted_an_enemy", true );
							}
						}
					}
				}
				break;
			case CLASS_PLAYER_ALLY:
				switch ( GetTeamNumber() )
				{
				case TEAM_CT:
					if ( !(m_iDisplayHistoryBits & DHF_HOSTAGE_SEEN_FAR ) && tr.fraction > 0.1f )
					{
						m_iDisplayHistoryBits |= DHF_HOSTAGE_SEEN_FAR;
						HintMessage( "#Hint_rescue_the_hostages", true );
					}
					else if ( !(m_iDisplayHistoryBits & DHF_HOSTAGE_SEEN_NEAR ) && tr.fraction <= 0.1f )
					{
						m_iDisplayHistoryBits |= DHF_HOSTAGE_SEEN_FAR;
						m_iDisplayHistoryBits |= DHF_HOSTAGE_SEEN_NEAR;
					}
					break;
				case TEAM_TERRORIST:
					if ( !(m_iDisplayHistoryBits & DHF_HOSTAGE_SEEN_FAR ) )
					{
						m_iDisplayHistoryBits |= DHF_HOSTAGE_SEEN_FAR;
						HintMessage( "#Hint_prevent_hostage_rescue", true );
					}
					break;
				}
				break;
			}

		}
	}
	*/
}

void CCSPlayer::PostThink_Impl()
{
	BaseClass::PostThink_Impl();

	// if we're spawning, clear it
	if ( m_bIsSpawning )
		m_bIsSpawning = false;

	if ( IsTaunting() )
	{
		if ( gpGlobals->curtime >= m_flTauntEndTime )
		{
			StopTaunting();
		}
		else if ( IsThirdPersonTaunt() && ( GetGroundEntity() == nullptr && GetWaterLevel() == WL_NotInWater ) )
		{
			StopTaunting();
		}
	}

	if ( IsLookingAtWeapon() )
	{
		if ( gpGlobals->curtime >= m_flLookWeaponEndTime )
		{
			StopLookingAtWeapon();
		}
	}

	// failsafe to show active world model if it fails to unhide by the time deploy is complete
	CWeaponCSBase *pCSWeapon = GetActiveCSWeapon();
	if ( pCSWeapon && pCSWeapon->GetActivity() != pCSWeapon->GetDeployActivity() )
	{
		pCSWeapon->ShowWeaponWorldModel( true );
	}

	UpdateAddonBits();

	ProcessSpottedEntityUpdate();

	//UpdateTeamMoney();

	if ( !(m_iDisplayHistoryBits & DHF_ROUND_STARTED ) && CanPlayerBuy(false ) )
	{
		m_iDisplayHistoryBits |= DHF_ROUND_STARTED;
	}
	if ( m_flNextMouseoverUpdate < gpGlobals->curtime )
	{
		m_flNextMouseoverUpdate = gpGlobals->curtime + 0.2f;
		if ( m_bShowHints )
		{
			UpdateMouseoverHints();
		}
	}

	if ( !m_bWasInBuyZone && IsInBuyZone() && IsAlive() )
	{
		// we entered a buyzone
		m_bWasInBuyZone = true;
		IGameEvent * event = gameeventmanager->CreateEvent( "enter_buyzone" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetBool( "canbuy", CanPlayerBuy( false ) );
			gameeventmanager->FireEvent( event );
		}
	}
	else if ( m_bWasInBuyZone && !IsInBuyZone() && IsAlive() )
	{
		// we exited a buy zone
		m_bWasInBuyZone = false;
		IGameEvent * event = gameeventmanager->CreateEvent( "exit_buyzone" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetBool( "canbuy", CanPlayerBuy( false ) );
			gameeventmanager->FireEvent( event );
		}
	}

	if ( !m_bWasInBombZoneTrigger && m_bInBombZoneTrigger )
	{
		// we entered a bomb zone
		m_bWasInBombZoneTrigger = true;
		IGameEvent * event = gameeventmanager->CreateEvent( "enter_bombzone" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetBool( "hasbomb", HasC4() );
			event->SetBool( "isplanted", CSGameRules()->m_bBombPlanted );
			gameeventmanager->FireEvent( event );
		}
	}
	else if ( m_bWasInBombZoneTrigger && !m_bInBombZoneTrigger )
	{
		// we exited a bomb zone
		m_bWasInBombZoneTrigger = false;
		IGameEvent * event = gameeventmanager->CreateEvent( "exit_bombzone" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetBool( "hasbomb", HasC4() );
			event->SetBool( "isplanted", CSGameRules()->m_bBombPlanted );
			gameeventmanager->FireEvent( event );
		}
	}

	if ( !m_bWasInHostageRescueZone && m_bInHostageRescueZone )
	{
		// we entered a hostage rescue zone
		m_bWasInHostageRescueZone = true;
		IGameEvent * event = gameeventmanager->CreateEvent( "enter_rescue_zone" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}
	else if ( m_bWasInHostageRescueZone && !m_bInHostageRescueZone )
	{
		// we exited a hostage rescue zone
		m_bWasInHostageRescueZone = false;
		IGameEvent * event = gameeventmanager->CreateEvent( "exit_rescue_zone" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	// Store the eye angles pitch so the client can compute its animation state correctly.
	QAngle eyeAngles = EyeAngles();
	Vector &angEyeAngles = m_angEyeAngles.GetForModify();
	angEyeAngles.x = eyeAngles.x;
	angEyeAngles.y = eyeAngles.y;
	angEyeAngles.z = eyeAngles.z;

	m_flThirdpersonRecoil = GetAimPunchAngle()[PITCH];

	m_bUseNewAnimstate ? m_PlayerAnimStateCSGO->Update( m_angEyeAngles[YAW], m_angEyeAngles[PITCH] ) : m_PlayerAnimState->Update( m_angEyeAngles[YAW], m_angEyeAngles[PITCH] );

	// check if we need to apply a deafness DSP effect.
	if ((m_applyDeafnessTime != 0.0f ) && (m_applyDeafnessTime <= gpGlobals->curtime ))
	{
		ApplyDeafnessEffect();
	}

	if ( IsPlayerUnderwater() && GetWaterLevel() < WL_Eyes )
	{
		StopSound( "Player.AmbientUnderWater" );
		SetPlayerUnderwater( false );
	}

	if( !m_bUseNewAnimstate && IsAlive() && m_cycleLatchTimer.IsElapsed() )
	{
		m_cycleLatchTimer.Start( CycleLatchInterval );

		// Cycle is a float from 0 to 1.  We don't need to transmit a whole float for that.  Compress it in to a small fixed point
		m_cycleLatch.GetForModify() = 16 * GetCycle();// 4 point fixed
	}

	// if player is not blind, set flash duration to default
	if ( m_flFlashDuration > 0.000001f && !IsBlind() )
	{
		m_flFlashDuration = 0.0f;
	}

	// inactive player drops the bomb after a certain duration (afk)
	if ( !m_bHasMovedSinceSpawn && CSGameRules()->GetRoundElapsedTime() > sv_spawn_afk_bomb_drop_time.GetFloat()
		 && !CSGameRules()->IsPlayingCoopMission() )
	{
		// Drop the C4
		CBaseCombatWeapon *pC4 = Weapon_OwnsThisType( "weapon_c4" );
		if ( pC4 )
		{
			SetBombDroppedTime( gpGlobals->curtime );
			CSWeaponDrop( pC4, false, false );

			//odd that the AFK player 'says' they have dropped the bomb... but it's better than nothing
			Radio( "SpottedLooseBomb",   "#Cstrike_TitlesTXT_Game_afk_bomb_drop" );
		}
	}

	if ( m_bNeedToUpdateCoinFromInventory )
	{
		m_bNeedToUpdateCoinFromInventory = false;

		bool bHasCoin = false;
		if ( CEconItemView const *pItemViewCoin = Inventory()->GetItemInLoadout( 0, LOADOUT_POSITION_FLAIR0 ) )
		{
			if ( const GameItemDefinition_t *pDefItem = pItemViewCoin->GetItemDefinition() )
			{
				bHasCoin = true;
				SetRank( MEDAL_CATEGORY_SEASON_COIN, MedalRank_t( pDefItem->GetDefinitionIndex() ) );
			}
		}
		if ( !bHasCoin )
		{
			SetRank( MEDAL_CATEGORY_SEASON_COIN, MedalRank_t( 0 ) );
		}
	}

	if ( m_bNeedToUpdateMusicFromInventory )
	{
		m_bNeedToUpdateMusicFromInventory = false;

		bool bHasMusic = false;
		if ( CEconItemView const *pItemViewMusic = Inventory()->GetItemInLoadout( 0, LOADOUT_POSITION_MUSICKIT ) )
		{
			static const CEconItemAttributeDefinition *pAttr_MusicID = GetItemSchema()->GetAttributeDefinitionByName( "music id" );
			uint32 unMusicID;

			if ( pItemViewMusic && pItemViewMusic->IsValid() && pItemViewMusic->FindAttribute( pAttr_MusicID, &unMusicID ) )
			{
				SetMusicID( unMusicID );
				bHasMusic = true;
			}
		}
		if ( !bHasMusic )
		{
			SetMusicID( CSMUSIC_NOPACK );
		}
	}

	if ( m_bNeedToUpdatePlayerSprayFromInventory )
	{
		m_bNeedToUpdatePlayerSprayFromInventory = false;
		static_assert( std::size( m_unEquippedPlayerSprayIDs ) == ( LOADOUT_POSITION_SPRAY0 /*LOADOUT_POSITION_SPRAY3*/ + 1 - LOADOUT_POSITION_SPRAY0 ) );
		for ( int iSprayLoadoutSlot = LOADOUT_POSITION_SPRAY0; iSprayLoadoutSlot <= LOADOUT_POSITION_SPRAY0 /*LOADOUT_POSITION_SPRAY3*/; ++ iSprayLoadoutSlot )
		{
			bool bHasEquippedPlayerSpray = false;
			if ( CEconItemView const *pItemViewEquipped = Inventory()->GetItemInLoadout( 0, iSprayLoadoutSlot ) )
			{
				if ( pItemViewEquipped && pItemViewEquipped->IsValid() )
				{
					if ( uint32 unStickerKitID = pItemViewEquipped->GetStickerAttributeBySlotIndexInt( 0, k_EStickerAttribute_ID, 0 ) )
					{
						m_unEquippedPlayerSprayIDs[ iSprayLoadoutSlot - LOADOUT_POSITION_SPRAY0 ] = unStickerKitID;
						bHasEquippedPlayerSpray = true;
					}
				}
			}
			if ( !bHasEquippedPlayerSpray )
			{
				m_unEquippedPlayerSprayIDs[ iSprayLoadoutSlot - LOADOUT_POSITION_SPRAY0 ] = 0;
			}
		}
	}

	// Persona data update disabled - GC functionality removed
	m_bNeedToUpdatePersonaDataPublicFromInventory = false;

	if ( m_flFlinchStack < 1.0 )
	{
		m_flFlinchStack = Approach( 1.0, m_flFlinchStack, gpGlobals->frametime * 0.35 );//0.65
		//Msg( "m_flFlinchStack = %f\n", m_flFlinchStack );
	}

	m_flFlinchStack = clamp( m_flFlinchStack, 0.1, 1.0 );

	int nTeamCheck = CSGameRules()->IsHostageRescueMap() ? TEAM_TERRORIST : TEAM_CT;
	//int nOtherTeam = IsHostageRescueMap() ? TEAM_CT : TEAM_TERRORIST;

	if ( CSGameRules()->IsPlayingCoopGuardian() || CSGameRules()->IsPlayingCoopMission() )
	{

		float flDistance = 0;
		float flDistMin = (float)mp_guardian_player_dist_min.GetInt();
		float flDistMax = (float)mp_guardian_player_dist_max.GetInt();
		if ( CSGameRules()->IsPlayingCoopGuardian() && TheCSBots() && TheNavMesh
			 && GetTeamNumber() == nTeamCheck && IsAlive() )
		{

			if ( CSGameRules()->IsHostageRescueMap() )
			{
				Vector vecStartSpot = Vector( 0, 0, 0 );
				for ( int iHostage = 0; iHostage < std::ssize( g_Hostages ); iHostage++ )
				{
					CHostage *pHostage = g_Hostages[iHostage];
					if ( pHostage )
					{
						vecStartSpot = ( vecStartSpot + pHostage->GetAbsOrigin() ) / ( iHostage + 1 );
					}
				}

				flDistance = ( GetAbsOrigin() - vecStartSpot ).Length();
			}
			else if ( TheCSBots()->GetTerroristTargetSite() >= 0 )
			{
				const CCSBotManager::Zone *zone = TheCSBots()->GetZone( mp_guardian_target_site.GetInt() );
				if ( zone && zone->m_area[0] )
					flDistance = ( GetAbsOrigin() - zone->m_area[0]->GetCenter() ).Length();
			}
		}

		bool bCanHurt = false;
		int nDamageToGive = 20;

		if ( CSGameRules()->IsPlayingCoopGuardian() )
			bCanHurt = true;

		if ( IsAlive() && flDistMin > 0 )
			m_flGuardianTooFarDistFrac = std::max<std::common_type_t<int, float>>( 0, ( flDistance - flDistMin ) / ( flDistMax - flDistMin ) );
		else
			m_flGuardianTooFarDistFrac = 0;

		if ( flDistance > flDistMax )
		{
			if ( bCanHurt && m_flNextGuardianTooFarHurtTime <= gpGlobals->curtime )
			{
				Vector vecDamagePos = GetAbsOrigin();

				CWorld *pWorld = GetWorldEntity();
				if ( !pWorld )
					return;

				CTakeDamageInfo info( pWorld, pWorld, nDamageToGive, DMG_GENERIC );
				info.SetDamagePosition( vecDamagePos );
				info.SetDamageForce( vec3_origin );
				TakeDamage( info );

				m_flNextGuardianTooFarHurtTime = gpGlobals->curtime + 0.75;
			}
		}
	}

	if ( m_flDetectedByEnemySensorTime > 0.0f && (gpGlobals->curtime - m_flDetectedByEnemySensorTime) > 5.0f )
	{
		m_flDetectedByEnemySensorTime = 0.0f;
	}
}

void CCSPlayer::PushawayThink()
{
	// Push physics props out of our way.
	PerformObstaclePushaway( this );
	SetNextThink( gpGlobals->curtime + PUSHAWAY_THINK_INTERVAL, CS_PUSHAWAY_THINK_CONTEXT );
}

void CCSPlayer::SetModel_Impl( const char *szModelName )
{
	m_bUseNewAnimstate = ( V_stristr( szModelName, "custom_player" ) != 0 );

	if ( m_bUseNewAnimstate )
	{
		if ( m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
			m_PlayerAnimStateCSGO->Reset();

	}

	BaseClass::SetModel_Impl( szModelName );
}

//-----------------------------------------------------------------------------
// Purpose: Returns whether or not we can switch to the given weapon.
// Input  : pWeapon -
//-----------------------------------------------------------------------------
bool CCSPlayer::Weapon_CanSwitchTo_Impl( CBaseCombatWeapon *pWeapon )
{
	if ( !pWeapon->CanDeploy() )
		return false;

	if ( GetActiveWeapon() )
	{
		if ( !GetActiveWeapon()->CanHolster() )
			return false;
	}

	return true;
}

void CCSPlayer::OnSwitchWeapons_Impl( CBaseCombatWeapon* pBaseWeapon )
{
	if ( pBaseWeapon )
	{
		CWeaponCSBase* pWeapon = entity_cast<CWeaponCSBase>( pBaseWeapon );

		if ( pWeapon )
		{
			IGameEvent * event = gameeventmanager->CreateEvent( "item_equip" );
			if( event )
			{
				const char *weaponName = pWeapon->GetClassname();
				if ( IsWeaponClassname( weaponName ) )
				{
					weaponName += WEAPON_CLASSNAME_PREFIX_LENGTH;
				}
				event->SetInt( "userid", GetUserID() );
				event->SetString( "item", weaponName );
				event->SetBool( "canzoom", pWeapon->HasZoom()  );
				event->SetBool( "hassilencer", pWeapon->HasSilencer() );
				event->SetBool( "issilenced", pWeapon->IsSilenced() );
				event->SetBool( "hastracers", (pWeapon->GetCSWpnData().GetTracerFrequency() > 0 ) ? true : false );
				int nType = pWeapon->GetWeaponType();
				event->SetInt( "weptype", (nType == WEAPONTYPE_UNKNOWN ) ? -1 : nType );
				/*
				WEAPONTYPE_UNKNOWN = -1
				//
				WEAPONTYPE_KNIFE=0,
				WEAPONTYPE_PISTOL,
				WEAPONTYPE_SUBMACHINEGUN,
				WEAPONTYPE_RIFLE,
				WEAPONTYPE_SHOTGUN,
				WEAPONTYPE_SNIPER_RIFLE,
				WEAPONTYPE_MACHINEGUN,
				WEAPONTYPE_C4,
				WEAPONTYPE_GRENADE,
				*/

				bool bIsPainted = false;
				CEconItemView *pItem = pWeapon->GetEconItemView();
				if (pItem)
				{
					const CPaintKit *pPaintKit = pItem->GetCustomPaintKit();
					if ( pPaintKit && (pPaintKit->nID > 0 ) )
					{
						bIsPainted = true;
					}
				}
				event->SetBool( "ispainted", bIsPainted );

				gameeventmanager->FireEvent( event );
			}

			CSWeaponType weaponType = pWeapon->GetWeaponType();
			CSWeaponID weaponID = static_cast<CSWeaponID>( pWeapon->GetCSWeaponID() );

			if ( weaponType == WEAPONTYPE_GRENADE )
			{	// When switching to grenade remember the preferred grenade
				m_nPreferredGrenadeDrop = weaponID;
			}

			if ( weaponType != WEAPONTYPE_KNIFE && weaponType != WEAPONTYPE_C4 && weaponType != WEAPONTYPE_GRENADE )
			{
				if ( ks::find_index( m_WeaponTypesHeld, weaponID ) == -1 )
				{
					// Add this weapon to the list of weapons used by the player
					m_WeaponTypesHeld.push_back( weaponID );
				}
			}

			MDLCACHE_CRITICAL_SECTION();
			// Add a deploy event to let the 3rd person animation system know to update to the current weapon and optionally play a deploy animation if it exists.
			if ( (gpGlobals->curtime - pBaseWeapon->m_flLastTimeInAir) < 0.1f )
			{
				// if the weapon was flying through the air VERY recently, assume we 'caught' it and play a catch anim
				DoAnimationEvent( PLAYERANIMEVENT_CATCH_WEAPON );
			}
			else
			{
				DoAnimationEvent( PLAYERANIMEVENT_DEPLOY );
			}

		}
	}
}

bool CCSPlayer::ShouldDoLargeFlinch( const CTakeDamageInfo& info, int nHitGroup )
{
	if ( FBitSet( GetFlags(), FL_DUCKING ) )
		return false;

	//CWeaponCSBase *pWeapon = entity_cast<CWeaponCSBase>(info.GetWeapon());
	//if ( pWeapon && pWeapon->GetWeaponType() == WEAPONTYPE_SUBMACHINEGUN )
	//	return true;

	if ( nHitGroup == HITGROUP_LEFTLEG )
		return false;

	if ( nHitGroup == HITGROUP_RIGHTLEG )
		return false;

	return true;
}

bool CCSPlayer::IsArmored( int nHitGroup )
{
	bool bApplyArmor = false;

	if ( ArmorValue() > 0 )
	{
		switch ( nHitGroup )
		{
		case HITGROUP_GENERIC:
		case HITGROUP_CHEST:
		case HITGROUP_STOMACH:
		case HITGROUP_LEFTARM:
		case HITGROUP_RIGHTARM:
			bApplyArmor = true;
			break;
		case HITGROUP_HEAD:
			if ( m_bHasHelmet )
			{
				bApplyArmor = true;
			}
			break;
		default:
			break;
		}
	}

	return bApplyArmor;
}

void CCSPlayer::Pain( CCSPlayer* pAttacker, bool bHasArmour, int nDmgTypeBits )
{
	if ( nDmgTypeBits & DMG_BURN )
	{
		if ( bHasArmour == false )
		{
			EmitSound( "Player.BurnDamage" );
		}
		else
		{
			EmitSound( "Player.BurnDamageKevlar" );
		}
		return;
	}

	if ( nDmgTypeBits & DMG_CLUB )
	{
		if ( bHasArmour == false )
		{
			EmitSound( "Flesh.BulletImpact" );
		}
		else
		{
			EmitSound( "Player.DamageKevlar" );
		}
		return;
	}

	switch (m_LastHitGroup )
	{
		case HITGROUP_HEAD: {
			//When hit in the head we play a sound for the player who made the headshot to give them
			//feedback. This plays even at a very long range. Other players receive another sound
			//that doesn't carry as far.
			CRecipientFilter filter;
			for (int i = 1; i <= gpGlobals->maxClients; ++i)
			{
				CBasePlayer* pPlayer = UTIL_PlayerByIndex(i);
				if (!pPlayer || pPlayer == pAttacker)
				{
					//exclude the player who made the shot.
					continue;
				}

				filter.AddRecipient(pPlayer);
			}

			EmitSound_t params;
			params.m_pSoundName = m_bHasHelmet ? "Player.DamageHelmet" : "Player.DamageHeadShot";
			params.m_flSoundTime = 0.0f;
			params.m_pflSoundDuration = nullptr;
			params.m_bWarnOnDirectWaveReference = true;

			EmitSound(filter, entindex(), params);

			if (pAttacker != nullptr)
			{
				//The player who made the shot gets this 'feedback' version of the sound.
				CRecipientFilter attacker_filter;
				attacker_filter.AddRecipient(pAttacker);

				EmitSound_t attacker_params;
				attacker_params.m_pSoundName = m_bHasHelmet ? "Player.DamageHelmetFeedback" : "Player.DamageHeadShotFeedback";
				attacker_params.m_flSoundTime = 0.0f;
				attacker_params.m_pflSoundDuration = nullptr;
				attacker_params.m_bWarnOnDirectWaveReference = true;

				EmitSound(attacker_filter, entindex(), attacker_params);
			}

			break;
		}
		default:
			if ( bHasArmour == false )
			{
				EmitSound( "Flesh.BulletImpact" );
			}
			else
			{
				EmitSound( "Player.DamageKevlar" );
			}
			break;
	}
}
