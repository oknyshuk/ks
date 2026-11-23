#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.tslist;
import ks.core.types;
import ks.core.vprof;
import ks.platform;
import ks.tier1.filename_table;
import ks.tier1.fixed_pool;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.strtools;
#include "SoundEmitterSystem/isoundemittersystembase.h"
import std;
#include "soundflags.h"
#include "tier2/interval.h"
#include "tier2/tier2.h"

soundlevel_t TextToSoundLevel( const char *key );

struct CSoundEntry : public ks::pooled< CSoundEntry >
{
	std::string_view			m_Name;		// in ks::global_symbols()
	CSoundParametersInternal	m_SoundParams;
	uint16						m_nScriptFileIndex;
	bool						m_bRemoved : 1;
	bool						m_bIsOverride : 1;

	class CSoundEntryLess
	{
	public:
		bool Less( CSoundEntry * const & lhs, CSoundEntry *const & rhs, void *pCtx )
		{
			return ( V_stricmp( lhs->m_Name.data(), rhs->m_Name.data() ) < 0 ) ? true : false;
		}
	};

	private:
		static ks::fixed_pool s_Allocator;
		friend class ks::pooled< CSoundEntry >;
};
