// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#pragma once

#define STUB_WEAPON_CLASS_IMPLEMENT( entityName, className )		\
	IMPLEMENT_REFLECT_PREDMAP( className );							\
	LINK_ENTITY_TO_CLASS( entityName, className );
// The class (in a partition, where the closed set of entity kinds sees it) and its registration.
#define DECLARE_STUB_WEAPON_CLASS( className, baseClassName )	\
	class [[= ks::reflect::NetTable{ .name = "DT_" #className } ]]			\
	      C##className : public baseClassName						\
	{																\
		[[no_unique_address]] ks::kind_stamp< C##className > m_kindStamp{ this };	\
		DECLARE_CLASS( C##className, baseClassName );				\
	public:															\
		DECLARE_PREDICTABLE();										\
		DECLARE_CLIENTCLASS();										\
		C##className();	/* out of line, in STUB_WEAPON_CLASS */	\
		~C##className();										\
	private:														\
		C##className( const C##className & );						\
	};
#define STUB_WEAPON_CLASS( entityName, className )	\
	C##className::C##className() = default;					\
	C##className::~C##className() = default;					\
	IMPLEMENT_REFLECT_CLIENTCLASS( C##className, DT_##className, C##className )	\
	STUB_WEAPON_CLASS_IMPLEMENT( entityName, C##className );
