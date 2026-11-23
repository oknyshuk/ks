#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.basetypes;
import ks.core.types;
import ks.math.polyhedron;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.interfaces;
#include "resourcefile/resourceintrospection.h"
#include "resourcefile/resourcedictionary.h"
#include "resourcefile/resourcetype.h"
#include "tier2/tier2.h"

//-----------------------------------------------------------------------------
// Resource system. No resource system is implemented in this engine: g_pResourceSystem
// stays null, so the introspection lookups below report "not found" and the field
// queries report size/alignment 0. There is no abstract interface any more; this is
// the one concrete (stateless) type.
//-----------------------------------------------------------------------------
class IResourceSystem
{
public:
	const CResourceStructIntrospection* FindStructIntrospection( ResourceStructureId_t id ) const { return nullptr; }
	const CResourceStructIntrospection* FindStructIntrospection( const char *pStructName ) const { return nullptr; }
	const CResourceEnumIntrospection* FindEnumIntrospection( ResourceStructureId_t id ) const { return nullptr; }

	const CResourceStructIntrospection* FindStructIntrospectionForResourceType( ResourceType_t nType ) const { return nullptr; }
	const CResourceStructIntrospection* FindPermanentStructIntrospectionForResourceType( ResourceType_t nType ) const { return nullptr; }

	int GetFieldSize( ResourceFieldType_t nType ) const { return 0; }
	int GetFieldAlignment( ResourceFieldType_t nType ) const { return 0; }

	void InstallSchemaClassBinding( class CSchemaClassBindingBase *pBinding ) {}
	void RegisterFrameCounter( uint32 *pFrameCounter ) {}
	void UnregisterFrameCounter( uint32 *pFrameCounter ) {}
	void MarkFinishedFrameCounter( uint32 *pFrameCounter ) { *pFrameCounter = g_nResourceFrameCount; }
};
