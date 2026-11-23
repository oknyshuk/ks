// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) 2026 oknyshuk

module;
#include "client_class.h"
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
#include "predictable_entity.h"
#include "vscript_game.h"
#include "ispatialpartition.h"
#include "view_shared.h"
#include "engine/ivmodelinfo.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "entity_mixins.h"

module ks.client:triggers;

import ks.tier1.closed_set;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.core.types;
import :brush;
import :entity_core;


using namespace ::ks::reflect;

class CBaseTrigger : public CBaseToggle
{
	[[no_unique_address]] ks::kind_stamp< CBaseTrigger > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CBaseTrigger();
	~CBaseTrigger() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_BaseTrigger" } ]]
	[[= ks::reflect::From<"m_spawnflags", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseTrigger, CBaseToggle );
	DECLARE_CLIENTCLASS();

public:

	[[= ks::reflect::Net{} ]] bool	m_bClientSidePredicted;
};

class CBaseVPhysicsTrigger : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBaseVPhysicsTrigger > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CBaseVPhysicsTrigger();
	~CBaseVPhysicsTrigger() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_BaseVPhysicsTrigger" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseVPhysicsTrigger , CBaseEntity );
	DECLARE_CLIENTCLASS();

public:

	//virtual bool PassesTriggerFilters(CBaseEntity *pOther);

protected:
	bool						m_bDisabled;
	string_t					m_iFilterName;
	//CHandle<class C_BaseFilter>	m_hFilter; //CBaseFilter is not networked yet. Only really care about m_bDisabled for this first pass.
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CCenterPrint
{
public:
						CCenterPrint( void );

	void		Destroy( void );
	
	void		SetTextColor( int r, int g, int b, int a );
	void		Print( const char *text );
	void		Print( const wchar_t *text );
	void		ColorPrint( int r, int g, int b, int a, char *text );
	void		ColorPrint( int r, int g, int b, int a, wchar_t *text );
	void		Clear( void );
};

extern CCenterPrint *GetCenterPrint();
