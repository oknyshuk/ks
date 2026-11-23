// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)


#include "vjolt_jolt.h"
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/JobSystemWithBarrier.h>
#include <Jolt/Core/FixedSizeFreeList.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/PhysicsScene.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollidePointResult.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/EmptyShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Ragdoll/Ragdoll.h>
#include <Jolt/Physics/Collision/CollisionDispatch.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Constraints/ConeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
import std;
import ks.core.logging;
import ks.core.platform;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.math.vector4d;
import ks.platform;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
import ks.tier1.text_writer;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
#include "compat/branch_overrides.h"
#include "vcollide_parse.h"
#include "vphysics/collision_set.h"
#include "vjolt_interface.h"

#include "vjolt_surfaceprops.h"

#include "vjolt_keyvalues_schema.h"

//-------------------------------------------------------------------------------------------------

const JoltKVSchemaFunc_t FillBaseProp =
{
	sizeof( surfacedata_t ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		surfacedata_t *pSurfaceDataPtr = reinterpret_cast< surfacedata_t * >( pPtr );

		int nSurfaceIndex = IPhysicsSurfaceProps::GetInstance().GetSurfaceIndex( pProp->GetString() );
		if ( nSurfaceIndex == -1 )
		{
			Log_Warning( LOG_VJolt, "You must specify the base material %s before it can be used. Defaulting to 'default' as a base.\n", pProp->GetString() );
			// Always the default material.
			nSurfaceIndex = 0;
		}

		*pSurfaceDataPtr = *IPhysicsSurfaceProps::GetInstance().GetSurfaceData( nSurfaceIndex );
	}
};

const JoltKVSchemaFunc_t FillStringProp =
{
	0, // Varies.
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		char *pszStringPtr = reinterpret_cast< char * >( pPtr );
		V_strncpy( pszStringPtr, pProp->GetString(), static_cast< strlen_t >( size ) );
	}
};

const JoltKVSchemaFunc_t FillIntProp =
{
	sizeof( int ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		int *pIntPtr = reinterpret_cast< int * >( pPtr );
		*pIntPtr = pProp->GetInt();
	}
};

const JoltKVSchemaFunc_t FillFloatProp =
{
	sizeof( float ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		float *pFloatPtr = reinterpret_cast< float * >( pPtr );
		*pFloatPtr = pProp->GetFloat();
	}
};

const JoltKVSchemaFunc_t FillUnsignedCharProp =
{
	sizeof( unsigned char ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		unsigned char *pCharPtr = reinterpret_cast< unsigned char * >( pPtr );
		*pCharPtr = static_cast< unsigned char >( pProp->GetInt() );
	}
};

const JoltKVSchemaFunc_t FillBoolProp =
{
	sizeof( bool ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		bool *pBoolPtr = reinterpret_cast< bool * >( pPtr );
		*pBoolPtr = pProp->GetBool();
	}
};

const JoltKVSchemaFunc_t FillVectorProp =
{
	sizeof( Vector ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		Vector *pVectorPtr = reinterpret_cast< Vector * >( pPtr );
		sscanf( pProp->GetString(), "%f %f %f", &pVectorPtr->x, &pVectorPtr->y, &pVectorPtr->z );
	}
};

const JoltKVSchemaFunc_t FillVector4DProp =
{
	sizeof( Vector4D ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		Vector4D *pVector4DPtr = reinterpret_cast< Vector4D * >( pPtr );
		sscanf( pProp->GetString(), "%f %f %f %f", &pVector4DPtr->x, &pVector4DPtr->y, &pVector4DPtr->z, &pVector4DPtr->w );
	}
};

const JoltKVSchemaFunc_t FillQAngleProp =
{
	sizeof( QAngle ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		QAngle *pQAnglePtr = reinterpret_cast< QAngle * >( pPtr );
		sscanf( pProp->GetString(), "%f %f %f", &pQAnglePtr->x, &pQAnglePtr->y, &pQAnglePtr->z );
	}
};

const JoltKVSchemaFunc_t FillIntPairProp =
{
	sizeof( JoltPhysicsIntPair ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		JoltPhysicsIntPair *pIntPairPtr = reinterpret_cast< JoltPhysicsIntPair * >( pPtr );
		sscanf( pProp->GetString(), "%d,%d", &pIntPairPtr->Index0, &pIntPairPtr->Index1 );
	}
};

const JoltKVSchemaFunc_t FillGameMaterialProp =
{
	sizeof( unsigned short ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		const char *pValue = pProp->GetString();
		unsigned short *pShortPtr = reinterpret_cast< unsigned short * >( pPtr );

		if ( V_strlen( pValue ) == 1 && !V_isdigit( pValue[ 0 ] ) )
			*pShortPtr = FastASCIIToUpper( pValue[ 0 ] );
		else
			*pShortPtr = pProp->GetInt();
	}
};

const JoltKVSchemaFunc_t FillSoundProp =
{
	sizeof( unsigned short ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		const char *pValue = pProp->GetString();
		unsigned short *pShortPtr = reinterpret_cast< unsigned short * >( pPtr );

		*pShortPtr = IPhysicsSurfaceProps::GetInstance().RegisterSound( pValue );
	}
};

const JoltKVSchemaFunc_t FillSurfaceProp =
{
	sizeof( int ),
	[]( KeyValues *pProp, void *pPtr, size_t size )
	{
		const char* pValue = pProp->GetString();
		int *pIntPtr = reinterpret_cast< int * >( pPtr );

		*pIntPtr = IPhysicsSurfaceProps::GetInstance().GetSurfaceIndex( pValue );
	}
};

//-------------------------------------------------------------------------------------------------

void ParseJoltKVSchema( KeyValues *pKV, const JoltKVSchemaProp_t *pDescs, uint count, void *pObj, void *pUnknownKeyObj, IVPhysicsKeyHandler pUnknownKeyHandler )
{
	bool bHandled = false;

    for ( KeyValues* pProp = pKV->GetFirstSubKey(); pProp != nullptr; pProp = pProp->GetNextKey() )
    {
        const char *pName = pProp->GetName();
        
        for ( uint i = 0; i < count; i++ )
        {
            const JoltKVSchemaProp_t &desc = pDescs[ i ];

            if ( !V_stricmp( pName, desc.pszName ) )
            {
                contract_assert( ( desc.func.ptr_size == 0 || desc.size == desc.func.ptr_size ) && "Desc element size does not match function size" );

				int *pArraySize = nullptr;
				if ( desc.arrayOffset != static_cast<size_t>( ~0llu ) )
					pArraySize = reinterpret_cast< int * >( reinterpret_cast< char * >( pObj ) + desc.arrayOffset );

				char* pElement = reinterpret_cast< char * >( pObj ) + desc.offset;
				if ( pArraySize )
					pElement += *pArraySize * desc.size;

                desc.func.ReadFunc( pProp, reinterpret_cast< void * >( pElement ), desc.size);
				if ( desc.fixupFunc )
					desc.fixupFunc( pObj );
				if ( pArraySize )
					( *pArraySize )++;
				bHandled = true;
            }
        }

		if ( !bHandled && pUnknownKeyHandler )
			pUnknownKeyHandler.ParseKeyValue( pUnknownKeyObj, pName, pProp->GetString() );
    }
}

void ParseJoltKVCustom( KeyValues *pKV, void *pUnknownKeyObj, IVPhysicsKeyHandler pUnknownKeyHandler )
{
	// Josh:
	// Parse out custom KV entries like "vehicle_sounds" etc
	// out recursively.

	for ( KeyValues* pProp = pKV->GetFirstSubKey(); pProp != nullptr; pProp = pProp->GetNextKey() )
	{
		if ( pUnknownKeyHandler )
			pUnknownKeyHandler.ParseKeyValue( pUnknownKeyObj, pProp->GetName(), pProp->GetString());

		ParseJoltKVCustom( pProp, pUnknownKeyObj, pUnknownKeyHandler );
	}
}

//-------------------------------------------------------------------------------------------------

// Some compiled models carry a block with no name (`{ "model" ... }` where `break { ... }` was meant).
// Source's own parser read the `{` as a block name and skipped the block; KeyValues rejects the whole
// buffer, which would throw away the rest of the model's data (mass, damping, ...). Name such blocks:
// a `{` is a nameless block when the token before it is not a string, i.e. it follows `}` or `{`.
static std::string NameNamelessBlocks( std::string_view text, bool &bPatched )
{
	std::string out;
	out.reserve( text.size() + 16 );

	enum class Token { None, String, Open, Close } last = Token::None;
	for ( std::size_t i = 0; i < text.size(); )
	{
		const char c = text[i];
		if ( c == '"' )
		{
			// quoted string: no escapes in this format
			const std::size_t end = text.find( '"', i + 1 );
			const std::size_t stop = end == std::string_view::npos ? text.size() : end + 1;
			out.append( text.substr( i, stop - i ) );
			i = stop;
			last = Token::String;
		}
		else if ( c == '/' && i + 1 < text.size() && text[i + 1] == '/' )
		{
			const std::size_t end = text.find( '\n', i );
			const std::size_t stop = end == std::string_view::npos ? text.size() : end;
			out.append( text.substr( i, stop - i ) );
			i = stop;
		}
		else if ( c == '{' )
		{
			if ( last == Token::Close || last == Token::Open )
			{
				out.append( "\"unnamed\" " );
				bPatched = true;
			}
			out.push_back( c );
			++i;
			last = Token::Open;
		}
		else if ( c == '}' )
		{
			out.push_back( c );
			++i;
			last = Token::Close;
		}
		else
		{
			if ( !std::isspace( static_cast< unsigned char >( c ) ) )
			{
				last = Token::String; // an unquoted word
			}
			out.push_back( c );
			++i;
		}
	}
	return out;
}

KeyValues *HeaderlessKVBufferToKeyValues( const char *pszBuffer, const char *pszSetName )
{
	bool bPatched = false;
	const std::string body = NameNamelessBlocks( pszBuffer, bPatched );
	if ( bPatched )
	{
		Log_Warning( LOG_VJolt, "%s: the key values have a block with no name; it is ignored.\n", pszSetName );
	}

	ks::text_writer buffer;
	buffer.put( "\"PhysProps\"\r\n{" );
	buffer.put( body );
	buffer.put( "\r\n}" );

	KeyValues *pszKV = new KeyValues( pszSetName );

	if ( !pszKV->LoadFromBuffer( pszSetName, buffer.view() ) )
	{
		pszKV->deleteThis();
		pszKV = nullptr;
	}

	return pszKV;
}
