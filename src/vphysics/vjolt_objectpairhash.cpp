// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)


#include "vjolt_jolt.h"
import std;
import ks.core.basetypes;
import ks.platform;
#include "vphysics/object_hash.h"

#include "vphysics/object_hash.h"

//-------------------------------------------------------------------------------------------------

const IPhysicsObjectPairHash::Neighbours *IPhysicsObjectPairHash::Find( void *pObject ) const
{
	const auto it = m_Pairs.find( pObject );
	return it != m_Pairs.end() ? &it->second : nullptr;
}

//-------------------------------------------------------------------------------------------------

void IPhysicsObjectPairHash::AddObjectPair( void *pObject0, void *pObject1 )
{
	m_Pairs[ pObject0 ].insert( pObject1 );
	m_Pairs[ pObject1 ].insert( pObject0 );
}

void IPhysicsObjectPairHash::RemoveObjectPair( void *pObject0, void *pObject1 )
{
	// Drop objects that lose their last pair, so IsObjectInHash stays a plain lookup.
	for ( auto [ pFrom, pTo ] : { std::pair{ pObject0, pObject1 }, std::pair{ pObject1, pObject0 } } )
	{
		const auto it = m_Pairs.find( pFrom );
		if ( it != m_Pairs.end() && it->second.erase( pTo ) && it->second.empty() )
			m_Pairs.erase( it );
	}
}

bool IPhysicsObjectPairHash::IsObjectPairInHash( void *pObject0, void *pObject1 )
{
	const Neighbours *pNeighbours = Find( pObject0 );
	return pNeighbours && pNeighbours->contains( pObject1 );
}

void IPhysicsObjectPairHash::RemoveAllPairsForObject( void *pObject0 )
{
	const auto it = m_Pairs.find( pObject0 );
	if ( it == m_Pairs.end() )
		return;

	// Take the neighbours out first: unlinking the back references mutates the map, and
	// would invalidate this entry underneath us if the object was ever paired with itself.
	const Neighbours neighbours = std::move( it->second );
	m_Pairs.erase( it );

	for ( void *pOther : neighbours )
		RemoveObjectPair( pObject0, pOther );
}

bool IPhysicsObjectPairHash::IsObjectInHash( void *pObject0 )
{
	return Find( pObject0 ) != nullptr;
}

//-------------------------------------------------------------------------------------------------

int IPhysicsObjectPairHash::GetPairCountForObject( void *pObject0 )
{
	const Neighbours *pNeighbours = Find( pObject0 );
	return pNeighbours ? int( pNeighbours->size() ) : 0;
}

int IPhysicsObjectPairHash::GetPairListForObject( void *pObject0, int nMaxCount, void **ppObjectList )
{
	const Neighbours *pNeighbours = Find( pObject0 );
	if ( !pNeighbours )
		return 0;

	const int nCount = Min( nMaxCount, int( pNeighbours->size() ) );
	std::copy_n( pNeighbours->begin(), nCount, ppObjectList );
	return nCount;
}

//-------------------------------------------------------------------------------------------------
