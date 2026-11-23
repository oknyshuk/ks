// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.dbg;
import ks.core.platform;
import ks.core.types;
import ks.core.vprof;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.strtools;
#include "dt.h"
#include "dt_recv_eng.h"
#include "dt_encode.h"
#include "dt_instrumentation.h"
#include "dt_stack.h"
import std;
import std.compat;
#include "dt_recv_decoder.h"
#include "engine/net/ffi.rs.h"
#include "dt_common_eng.h"
#include "serializedentity.h"
#include "netmessages.h"


class CClientSendTable;


// Testing out this pattern.. you can write simple code blocks inside of
// codeToRun. The thing that sucks is that you can't access your function's
// local variables inside of codeToRun.
//
// If it used an iterator class, it could access local function variables,
// but the iterator class might be more trouble than it's worth.
#define FOR_EACH_PROP_R( TableType, pTablePointer, tableCode, propCode )	\
	class CPropVisitor 										\
	{ 														\
		public:												\
		static void Visit_R( TableType *pTable )					\
		{													\
			tableCode;										\
															\
			for ( int i=0; i < pTable->GetNumProps(); i++ )	\
			{												\
				TableType::PropType *pProp = pTable->GetProp( i );	\
															\
				propCode;									\
															\
				if ( pProp->GetType() == DPT_DataTable )	\
					Visit_R( pProp->GetDataTable() );		\
			}												\
		}													\
	};														\
	CPropVisitor::Visit_R( pTablePointer );				

#define SENDPROP_VISIT( pTablePointer, tableCode, propCode )  FOR_EACH_PROP_R( SendTable, pTablePointer, tableCode, propCode )
#define RECVPROP_VISIT( pTablePointer, tableCode, propCode )  FOR_EACH_PROP_R( RecvTable, pTablePointer, tableCode, propCode )
#define SETUP_VISIT() class CDummyClass {} // Workaround for parser bug in VC7.1

// ------------------------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------------------------ //

std::vector< RecvTable* > g_RecvTables;
std::vector< std::unique_ptr< CRecvDecoder > > g_RecvDecoders;
std::vector< std::unique_ptr< CClientSendTable > > g_ClientSendTables;

// ------------------------------------------------------------------------------------ //
// Static helper functions.
// ------------------------------------------------------------------------------------ //

RecvTable* FindRecvTable( const char *pName )
{
	for ( RecvTable *pTable : g_RecvTables )
	{
		if ( stricmp( pTable->GetName(), pName ) == 0 )
			return pTable;
	}
	return 0;
}


static CClientSendTable* FindClientSendTable( const char *pName )
{
	for ( const auto &pTable : g_ClientSendTables )
	{
		if ( stricmp( pTable->GetName(), pName ) == 0 )
			return pTable.get();
	}

	return nullptr;
}


// Find all child datatable properties for the send tables.
bool SetupClientSendTableHierarchy()
{
	for ( const auto &pClientTable : g_ClientSendTables )
	{
		CClientSendTable *pTable = pClientTable.get();
		
		// For each datatable property, find the table it references.
		for ( int iProp=0; iProp < pTable->GetNumProps(); iProp++ )
		{
			CClientSendProp *pClientProp = pTable->GetClientProp( iProp );
			SendProp *pProp = &pTable->m_SendTable.m_pProps[iProp];

			if ( pProp->m_Type == DPT_DataTable )
			{
				const char *pTableName = pClientProp->GetTableName();
				if ( !( pTableName ) ) Error("SetupClientSendTableHierarchy: missing table name for prop '%s'.", pProp->GetName());

				CClientSendTable *pChild = FindClientSendTable( pTableName );
				if ( !pChild )
				{
					DataTable_Warning( "SetupClientSendTableHierarchy: missing SendTable '%s' (referenced by '%s').\n", pTableName, pTable->GetName() );
					return false;
				}

				pProp->SetDataTable( &pChild->m_SendTable );
			}
		}
	}
	
	return true;
}


static RecvProp* FindRecvProp( RecvTable *pTable, const char *pName )
{
	for ( int i=0; i < pTable->GetNumProps(); i++ )
	{
		RecvProp *pProp = pTable->GetProp( i );

		if ( !V_stricmp( pProp->GetName(), pName ) )
			return pProp;

		//
		// Special case to receive UTL vector networked prop into a larger UTL vector networked prop on the client
		// See dt_utlvector_recv.cpp / RecvPropUtlVector for details of this remapping
		//
		if ( char const *p_SEND_Length = StringAfterPrefix( pName, "lengthprop" ) )
		{
			// We are being sent a lengthprop##
			if ( char const *p_RECV_Length = StringAfterPrefix( pProp->GetName(), "lengthprop" ) )
			{
				if ( V_atoi( p_SEND_Length ) <= V_atoi( p_RECV_Length ) )
					return pProp;
			}
		}
		else if ( char const *p_SEND_LPT = StringAfterPrefix( pName, "_LPT_" ) )
		{
			// We are being sent an _LPT_(varname)_## field
			if ( char const *p_RECV_LPT = StringAfterPrefix( pProp->GetName(), "_LPT_" ) )
			{
				// Trim the length from the field
				char const *p_SEND_LPT_size = std::strrchr( p_SEND_LPT, '_' );
				char const *p_RECV_LPT_size = std::strrchr( p_RECV_LPT, '_' );
				if ( p_SEND_LPT_size && p_RECV_LPT_size &&
					( p_SEND_LPT_size - p_SEND_LPT == p_RECV_LPT_size - p_RECV_LPT ) &&
					!V_strnicmp( p_SEND_LPT, p_RECV_LPT, p_RECV_LPT_size - p_RECV_LPT ) &&
					( V_atoi( p_SEND_LPT_size + 1 ) <= V_atoi( p_RECV_LPT_size + 1 ) ) )
					return pProp;
			}
		}
		else if ( char const *p_SEND_ST = StringAfterPrefix( pName, "_ST_" ) )
		{
			// We are being sent an _ST_(varname)_## field
			if ( char const *p_RECV_ST = StringAfterPrefix( pProp->GetName(), "_ST_" ) )
			{
				// Trim the length from the field
				char const *p_SEND_ST_size = std::strrchr( p_SEND_ST, '_' );
				char const *p_RECV_ST_size = std::strrchr( p_RECV_ST, '_' );
				if ( p_SEND_ST_size && p_RECV_ST_size &&
					( p_SEND_ST_size - p_SEND_ST == p_RECV_ST_size - p_RECV_ST ) &&
					!V_strnicmp( p_SEND_ST, p_RECV_ST, p_RECV_ST_size - p_RECV_ST ) &&
					( V_atoi( p_SEND_ST_size + 1 ) <= V_atoi( p_RECV_ST_size + 1 ) ) )
					return pProp;
			}
		}
		//
		// End of UTL vector backwards compatibility receiving remap
		//
	}

	// Support recursing into base classes to find the required field:
	if ( pTable->GetNumProps() )
	{
		RecvProp *pSubProp = pTable->GetProp( 0 );
		if ( ( pSubProp->GetType() == DPT_DataTable ) &&
			!V_stricmp( pSubProp->GetName(), "baseclass" ) )
			return FindRecvProp( pSubProp->GetDataTable(), pName );
	}
	
	return nullptr;
}


// See if the RecvProp is fit to receive the SendProp's data.
bool CompareRecvPropToSendProp( const RecvProp *pRecvProp, const SendProp *pSendProp )
{
	while ( 1 )
	{
		if ( !( pRecvProp && pSendProp ) ) Error("CompareRecvPropToSendProp: missing a property.");

		if ( pRecvProp->GetType() != pSendProp->GetType() || pRecvProp->IsInsideArray() != pSendProp->IsInsideArray() )
		{
			return false;
		}

		if ( pRecvProp->GetType() == DPT_Array )
		{
			// It should be OK to receive into a larger array, just later elements
			// will not ever be received
			if ( pRecvProp->GetNumElements() < pSendProp->GetNumElements() )
				return false;
			
			pRecvProp = pRecvProp->GetArrayProp();
			pSendProp = pSendProp->GetArrayProp();
		}
		else
		{
			return true;
		}
	}
}

// SendProp -> its matching RecvProp; the first match wins if a table is visited twice.
typedef std::map< const SendProp *, RecvProp * > MatchingProps_t;

static bool MatchRecvPropsToSendProps_R( MatchingProps_t& lookup, char const *sendTableName, SendTable *pSendTable, RecvTable *pRecvTable, bool bAllowMismatches, bool *pAnyMismatches )
{
	for ( int i=0; i < pSendTable->m_nProps; i++ )
	{
		SendProp *pSendProp = &pSendTable->m_pProps[i];

		if ( pSendProp->IsExcludeProp() || pSendProp->IsInsideArray() )
			continue;

		// Find a RecvProp by the same name and type.
		RecvProp *pRecvProp = 0;
		if ( pRecvTable )
			pRecvProp = FindRecvProp( pRecvTable, pSendProp->GetName() );

		if ( pRecvProp )
		{
			if ( !CompareRecvPropToSendProp( pRecvProp, pSendProp ) )
			{
				Warning( "RecvProp type doesn't match server type for %s/%s\n", pSendTable->GetName(), pSendProp->GetName() );
				return false;
			}

			lookup.emplace( pSendProp, pRecvProp );
		}
		else
		{
			if ( pAnyMismatches )
			{
				*pAnyMismatches = true;
			}

			DevWarning( "Missing RecvProp for %s - %s/%s\n", sendTableName, pSendTable->GetName(), pSendProp->GetName() );
			if ( !bAllowMismatches )
			{
				return false;
			}
		}

		// Recurse.
		if ( pSendProp->GetType() == DPT_DataTable )
		{
			if ( !MatchRecvPropsToSendProps_R( lookup, sendTableName, pSendProp->GetDataTable(), pRecvProp ? pRecvProp->GetDataTable() : 0, bAllowMismatches, pAnyMismatches ) )
				return false;
		}
	}

	return true;
}


extern bool s_debug_info_shown;
extern int  s_debug_bits_start;

static inline void ShowDecodeDeltaWatchInfo( 
	char *what,
	const RecvTable *pTable,
	const SendProp *pProp, 
	bf_read &buffer,
	const int objectID,
	const int index )
{
	if ( !ShouldWatchThisProp( pTable, objectID, pProp->GetName()) )
		return;

	extern int host_framecount;

	static int lastframe = -1;
	if ( host_framecount != lastframe )
	{
		lastframe = host_framecount;
		ConDMsg( "D: delta entity: %i %s\n", objectID, pTable->GetName() );
	}

	// work on copy of bitbuffer
	bf_read copy = buffer;

	s_debug_info_shown = true;

	DecodeInfo info;
	info.m_pStruct = nullptr;
	info.m_pData = nullptr;
	info.m_pRecvProp = nullptr;
	info.m_pProp = pProp;
	info.m_pIn = &copy;
	info.m_ObjectID = objectID;
	info.m_Value.m_Type = (SendPropType)pProp->m_Type;
	
	int startBit = copy.GetNumBitsRead();

	g_PropTypeFns[pProp->m_Type].Decode( &info );

	int bits = copy.GetNumBitsRead() - startBit;

	const char *type = g_PropTypeFns[pProp->m_Type].GetTypeNameString();
	const char *value = info.m_Value.ToString();

	ConDMsg( "D[%s]:%s %s, %s, index %i, offset %i, bits %i, value %s\n", what, pTable->GetName(), pProp->GetName(), type, index, startBit, bits, value );
}




// ------------------------------------------------------------------------------------ //
// Interface functions.
// ------------------------------------------------------------------------------------ //
bool RecvTable_Init( RecvTable **pTables, int nTables )
{
	SETUP_VISIT();

	for ( int i=0; i < nTables; i++ )
	{
		RECVPROP_VISIT( pTables[i], 
			{
				if ( pTable->IsInMainList() )
					return;
				
				// Shouldn't have a decoder yet.
				if ( !( !pTable->m_pDecoder ) ) Error("RecvTable_Init: table '%s' has a decoder already.", pTable->GetName());
				
				pTable->SetInMainList( true );
				g_RecvTables.push_back( pTable );
			},

			{}
		);
	}

	return true;
}


void RecvTable_Term( bool clearall /*= true*/ )
{
	DTI_Term();

	SETUP_VISIT();

	for ( RecvTable *pRecvTable : g_RecvTables )
	{
		RECVPROP_VISIT( pRecvTable,
			{
				if ( !pTable->IsInMainList() )
					return;

				pTable->SetInMainList( false );
				pTable->m_pDecoder = 0;
			},

			{}
		);
	}

	if ( clearall )
	{
		g_RecvTables.clear(); g_RecvTables.shrink_to_fit();
	}
	g_RecvDecoders.clear(); g_RecvDecoders.shrink_to_fit();
	g_ClientSendTables.clear(); g_ClientSendTables.shrink_to_fit();
}

void RecvTable_FreeSendTable( SendTable *pTable )
{
	for ( int iProp=0; iProp < pTable->m_nProps; iProp++ )
	{
		SendProp *pProp = &pTable->m_pProps[iProp];

		delete [] pProp->m_pVarName;

		if ( pProp->m_pExcludeDTName )
			delete [] pProp->m_pExcludeDTName;
	}

	if ( pTable->m_pProps )
		delete [] pTable->m_pProps;

	delete [] pTable->m_pNetTableName;
	delete pTable;
}

static char* AllocString( const char *pStr )
{
	int allocLen = std::strlen( pStr ) + 1;

	char *pOut = new char[allocLen];
	V_strncpy( pOut, pStr, allocLen );
	return pOut;
}

SendTable *RecvTable_ReadInfos( const ks::net::CSVCMsg_SendTable& msg, int nDemoProtocol )
{
	SendTable *pTable = new SendTable;

	pTable->m_pNetTableName = AllocString( msg.net_table_name->c_str() );

	// Read the property list.
	pTable->m_nProps = msg.props.size();
	pTable->m_pProps = pTable->m_nProps ? new SendProp[ pTable->m_nProps ] : nullptr;

	for ( int iProp=0; iProp < pTable->m_nProps; iProp++ )
	{
		SendProp *pProp = &pTable->m_pProps[iProp];
		const ks::net::CSVCMsg_SendTable::sendprop_t& sendProp = msg.props[ iProp ];

		pProp->m_Type = (SendPropType)sendProp.type.get();
		pProp->m_pVarName = AllocString( sendProp.var_name->c_str() );

		pProp->SetFlags( sendProp.flags );
		pProp->SetPriority( sendProp.priority );

		if ( ( pProp->m_Type == DPT_DataTable ) || ( pProp->IsExcludeProp() ) )
		{
			pProp->m_pExcludeDTName = AllocString( sendProp.dt_name->c_str() );
		}
		else if ( pProp->GetType() == DPT_Array )
		{
			pProp->SetNumElements( sendProp.num_elements );
		}
		else
		{
			pProp->m_fLowValue = sendProp.low_value;
			pProp->m_fHighValue = sendProp.high_value;
			pProp->m_nBits = sendProp.num_bits;
		}
	}

	return pTable;
}

bool RecvTable_RecvClassInfos( const ks::net::CSVCMsg_SendTable& msg, int nDemoProtocol )
{
	SendTable *pSendTable = RecvTable_ReadInfos( msg, nDemoProtocol );

	if ( !pSendTable )
		return false;

	bool ret = DataTable_SetupReceiveTableFromSendTable( pSendTable, msg.needs_decoder );

	RecvTable_FreeSendTable( pSendTable );

	return ret;
}

static void CopySendPropsToRecvProps( 
	const MatchingProps_t& lookup, 
	const std::vector< const SendProp* > &sendProps, 
	std::vector< const RecvProp* > &recvProps 
	)
{
	recvProps.assign( std::ssize( sendProps ), {} );
	for ( int iSendProp=0; iSendProp < std::ssize( sendProps ); iSendProp++ )
	{
		const SendProp *pSendProp = sendProps[iSendProp];
		auto it = lookup.find( pSendProp );
		if ( it == lookup.end() )
		{
			recvProps[iSendProp] = 0;
		}
		else
		{
			recvProps[iSendProp] = it->second;
		}
	}
}

void RecvSchemaDeleter::operator()( ks::net::Schema *p ) const
{
	rust::Box<ks::net::Schema>::from_raw( p );
}

static bool BuildSchema( CRecvDecoder *pDecoder )
{
	rust::Box<ks::net::Schema> schema = ks::net::new_schema();
	const std::vector< const SendProp * > &props = pDecoder->m_Precalc.m_Props;
	std::vector< const SendProp * > elements;
	auto add = [&]( const SendProp *pProp ) {
		int element = -1;
		if ( pProp->GetType() == DPT_Array )
		{
			const SendProp *pElement = pProp->GetArrayProp();
			if ( !pElement )
				return false;
			auto it = std::find( elements.begin(), elements.end(), pElement );
			element = int( props.size() + ( it - elements.begin() ) );
			if ( it == elements.end() )
				elements.push_back( pElement );
		}
		if ( schema->add_prop( pProp->GetType(), pProp->GetFlags(), pProp->m_nBits, pProp->GetType() == DPT_Array ? pProp->GetNumArrayLengthBits() : 0, element ) )
			return true;
		Warning( "RecvTable_CreateDecoders: undecodable send prop '%s' (type %d, flags 0x%x, %d bits)\n", pProp->GetName(), pProp->GetType(), pProp->GetFlags(), pProp->m_nBits );
		return false;
	};
	for ( const SendProp *pProp : props )
		if ( !add( pProp ) )
			return false;
	for ( std::size_t i = 0; i < elements.size(); ++i )
		if ( !add( elements[i] ) )
			return false;
	if ( !schema->seal( props.size() ) )
		return false;
	pDecoder->m_pSchema.reset( schema.into_raw() );
	return true;
}

bool RecvTable_CreateDecoders( const CStandardSendProxies *pSendProxies, bool bAllowMismatches, bool *pAnyMismatches )
{
	DTI_Init();

	SETUP_VISIT();

	if ( pAnyMismatches )
	{
		*pAnyMismatches = false;
	}

	// First, now that we've supposedly received all the SendTables that we need,
	// set their datatable child pointers.
	if ( !SetupClientSendTableHierarchy() )
		return false;

	bool bRet = true;

	for ( const auto &pRecvDecoder : g_RecvDecoders )
	{
		CRecvDecoder *pDecoder = pRecvDecoder.get();


		// It should already have been linked to its ClientSendTable.
		contract_assert( pDecoder->m_pClientSendTable );
		if ( !pDecoder->m_pClientSendTable )
			return false;


		// For each decoder, precalculate the SendTable's flat property list.
		if ( !pDecoder->m_Precalc.SetupFlatPropertyArray() )
			return false;

		MatchingProps_t	PropLookup;

		// Now match RecvProp with SendProps.
		if ( !MatchRecvPropsToSendProps_R( PropLookup, pDecoder->GetSendTable()->m_pNetTableName, pDecoder->GetSendTable(), pDecoder->GetRecvTable(), bAllowMismatches, pAnyMismatches ) )
		{
			bRet = false;
		}
		else
		{
	
			// Now fill out the matching RecvProp array.
			CSendTablePrecalc *pPrecalc = &pDecoder->m_Precalc;
			CopySendPropsToRecvProps( PropLookup, pPrecalc->m_Props, pDecoder->m_Props );
			CopySendPropsToRecvProps( PropLookup, pPrecalc->m_DatatableProps, pDecoder->m_DatatableProps );

			pDecoder->m_bHasVectorLengths = false;
			for ( int iProp = 0; iProp < std::ssize( pDecoder->m_Props ); iProp++ )
				pDecoder->m_bHasVectorLengths |= pDecoder->IsVectorLength( iProp );
		
			if ( !BuildSchema( pDecoder ) )
			{
				Warning( "RecvTable_CreateDecoders: bad send props in '%s'\n", pDecoder->GetName() );
				return false;
			}

			DTI_HookRecvDecoder( pDecoder );
		}
	}

	return bRet;
}

// Decode one field of a serialized entity onto the struct the stack is walking.
static inline void RecvTable_DecodeField(
	CRecvDecoder *pDecoder,
	CClientDatatableStack &theStack,
	CFieldPath path,
	bf_read &buf,
	int objectID )
{
	theStack.SeekToProp( path );
	unsigned char *pBase = theStack.UpdateRoutesExplicit();

	// A missing prop is allowed when playing back a demo with older tables.
	const RecvProp *pProp = pDecoder->GetProp( path );

	DecodeInfo decodeInfo;
	decodeInfo.m_pStruct = pBase;
	decodeInfo.m_pData = pBase && pProp ? pBase + pProp->GetOffset() : nullptr;
	decodeInfo.m_pRecvProp = pBase ? pProp : nullptr; // no base: skip the data
	decodeInfo.m_pProp = pDecoder->GetSendProp( path );
	decodeInfo.m_pIn = &buf;
	decodeInfo.m_ObjectID = objectID;

	g_PropTypeFns[ decodeInfo.m_pProp->GetType() ].Decode( &decodeInfo );
}

// Routes are lazy and lengths go first, so a vector's element routes are formed after its resize.
// (Prop order alone can't guarantee that: SPROP_CHANGES_OFTEN.) Nested vectors are unsupported.
bool RecvTable_Decode( 
	RecvTable *pTable, 
	void *pStruct, 
	SerializedEntityHandle_t dest,
	int objectID
	)
{
	CRecvDecoder *pDecoder = pTable->m_pDecoder;
	if ( !( pDecoder ) ) Error("RecvTable_Decode: table '%s' missing a decoder.", pTable->GetName());

	CSerializedEntity *pEntity = reinterpret_cast< CSerializedEntity * >( dest );
	contract_assert( pEntity );

	CClientDatatableStack theStack( pDecoder, (unsigned char*)pStruct, objectID );
	theStack.Init( true, false );

	bf_read buf;
	buf.SetDebugName( "CFlattenedSerializer::Decode" );
	pEntity->StartReading( buf );

	pDecoder->ForEachLengthsFirst( pEntity->GetFieldCount(),
		[&]( int i ) { return pEntity->GetFieldPath( i ); },
		[&]( int i )
		{
			CFieldPath path;
			int nDataOffset, nNextDataOffset;
			pEntity->GetField( i, path, &nDataOffset, &nNextDataOffset );
			buf.Seek( nDataOffset );
			RecvTable_DecodeField( pDecoder, theStack, path, buf, objectID );
		} );

	return !buf.IsOverflowed();			
}

void RecvTable_DecodeZeros( RecvTable *pTable, void *pStruct, int objectID )
{
	CRecvDecoder *pDecoder = pTable->m_pDecoder;
	if ( !( pDecoder ) ) Error("RecvTable_DecodeZeros: table '%s' missing a decoder.", pTable->GetName());

	CClientDatatableStack theStack( pDecoder, (unsigned char*)pStruct, objectID );
	theStack.Init( true, false );

	pDecoder->ForEachLengthsFirst( pDecoder->GetNumProps(),
		[]( int iProp ) { return iProp; },
		[&]( int iProp )
		{
			theStack.SeekToProp( iProp );
			unsigned char *pBase = theStack.UpdateRoutesExplicit();
			const RecvProp *pProp = pDecoder->GetProp( iProp );

			DecodeInfo decodeInfo;
			decodeInfo.m_pStruct = pBase;
			decodeInfo.m_pData = pBase && pProp ? pBase + pProp->GetOffset() : nullptr;
			decodeInfo.m_pRecvProp = pBase ? pProp : nullptr;
			decodeInfo.m_pProp = pDecoder->GetSendProp( iProp );
			decodeInfo.m_pIn = nullptr;
			decodeInfo.m_ObjectID = objectID;

			g_PropTypeFns[decodeInfo.m_pProp->GetType()].DecodeZero( &decodeInfo );
		} );
}


// Copies pProp's state from pIn to pOut. pDecodeInfo MUST be setup by calling InitDecodeInfoForSkippingProps
// with pIn.
//
// NOTE: this routine isn't optimal. If it shows up on the profiles, then it's easy to
// make this fast by adding a special routine to copy a property's state to PropTypeFns.
static void CopyPropState( 
	CRecvDecoder *pDecoder, 
	int iSendProp, 
	bf_read *pIn, 
	CDeltaBitsWriter *pOut
	)
{
	const SendProp *pProp = pDecoder->GetSendProp( iSendProp );

	int iStartBit = pIn->GetNumBitsRead();

	// skip over data
	SkipPropData( pIn, pProp );
	
	// Figure out how many bits it took.
	int nBits = pIn->GetNumBitsRead() - iStartBit;
	
	// Copy the data 
	pIn->Seek( iStartBit );

	pOut->WritePropIndex( iSendProp );
	pOut->GetBitBuf()->WriteBitsFromBuffer( pIn, nBits );
}


bool RecvTable_MergeDeltas(
	RecvTable *pTable,

	SerializedEntityHandle_t oldState, // Can be invalid
	SerializedEntityHandle_t newState,
	SerializedEntityHandle_t mergedState,

	int objectID,
	std::vector< int > *pVecChanges 
	)
{
	contract_assert( SERIALIZED_ENTITY_HANDLE_INVALID != newState );
	contract_assert( SERIALIZED_ENTITY_HANDLE_INVALID != mergedState );

	CSerializedEntity *pOldState = oldState != SERIALIZED_ENTITY_HANDLE_INVALID ? reinterpret_cast< CSerializedEntity * >( oldState ) : nullptr;

	CSerializedEntity *pNewState = reinterpret_cast< CSerializedEntity * >( newState );
	contract_assert( pNewState );

	CSerializedEntity *pMergedState = reinterpret_cast< CSerializedEntity * >( mergedState );
	contract_assert( pMergedState );

	if ( !( pTable && pNewState && pMergedState ) ) Error("RecvTable_MergeDeltas: invalid parameters passed.");

	CRecvDecoder *pDecoder = pTable->m_pDecoder;
	if ( !( pDecoder ) ) Error("RecvTable_MergeDeltas: table '%s' is missing its decoder.", pTable->GetName());

	CSerializedEntityFieldIterator oldIterator( pOldState );
	CSerializedEntityFieldIterator newIterator( pNewState );
	bf_read oldBits, newBits;
	oldBits.SetDebugName( "CFlattenedSerializer::MergeDeltas: oldBits" );
	newBits.SetDebugName( "CFlattenedSerializer::MergeDeltas: newBits" );

	if ( pOldState )
	{
		pOldState->StartReading( oldBits );
	}
	pNewState->StartReading( newBits );

	pMergedState->Clear();

	const CFieldPath *oldFieldPath = oldIterator.FirstPtr();
	const CFieldPath *newFieldPath = newIterator.FirstPtr();

	uint8 packedData[MAX_PACKEDENTITY_DATA];
	bf_write fieldDataBuf( "CFlattenedSerializer::WriteFieldList fieldDataBuf", packedData, sizeof( packedData ) );

	while ( 1 )
	{
		// Write any properties in the previous state that aren't in the new state.
		while ( *oldFieldPath < *newFieldPath )
		{
			pMergedState->AddPathAndOffset( *oldFieldPath, fieldDataBuf.GetNumBitsWritten() );

			oldBits.Seek( oldIterator.GetOffset() );
			fieldDataBuf.WriteBitsFromBuffer( &oldBits, oldIterator.GetLength() );

			oldFieldPath = oldIterator.NextPtr();
		}

		if ( *newFieldPath == PROP_SENTINEL )
			break;

		// Check if we're at the end here so the while() statement above can seek the old buffer
		// to its end too.
		bool bBoth = ( *oldFieldPath == *newFieldPath ); 
		// If the old state has this property too, then just skip over its data.
		if ( bBoth )
		{
			oldFieldPath = oldIterator.NextPtr();
		}
		
		pMergedState->AddPathAndOffset( *newFieldPath, fieldDataBuf.GetNumBitsWritten() );
		newBits.Seek( newIterator.GetOffset() );
		fieldDataBuf.WriteBitsFromBuffer( &newBits, newIterator.GetLength() );

		if ( pVecChanges )
		{
			pVecChanges->push_back( *newFieldPath );
		}

		newFieldPath = newIterator.NextPtr();
	}

	pMergedState->PackWithFieldData( packedData, fieldDataBuf.GetNumBitsWritten() );

	if ( !( !fieldDataBuf.IsOverflowed() ) ) Error("RecvTable_MergeDeltas: overflowed in RecvTable '%s'.", pTable->GetName() );

	return true;
}

template< bool bDTIEnabled >
bool RecvTable_ReadFieldList_Guts( 
	RecvTable *pTable, 

	bf_read &buf, 
	SerializedEntityHandle_t dest, 
	int nObjectId 
	)
{
	CSerializedEntity *pEntity = reinterpret_cast< CSerializedEntity * >( dest );
	contract_assert( pEntity );

	pEntity->Clear();

	if ( !pTable )
		Error( "RecvTable_ReadFieldList: Missing RecvTable for class\n" );
	CRecvDecoder *pDecoder = pTable->m_pDecoder;
	if ( !pDecoder )
		Error( "RecvTable_ReadFieldList: table '%s' missing a decoder.", pTable->GetName() );

	if ( !bDTIEnabled && pDecoder->m_pSchema )
	{
		static thread_local std::array< uint16, MAX_DATATABLE_PROPS > paths;
		static thread_local std::array< uint32, MAX_DATATABLE_PROPS > offsets;
		std::size_t nStart = buf.GetNumBitsRead();
		std::size_t nEnd = nStart + buf.GetNumBitsLeft();
		const int nFields = ks::net::read_fields( *pDecoder->m_pSchema, { (const uint8_t *)buf.GetBasePointer(), std::size_t( buf.TotalBytesAvailable() ) }, nStart, nEnd, { paths.data(), paths.size() }, { offsets.data(), offsets.size() } );
		if ( nFields < 0 )
		{
			buf.SetOverflowFlag();
			return false;
		}
		for ( int i = 0; i < nFields; ++i )
			pEntity->AddPathAndOffset( paths[i], offsets[i] );
		buf.Seek( nStart );
		pEntity->PackWithFieldData( buf, nEnd - nStart );
		buf.Seek( nEnd );
		return true;
	}

	// Unvalidated legacy parser, only for the developer-only DTI statistics.
	std::vector< int > fieldBits;
	pEntity->ReadFieldPaths( &buf, bDTIEnabled ? &fieldBits : nullptr );

	// Remember where the "data" payload started
	int nStartBit = buf.GetNumBitsRead();

	CFieldPath path;
	for ( int nFieldIndex = 0; nFieldIndex < pEntity->GetFieldCount(); ++nFieldIndex )
	{
		int nDataOffset = buf.GetNumBitsRead();

		path = pEntity->GetFieldPath( nFieldIndex );
		pEntity->SetFieldDataBitOffset( nFieldIndex, nDataOffset - nStartBit ); // Offset from start of data payload

		const SendProp *pSendProp = pDecoder->GetSendProp( path );
		g_PropTypeFns[ pSendProp->GetType() ].SkipProp( pSendProp, &buf );
		// buffer now just after payload

		if ( bDTIEnabled )
		{
			DTI_HookDeltaBits( pDecoder, path, buf.GetNumBitsRead() - nDataOffset, fieldBits[ nFieldIndex ] );
		}
	}

	int nLastBit = buf.GetNumBitsRead();

	// Rewind
	buf.Seek( nStartBit );
	// Copy
	pEntity->PackWithFieldData( buf, nLastBit - nStartBit );
	// Put head back to end
	buf.Seek( nLastBit );

	return true;
}

bool RecvTable_ReadFieldList( 
	RecvTable *pTable, 

	bf_read &buf, 
	SerializedEntityHandle_t dest, 
	int nObjectId, 
	bool bUpdateDTI 
	)
{
	if ( g_bDTIEnabled && bUpdateDTI )
	{
		return RecvTable_ReadFieldList_Guts< true >( pTable, buf, dest, nObjectId );
	}

	return RecvTable_ReadFieldList_Guts< false >( pTable, buf, dest, nObjectId );
}
