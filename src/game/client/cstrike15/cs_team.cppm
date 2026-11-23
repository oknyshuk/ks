// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <stddef.h>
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

module ks.client:cstrike15.cs_team;

import ks.tier1.closed_set;
import ks.platform;
import ks.tier1.reflect_wirevar;
import :core_types;
import :entity_core;


using namespace ::ks::reflect;


// Purpose: Client side CTFTeam class


//-----------------------------------------------------------------------------
// Purpose: TF's Team manager
//-----------------------------------------------------------------------------
class CCSTeam : public CTeam
{
	[[no_unique_address]] ks::kind_stamp< CCSTeam > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_CSTeam" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CCSTeam, CTeam );
public:
	DECLARE_CLIENTCLASS();

					CCSTeam();
	~CCSTeam() noexcept;
};

const char* Helper_GetLocalPlayerAssassinationQuestLocToken( const CEconQuestDefinition *pQuest );
bool Helper_GetDecoratedAssassinationTargetName( const CEconQuestDefinition *pQuest, wchar_t* pszBuffer, size_t nBuffSizeInCharacters );
