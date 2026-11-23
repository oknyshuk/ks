// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

// The closed set of sound operators: every class that registers itself with
// SOS_END_OPERATOR_CONSTRUCTOR. CSosOperator's dispatchers are in sos_op_dispatch.cpp.

#include "sos_op_block_entry.h"
#include "sos_op_convar.h"
#include "sos_op_dashboard.h"
#include "sos_op_delta.h"
#include "sos_op_distant_dsp.h"
#include "sos_op_entity_info.h"
#include "sos_op_entry_time.h"
#include "sos_op_falloff.h"
#include "sos_op_filters.h"
#include "sos_op_iterate_merge_speakers.h"
#include "sos_op_map_name.h"
#include "sos_op_math.h"
#include "sos_op_mixer.h"
#include "sos_op_mixlayer.h"
#include "sos_op_occlusion.h"
#include "sos_op_opvar.h"
#include "sos_op_output.h"
#include "sos_op_platform.h"
#include "sos_op_player_info.h"
#include "sos_op_pos_vec8.h"
#include "sos_op_source_info.h"
#include "sos_op_spatialize.h"
#include "sos_op_start_entry.h"
#include "sos_op_stop_entry.h"
#include "sos_op_sys_time.h"
#include "sos_op_tracks.h"
#include "sos_op_util.h"
import std;
import ks.tier1.closed_set;

inline constexpr std::meta::info kSosOperators[] = {
	^^CSosOperatorBlockEntry,
	^^CSosOperatorConvar,
	^^CSosOperatorSetConvar,
	^^CSosOperatorDashboard,
	^^CSosOperatorDelta,
	^^CSosOperatorDistantDSP,
	^^CSosOperatorEntityInfo,
	^^CSosOperatorEntryTime,
	^^CSosOperatorFalloff,
	^^CSosOperatorFalloffTail,
	^^CSosOperatorFloatFilter,
	^^CSosOperatorIterateAndMergeSpeakers,
	^^CSosOperatorMapName,
	^^CSosOperatorFunc1,
	^^CSosOperatorFloat,
	^^CSosOperatorFloatAccumulate12,
	^^CSosOperatorVec3,
	^^CSosOperatorSpeakers,
	^^CSosOperatorSourceDistance,
	^^CSosOperatorRemapValue,
	^^CSosOperatorCurve4,
	^^CSosOperatorFacing,
	^^CSosOperatorRandom,
	^^CSosOperatorLogicSwitch,
	^^CSosOperatorMixGroup,
	^^CSosOperatorMixLayer,
	^^CSosOperatorOcclusion,
	^^CSosOperatorSetOpvarFloat,
	^^CSosOperatorGetOpvarFloat,
	^^CSosOperatorIncrementOpvarFloat,
	^^CSosOperatorOutput,
	^^CSosOperatorPlatform,
	^^CSosOperatorViewInfo,
	^^CSosOperatorPosVec8,
	^^CSosOperatorSourceInfo,
	^^CSosOperatorSpatializeSpeakers,
	^^CSosOperatorStartEntry,
	^^CSosOperatorStopEntry,
	^^CSosOperatorSysTime,
	^^CSosOperatorGetTrackSyncPoint,
	^^CSosOperatorQueueToTrack,
	^^CSosOperatorPlayOnTrack,
	^^CSosOperatorStopTrack,
	^^CSosOperatorPrintFloat,
};

using SosOperatorKinds = ks::closed_set< ^^CSosOperator, kSosOperators >;
