// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "basehandle.h"
#include "string_t.h"
#include "bspfile.h"
#include "filesystem.h"
#include "tier2/tier2_logging.h"
#include "declare_class.h"
#include "edict.h"
#include "entity_mixins.h"
#include "server_class.h"
#include "activitylist.h"
#include "datamap.h"
#include "dt_recv.h"
#include "dt_send.h"
#include "eiface.h"
#include "iclientunknown.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "vphysics_interface.h"
#include "predictable_entity.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "iscenetokenprocessor.h"
#include "studio.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "bittools.h"
#include "worldsize.h"
#include "shareddefs.h"
#include "engine/IEngineSound.h"
#include "engine/IEngineTrace.h"
#include "engine/IStaticPropMgr.h"
#include "engine/ivdebugoverlay.h"
#include "igameevents.h"
#include "ivoiceserver.h"
#include "proto_types.h"
#include "vscript/ivscript.h"
#include "enginecallback.h"
#include "irecipientfilter.h"
#include "shake.h"
#include "util.h"
#include "vscript_game.h"
#include "responserules/response_types.h"
#include "vcollide_parse.h"
#include "videocfg/videocfg.h"
#include "ai_criteria.h"
#include "baseentity.h"
#include <stddef.h>
#include "animation.h"
#include "bone_setup.h"
#include "datacache/idatacache.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "const.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "materialsystem/imaterial.h"
module ks.server:vscript_glue;

import ks.tier1.createinterface;
import ks.core.basetypes;
import ks.math.vector;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.platform;
import ks.core.platform;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.core.threadtools;
import ks.tier1.reflect_wirevar;
import ks.core.vprof;
import ks.game.ai_activity;
import ks.math.ssequaternion;
import ks.core.dbg;
import ks.tier1.convar;
import ks.core.random;
import ks.math.ssemath;
import ks.math.vplane;
import ks.tier1.exprevaluator;
import ks.game.shareddefs;
import ks.core.color;
import ks.math.vmatrix;
import ks.tier1.icvar;
import ks.tier1.playerid;
import ks.game.entity_cast;
import ks.tier1.strtools;
import ks.game.entitycore;
import ks.game.mapentities_shared;
import ks.tier1.datamanager;
import ks.game.igamemovement;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.map_ops;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.tier1.envelope;
import ks.core.tslist;
import ks.core.logging;
import :entity_core;

using namespace ::ks::reflect;

// Matching the high level concept is significantly better than other criteria
// FIXME:  Could do this in the script file by making it required and bumping up weighting there instead...
inline constexpr auto CONCEPT_WEIGHT = 5.0f;


typedef struct KeyValueData_s KeyValueData;



typedef std::vector< CBaseEntity* > EntityList_t;

class CBaseEntityScriptInstanceHelper : public IScriptInstanceHelper
{
public:
	CBaseEntityScriptInstanceHelper() : IScriptInstanceHelper( std::type_identity< CBaseEntityScriptInstanceHelper >{} ) {}
	bool ToString( void *p, char *pBuf, int bufSize );
	void *BindOnRead( HSCRIPT hInstance, void *pOld, const char *pszId );
};

extern CBaseEntityScriptInstanceHelper g_BaseEntityScriptInstanceHelper;

// Only allow scripts to create entities during map initialization
bool IsEntityCreationAllowedInScripts( void );

extern LoggingChannelID_t LOG_VScript;;

HSCRIPT VScriptCompileScript( const char *pszScriptName, bool bWarnMissing = false );

bool VScriptRunScript( const char *pszScriptName, HSCRIPT hScope, bool bWarnMissing = false );

inline bool VScriptRunScript( const char *pszScriptName, bool bWarnMissing = false ) { return VScriptRunScript( pszScriptName, nullptr, bWarnMissing ); }


// Only allow scripts to create entities during map initialization





// Purpose: Entity that simulates bullets that are underwater.

inline constexpr auto WATER_BULLET_BUBBLES_PER_INCH = 0.05f;
