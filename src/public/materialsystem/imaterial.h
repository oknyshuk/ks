#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
import ks.core.types;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.keyvalues;
import ks.vstdlib.callqueue;
import ks.tier1.fixed_pool;
import ks.tier1.filename_table;
import ks.math.vector2d;
import std;

#include "bitmap/imageformat.h"
#include "materialsystem/imaterialsystem.h"

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------

class IMaterialVar;
class ITexture;
class IMaterialProxy;

//-----------------------------------------------------------------------------
// Flags for GetVertexFormat
//-----------------------------------------------------------------------------
inline constexpr auto VERTEX_POSITION = 0x0001;
inline constexpr auto VERTEX_NORMAL = 0x0002;
inline constexpr auto VERTEX_COLOR = 0x0004;
inline constexpr auto VERTEX_SPECULAR = 0x0008;

inline constexpr auto VERTEX_TANGENT_S = 0x0010;
inline constexpr auto VERTEX_TANGENT_T = 0x0020;
inline constexpr auto VERTEX_TANGENT_SPACE = ( VERTEX_TANGENT_S | VERTEX_TANGENT_T );

// Indicates we're using wrinkle
inline constexpr auto VERTEX_WRINKLE = 0x0040;

// Indicates we're using bone indices
inline constexpr auto VERTEX_BONE_INDEX = 0x0080;

	// Indicates this expects a color stream on stream 1
inline constexpr auto VERTEX_COLOR_STREAM_1 = 0x0100;

// Indicates this format shouldn't be bloated to cache align it
// (only used for VertexUsage)
inline constexpr auto VERTEX_FORMAT_USE_EXACT_FORMAT = 0x0200;

// Indicates that compressed vertex elements are to be used (see also VertexCompressionType_t)
inline constexpr auto VERTEX_FORMAT_COMPRESSED = 0x400;

// Position or normal (if present) should be 4D not 3D
inline constexpr auto VERTEX_FORMAT_PAD_POS_NORM = 0x800;

// Update this if you add or remove bits...
inline constexpr auto VERTEX_LAST_BIT = 11;

inline constexpr auto VERTEX_BONE_WEIGHT_BIT = (VERTEX_LAST_BIT + 1);
inline constexpr auto USER_DATA_SIZE_BIT = (VERTEX_LAST_BIT + 4);
inline constexpr auto TEX_COORD_SIZE_BIT = (VERTEX_LAST_BIT + 7);

inline constexpr auto VERTEX_BONE_WEIGHT_MASK = ( 0x7 << VERTEX_BONE_WEIGHT_BIT );
inline constexpr auto USER_DATA_SIZE_MASK = ( 0x7 << USER_DATA_SIZE_BIT );

inline constexpr auto VERTEX_FORMAT_FIELD_MASK = 0x0FF;

// If everything is off, it's an unknown vertex format
inline constexpr auto VERTEX_FORMAT_UNKNOWN = 0;



//-----------------------------------------------------------------------------
// Macros for construction..
//-----------------------------------------------------------------------------
template <typename T1> [[gnu::always_inline]] inline auto VERTEX_BONEWEIGHT( T1 _n ) { return ((_n) << VERTEX_BONE_WEIGHT_BIT); }
#define VERTEX_USERDATA_SIZE( _n )			((_n) << USER_DATA_SIZE_BIT)
#define VERTEX_TEXCOORD_MASK( _coord )		(( 0x7ULL ) << ( TEX_COORD_SIZE_BIT + 3 * (_coord) ))

inline VertexFormat_t VERTEX_TEXCOORD_SIZE( int nIndex, int nNumCoords )
{
	uint64 n64=nNumCoords;
	uint64 nShift=TEX_COORD_SIZE_BIT + (3*nIndex);
	return n64 << nShift;
}



//-----------------------------------------------------------------------------
// Gets at various vertex format info...
//-----------------------------------------------------------------------------
inline int VertexFlags( VertexFormat_t vertexFormat )
{
	return static_cast<int> ( vertexFormat & ( (1 << (VERTEX_LAST_BIT+1)) - 1 ) );
}

inline int NumBoneWeights( VertexFormat_t vertexFormat )
{
	return static_cast<int> ( (vertexFormat >> VERTEX_BONE_WEIGHT_BIT) & 0x7 );
}

inline int UserDataSize( VertexFormat_t vertexFormat )
{
	return static_cast<int> ( (vertexFormat >> USER_DATA_SIZE_BIT) & 0x7 );
}

inline int TexCoordSize( int nTexCoordIndex, VertexFormat_t vertexFormat )
{
	return static_cast<int> ( (vertexFormat >> (TEX_COORD_SIZE_BIT + 3*nTexCoordIndex) ) & 0x7 );
}

inline VertexCompressionType_t CompressionType( VertexFormat_t vertexFormat )
{
	// This is trivial now, but we may add multiple flavors of compressed vertex later on
	if ( vertexFormat & VERTEX_FORMAT_COMPRESSED )
		return VERTEX_COMPRESSION_ON;
	else
		return VERTEX_COMPRESSION_NONE;
}


//-----------------------------------------------------------------------------
// VertexElement_t (enumerates all usable vertex elements)
//-----------------------------------------------------------------------------
// FIXME: unify this with VertexFormat_t (i.e. construct the lower bits of VertexFormat_t with "1 << (VertexElement_t)element")
enum VertexElement_t
{
	VERTEX_ELEMENT_NONE = -1,

	// Deliberately explicitly numbered so it's a pain in the ass to change, so you read this:
	// #!#!#NOTE#!#!# update GetVertexElementSize, VertexElementToDeclType and
	//                IVBAllocTracker (elementTable) when you update this!
	VERTEX_ELEMENT_POSITION		= 0,
	VERTEX_ELEMENT_POSITION4D	= 1,
	VERTEX_ELEMENT_NORMAL		= 2,
	VERTEX_ELEMENT_NORMAL4D		= 3,
	VERTEX_ELEMENT_COLOR		= 4,
	VERTEX_ELEMENT_SPECULAR		= 5,
	VERTEX_ELEMENT_TANGENT_S	= 6,
	VERTEX_ELEMENT_TANGENT_T	= 7,
	VERTEX_ELEMENT_WRINKLE		= 8,
	VERTEX_ELEMENT_BONEINDEX	= 9,
	VERTEX_ELEMENT_BONEWEIGHTS1	= 10,
	VERTEX_ELEMENT_BONEWEIGHTS2	= 11,
	VERTEX_ELEMENT_BONEWEIGHTS3	= 12,
	VERTEX_ELEMENT_BONEWEIGHTS4	= 13,
	VERTEX_ELEMENT_USERDATA1	= 14,
	VERTEX_ELEMENT_USERDATA2	= 15,
	VERTEX_ELEMENT_USERDATA3	= 16,
	VERTEX_ELEMENT_USERDATA4	= 17,
	VERTEX_ELEMENT_TEXCOORD1D_0	= 18,
	VERTEX_ELEMENT_TEXCOORD1D_1	= 19,
	VERTEX_ELEMENT_TEXCOORD1D_2	= 20,
	VERTEX_ELEMENT_TEXCOORD1D_3	= 21,
	VERTEX_ELEMENT_TEXCOORD1D_4	= 22,
	VERTEX_ELEMENT_TEXCOORD1D_5	= 23,
	VERTEX_ELEMENT_TEXCOORD1D_6	= 24,
	VERTEX_ELEMENT_TEXCOORD1D_7	= 25,
	VERTEX_ELEMENT_TEXCOORD2D_0	= 26,
	VERTEX_ELEMENT_TEXCOORD2D_1	= 27,
	VERTEX_ELEMENT_TEXCOORD2D_2	= 28,
	VERTEX_ELEMENT_TEXCOORD2D_3	= 29,
	VERTEX_ELEMENT_TEXCOORD2D_4	= 30,
	VERTEX_ELEMENT_TEXCOORD2D_5	= 31,
	VERTEX_ELEMENT_TEXCOORD2D_6	= 32,
	VERTEX_ELEMENT_TEXCOORD2D_7	= 33,
	VERTEX_ELEMENT_TEXCOORD3D_0	= 34,
	VERTEX_ELEMENT_TEXCOORD3D_1	= 35,
	VERTEX_ELEMENT_TEXCOORD3D_2	= 36,
	VERTEX_ELEMENT_TEXCOORD3D_3	= 37,
	VERTEX_ELEMENT_TEXCOORD3D_4	= 38,
	VERTEX_ELEMENT_TEXCOORD3D_5	= 39,
	VERTEX_ELEMENT_TEXCOORD3D_6	= 40,
	VERTEX_ELEMENT_TEXCOORD3D_7	= 41,
	VERTEX_ELEMENT_TEXCOORD4D_0	= 42,
	VERTEX_ELEMENT_TEXCOORD4D_1	= 43,
	VERTEX_ELEMENT_TEXCOORD4D_2	= 44,
	VERTEX_ELEMENT_TEXCOORD4D_3	= 45,
	VERTEX_ELEMENT_TEXCOORD4D_4	= 46,
	VERTEX_ELEMENT_TEXCOORD4D_5	= 47,
	VERTEX_ELEMENT_TEXCOORD4D_6	= 48,
	VERTEX_ELEMENT_TEXCOORD4D_7	= 49,

	VERTEX_ELEMENT_NUMELEMENTS	= 50
};

inline void Detect_VertexElement_t_Changes( VertexElement_t element ) // GREPs for VertexElement_t will hit this
{
	// Make it harder for someone to change VertexElement_t without noticing that dependent code
	// (GetVertexElementSize, VertexElementToDeclType, IVBAllocTracker) needs updating
	contract_assert( VERTEX_ELEMENT_NUMELEMENTS == 50 );
	switch ( element )
	{
		case VERTEX_ELEMENT_POSITION:		contract_assert( VERTEX_ELEMENT_POSITION		== 0 ); break;
		case VERTEX_ELEMENT_POSITION4D:		contract_assert( VERTEX_ELEMENT_POSITION4D	== 1 ); break;
		case VERTEX_ELEMENT_NORMAL:			contract_assert( VERTEX_ELEMENT_NORMAL		== 2 ); break;
		case VERTEX_ELEMENT_NORMAL4D:		contract_assert( VERTEX_ELEMENT_NORMAL4D		== 3 ); break;
		case VERTEX_ELEMENT_COLOR:			contract_assert( VERTEX_ELEMENT_COLOR		== 4 ); break;
		case VERTEX_ELEMENT_SPECULAR:		contract_assert( VERTEX_ELEMENT_SPECULAR		== 5 ); break;
		case VERTEX_ELEMENT_TANGENT_S:		contract_assert( VERTEX_ELEMENT_TANGENT_S	== 6 ); break;
		case VERTEX_ELEMENT_TANGENT_T:		contract_assert( VERTEX_ELEMENT_TANGENT_T	== 7 ); break;
		case VERTEX_ELEMENT_WRINKLE:		contract_assert( VERTEX_ELEMENT_WRINKLE		== 8 ); break;
		case VERTEX_ELEMENT_BONEINDEX:		contract_assert( VERTEX_ELEMENT_BONEINDEX	== 9 ); break;
		case VERTEX_ELEMENT_BONEWEIGHTS1:	contract_assert( VERTEX_ELEMENT_BONEWEIGHTS1	== 10 ); break;
		case VERTEX_ELEMENT_BONEWEIGHTS2:	contract_assert( VERTEX_ELEMENT_BONEWEIGHTS2	== 11 ); break;
		case VERTEX_ELEMENT_BONEWEIGHTS3:	contract_assert( VERTEX_ELEMENT_BONEWEIGHTS3	== 12 ); break;
		case VERTEX_ELEMENT_BONEWEIGHTS4:	contract_assert( VERTEX_ELEMENT_BONEWEIGHTS4	== 13 ); break;
		case VERTEX_ELEMENT_USERDATA1:		contract_assert( VERTEX_ELEMENT_USERDATA1	== 14 ); break;
		case VERTEX_ELEMENT_USERDATA2:		contract_assert( VERTEX_ELEMENT_USERDATA2	== 15 ); break;
		case VERTEX_ELEMENT_USERDATA3:		contract_assert( VERTEX_ELEMENT_USERDATA3	== 16 ); break;
		case VERTEX_ELEMENT_USERDATA4:		contract_assert( VERTEX_ELEMENT_USERDATA4	== 17 ); break;
		case VERTEX_ELEMENT_TEXCOORD1D_0:	contract_assert( VERTEX_ELEMENT_TEXCOORD1D_0	== 18 ); break;
		case VERTEX_ELEMENT_TEXCOORD1D_1:	contract_assert( VERTEX_ELEMENT_TEXCOORD1D_1	== 19 ); break;
		case VERTEX_ELEMENT_TEXCOORD1D_2:	contract_assert( VERTEX_ELEMENT_TEXCOORD1D_2	== 20 ); break;
		case VERTEX_ELEMENT_TEXCOORD1D_3:	contract_assert( VERTEX_ELEMENT_TEXCOORD1D_3	== 21 ); break;
		case VERTEX_ELEMENT_TEXCOORD1D_4:	contract_assert( VERTEX_ELEMENT_TEXCOORD1D_4	== 22 ); break;
		case VERTEX_ELEMENT_TEXCOORD1D_5:	contract_assert( VERTEX_ELEMENT_TEXCOORD1D_5	== 23 ); break;
		case VERTEX_ELEMENT_TEXCOORD1D_6:	contract_assert( VERTEX_ELEMENT_TEXCOORD1D_6	== 24 ); break;
		case VERTEX_ELEMENT_TEXCOORD1D_7:	contract_assert( VERTEX_ELEMENT_TEXCOORD1D_7	== 25 ); break;
		case VERTEX_ELEMENT_TEXCOORD2D_0:	contract_assert( VERTEX_ELEMENT_TEXCOORD2D_0	== 26 ); break;
		case VERTEX_ELEMENT_TEXCOORD2D_1:	contract_assert( VERTEX_ELEMENT_TEXCOORD2D_1	== 27 ); break;
		case VERTEX_ELEMENT_TEXCOORD2D_2:	contract_assert( VERTEX_ELEMENT_TEXCOORD2D_2	== 28 ); break;
		case VERTEX_ELEMENT_TEXCOORD2D_3:	contract_assert( VERTEX_ELEMENT_TEXCOORD2D_3	== 29 ); break;
		case VERTEX_ELEMENT_TEXCOORD2D_4:	contract_assert( VERTEX_ELEMENT_TEXCOORD2D_4	== 30 ); break;
		case VERTEX_ELEMENT_TEXCOORD2D_5:	contract_assert( VERTEX_ELEMENT_TEXCOORD2D_5	== 31 ); break;
		case VERTEX_ELEMENT_TEXCOORD2D_6:	contract_assert( VERTEX_ELEMENT_TEXCOORD2D_6	== 32 ); break;
		case VERTEX_ELEMENT_TEXCOORD2D_7:	contract_assert( VERTEX_ELEMENT_TEXCOORD2D_7	== 33 ); break;
		case VERTEX_ELEMENT_TEXCOORD3D_0:	contract_assert( VERTEX_ELEMENT_TEXCOORD3D_0	== 34 ); break;
		case VERTEX_ELEMENT_TEXCOORD3D_1:	contract_assert( VERTEX_ELEMENT_TEXCOORD3D_1	== 35 ); break;
		case VERTEX_ELEMENT_TEXCOORD3D_2:	contract_assert( VERTEX_ELEMENT_TEXCOORD3D_2	== 36 ); break;
		case VERTEX_ELEMENT_TEXCOORD3D_3:	contract_assert( VERTEX_ELEMENT_TEXCOORD3D_3	== 37 ); break;
		case VERTEX_ELEMENT_TEXCOORD3D_4:	contract_assert( VERTEX_ELEMENT_TEXCOORD3D_4	== 38 ); break;
		case VERTEX_ELEMENT_TEXCOORD3D_5:	contract_assert( VERTEX_ELEMENT_TEXCOORD3D_5	== 39 ); break;
		case VERTEX_ELEMENT_TEXCOORD3D_6:	contract_assert( VERTEX_ELEMENT_TEXCOORD3D_6	== 40 ); break;
		case VERTEX_ELEMENT_TEXCOORD3D_7:	contract_assert( VERTEX_ELEMENT_TEXCOORD3D_7	== 41 ); break;
		case VERTEX_ELEMENT_TEXCOORD4D_0:	contract_assert( VERTEX_ELEMENT_TEXCOORD4D_0	== 42 ); break;
		case VERTEX_ELEMENT_TEXCOORD4D_1:	contract_assert( VERTEX_ELEMENT_TEXCOORD4D_1	== 43 ); break;
		case VERTEX_ELEMENT_TEXCOORD4D_2:	contract_assert( VERTEX_ELEMENT_TEXCOORD4D_2	== 44 ); break;
		case VERTEX_ELEMENT_TEXCOORD4D_3:	contract_assert( VERTEX_ELEMENT_TEXCOORD4D_3	== 45 ); break;
		case VERTEX_ELEMENT_TEXCOORD4D_4:	contract_assert( VERTEX_ELEMENT_TEXCOORD4D_4	== 46 ); break;
		case VERTEX_ELEMENT_TEXCOORD4D_5:	contract_assert( VERTEX_ELEMENT_TEXCOORD4D_5	== 47 ); break;
		case VERTEX_ELEMENT_TEXCOORD4D_6:	contract_assert( VERTEX_ELEMENT_TEXCOORD4D_6	== 48 ); break;
		case VERTEX_ELEMENT_TEXCOORD4D_7:	contract_assert( VERTEX_ELEMENT_TEXCOORD4D_7	== 49 ); break;
	default:
		contract_assert( 0 ); // Invalid input or VertexElement_t has definitely changed
		break;
	}
}

// We're testing 2 normal compression methods
// One compressed normals+tangents into a SHORT2 each (8 bytes total)
// The other compresses them together, into a single UBYTE4 (4 bytes total)
// FIXME: pick one or the other, compare lighting quality in important cases
// The UBYTE4 scheme is used (the SHORT2 scheme was dropped).

inline int GetVertexElementSize( VertexElement_t element, VertexCompressionType_t compressionType )
{
	Detect_VertexElement_t_Changes( element );

	if ( compressionType == VERTEX_COMPRESSION_ON )
	{
		// Compressed-vertex element sizes
		switch ( element )
		{
			// Normals and tangents (userdata4) are combined into a single UBYTE4 vertex element
			case VERTEX_ELEMENT_NORMAL:
				return ( 4 * sizeof( unsigned char ) );
			case VERTEX_ELEMENT_USERDATA4:
				return ( 0 );
			// Compressed bone weights use a SHORT2 vertex element:
			case VERTEX_ELEMENT_BONEWEIGHTS1:
			case VERTEX_ELEMENT_BONEWEIGHTS2:
				return ( 2 * sizeof( short ) );
			default:
				break;
		}
	}

	// Uncompressed-vertex element sizes
	switch ( element )
	{
		case VERTEX_ELEMENT_POSITION:		return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_POSITION4D:		return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_NORMAL:			return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_NORMAL4D:		return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_COLOR:			return ( 4 * sizeof( unsigned char ) );
		case VERTEX_ELEMENT_SPECULAR:		return ( 4 * sizeof( unsigned char ) );
		case VERTEX_ELEMENT_TANGENT_S:		return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_TANGENT_T:		return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_WRINKLE:		return ( 1 * sizeof( float ) ); // Packed into Position.W
		case VERTEX_ELEMENT_BONEINDEX:		return ( 4 * sizeof( unsigned char ) );
		case VERTEX_ELEMENT_BONEWEIGHTS1:	return ( 1 * sizeof( float ) );
		case VERTEX_ELEMENT_BONEWEIGHTS2:	return ( 2 * sizeof( float ) );
		case VERTEX_ELEMENT_BONEWEIGHTS3:	return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_BONEWEIGHTS4:	return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_USERDATA1:		return ( 1 * sizeof( float ) );
		case VERTEX_ELEMENT_USERDATA2:		return ( 2 * sizeof( float ) );
		case VERTEX_ELEMENT_USERDATA3:		return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_USERDATA4:		return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD1D_0:	return ( 1 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD1D_1:	return ( 1 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD1D_2:	return ( 1 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD1D_3:	return ( 1 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD1D_4:	return ( 1 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD1D_5:	return ( 1 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD1D_6:	return ( 1 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD1D_7:	return ( 1 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD2D_0:	return ( 2 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD2D_1:	return ( 2 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD2D_2:	return ( 2 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD2D_3:	return ( 2 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD2D_4:	return ( 2 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD2D_5:	return ( 2 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD2D_6:	return ( 2 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD2D_7:	return ( 2 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD3D_0:	return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD3D_1:	return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD3D_2:	return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD3D_3:	return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD3D_4:	return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD3D_5:	return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD3D_6:	return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD3D_7:	return ( 3 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD4D_0:	return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD4D_1:	return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD4D_2:	return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD4D_3:	return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD4D_4:	return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD4D_5:	return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD4D_6:	return ( 4 * sizeof( float ) );
		case VERTEX_ELEMENT_TEXCOORD4D_7:	return ( 4 * sizeof( float ) );
		default:
			contract_assert( 0 );
			return 0;
	};
}


//-----------------------------------------------------------------------------
// Shader state flags can be read from the FLAGS materialvar
// Also can be read or written to with the Set/GetMaterialVarFlags() call
// Also make sure you add/remove a string associated with each flag below to CShaderSystem::ShaderStateString in ShaderSystem.cpp
//-----------------------------------------------------------------------------
enum MaterialVarFlags_t
{
	MATERIAL_VAR_DEBUG					  = (1 << 0),
	MATERIAL_VAR_NO_DEBUG_OVERRIDE		  = (1 << 1),
	MATERIAL_VAR_NO_DRAW				  = (1 << 2),
	MATERIAL_VAR_USE_IN_FILLRATE_MODE	  = (1 << 3),

	MATERIAL_VAR_VERTEXCOLOR			  = (1 << 4),
	MATERIAL_VAR_VERTEXALPHA			  = (1 << 5),
	MATERIAL_VAR_SELFILLUM				  = (1 << 6),
	MATERIAL_VAR_ADDITIVE				  = (1 << 7),
	MATERIAL_VAR_ALPHATEST				  = (1 << 8),
	MATERIAL_VAR_PSEUDO_TRANSLUCENT		  = (1 << 9), // used to mark water materials for rendering after opaques but before translucents (with alpha blending but also with depth writes)
	MATERIAL_VAR_ZNEARER				  = (1 << 10),
	MATERIAL_VAR_MODEL					  = (1 << 11),
	MATERIAL_VAR_FLAT					  = (1 << 12),
	MATERIAL_VAR_NOCULL					  = (1 << 13),
	MATERIAL_VAR_NOFOG					  = (1 << 14),
	MATERIAL_VAR_IGNOREZ				  = (1 << 15),
	MATERIAL_VAR_DECAL					  = (1 << 16),
	MATERIAL_VAR_ENVMAPSPHERE			  = (1 << 17), // OBSOLETE
	MATERIAL_VAR_AOPREPASS				  = (1 << 18),
	MATERIAL_VAR_ENVMAPCAMERASPACE	      = (1 << 19), // OBSOLETE
	MATERIAL_VAR_BASEALPHAENVMAPMASK	  = (1 << 20),
	MATERIAL_VAR_TRANSLUCENT              = (1 << 21),
	MATERIAL_VAR_NORMALMAPALPHAENVMAPMASK = (1 << 22),
	MATERIAL_VAR_NEEDS_SOFTWARE_SKINNING  = (1 << 23), // OBSOLETE
	MATERIAL_VAR_OPAQUETEXTURE			  = (1 << 24),
	MATERIAL_VAR_MULTIPLY				  = (1 << 25),
	MATERIAL_VAR_SUPPRESS_DECALS		  = (1 << 26),
	MATERIAL_VAR_HALFLAMBERT			  = (1 << 27),
	MATERIAL_VAR_WIREFRAME                = (1 << 28),
	MATERIAL_VAR_ALLOWALPHATOCOVERAGE     = (1 << 29),
	MATERIAL_VAR_ALPHA_MODIFIED_BY_PROXY  = (1 << 30),
	MATERIAL_VAR_VERTEXFOG				  = (1 << 31),

	// NOTE: Only add flags here that either should be read from
	// .vmts or can be set directly from client code. Other, internal
	// flags should to into the flag enum in IMaterial.h
};


//-----------------------------------------------------------------------------
// Internal flags not accessible from outside the material system. Stored in Flags2
//-----------------------------------------------------------------------------
enum MaterialVarFlags2_t
{
	// NOTE: These are for $flags2!!!!!
//	UNUSED											= (1 << 0),

	MATERIAL_VAR2_LIGHTING_UNLIT					= 0,
	MATERIAL_VAR2_LIGHTING_VERTEX_LIT				= (1 << 1),
	MATERIAL_VAR2_LIGHTING_LIGHTMAP					= (1 << 2),
	MATERIAL_VAR2_LIGHTING_BUMPED_LIGHTMAP			= (1 << 3),
	MATERIAL_VAR2_LIGHTING_MASK						= 
		( MATERIAL_VAR2_LIGHTING_VERTEX_LIT | 
		  MATERIAL_VAR2_LIGHTING_LIGHTMAP | 
		  MATERIAL_VAR2_LIGHTING_BUMPED_LIGHTMAP ),

	// FIXME: Should this be a part of the above lighting enums?
	MATERIAL_VAR2_DIFFUSE_BUMPMAPPED_MODEL					= (1 << 4),
	MATERIAL_VAR2_USES_ENV_CUBEMAP							= (1 << 5),
	MATERIAL_VAR2_NEEDS_TANGENT_SPACES						= (1 << 6),
	MATERIAL_VAR2_NEEDS_SOFTWARE_LIGHTING					= (1 << 7),
	// GR - HDR path puts lightmap alpha in separate texture...
	MATERIAL_VAR2_BLEND_WITH_LIGHTMAP_ALPHA					= (1 << 8),
	MATERIAL_VAR2_USE_FLASHLIGHT							= (1 << 10),
	MATERIAL_VAR2_USE_PAINT									= (1 << 11),
	MATERIAL_VAR2_NEEDS_FIXED_FUNCTION_FLASHLIGHT			= (1 << 12),
	MATERIAL_VAR2_USE_EDITOR								= (1 << 13),
	MATERIAL_VAR2_NEEDS_POWER_OF_TWO_FRAME_BUFFER_TEXTURE	= (1 << 14),
	MATERIAL_VAR2_NEEDS_FULL_FRAME_BUFFER_TEXTURE			= (1 << 15),
	MATERIAL_VAR2_IS_SPRITECARD								= (1 << 16),
	MATERIAL_VAR2_USES_VERTEXID								= (1 << 17),
	MATERIAL_VAR2_SUPPORTS_HW_SKINNING						= (1 << 18),
	MATERIAL_VAR2_SUPPORTS_FLASHLIGHT						= (1 << 19),
	MATERIAL_VAR2_USE_GBUFFER0                              = (1 << 20),
	MATERIAL_VAR2_USE_GBUFFER1                              = (1 << 21),
	MATERIAL_VAR2_SELFILLUMMASK								= (1 << 22),
	MATERIAL_VAR2_SUPPORTS_TESSELLATION						= (1 << 23)
};


//-----------------------------------------------------------------------------
// Preview image return values
//-----------------------------------------------------------------------------
enum PreviewImageRetVal_t
{
	MATERIAL_PREVIEW_IMAGE_BAD = 0,
	MATERIAL_PREVIEW_IMAGE_OK,
	MATERIAL_NO_PREVIEW_IMAGE,
};


//-----------------------------------------------------------------------------
// material interface
//-----------------------------------------------------------------------------
struct RenderPassList_t;
class IShader;
class IFileList;
class CBasePerMaterialContextData;
typedef short StateSnapshot_t;

struct ShaderRenderState_t
{
	// These are the same, regardless of whether alpha or color mod is used
	int				m_Flags;	// Can't shrink this to a short
	VertexFormat_t	m_VertexFormat;
	VertexFormat_t	m_VertexUsage;

	// List of all snapshots
	RenderPassList_t *m_pSnapshots;
};

class IMaterial : public ks::pooled< IMaterial >
{
public:
	// Get the name of the material.  This is a full path to 
	// the vmt file starting from "hl2/materials" (or equivalent) without
	// a file extension.
	const char *	GetName() const;
	const char *	GetTextureGroupName() const;

	// Get the preferred size/bitDepth of a preview image of a material.
	// This is the sort of image that you would use for a thumbnail view
	// of a material, or in WorldCraft until it uses materials to render.
	// separate this for the tools maybe
	PreviewImageRetVal_t GetPreviewImageProperties( int *width, int *height, 
				 			ImageFormat *imageFormat, bool* isTranslucent ) const;
	
	// Get a preview image at the specified width/height and bitDepth.
	// Will do resampling if necessary.(not yet!!! :) )
	// Will do color format conversion. (works now.)
	PreviewImageRetVal_t GetPreviewImage( unsigned char *data, 
												 int width, int height,
												 ImageFormat imageFormat ) const;
	// 
	int				GetMappingWidth( );
	int				GetMappingHeight( );

	int				GetNumAnimationFrames( );

	// For material subrects (material pages).  Offset(u,v) and scale(u,v) are normalized to texture.
	bool			InMaterialPage( void );
	void			GetMaterialOffset( float *pOffset );
	void			GetMaterialScale( float *pScale );
	IMaterial		*GetMaterialPage( void );

	// find a vmt variable.
	// This is how game code affects how a material is rendered.
	// The game code must know about the params that are used by
	// the shader for the material that it is trying to affect.
	IMaterialVar *	FindVar( const char *varName, bool *found, bool complain = true );

	// The user never allocates or deallocates materials.  Reference counting is
	// used instead.  Garbage collection is done upon a call to 
	// IMaterialSystem::UncacheUnusedMaterials.
	void			IncrementReferenceCount( void );
	void			DecrementReferenceCount( void );

	inline void AddRef() { IncrementReferenceCount(); }
	inline void Release() { DecrementReferenceCount(); }

	// Each material is assigned a number that groups it with like materials
	// for sorting in the application.
	int 			GetEnumerationID( void ) const;

	void			GetLowResColorSample( float s, float t, float *color ) const;

	// This computes the state snapshots for this material
	void			RecomputeStateSnapshots();

	// Are we translucent?
	bool			IsTranslucent();

	// Are we alphatested?
	bool			IsAlphaTested();

	// Are we vertex lit?
	bool			IsVertexLit();

	// Gets the vertex format
	VertexFormat_t	GetVertexFormat() const;

	// returns true if this material uses a material proxy
	bool			HasProxy( void ) const;

	bool			UsesEnvCubemap( void );

	bool			NeedsTangentSpace( void );

	bool			NeedsPowerOfTwoFrameBufferTexture( bool bCheckSpecificToThisFrame = true );
	bool			NeedsFullFrameBufferTexture( bool bCheckSpecificToThisFrame = true );
	
	// returns true if the shader doesn't do skinning itself and requires
	// the data that is sent to it to be preskinned.
	bool			NeedsSoftwareSkinning( void );
	
	// Apply constant color or alpha modulation
	void			AlphaModulate( float alpha );
	void			ColorModulate( float r, float g, float b );

	// Material Var flags...
	void			SetMaterialVarFlag( MaterialVarFlags_t flag, bool on );
	bool			GetMaterialVarFlag( MaterialVarFlags_t flag ) const;

	// Gets material reflectivity
	void			GetReflectivity( Vector& reflect );

	// Gets material property flags
	bool			GetPropertyFlag( MaterialPropertyTypes_t type );

	// Is the material visible from both sides?
	bool			IsTwoSided();

	// Sets the shader associated with the material
	void			SetShader( const char *pShaderName );

	// Can't be const because the material might have to precache itself.
	int				GetNumPasses( void ); 

	// Can't be const because the material might have to precache itself.
	int				GetTextureMemoryBytes( void ); 

	// Meant to be used with materials created using CreateMaterial
	// It updates the materials to reflect the current values stored in the material vars
	void			Refresh();

	// GR - returns true is material uses lightmap alpha for blending
	bool			NeedsLightmapBlendAlpha( void );

	// returns true if the shader doesn't do lighting itself and requires
	// the data that is sent to it to be prelighted
	bool			NeedsSoftwareLighting( void );

	// Gets at the shader parameters
	int				ShaderParamCount() const;
	IMaterialVar	**GetShaderParams( void );

	// Returns true if this is the error material you get back from IMaterialSystem::FindMaterial if
	// the material can't be found.
	bool			IsErrorMaterial() const;

	// Gets the current alpha modulation
	float			GetAlphaModulation();
	void			GetColorModulation( float *r, float *g, float *b );

	// Is this translucent given a particular alpha modulation?
	bool			IsTranslucentUnderModulation( float fAlphaModulation = 1.0f ) const;
	
	// fast find that stores the index of the found var in the string table in local cache
	IMaterialVar *	FindVarFast( char const *pVarName, unsigned int *pToken );

	// Sets new VMT shader parameters for the material
	void			SetShaderAndParams( KeyValues *pKeyValues );
	const char *	GetShaderName() const;

	void			DeleteIfUnreferenced();

	bool			IsSpriteCard();

	void			CallBindProxy( void *proxyData, ICallQueue *pCallQueue );

	void			RefreshPreservingMaterialVars();

	bool			WasReloadedFromWhitelist();

	// when enabled, 0 will be a pure exclude, otherwise the desired maxmip
	bool			SetTempExcluded( bool bSet, int nExcludedDimensionLimit = 0 );

	int				GetReferenceCount() const;

	// ---- materialsystem-internal interface -------------------------------------------------
	// A material is either a shader material or, with the "Subrect" shader, a view onto a
	// rectangle of a material page that renders with the page's shader and state.
	IMaterial( char const *pMaterialName, const char *pTextureGroupName, KeyValues *pVMTKeyValues );
	IMaterial( const char *pMaterialName, const char *pTextureGroupName, KeyValues *pVMTKeyValues, KeyValues *pPatchKeyValues, bool bAssumeCreateFromFile );
	~IMaterial();
	IMaterial( const IMaterial & ) = delete;
	IMaterial &operator=( const IMaterial & ) = delete;

	static IMaterial *CreateMaterial( char const *pMaterialName, const char *pTextureGroupName, KeyValues *pKeyValues = nullptr );
	static void DestroyMaterial( IMaterial *pMaterial );
	static IMaterial *CreateMaterialSubRect( char const *pMaterialName, const char *pTextureGroupName,
		KeyValues *pKeyValues = nullptr, KeyValues *pPatchKeyValues = nullptr, bool bAssumeCreateFromFile = false );
	static void DestroyMaterialSubRect( IMaterial *pMaterial );

	bool IsSubRect() const { return m_bSubRect; }

	// The material's own versions of the calls that game code makes queue-friendly
	void DecrementReferenceCountImmediate();
	void DeleteIfUnreferencedImmediate();
	void RecomputeStateSnapshotsImmediate();
	void SetMaterialVarFlagImmediate( MaterialVarFlags_t flag, bool on );
	void AlphaModulateImmediate( float alpha );
	void ColorModulateImmediate( float r, float g, float b );
	float GetAlphaModulationImmediate();
	void GetColorModulationImmediate( float *r, float *g, float *b );
	bool IsTranslucentImmediate();

	IMaterialVar** GetVars();
	bool IsPrecached_Inline( ) const;
	bool IsPrecached( ) const;
	bool IsPrecachedVars_Inline( ) const;
	bool IsPrecachedVars( ) const;
	CBasePerMaterialContextData ** GetContextData( int modulationFlags );
	bool PrecacheVars_Inline( KeyValues *pKeyValues = nullptr, KeyValues *pPatchKeyValues = nullptr, std::vector< FileNameHandle_t > *pIncludes = nullptr );
	void Precache_Inline();
	void Precache();
	bool PrecacheVars( KeyValues *pKeyValues = nullptr, KeyValues *pPatchKeyValues = nullptr, std::vector< FileNameHandle_t > *pIncludes = nullptr );
	void ReportVarChanged( IMaterialVar *pVar );
	uint32 GetChangeID() const;
	uint32 GetChangeTimestamp() const;
	void ClearContextData( void );
	ShaderRenderState_t * GetRenderState();
	void PrecacheMappingDimensions( );
	VertexFormat_t GetVertexUsage() const;
	bool PerformDebugTrace() const;
	bool IsSuppressed() const;
	void ToggleSuppression();
	void ToggleDebugTrace();
	bool NoDebugOverride() const;
	bool UseFog( void ) const;
	bool IsUsingDiffuseBumpedLighting() const;
	bool IsUsingLightmap() const;
	bool IsManuallyCreated() const;
	void DecideShouldReloadFromWhitelist( IFileList *pFilesToReload );
	void ReloadFromWhitelistIfMarked();
	void Uncache( bool bPreserveVars = false );
	void ReloadTextures( void );
	void SetEnumerationID( int id );
	bool IsTranslucentInternal( float fAlphaModulation ) const;
	StateSnapshot_t GetSnapshotId( int modulation, int renderPass );
	unsigned char* GetInstanceCommandBuffer( int modulation );
	void DrawMesh( VertexCompressionType_t vertexCompression, bool bIsAlphaModulating, bool bRenderingPreTessPatchMesh );
	IShader * GetShader() const;
	void AddMaterialVar( IMaterialVar *pMaterialVar );
	void FindRepresentativeTexture( void );
	void SetMinLightmapPageID( int pageID );
	void SetMaxLightmapPageID( int pageID );
	int GetMinLightmapPageID( ) const;
	int GetMaxLightmapPageID( ) const;
	void SetNeedsWhiteLightmap( bool val );
	bool GetNeedsWhiteLightmap( ) const;
	void MarkAsPreloaded( bool bSet );
	bool IsPreloaded() const;
	void ArtificialAddRef( void );
	void ArtificialRelease( void );
	bool NeedsFixedFunctionFlashlight() const;
	bool IsUsingVertexID( ) const;
	void CompactMaterialVars();
	bool HasQueueFriendlyProxies() const;

private:

	RenderPassList_t * CreateRenderPassList();
	void DestroyRenderPassList( RenderPassList_t *pPassList );
	IMaterialVar* GetDummyVariable();
	void CleanUpShaderParams();
	void InitializeMaterialProxy( KeyValues* pFallbackKeyValues );
	void CleanUpMaterialProxy();
	int FindMaterialVarFlag( char const* pFlagName ) const;
	void PrintMaterialFlags( int flags, int flagsDefined );
	bool ParseMaterialFlag( KeyValues* pParseValue, IMaterialVar* pFlagVar,
		IMaterialVar* pFlagDefinedVar, bool parsingOverrides, int& flagMask, int& overrideMask );
	bool ShouldSkipVar( KeyValues *pMaterialVar, bool * pWasConditional );
	int ParseMaterialVars( IShader* pShader, KeyValues& keyValues, 
		KeyValues* pOverride, bool modelDefault, IMaterialVar** ppVars );
	KeyValues* InitializeShader( KeyValues &keyValues, KeyValues &patchKeyValues );
	bool InitializeStateSnapshots();
	void CleanUpStateSnapshots();
	void SetupErrorShader();
	bool IsValidRenderState() const;
	int GetMaterialVarFlags() const;
	void SetMaterialVarFlags( int flags, bool on );
	int GetMaterialVarFlags2() const;
	void SetMaterialVarFlags2( int flags, bool on );
	bool UsesUNCFileName() const;
	bool PrecacheVars_Internal( KeyValues *pKeyValues, KeyValues *pPatchKeyValues, std::vector< FileNameHandle_t > *pIncludes );
	void Precache_Internal();
	char const* GetPreviewImageName( );
	char const* GetPreviewImageFileName( void ) const;
	IMaterialVar* GetShaderParam( int id );
	void ParseMaterialVars( KeyValues &keyValues );
	void SetupMaterialVars( void );
	IMaterialVar		* GetDummyMaterialVar();

	static ks::fixed_pool s_Allocator;
	friend class ks::pooled< IMaterial >;

	const bool m_bSubRect = false;

	// Modulation as it will be once the queued calls have run
	float m_flPendingAlphaModulation = 1.0f;
	Vector m_vecPendingColorModulation{ 1.0f, 1.0f, 1.0f };
	void SyncPendingModulation();

	// shader material
	enum
	{
		MATERIAL_NEEDS_WHITE_LIGHTMAP = 0x1,
		MATERIAL_IS_PRECACHED = 0x2,
		MATERIAL_VARS_IS_PRECACHED = 0x4,
		MATERIAL_VALID_RENDERSTATE = 0x8,
		MATERIAL_IS_MANUALLY_CREATED = 0x10,
		MATERIAL_USES_UNC_FILENAME = 0x20,
		MATERIAL_IS_PRELOADED = 0x40,
		MATERIAL_ARTIFICIAL_REFCOUNT = 0x80,
	};

	int					m_iEnumerationID;
	
	int					m_minLightmapPageID;
	int					m_maxLightmapPageID;

	unsigned short		m_MappingWidth;
	unsigned short		m_MappingHeight;
	
	IShader				*m_pShader;

	std::string_view	m_Name;					// both in ks::global_symbols()
	// Any textures created for this material go under this texture group.
	std::string_view	m_TextureGroupName;

	std::atomic<int>		m_RefCount;
	unsigned short		m_Flags;

	unsigned char		m_VarCount;
	unsigned char		m_ProxyCount;

	IMaterialVar**		m_pShaderParams;
	IMaterialProxy**	m_ppProxies;
	ShaderRenderState_t m_ShaderRenderState;

	// This remembers filenames of VMTs that we included so we can sv_pure/flush ourselves if any of them need to be reloaded.
	std::vector< FileNameHandle_t > m_VMTIncludes;
	bool m_bShouldReloadFromWhitelist;	// Tells us if the material decided it should be reloaded due to sv_pure whitelist changes.

	ITexture	*m_representativeTexture;
	Vector				m_Reflectivity;
	uint32				m_ChangeID;

	// Used only by procedural materials; it essentially is an in-memory .VMT file
	KeyValues			*m_pVMTKeyValues;

#ifdef _DEBUG
	// Makes it easier to see what's going on
	char				*m_pDebugName;
#endif

	// material page rectangle
	enum
	{
		MATERIALSUBRECT_IS_PRECACHED = 0x1,
		MATERIALSUBRECT_VARS_IS_PRECACHED = 0x2,
		MATERIALSUBRECT_IS_MANUALLY_CREATED = 0x4,	
		MATERIALSUBRECT_USES_UNC_FILENAME = 0x20,
		MATERIALSUBRECT_IS_PRELOADED = 0x40,
		MATERIALSUBRECT_ARTIFICIAL_REFCOUNT = 0x80,
	};


	IMaterial			*m_pMaterialPage;
	IMaterial			*m_pModelMaterialPage;

	int							m_iEnumID;

	std::string_view			m_symName;					// both in ks::global_symbols()
	std::string_view			m_symTextureGroupName;

	Vector2D					m_vecOffset;
	Vector2D					m_vecScale;
	Vector2D					m_vecSize;

	short						m_nRefCount;

	unsigned int				m_fLocal;					// Local flags - precached etc...

	std::vector< IMaterialVar* >	m_aMaterialVars;

	// Used only by procedural materials; it essentially is an in-memory .VMT file
	KeyValues					*m_pSubRectVMTKeyValues;

#ifdef _DEBUG
	// Makes it easier to see what's going on
	char*						m_pSubRectDebugName;
#endif
};


inline bool IsErrorMaterial( IMaterial *pMat )
{
	return !pMat || pMat->IsErrorMaterial();
}


//
// Vertex stream specifications
//

struct VertexStreamSpec_t
{
	enum StreamSpec_t
	{
		STREAM_DEFAULT,		// stream 0: with position, normal, etc.
		STREAM_SPECULAR1,	// stream 1: following specular vhv lighting
		STREAM_FLEXDELTA,	// stream 2: flex deltas
		STREAM_MORPH,		// stream 3: morph
		STREAM_UNIQUE_A,	// unique stream 4
		STREAM_UNIQUE_B,	// unique stream 5
		STREAM_UNIQUE_C,	// unique stream 6
		STREAM_UNIQUE_D,	// unique stream 7
		STREAM_SUBDQUADS,	// stream 8: quad buffer for subd's
	};

	enum
	{
		MAX_UNIQUE_STREAMS = 4
	};

	VertexFormat_t iVertexDataElement;
	StreamSpec_t iStreamSpec;
};

inline VertexStreamSpec_t * FindVertexStreamSpec( VertexFormat_t iElement, VertexStreamSpec_t *arrVertexStreamSpec )
{
	for ( ; arrVertexStreamSpec &&
		    arrVertexStreamSpec->iVertexDataElement != VERTEX_FORMAT_UNKNOWN ;
		    ++ arrVertexStreamSpec )
	{
		if ( arrVertexStreamSpec->iVertexDataElement == iElement )
			return arrVertexStreamSpec;
	}
	return nullptr;
}
