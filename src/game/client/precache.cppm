// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "tier2/resourceprecacher.h"
#include "client_class.h"
#include "predictable_entity.h"
#include "declare_class.h"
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
#include "vscript_game.h"
#include "ispatialpartition.h"
#include "view_shared.h"
#include "engine/ivmodelinfo.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "entity_mixins.h"

module ks.client:precache;

import ks.tier1.closed_set;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.core.basetypes;
import ks.tier1.createinterface;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.tier1.interpolatedvar;
import :cstrike15.weapons;
import :entity_core;
import :game_system;


//-----------------------------------------------------------------------------
// Responsible for kicking off the precaching of resources
//-----------------------------------------------------------------------------
class CPrecacheRegister : public IGameSystem
{
	// Inherited from IGameSystem
public:
	char const *Name_Impl() { return "PrecacheRegister"; }
	bool IsPerFrame_Impl() { return false; }
	bool Init_Impl();
	void PostInit_Impl() {}
	void Shutdown_Impl() {}
	void LevelInitPreEntity_Impl();
	void LevelInitPostEntity_Impl() {}
	void LevelShutdownPreEntity_Impl() {}
	void LevelShutdownPostEntity_Impl();
	void OnSave_Impl() {}
	void OnRestore_Impl() {}
	void SafeRemoveIfDesired_Impl() {}

	// Other public methods
public:
	CPrecacheRegister();
	~CPrecacheRegister() {}

private:
};

//-----------------------------------------------------------------------------
// Singletons
//-----------------------------------------------------------------------------
extern PrecacheHandler_t g_PrecacheHandler;
extern CPrecacheRegister *g_pPrecacheRegister;

using namespace ::ks::reflect;

// For introspection

[[gnu::always_inline]] inline constexpr auto UsePrediction() { return 1; }

// CLIENT DLL includes

// Game DLL includes

#define DECLARE_NETWORKCLASS_NOBASE()									\
		DECLARE_CLIENTCLASS_NOBASE()							

// The prediction descriptor DSL is gone: prediction maps are generated from Pred and PredFrom
// annotations by game/shared/reflect_predmap.h, and every one of the 53 in the tree was proven
// byte-equal to its macro-built predecessor before the block was removed. DECLARE_PREDICTABLE
// above stays -- it declares m_PredMap, which the emitter fills.

// On the client .dll this creates a mapping between a classname and
//  a client side class.  Probably could be templatized at some point.

#define IMPLEMENT_NETWORKCLASS(className, dataTable)					\
	IMPLEMENT_CLIENTCLASS(className, dataTable, className)
#define IMPLEMENT_NETWORKCLASS_DT(className, dataTable)					\
	IMPLEMENT_CLIENTCLASS_DT(className, dataTable, className)

// LINK_ENTITY_TO_CLASS_SIMPLE_DERIVED builds its table by reflection

#undef DECLARE_NETWORKCLASS_NOBASE
#undef IMPLEMENT_NETWORKCLASS
#undef IMPLEMENT_NETWORKCLASS_DT


using namespace ::ks::reflect;

class CPredictedViewModel : public CBaseViewModel
{
	[[no_unique_address]] ks::kind_stamp< CPredictedViewModel > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PredictedViewModel" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPredictedViewModel, CBaseViewModel );
public:

	DECLARE_NETWORKCLASS();

	CPredictedViewModel( void );
	~CPredictedViewModel() noexcept;
							
	void CalcViewModelLag_Impl( Vector& origin, QAngle& angles, QAngle& original_angles );
	void AddViewModelBob_Impl( CBasePlayer *owner, Vector& eyePosition, QAngle& eyeAngles );
	void ApplyViewModelPitchAndDip( CBasePlayer *owner, Vector& origin, QAngle& angles );

	void CalcViewModelView_Impl( CBasePlayer *owner, const Vector& eyePosition, const QAngle& eyeAngles );

	BobState_t	&GetBobState() { return m_BobState; }

	bool ShouldPredict_Impl( void );

private:
	
	// This is used to lag the angles.
	CInterpolatedVar<QAngle> m_LagAnglesHistory;
	QAngle m_vLagAngles;
	Vector	m_vPredictedOffset;

	CPredictedViewModel( const CPredictedViewModel & ); // not defined, not accessible

protected:
	BobState_t		m_BobState;		// view model head bob state
	QAngle m_vLoweredWeaponOffset;
	float m_flInaccuracyTilt;
	float m_flOldAccuracyDiffSmoothed;

};
