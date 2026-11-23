// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#pragma once

// (in an implementation unit that imports :entity_kinds; a class outside EntityKinds, or one that is only
// a base of the listed classes (not a leaf), does not compile)
#define LINK_ENTITY_TO_CLASS(mapClassName,DLLClassName) \
	static EntityFactory mapClassName( #mapClassName, EntityKindIds::leaf_kind_of< DLLClassName >, sizeof( DLLClassName ), &CreateEntityOfType< DLLClassName > );
#define LINK_ENTITY_TO_CLASS_ALIAS(mapClassName,DLLClassName) LINK_ENTITY_TO_CLASS( mapClassName, DLLClassName )
#ifdef	DEBUG
#define ASSERT(f)		DBG_AssertFunction((bool)((f)!=0), #f, __FILE__, __LINE__, nullptr)
#define ASSERTSZ(f, sz)	DBG_AssertFunction((bool)((f)!=0), #f, __FILE__, __LINE__, sz)
#else	// !DEBUG
#define ASSERT(f)
#define ASSERTSZ(f, sz)
#endif	// !DEBUG
