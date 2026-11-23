#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "vphysics_interface.h"
import ks.core.basetypes;
import ks.tier1.keyvalues;
import ks.math.compressed_vector;
import ks.math.vector;
import std;

struct solid_t
{
	char	name[512];
	char	parent[512];
	char	surfaceprop[512];
	Vector	massCenterOverride;
	int		index;
	int		contents;
	objectparams_t params;
};

struct fluid_t
{
	int index;
	char surfaceprop[512];

	fluidparams_t params;

	fluid_t() {}
	fluid_t( fluid_t const& src ) : params(src.params)
	{
		index = src.index;
	}
};

struct ragdollcollisionrules_t
{
	void Defaults( IPhysics *pPhysics, IPhysicsCollisionSet *pSetIn )
	{
		pCollisionSet = pSetIn;
		bSelfCollisions = true;
	}
	int	   bSelfCollisions;
	IPhysicsCollisionSet *pCollisionSet;
};

struct ragdollanimatedfriction_t
{
	float minFriction;
	float maxFriction;
	float timeIn;
	float timeOut;
	float timeHold;
};

//-----------------------------------------------------------------------------
// Purpose: Pass this into the parser to handle the keys that vphysics does not
// parse: a non-owning, optional handle to any object with (public)
//	void ParseKeyValue( void *pData, const char *pKey, const char *pValue );
//	void SetDefaults( void *pData );
//-----------------------------------------------------------------------------
class IVPhysicsKeyHandler
{
public:
	IVPhysicsKeyHandler() = default;
	IVPhysicsKeyHandler( std::nullptr_t ) {}

	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, IVPhysicsKeyHandler > )
	IVPhysicsKeyHandler( T *pHandler )
	{
		if ( !pHandler )
			return;
		m_pHandler = pHandler;
		m_pfnParseKeyValue = []( void *p, void *pData, const char *pKey, const char *pValue ) { static_cast< T * >( p )->ParseKeyValue( pData, pKey, pValue ); };
		m_pfnSetDefaults = []( void *p, void *pData ) { static_cast< T * >( p )->SetDefaults( pData ); };
	}

	explicit operator bool() const { return m_pHandler != nullptr; }

	void ParseKeyValue( void *pData, const char *pKey, const char *pValue ) const { m_pfnParseKeyValue( m_pHandler, pData, pKey, pValue ); }
	void SetDefaults( void *pData ) const { m_pfnSetDefaults( m_pHandler, pData ); }

private:
	void *m_pHandler = nullptr;
	void ( *m_pfnParseKeyValue )( void *, void *, const char *, const char * ) = nullptr;
	void ( *m_pfnSetDefaults )( void *, void * ) = nullptr;
};


class IVPhysicsKeyParser
{
public:

	const char *GetCurrentBlockName( void );
	bool		Finished( void );
	void		ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler unknownKeyHandler );
	void		ParseFluid( fluid_t *pFluid, IVPhysicsKeyHandler unknownKeyHandler );
	void		ParseRagdollConstraint( constraint_ragdollparams_t *pConstraint, IVPhysicsKeyHandler unknownKeyHandler );
	void		ParseSurfaceTable( int *table, IVPhysicsKeyHandler unknownKeyHandler );
	void		ParseCustom( void *pCustom, IVPhysicsKeyHandler unknownKeyHandler );
	void		ParseVehicle( vehicleparams_t *pVehicle, IVPhysicsKeyHandler unknownKeyHandler );
	void		SkipBlock( void );
	void		ParseCollisionRules( ragdollcollisionrules_t *pRules, IVPhysicsKeyHandler unknownKeyHandler );
	void		ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *pFriction, IVPhysicsKeyHandler unknownKeyHandler	);

	IVPhysicsKeyParser( KeyValues *pKV );
	~IVPhysicsKeyParser();
	IVPhysicsKeyParser( const IVPhysicsKeyParser & ) = delete;
	IVPhysicsKeyParser &operator=( const IVPhysicsKeyParser & ) = delete;

private:

	void		NextBlock();

	KeyValues *m_pKV;
	KeyValues *m_pCurrentBlock;
};
