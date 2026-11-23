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
#include "isaverestore.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "dt_utlvector_common.h"
#include "reflect_sendtable.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "bone_setup.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "props_shared.h"
#include "bone_accessor.h"

module ks.server:reflect_fields;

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
import ks.tier1.registry;
import :entity_core;
import :entity_handle;
import :entity_io;
import :shared_defs;

using namespace ::ks::reflect;

// declarations / purview macros repeated from their home partition

// Each datamap_t is broken down into two flattened arrays of fields, 
//  one for PC_NETWORKED_DATA and one for PC_NON_NETWORKED_ONLY (optimized_datamap_t::datamapinfo_t::flattenedoffsets_t)
// Each flattened array is sorted by offset for better cache performance
// Finally, contiguous "runs" off offsets are precomputed (optimized_datamap_t::datamapinfo_t::datacopyruns_t) for fast copy operations

// A data run is a set of DEFINE_PRED_FIELD fields in a c++ object which are contiguous and can be processing
//  using a single memcpy operation
struct datarun_t
{
	datarun_t() : m_nStartFlatField( 0 ), m_nEndFlatField( 0 ), m_nLength( 0 )
	{
		for ( int i = 0 ; i < TD_OFFSET_COUNT; ++i )
		{
			m_nStartOffset[ i ] = 0;
		}
	}

	// Indices of start/end fields in the flattened typedescription_t list
	int m_nStartFlatField;
	int m_nEndFlatField;

	// Offsets for run in the packed/unpacked data (I think the run starts need to be properly aligned)
	int m_nStartOffset[ TD_OFFSET_COUNT ];
	int m_nLength;
};

struct datacopyruns_t 
{
public:
	std::vector< datarun_t > m_vecRuns;
};

struct flattenedoffsets_t
{
	std::vector< typedescription_t >	m_Flattened;
	int								m_nPackedSize; // Contiguous memory to pack all of these together for TD_OFFSET_PACKED
	int								m_nPackedStartOffset;
};

struct datamapinfo_t
{
	// Flattened list, with FIELD_EMBEDDED, FTYPEDESC_PRIVATE, 
	//  and FTYPEDESC_OVERRIDE (overridden) fields removed
	flattenedoffsets_t	m_Flat;
	datacopyruns_t		m_CopyRuns;
};

struct optimized_datamap_t
{
	// Optimized info for PC_NON_NETWORKED and PC_NETWORKED data
	datamapinfo_t	m_Info[ PC_COPYTYPE_COUNT ];
};

inline optimized_datamap_t *OptimizedDataMap( const datamap_t *pMap )
{
	return static_cast<optimized_datamap_t *>( pMap->m_pOptimizedDataMap );
}

class CPredictionCopy
{
public:
	typedef enum
	{
		DIFFERS = 0,
		IDENTICAL,
		WITHINTOLERANCE,
	} difftype_t;

	typedef enum
	{
		TRANSFERDATA_COPYONLY = 0,  // Data copying only (uses runs)
		TRANSFERDATA_ERRORCHECK_NOSPEW, // Checks for errors, returns after first error found
		TRANSFERDATA_ERRORCHECK_SPEW,   // checks for errors, reports all errors to console
		TRANSFERDATA_ERRORCHECK_DESCRIBE, // used by hud_pdump, dumps values, etc, for all fields
	} optype_t;

	CPredictionCopy( int type, byte *dest, bool dest_packed, const byte *src, bool src_packed,
		optype_t opType, FN_FIELD_COMPARE func = nullptr );
	
	int		TransferData( const char *operation, int entindex, datamap_t *dmap );

	static bool PrepareDataMap( datamap_t *dmap );
	static const typedescription_t *FindFlatFieldByName( const char *fieldname, const datamap_t *dmap );
private:

	// Operations:
	void	TransferDataCopyOnly( const datamap_t *dmap );
	void	TransferDataErrorCheckNoSpew( char const *pchOperation, const datamap_t *dmap );
	void	TransferDataErrorCheckSpew( char const *pchOperation, const datamap_t *dmap );
	void	TransferDataDescribe( char const *pchOperation, const datamap_t *dmap );

	// Report function
	void	ReportFieldsDiffer( const datamap_t *pCurrentMap, const typedescription_t *pField, const char *fmt, ... );
	void	OutputFieldDescription( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t dt, const char *fmt, ... );
	
	// Helper for TransferDataCopyOnly
	void	CopyFlatFieldsUsingRuns( const datamap_t *pCurrentMap, int nPredictionCopyType );
	void	CopyFlatFields( const datamap_t *pCurrentMap, int nPredictionCopyType );
	template< class T >
	[[gnu::always_inline]] inline void CopyField( difftype_t difftype, T *outvalue, const T *invalue, int count );

	// Helper for TransferDataErrorCheckNoSpew
	void	ErrorCheckFlatFields_NoSpew( const datamap_t *pCurrentMap, int nPredictionCopyType );
	template< class T >
	[[gnu::always_inline]] inline void ProcessField_Compare_NoSpew( const datamap_t *pCurrentMap, const typedescription_t *pField, const T *pOutputData, const T *pInputData, int fieldSize );

	// Helper for TransferDataErrorCheckSpew
	void	ErrorCheckFlatFields_Spew( const datamap_t *pCurrentMap, int nPredictionCopyType );
	template< class T >
	[[gnu::always_inline]] inline void ProcessField_Compare_Spew( const datamap_t *pCurrentMap, const typedescription_t *pField, const T *pOutputData, const T *pInputData, int fieldSize );

	// Helper for TransferDataDescribe
	void	DescribeFields( const std::vector< const datamap_t * > &vecGroups, const datamap_t *pCurrentMap, int nPredictionCopyType );
	// Main entry point
	template< class T >
	[[gnu::always_inline]] inline void ProcessField_Describe( const datamap_t *pCurrentMap, const typedescription_t *pField, const T *pOutputData, const T *pInputData, int fieldSize );

	// Helpers for entity field watcher
	void	DetermineWatchField( const char *operation, int entindex, const datamap_t *dmap );
	void	WatchMsg( const typedescription_t *pField, const char *fmt, ... );
	void	DumpWatchField( const typedescription_t *pField, const byte *outvalue, int count );
	template< class T >
	[[gnu::always_inline]] inline void WatchField( const typedescription_t *pField, const T *outvalue, int count );

	// Helper for ErrorCheck ops
	template< class T >
	[[gnu::always_inline]] inline difftype_t CompareField( const typedescription_t *pField, const T *outvalue, const T *invalue, int count );
	// Used by TRANSFERDATA_ERRORCHECK_SPEW and by TRANSFERDATA_ERRORCHECK_DESCRIBE
	template< class T >
	[[gnu::always_inline]] inline void DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const T *outvalue, const T *invalue, int count );

private:

	optype_t		m_OpType;
	int				m_nType;
	byte			*m_pDest;
	const byte		*m_pSrc;
	int				m_nDestOffsetIndex;
	int				m_nSrcOffsetIndex;
	int				m_nErrorCount;
	int				m_nEntIndex;

	FN_FIELD_COMPARE	m_FieldCompareFunc;

	const typedescription_t	 *m_pWatchField;
	char const			*m_pOperation;

};

typedef void (*FN_FIELD_DESCRIPTION)( const char *classname, const char *fieldname, const char *fieldtype,
	bool networked, const char *value );

// 
// Compare methods
// 
// Specializations
template<> [[gnu::always_inline]] inline CPredictionCopy::difftype_t CPredictionCopy::CompareField( const typedescription_t *pField, const float *outvalue, const float *invalue, int count );

template<> [[gnu::always_inline]] inline CPredictionCopy::difftype_t CPredictionCopy::CompareField( const typedescription_t *pField, const Vector *outvalue, const Vector *invalue, int count );

template<> [[gnu::always_inline]] inline CPredictionCopy::difftype_t CPredictionCopy::CompareField( const typedescription_t *pField, const Quaternion *outvalue, const Quaternion *invalue, int count );

template<> [[gnu::always_inline]] inline CPredictionCopy::difftype_t CPredictionCopy::CompareField( const typedescription_t *pField, const char *outvalue, const char *invalue, int count );

template<> [[gnu::always_inline]] inline CPredictionCopy::difftype_t CPredictionCopy::CompareField( const typedescription_t *pField, const EHANDLE *outvalue, const EHANDLE *invalue, int count );

template<> [[gnu::always_inline]] inline CPredictionCopy::difftype_t CPredictionCopy::CompareField( const typedescription_t *pField, const color32 *outvalue, const color32 *invalue, int count );

//
// Describe Methods
//

// Specializations
template<> [[gnu::always_inline]] inline void CPredictionCopy::DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const short *outvalue, const short *invalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const int *outvalue, const int *invalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const bool *outvalue, const bool *invalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const float *outvalue, const float *invalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const char *outvalue, const char *invalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const Vector* outValue, const Vector *inValue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const Quaternion* outValue, const Quaternion *inValue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const EHANDLE *outvalue, const EHANDLE *invalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const color32 *outvalue, const color32 *invalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::DescribeField( const datamap_t *pCurrentMap, const typedescription_t *pField, difftype_t difftype, const uint8 *outvalue, const uint8 *invalue, int count );

//
// Watch Methods
//
// Specializations
template<> [[gnu::always_inline]] inline void CPredictionCopy::WatchField( const typedescription_t *pField, const short *outvalue,int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::WatchField( const typedescription_t *pField, const int *outvalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::WatchField( const typedescription_t *pField, const bool *outvalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::WatchField( const typedescription_t *pField, const float *outvalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::WatchField( const typedescription_t *pField, const Vector *outvalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::WatchField( const typedescription_t *pField, const Quaternion *outvalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::WatchField( const typedescription_t *pField, const EHANDLE *outvalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::WatchField( const typedescription_t *pField, const char *outvalue, int count );

template<> [[gnu::always_inline]] inline void CPredictionCopy::WatchField( const typedescription_t *pField, const color32 *outvalue, int count );

//
// Copy Methods
//
// specializations
template<> [[gnu::always_inline]] inline void CPredictionCopy::CopyField( difftype_t difftype, char *outvalue, const char *invalue, int count );

template< class T >
[[gnu::always_inline]] inline void CPredictionCopy::ProcessField_Compare_NoSpew( const datamap_t *pCurrentMap, const typedescription_t *pField, const T *pOutputData, const T *pInputData, int fieldSize )
{
	difftype_t difftype = CompareField( pField, pOutputData, pInputData, fieldSize );
	if ( difftype == DIFFERS )
	{
		++m_nErrorCount;
	}
}

template< class T >
[[gnu::always_inline]] inline void CPredictionCopy::ProcessField_Compare_Spew( const datamap_t *pCurrentMap, const typedescription_t *pField, const T *pOutputData, const T *pInputData, int fieldSize )
{
	difftype_t difftype = CompareField( pField, pOutputData, pInputData, fieldSize );
	DescribeField( pCurrentMap, pField, difftype, pOutputData, pInputData, fieldSize );
}

template< class T >
[[gnu::always_inline]] inline void CPredictionCopy::ProcessField_Describe( const datamap_t *pCurrentMap, const typedescription_t *pField, const T *pOutputData, const T *pInputData, int fieldSize )
{
	difftype_t difftype = CompareField( pField, pOutputData, pInputData, fieldSize );
	DescribeField( pCurrentMap, pField, difftype, pOutputData, pInputData, fieldSize );
}


// Emits datamap entries for annotated members. Unlike SendProp there is no factory to call --
// the DEFINE_* macros are aggregate initialisers -- so the emitter builds typedescription_t
// directly and byte-identity is a straight field comparison.
//
// One Key annotation covers both kinds, because which kind it is *is* derivable: a member
// whose type derives from CBaseEntityOutput is an output (DEFINE_OUTPUT), anything else is a
// keyfield (DEFINE_KEYFIELD). The map name is the only thing that cannot be derived.

extern ISaveRestoreOps *eventFuncs;	// the save/restore ops of entity outputs (server)




namespace ksr::pred
{
// An embedded entry: the member's type has a prediction map of its own, which is what
// DEFINE_PRED_TYPEDESCRIPTION names. The flags are the macro's own, and it sets no size.
consteval bool is_embedded_map( std::meta::info m )
{
	return tag_of( m ) == FIELD_EMBEDDED
	       && has_static_member( unwrap( std::meta::type_of( m ) ), "m_PredMap" );
}

template <std::meta::info M, std::size_t Base = 0>
consteval FieldDesc desc_of()
{
	const std::meta::info t = std::meta::type_of( M );
	const Pred p = get<Pred>( M );

	FieldDesc d;
	d.type      = tag_of( M );
	d.name      = intern( std::meta::identifier_of( M ) );
	d.external  = nullptr;
	d.offset    = static_cast<int>( Base + byte_offset_of( M ) );
	d.bytes     = static_cast<int>( ks::reflect::wire_size_of( t ) );
	d.flags     = static_cast<short>( p.flags );
	d.tolerance = p.tolerance;
	if ( is_array_member( t ) ) d.count = static_cast<int>( array_extent_of( t ) );
	if ( is_embedded_map( M ) )
	{
		d.flags = FTYPEDESC_SAVE | FTYPEDESC_KEY;
		d.bytes = 0;
	}
	return d;
}

// One entry for a member named by a class-level PredFrom<>, whose offset is relative to the
// predicting class rather than the declaring one.
consteval FieldDesc desc_from( std::meta::info m, Pred p, int offset )
{
	const std::meta::info t = std::meta::type_of( m );

	FieldDesc d;
	d.type      = tag_of( m );
	d.name      = intern( std::meta::identifier_of( m ) );
	d.offset    = offset;
	d.bytes     = static_cast<int>( ks::reflect::wire_size_of( t ) );
	d.flags     = static_cast<short>( p.flags );
	d.tolerance = p.tolerance;
	if ( is_array_member( t ) ) d.count = static_cast<int>( array_extent_of( t ) );
	return d;
}

template <class C>
std::vector<typedescription_t> &fields()
{
	static std::vector<typedescription_t> out = []
	{
		std::vector<typedescription_t> v;
		template for ( constexpr auto m : members<Pred, C> )
		{
			if constexpr ( is_embedded_map( m ) )
			{
				FieldDesc d = desc_of<m, flattened_offset( ^^C, m )>();
				d.td = &[: static_member_of( unwrap( std::meta::type_of( m ) ), "m_PredMap" ) :];
				v.push_back( MakeField( d ) );
			}
			else
			{
				v.push_back( MakeField( desc_of<m, flattened_offset( ^^C, m )>() ) );
			}
		}
		// Members declared in a base that this class predicts itself. Order is not observable, so
		// these are simply appended.
		template for ( constexpr auto ann : std::define_static_array( pred_from_annotations( ^^C ) ) )
		{
			constexpr auto args = std::define_static_array( std::meta::template_arguments_of( ann ) );
			constexpr auto ref  = require_member( ^^C, std::meta::extract<name_t>( args[0] ) );
			v.push_back( MakeField( desc_from( ref.member, std::meta::extract<Pred>( args[1] ),
			                                   static_cast<int>( ref.offset ) ) ) );
		}
		// An empty prediction map is not an empty array. END_PREDICTION_DATA keeps the dummy
		// entry the macro opens with -- "so you can define empty tables" -- and reports
		// dataNumFields = 1 rather than 0, so the faithful reproduction is that one field.
		if ( v.empty() )
			v.push_back( typedescription_t{} );
		return v;
	}();
	return out;
}



} // namespace ksr::pred

// Replaces IMPLEMENT_SERVERCLASS_ST plus its prop list. The DT_x::g_SendTable global stays and is filled in a
// static initializer, as BEGIN_SEND_TABLE's ServerClassInit did: REFERENCE_SEND_TABLE names that global, and 25
// tables reach another table through it.

// One of a class's *secondary* tables: the members that name it, rather than the class's own set.
// CBaseCombatCharacter sends DT_BCCLocalPlayerExclusive and DT_BCCNonLocalPlayerExclusive besides
// its own table, and each is a separate namespace global with no class registration behind it.

// The table alone, for a class whose registration is written separately -- which is every form that
// opens a table without declaring a class: BEGIN_NETWORK_TABLE in shared code, and a bare
// BEGIN_SEND_TABLE or BEGIN_RECV_TABLE beside an IMPLEMENT_CLIENTCLASS, _FACTORY or _EVENT line.
// BEGIN_NETWORK_TABLE expands to BEGIN_SEND_TABLE on this side and BEGIN_RECV_TABLE on the other,
// so this is defined in both emitters under one name and the call site needs no guard.
// IMPLEMENT_SERVERCLASS_INTERNAL already supplies the ServerClass, GetServerClass,
// m_pClassSendTable and the forgot-to-declare stub; only the SendTable itself is missing. _NOBASE
// needs no separate macro: whether the baseclass prop is emitted is what NetTable.base records.

// What the server registers, its InterfaceRegs and ConVars: `ConVar x( side_registry(), ... )`.
ks::registry &side_registry();
