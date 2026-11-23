// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2012 Valve Corporation

module;
#include "client_class.h"
#include "networkvar.h"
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

module ks.client:cstrike15.Effects.chicken;

import ks.tier1.closed_set;
import ks.core.basetypes;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
import :core_types;
import :entity_core;
import :props;


using namespace ::ks::reflect;


// Purpose: Client side interactive, shootable chicken

class CCChicken : public CDynamicProp
{
	[[no_unique_address]] ks::kind_stamp< CCChicken > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_CChicken" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CCChicken, CDynamicProp );
	DECLARE_CLIENTCLASS();

	CCChicken();
	~CCChicken() noexcept;

private:
	CCChicken( const CCChicken& );				// not defined, not accessible

public:
	void SetClientSideHolidayHatAddon( bool bEnable );

public:
	void Spawn_Impl();

	static void RecvProxy_Jumped( const CRecvProxyData *pData, void *pStruct, void *pOut );

	void ClientThink_Impl( );

private:
	CHandle<CBaseAnimating> m_hHolidayHatAddon;
	Activity m_lastActivity;

	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int } ]]
	                    [[= ks::reflect::Proxy<RecvProxy_Jumped, ks::reflect::WireSide::Recv>{} ]] ks::net::var< bool > m_jumpedThisFrame{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< EHANDLE > m_leader{ this };				// who we are following, or NULL

};
