#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <wctype.h>
#include <time.h>
#include <stdarg.h>

#include <string>
#include <unordered_map>

 //========== Copyright (c) Valve Corporation, All rights reserved. ========
//
// Purpose:
//
//==========================================================================

//-------------------------------------
//-------------------------------------

#undef _STD_USING

#ifdef _HAS_EXCEPTIONS
#undef _HAS_EXCEPTIONS
#endif

#define _HAS_EXCEPTIONS 0


import ks.core.basetypes;
import ks.core.dbg;
import ks.core.memalloc;
import ks.core.platform;
import ks.core.random;
import ks.core.scratcharena;
import ks.core.time;
import ks.core.types;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.convar;
import ks.tier1.fmtstr;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.map_ops;
import ks.tier1.string_ops;
import ks.tier1.strtools;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
#include "datamap.h"
import std;

#include "sqpcheader.h"
#include "squirrel.h"
#include "sqstdaux.h"
#include "sqstdstring.h"
#include "sqstdmath.h"
#include "sqstate.h"
#include "sqvm.h"
#include "sqobject.h"
#include "sqstring.h"
#include "sqarray.h"
#include "sqtable.h"
#include "squserdata.h"
#include "sqfuncproto.h"
#include "sqclass.h"
#include "sqclosure.h"

#include "vscript/ivscript.h"

#include "init_nut.h"

#ifdef VSQUIRREL_DEBUG_SERIALIZATION
static SQObjectType lastType;
#endif

inline int64 max( int64 a, int64 b)
{
	return a > b ? a : b;
}

//-----------------------------------------------------------------------------
// Stub out unwanted features
//-----------------------------------------------------------------------------
extern "C" 
{

SQRESULT sqstd_register_iolib(HSQUIRRELVM)
{
	return SQ_OK;
}

SQRESULT sqstd_loadfile(HSQUIRRELVM,const SQChar *,SQBool)
{
	return SQ_ERROR;
}

}

//-------------------------------------------------------------------------
// Helpers
//-------------------------------------------------------------------------

const char *FieldTypeToString( int type )
{
	switch( type )
	{
		case FIELD_VOID:		return "void";
		case FIELD_FLOAT:		return "float";
		case FIELD_CSTRING:		return "string";
		case FIELD_VECTOR:		return "Vector";
		case FIELD_INTEGER:		return "int";
		case FIELD_BOOLEAN:		return "bool";
		case FIELD_CHARACTER:	return "char";
		case FIELD_HSCRIPT:		return "handle";
		default:				return "<unknown>";
	}
}

static const char *SQTypeToString( SQObjectType sqType )
{
	switch( sqType )
	{
		case OT_FLOAT:			return "FLOAT";
		case OT_INTEGER:		return "INTEGER";
		case OT_BOOL:			return "BOOL";
		case OT_STRING:			return "STRING";
		case OT_NULL:			return "NULL";
		case OT_TABLE:			return "TABLE";
		case OT_ARRAY:			return "ARRAY";
		case OT_CLOSURE:		return "CLOSURE";
		case OT_NATIVECLOSURE:	return "NATIVECLOSURE";
		case OT_USERDATA:		return "USERDATA";
		case OT_GENERATOR:		return "GENERATOR";
		case OT_THREAD:			return "THREAD";
		case OT_USERPOINTER:	return "USERPOINTER";
		case OT_CLASS:			return "CLASS";
		case OT_INSTANCE:		return "INSTANCE";
		case OT_WEAKREF:		return "WEAKREF";
	}
	return "<unknown>";
}



// A null object, as an SQObjectPtr (Squirrel 3 has no global one).
static const SQObjectPtr _null_;

// The raise-error flag of sq_call
inline constexpr SQBool SQ_CALL_RAISE_ERROR = SQTrue;

// Typed reads of a native closure's arguments and its return value.
class StackHandler
{
public:
	explicit StackHandler( HSQUIRRELVM hVM ) : m_hVM( hVM ), m_nParams( sq_gettop( hVM ) ) {}

	SQInteger GetParamCount() const { return m_nParams; }
	SQObjectType GetType( SQInteger idx ) const { return sq_gettype( m_hVM, idx ); }

	SQInteger GetInt( SQInteger idx ) const { SQInteger v = 0; sq_getinteger( m_hVM, idx, &v ); return v; }
	float GetFloat( SQInteger idx ) const
	{
		SQFloat f = 0;
		if ( SQ_FAILED( sq_getfloat( m_hVM, idx, &f ) ) )
		{
			SQInteger i = 0;
			if ( SQ_SUCCEEDED( sq_getinteger( m_hVM, idx, &i ) ) )
				f = (SQFloat)i;
		}
		return f;
	}
	bool GetBool( SQInteger idx ) const
	{
		SQBool b = SQFalse;
		if ( SQ_FAILED( sq_getbool( m_hVM, idx, &b ) ) )
		{
			SQInteger i = 0;
			if ( SQ_SUCCEEDED( sq_getinteger( m_hVM, idx, &i ) ) )
				b = i != 0;
		}
		return b != SQFalse;
	}
	const SQChar *GetString( SQInteger idx ) const { const SQChar *p = nullptr; sq_getstring( m_hVM, idx, &p ); return p; }
	SQUserPointer GetUserData( SQInteger idx, SQUserPointer *pTypeTag = nullptr ) const
	{
		SQUserPointer p = nullptr;
		sq_getuserdata( m_hVM, idx, &p, pTypeTag );
		return p;
	}
	SQUserPointer GetInstanceUp( SQInteger idx, SQUserPointer typeTag ) const
	{
		SQUserPointer p = nullptr;
		if ( SQ_FAILED( sq_getinstanceup( m_hVM, idx, &p, typeTag, SQFalse ) ) )
			return nullptr;
		return p;
	}
	HSQOBJECT GetObjectHandle( SQInteger idx ) const { HSQOBJECT o; sq_resetobject( &o ); sq_getstackobj( m_hVM, idx, &o ); return o; }

	SQInteger Return() { return 0; }
	SQInteger Return( const SQChar *s ) { sq_pushstring( m_hVM, s, -1 ); return 1; }
	SQInteger Return( float f ) { sq_pushfloat( m_hVM, f ); return 1; }
	SQInteger Return( int i ) { sq_pushinteger( m_hVM, i ); return 1; }
	SQInteger Return( bool b ) { sq_pushbool( m_hVM, b ); return 1; }
	SQInteger Return( HSQOBJECT o ) { sq_pushobject( m_hVM, o ); return 1; }

private:
	HSQUIRRELVM m_hVM;
	SQInteger m_nParams;
};

//-------------------------------------------------------------------------
// Vector
//-------------------------------------------------------------------------
#define TYPETAG_VECTOR ((SQUserPointer)1)
SQInteger VectorRelease( SQUserPointer p, SQInteger size )
{
	delete (Vector *)p;
	return 0;
}

SQInteger VectorConstruct( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = new Vector;

	int i;
	for ( i = 0; i < 3 && i < sa.GetParamCount() - 1; i++ )
	{
		(*pVector)[i] = sa.GetFloat(i + 2);
	}

	for ( ; i < 3 ; i++ )
	{
		(*pVector)[i] = 0;
	}

	sq_setinstanceup(hVM, 1, pVector);
	sq_setreleasehook( hVM, 1, &VectorRelease );
	return 0;
}

SQInteger VectorGet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = *pszKey - 'x';
		if ( index >=0 && index <= 2)
		{
			sq_pushfloat( hVM, (*pVector)[index] );
			return 1;
		}
	}
	return SQ_ERROR;
}

SQInteger VectorSet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = *pszKey - 'x';
		if ( index >=0 && index <= 2)
		{
			(*pVector)[index] = sa.GetFloat(3);
			sq_pushfloat( hVM, (*pVector)[index] );
			return 0;
		}
	}
	return SQ_ERROR;
}

SQInteger VectorIterate( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	static const char *results[] =
	{
		"x", "y", "z"
	};
	const char *pszKey = (sa.GetType( 2 ) == OT_NULL ) ? "w" : sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = (*pszKey - 'x' ) + 1;
		if ( index >=0 && index <= 2)
		{
			sa.Return( results[index] );
			return 1;
		}
		sq_pushnull( hVM );
		return 1;
	}
	return SQ_ERROR;
}

SQInteger VectorToString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("(vector : (%f, %f, %f))", pVector->x, pVector->y, pVector->z))) );
	return 1;
}

SQInteger VectorTypeOf( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	sa.Return( "Vector" );
	return 1;
}

SQInteger VectorToKeyValueString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("%f %f %f))", pVector->x, pVector->y, pVector->z))) );
	return 1;
}

SQInteger VectorAdd( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,0);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,0);

	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;

	*pResult = *pVectorSrc + *pVectorAdd;

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorSubtract( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,0);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,0);

	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;

	*pResult = *pVectorSrc - *pVectorAdd;

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorScale( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVectorSrc )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float scale = sa.GetFloat( 2 );
	Vector *pResult = new Vector;

	*pResult = *pVectorSrc * scale;

	sq_getclass( hVM, -2 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorLength( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);
	
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->Length();
	sa.Return( flLength );
	
	return 1;
}

SQInteger VectorLengthSqr( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->LengthSqr();
	sa.Return( flLength );

	return 1;
}

SQInteger VectorLength2D( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->Length2D();
	sa.Return( flLength );

	return 1;
}

SQInteger VectorLength2DSqr( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->Length2DSqr();
	sa.Return( flLength );

	return 1;
}

SQInteger VectorCross( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,0);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,0);

	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;

	*pResult = (*pVectorSrc).Cross( *pVectorAdd );

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorDot( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,0);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,0);
	
	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flResult = (*pVectorSrc).Dot( *pVectorAdd );
	sa.Return( flResult );

	return 1;
}

SQInteger VectorNorm( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,0);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->NormalizeInPlace();
	sa.Return( flLength );

	return 1;
}


SQRegFunction g_VectorFuncs[] =
{
	{ "constructor",	VectorConstruct,	0, nullptr },
	{ "_get",			VectorGet,			2, ".." },
	{ "_set",			VectorSet,			3, "..n" },
	{ "_tostring",		VectorToString,		0, nullptr },
	{ "_typeof",		VectorTypeOf,		0, nullptr },
	{ "_nexti",			VectorIterate,		0, nullptr },
	{ "_add",			VectorAdd,			2, nullptr },
	{ "_sub",			VectorSubtract,		2, nullptr },
	{ "_mul",			VectorScale,		2, nullptr },
	{ "ToKVString",		VectorToKeyValueString, 0, nullptr },
	{ "Length",			VectorLength,		0, nullptr },
	{ "LengthSqr",		VectorLengthSqr,	0, nullptr },
	{ "Length2D",		VectorLength2D,		0, nullptr },
	{ "Length2DSqr",	VectorLength2DSqr,	0, nullptr },
	{ "Length2DSqr",	VectorLength2DSqr,	0, nullptr },
	{ "Dot",			VectorDot,			2, nullptr },
	{ "Cross",			VectorCross,		2, nullptr },
	{ "Norm",			VectorNorm,			0, nullptr },
};


bool RegisterVector( HSQUIRRELVM hVM )
{
	int top = sq_gettop( hVM );

	sq_pushroottable(hVM);
	sq_pushstring(hVM,"Vector",-1);

	if (SQ_FAILED(sq_newclass(hVM,0))) 
	{
		sq_settop(hVM,top);
		return false;
	}
	HSQOBJECT hClass;
	sq_getstackobj(hVM,-1, &hClass);
	sq_settypetag(hVM,-1,TYPETAG_VECTOR);
	sq_createslot(hVM,-3);

	sq_pushobject( hVM, hClass );
	for ( int i = 0; i < std::size( g_VectorFuncs ); i++ )
	{
		sq_pushstring(hVM,g_VectorFuncs[i].name,-1);
		sq_newclosure(hVM,g_VectorFuncs[i].f,0);
		if ( g_VectorFuncs[i].nparamscheck )
			sq_setparamscheck(hVM,g_VectorFuncs[i].nparamscheck,g_VectorFuncs[i].typemask);
		sq_setnativeclosurename(hVM,-1,g_VectorFuncs[i].name);
		sq_createslot(hVM,-3);
	}

	sq_pop(hVM,1);

	sq_settop( hVM, top );
	return true;
}

//-----------------------------------------------------------------------------
// Bridge code, some cribbed from SqPlus
//-----------------------------------------------------------------------------

const HSQOBJECT INVALID_HSQOBJECT = { (SQObjectType)-1, (SQTable *)-1 };

inline bool operator==( const HSQOBJECT &lhs, const HSQOBJECT &rhs ) { static_assert( sizeof(lhs._unVal) == sizeof(lhs._unVal.pTable) ); return ( lhs._type == rhs._type && lhs._unVal.pTable == rhs._unVal.pTable ); }
inline bool operator!=( const HSQOBJECT &lhs, const HSQOBJECT &rhs ) { return !operator==( lhs, rhs ); }

struct InstanceContext_t
{
	void *pInstance;
	ScriptClassDesc_t *pClassDesc;
	SQObjectPtr name;
};

// Serialization
inline constexpr int SAVEVERSION = 3;

#define SQ_VALIDATE_REF_COUNT( p ) ((void)0)

// A counted object for a weak reference that may be null (an SQObjectPtr built from a null pointer would crash).
static SQObjectPtr WeakRefObject( SQWeakRef *pWeakRef )
{
	return pWeakRef ? SQObjectPtr( pWeakRef ) : SQObjectPtr();
}

// IScriptVM::m_ErrorString holds a counted reference, as an SQObjectPtr would.
static void AssignCounted( HSQOBJECT &dst, const SQObjectPtr &src )
{
	const SQObject old = dst;
	dst._type = src._type;
	dst._unVal = src._unVal;
	__AddRef( dst._type, dst._unVal );
	__Release( old._type, old._unVal );
}

IScriptVM::IScriptVM( HSQUIRRELVM hVM )
  :	m_hVM( hVM ), m_iUniqueIdSerialNumber( 0 )
	, developer( "developer" )
{
	m_hOnCreateScopeFunc = _null_;
	m_hOnReleaseScopeFunc = _null_;
	m_hClassVector = _null_;
	m_ErrorString = _null_;
}

IScriptVM::~IScriptVM()
{
	__Release( m_ErrorString._type, m_ErrorString._unVal );
}




//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::Init()
{
	m_hVM = sq_open(1024);

	sq_setsharedforeignptr( m_hVM, this );
	sq_enabledebuginfo( m_hVM, SQTrue );
	sq_setnativedebughook( m_hVM, &QueryContinue );
	// Need to make this conditional on convar or commandline [2/11/2008 tom]
	sq_setprintfunc(m_hVM, &PrintFunc, &PrintFunc);
	sq_pushroottable(m_hVM);
	sqstd_register_mathlib(m_hVM);
	sqstd_register_stringlib(m_hVM);
	sqstd_seterrorhandlers(m_hVM);
	sq_pop(m_hVM,1);
	if ( IsDebug() || developer.GetInt() > 0 )
	{
		sq_enabledebuginfo( m_hVM, SQTrue );
	}
	sq_pushroottable( m_hVM);

	sq_pushstring( m_hVM, "developer", -1 );
	sq_newclosure( m_hVM, &GetDeveloper, 0 );
	sq_setnativeclosurename(m_hVM, -1, "developer" );
	sq_createslot( m_hVM, -3 );

	sq_pushstring( m_hVM, "GetFunctionSignature", -1 );
	sq_newclosure( m_hVM, &GetFunctionSignature, 0 );
	sq_setnativeclosurename(m_hVM, -1, "GetFunctionSignature" );
	sq_createslot( m_hVM, -3 );

	sq_pop( m_hVM, 1 );

	m_TypeMap.reserve( 256 );

	RegisterVector( m_hVM );

	sq_pushroottable(m_hVM );
	sq_pushstring( m_hVM, "Vector", -1 );
	sq_get(m_hVM,-2); //get the function from the root table
	sq_getstackobj(m_hVM,-1,&m_hClassVector);
	sq_addref(m_hVM,&m_hClassVector);
	sq_pop(m_hVM, 2);

	// Initialization scripts & hookup
	Run( (const char *)g_Script_init, "init.nut" );

	m_hOnCreateScopeFunc = LookupObject( "VSquirrel_OnCreateScope" );
	m_hOnReleaseScopeFunc = LookupObject( "VSquirrel_OnReleaseScope" );

	return true;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::Frame( float simTime )
{
	//
	// <sergiy> removed garbage collection that was called at least 2 times a frame (60 fps server tick / 30fps game = 2 calls a frame)
	//          and took 1 ms on PS3 PPU. It's not necessary because our scripts are supposed to never create circular references
	//          and everything else is handled with ref counting. For the case of bugs creating circular references, the plan is to add
	//          diagnostics that detects such loops and warns the developer.
	//
	return false;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::Shutdown()
{
	if ( m_hVM ) 
	{
		sq_collectgarbage( m_hVM );
		sq_pushnull(m_hVM);
		sq_setroottable(m_hVM);
		DisconnectDebugger();
		sq_close( m_hVM );
		m_hVM = nullptr;
	}
	m_TypeMap.clear();
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
ScriptLanguage_t IScriptVM::GetLanguage()
{
	return SL_SQUIRREL;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
const char *IScriptVM::GetLanguageName()
{
	return "Squirrel";
}

void IScriptVM::AddSearchPath( const char *pszSearchPath )
{

}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
HSQUIRRELVM IScriptVM::GetVM()
{
	return m_hVM;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::ConnectDebugger()
{
	// The remote debugger (sqdbg) has no Squirrel 3 counterpart.
	return false;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::DisconnectDebugger()
{
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
ScriptStatus_t IScriptVM::Run( const char *pszScript, bool bWait)
{
	contract_assert( bWait );
	if(SQ_SUCCEEDED(sq_compilebuffer(m_hVM,pszScript,(int)V_strlen(pszScript)*sizeof(SQChar),"unnamed",1))) 
	{
		HSQOBJECT hScript;
		sq_getstackobj(m_hVM,-1, &hScript);
		sq_addref(m_hVM, &hScript );
		sq_pop(m_hVM,1);

		ScriptStatus_t result = IScriptVM::ExecuteFunction( (HSCRIPT)(&hScript), nullptr, 0, nullptr, nullptr, bWait );

		sq_release( m_hVM, &hScript );

		return result;
	}
	return SCRIPT_ERROR;

}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
HSCRIPT IScriptVM::CompileScript( const char *pszScript, const char *pszId)
{
	if ( !pszScript || !*pszScript )
	{
		return nullptr;
	}

	if(SQ_SUCCEEDED(sq_compilebuffer(m_hVM,pszScript,(int)V_strlen(pszScript)*sizeof(SQChar),(pszId) ? pszId : "unnamed",1))) 
	{
		HSQOBJECT *pRet = new HSQOBJECT;
		sq_getstackobj(m_hVM,-1,pRet);
		sq_addref(m_hVM, pRet);
		sq_pop(m_hVM,1);
		return (HSCRIPT)pRet;
	}
	return nullptr;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::ReleaseScript( HSCRIPT hScript )
{
	ReleaseScriptObject( hScript );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
ScriptStatus_t IScriptVM::Run( HSCRIPT hScript, HSCRIPT hScope, bool bWait)
{
	return IScriptVM::ExecuteFunction( hScript, nullptr, 0, nullptr, hScope, bWait );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
ScriptStatus_t IScriptVM::Run( HSCRIPT hScript, bool bWait )
{
	contract_assert( bWait );
	return IScriptVM::Run( hScript, (HSCRIPT)nullptr, bWait );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
HSCRIPT IScriptVM::CreateScope( const char *pszScope, HSCRIPT hParent)
{
	if ( !hParent )
	{
		hParent = (HSCRIPT)&m_hVM->_roottable;
	}

	HSQOBJECT result;
	sq_pushobject( m_hVM, m_hOnCreateScopeFunc );
	sq_pushroottable( m_hVM );
	sq_pushstring( m_hVM, pszScope, -1 );
	sq_pushobject( m_hVM, *((HSQOBJECT *)hParent) );
	if ( sq_call( m_hVM, 3, true, SQ_CALL_RAISE_ERROR ) == SQ_OK )
	{
		sq_getstackobj(m_hVM,-1,&result);
		sq_pop(m_hVM,2);
	}
	else
	{
		result = _null_;
		sq_pop(m_hVM,1);
	}

	if ( sq_isnull( result ) )
	{
		return nullptr;
	}

	sq_addref(m_hVM, &result);
	HSQOBJECT *pRet = new HSQOBJECT;
	*pRet = result;
	return (HSCRIPT)pRet;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::ReleaseScope( HSCRIPT hScript )
{
	HSQOBJECT &o = *((HSQOBJECT *)hScript);
	sq_pushobject( m_hVM, m_hOnReleaseScopeFunc );
	sq_pushroottable( m_hVM );
	sq_pushobject(m_hVM, o );
	sq_call( m_hVM, 2, false, SQ_CALL_RAISE_ERROR );
	sq_pop(m_hVM,1);

	ReleaseScriptObject( hScript );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
HSQOBJECT IScriptVM::LookupObject( const char *pszObject, HSCRIPT hScope, bool bAddRef)
{
	HSQOBJECT result = { OT_NULL, nullptr };
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
		{
			return _null_;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}
	sq_pushstring( m_hVM, pszObject, -1 );
	if ( sq_get( m_hVM, -2 ) == SQ_OK )
	{
		sq_getstackobj(m_hVM,-1,&result);
		if ( bAddRef )
			sq_addref(m_hVM, &result);
		sq_pop(m_hVM,1);
	}
	sq_pop(m_hVM,1);
	return result;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
HSCRIPT IScriptVM::LookupFunction( const char *pszFunction, HSCRIPT hScope)
{
	HSQOBJECT result = LookupObject( pszFunction, hScope );
	if ( !sq_isnull( result ) )
	{
		if ( sq_isclosure(result) )
		{
			HSQOBJECT *pResult = new HSQOBJECT;
			*pResult = result;
			return (HSCRIPT)pResult;
		}
		sq_release( m_hVM, &result );
	}
	return nullptr;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::ReleaseFunction( HSCRIPT hScript )
{
	ReleaseScriptObject( hScript );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
ScriptStatus_t IScriptVM::ExecuteFunction( HSCRIPT hFunction, ScriptVariant_t *pArgs, int nArgs, ScriptVariant_t *pReturn, HSCRIPT hScope, bool bWait)
{
	if ( hScope == INVALID_HSCRIPT )
	{
		DevWarning( "Invalid scope handed to script VM\n" );
		return SCRIPT_ERROR;
	}
	contract_assert( bWait );
	if ( hFunction )
	{
		SQInteger initialTop = m_hVM->_top;
		HSQOBJECT &o = *((HSQOBJECT *)hFunction);
		contract_assert( bWait );

		sq_pushobject( m_hVM, o);
		if ( hScope ) 
		{
			if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
			{
				sq_pop(m_hVM,1);
				return SCRIPT_ERROR;
			}
			sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
		}
		else
		{
			sq_pushroottable( m_hVM );
		}

		for ( int i = 0; i < nArgs; i++ )
		{
			PushVariant( pArgs[i], true );
		}

		m_TimeStartExecute = Plat_FloatTime();
		if (SQ_SUCCEEDED(sq_call(m_hVM,1+nArgs, ( pReturn != nullptr ),SQ_CALL_RAISE_ERROR))) 
		{
			m_TimeStartExecute = 0.0f;
			if ( pReturn )
			{
				HSQOBJECT ret;
				sq_getstackobj(m_hVM,-1,&ret);
				if ( !ConvertToVariant( ret, pReturn ) )
				{
					DevMsg( "Script function returned unsupported type\n" );
				}

				sq_pop(m_hVM,2);
			}
			else
			{
				sq_pop(m_hVM,1);
			}
			if ( m_hVM->_top != initialTop )
			{
				Warning( "Callstack mismatch in VScript/Squirrel!\n" );
				contract_assert( m_hVM->_top == initialTop );
			}
			if ( !sq_isnull( m_ErrorString ) )
			{
				if ( sq_isstring( m_ErrorString ) )
				{
					sq_throwerror( m_hVM, m_ErrorString._unVal.pString->_val );
				}
				else
				{
					sq_throwerror( m_hVM, "Internal error" );
				}
				AssignCounted( m_ErrorString, _null_ );
				return SCRIPT_ERROR;
			}
			return SCRIPT_DONE;
		}
		m_TimeStartExecute = 0.0f;
		sq_pop(m_hVM,1);
	}

	if ( pReturn )
	{
		pReturn->m_type = FIELD_VOID;
	}
	return SCRIPT_ERROR;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::RegisterFunction( ScriptFunctionBinding_t *pScriptFunction )
{
	sq_pushroottable( m_hVM );
	RegisterFunctionGuts( pScriptFunction );
	sq_pop( m_hVM, 1 );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::RegisterClass( ScriptClassDesc_t *pClassDesc )
{
	if ( m_TypeMap.contains( pClassDesc ) )
	{
		return true;
	}

	sq_pushroottable( m_hVM );
	sq_pushstring( m_hVM, pClassDesc->m_pszScriptName, -1 );
	if ( sq_get( m_hVM, -2 ) == SQ_OK )
	{
		sq_pop( m_hVM, 2 );
		return false;
	}
	sq_pop( m_hVM, 1 );

	if ( pClassDesc->m_pBaseDesc )
	{
		IScriptVM::RegisterClass( pClassDesc->m_pBaseDesc );
	}

	int top = sq_gettop(m_hVM);

	HSQOBJECT newClass;
	newClass = CreateClass( pClassDesc );
	if ( newClass != INVALID_HSQOBJECT )
	{
		sq_pushobject( m_hVM, newClass );
		if ( pClassDesc->m_pfnConstruct )
		{
			sq_pushstring( m_hVM, "constructor", -1 );
			void **pUserData = (void **)sq_newuserdata(m_hVM, sizeof(void *));
			*pUserData = pClassDesc;
			sq_newclosure( m_hVM, &CallConstructor, 1 );
			sq_createslot( m_hVM, -3 );
		}

 			sq_pushstring( m_hVM, "_tostring", -1 );
 			sq_newclosure( m_hVM, &InstanceToString, 0 );
 			sq_createslot( m_hVM, -3 );

		sq_pushstring( m_hVM, "IsValid", -1 );
		sq_newclosure( m_hVM, &InstanceIsValid, 0 );
		sq_createslot( m_hVM, -3 );

		for ( int i = 0; i < std::ssize( pClassDesc->m_FunctionBindings ); i++ )
		{
			RegisterFunctionGuts( &pClassDesc->m_FunctionBindings[i], pClassDesc );
		}
		sq_pop( m_hVM, 1 );
		// more setup required for inheritance?
	}
	sq_settop(m_hVM, top);
	m_TypeMap.try_emplace( pClassDesc, newClass._unVal.pClass );
	return true;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::CreateNativeInstance( ScriptClassDesc_t *pDesc, SQUserPointer ud,SQRELEASEHOOK hook )
{
	sq_pushobject( m_hVM, SQObjectPtr(m_TypeMap.at(pDesc)) );
	if(SQ_FAILED(sq_createinstance(m_hVM,-1))) 
	{
		sq_pop( m_hVM, 1 );
		return false;
	}
	sq_remove(m_hVM,-2); //removes the class
	if(SQ_FAILED(sq_setinstanceup(m_hVM,-1,ud))) 
	{
		return false;
	}
	sq_setreleasehook(m_hVM,-1,hook);
	return true;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
HSCRIPT IScriptVM::RegisterInstance( ScriptClassDesc_t *pDesc, void *pInstance )
{
	if ( !IScriptVM::RegisterClass( pDesc ) )
	{
		return nullptr;
	}

	InstanceContext_t *pInstanceContext = new InstanceContext_t;
	pInstanceContext->pInstance = pInstance;
	pInstanceContext->pClassDesc = pDesc;
	pInstanceContext->name = _null_;

	if ( !CreateNativeInstance( pDesc, pInstanceContext, &ExternalInstanceReleaseHook ) )
	{
		delete pInstanceContext;
		return nullptr;
	}

	HSQOBJECT hObject;
	sq_getstackobj(m_hVM,-1,&hObject);
	sq_addref( m_hVM, &hObject );
	sq_pop( m_hVM, 1 );

	HSQOBJECT *pResult = new HSQOBJECT;
	*pResult = hObject;
	return (HSCRIPT)pResult;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::SetInstanceUniqeId( HSCRIPT hInstance, const char *pszId )
{
	if ( !hInstance )
	{
		ExecuteOnce( [&]{ DevMsg( "NULL instance passed to vscript!\n" ); } );
		return;
	}
	HSQOBJECT *pInstance = (HSQOBJECT *)hInstance;
	contract_assert( pInstance->_type == OT_INSTANCE );
	if ( pInstance->_type == OT_INSTANCE )
		((InstanceContext_t *)(pInstance->_unVal.pInstance->_userpointer))->name = SQString::Create( _ss(m_hVM), pszId );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::RemoveInstance( HSCRIPT hInstance )
{
	if ( !hInstance )
	{
		ExecuteOnce( [&]{ DevMsg( "NULL instance passed to vscript!\n" ); } );
		return;
	}
	HSQOBJECT *pInstance = (HSQOBJECT *)hInstance;
	contract_assert( pInstance->_type == OT_INSTANCE );
	if ( pInstance->_type == OT_INSTANCE )
		((InstanceContext_t *)(pInstance->_unVal.pInstance->_userpointer))->pInstance = nullptr;
	ReleaseScriptObject( hInstance );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void *IScriptVM::GetInstanceValue( HSCRIPT hInstance, ScriptClassDesc_t *pExpectedType )
{
	if ( !hInstance )
	{
		ExecuteOnce( [&]{ DevMsg( "NULL instance passed to vscript!\n" ); } );
		return nullptr;
	}
	HSQOBJECT *pInstance = (HSQOBJECT *)hInstance;
	if ( pInstance->_type == OT_INSTANCE && pInstance->_unVal.pInstance->_userpointer )
	{
		InstanceContext_t *pContext = ((InstanceContext_t *)(pInstance->_unVal.pInstance->_userpointer));
		if ( !pExpectedType || pContext->pClassDesc == pExpectedType || IsClassDerivedFrom( pContext->pClassDesc, pExpectedType ) )
			return pContext->pInstance;
	}
	return nullptr;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::IsClassDerivedFrom( const ScriptClassDesc_t *pDerivedClass, const ScriptClassDesc_t *pBaseClass )
{
	const ScriptClassDesc_t* pType = pDerivedClass->m_pBaseDesc;
	while ( pType )
	{
		if ( pType == pBaseClass )
			return true;

		pType = pType->m_pBaseDesc;
	}
	
	return false;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::GenerateUniqueKey( const char *pszRoot, char *pBuf, int nBufSize )
{
	contract_assert( V_strlen(pszRoot) + 40 + 1 <= nBufSize );
	if ( V_strlen(pszRoot) + 40 + 1 <= nBufSize )
	{
		V_snprintf( pBuf, nBufSize, "%x%x%llx_%s", RandomInt(0, 0xfff), Plat_MSTime(), m_iUniqueIdSerialNumber++, pszRoot ); // random to limit key compare when serial number gets large
		return true;
	}
	Error( "GenerateUniqueKey: buffer too small" );
	if ( nBufSize )
	{
		*pBuf = 0;
	}
	return false;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::ValueExists(  HSCRIPT hScope, const char *pszKey )
{
	return !sq_isnull( LookupObject( pszKey, hScope, false ) );
}

bool IScriptVM::SetValue( HSCRIPT hScope, const char *pszKey, const char *pszValue )
{
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
		{
			return false;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}

	sq_pushstring( m_hVM, pszKey, -1 );
	sq_pushstring( m_hVM, pszValue, -1 );

	sq_createslot( m_hVM, -3 );
	sq_pop( m_hVM, 1 );

	return true;
}




//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::SetValue( HSCRIPT hScope, const char *pszKey, const ScriptVariant_t &value )
{
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
		{
			return false;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}

	sq_pushstring( m_hVM, pszKey, -1 );
	if ( value.m_type == FIELD_HSCRIPT && value.m_hScript )
	{
		HSQOBJECT hObject = *((HSQOBJECT *)value.m_hScript);
		if ( sq_isinstance( hObject ) )
		{
			SQInstance *pInstance = hObject._unVal.pInstance;
			if ( pInstance->_class->_typetag && pInstance->_class->_typetag != TYPETAG_VECTOR )
			{
				InstanceContext_t *pContext = (InstanceContext_t *)pInstance->_userpointer;
				if ( sq_isnull( pContext->name ) )
				{
					pContext->name = m_hVM->_stack[m_hVM->_top - 1];
				}
			}
		}
	}
	PushVariant( value, true );
	sq_createslot( m_hVM, -3 );
	sq_pop(m_hVM,1);

	return true;
}

void IScriptVM::CreateTable( ScriptVariant_t &Table )
{
	HSQOBJECT hObject;

	sq_newtable( m_hVM );
	sq_getstackobj(m_hVM, -1, &hObject );
	sq_addref( m_hVM, &hObject );

	ConvertToVariant( hObject, &Table );
	sq_pop( m_hVM, 1 ); 
}




//------------------------------------------------------------------------------
// Purpose: returns the number of elements in the table
// Input  : hScope - the table
// Output : returns the number of elements in the table
//------------------------------------------------------------------------------
int	IScriptVM::GetNumTableEntries( HSCRIPT hScope )
{
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
		{
			return 0;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}

	int nCount = sq_getsize( m_hVM, -1 );

	sq_pop( m_hVM , 1 );

	return nCount;
}




//------------------------------------------------------------------------------
// Purpose: Gets a key / value pair from the table
// Input  : hScope - the table
//			nInterator - the current location inside of the table.  NOTE this is nota linear representation
// Output : returns the next iterator spot, otherwise -1 if error or end of table
//			pKey - the key entry
//			pValue - the value entry
//------------------------------------------------------------------------------
int IScriptVM::GetKeyValue( HSCRIPT hScope, int nIterator, ScriptVariant_t *pKey, ScriptVariant_t *pValue )
{
	HSQOBJECT KeyResult = { OT_NULL, nullptr };
	HSQOBJECT ValueResult = { OT_NULL, nullptr };

	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
		{
			return -1;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}

	intp nReturnValue;

	sq_pushinteger(m_hVM, nIterator);

	if ( SQ_SUCCEEDED(sq_next(m_hVM,-2) ) )
	{
		sq_getstackobj(m_hVM,-2, &KeyResult );
		sq_getstackobj(m_hVM,-1, &ValueResult );
		sq_addref( m_hVM,&KeyResult );
		sq_addref( m_hVM,&ValueResult );

		ConvertToVariant( KeyResult, pKey );
		ConvertToVariant( ValueResult, pValue );

		sq_pop(m_hVM,2); //pops key and val before the nex iteration

		sq_getinteger(m_hVM, -1, &nReturnValue);
	}
	else
	{
		nReturnValue = -1;
	}
	sq_pop( m_hVM, 1 ); //pops the null iterator
	sq_pop( m_hVM, 1 );
		
	return nReturnValue;
}




//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::GetValue( HSCRIPT hScope, const char *pszKey, ScriptVariant_t *pValue )
{
	HSQOBJECT result = LookupObject( pszKey, hScope );
	if ( ConvertToVariant( result, pValue ) && !sq_isnull( result ) )
	{
		return true;
	}
	__Release( result._type, result._unVal );
	return false;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::ClearValue( HSCRIPT hScope, const char *pszKey )
{
	if ( !hScope )
	{
		sq_pushroottable( m_hVM );
	}
	else
	{
		if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
		{
			return false;
		}
		sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
	}
	sq_pushstring( m_hVM, pszKey, -1 );
	sq_deleteslot( m_hVM, -2, false );
	sq_pop(m_hVM,1);
	return false;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::ReleaseValue( ScriptVariant_t &value )
{
	if ( value.m_type == FIELD_HSCRIPT )
	{
		sq_release( m_hVM, (HSQOBJECT *)value.m_hScript );
		delete ((HSQOBJECT *)value.m_hScript);
	}
	else
	{
		value.Free();
	}
	value.m_type = FIELD_VOID;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::RaiseException( const char *pszExceptionText )
{
	AssignCounted( m_ErrorString, SQObjectPtr( SQString::Create( m_hVM->_sharedstate, pszExceptionText ) ) );
	return true;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
static void DumpValue( HSQUIRRELVM hVM, int indent, std::vector< const void * > &seen )
{
	// The value is at the top of the stack; leaves the stack as it found it.
	SQObjectType type = sq_gettype( hVM, -1 );
	sq_tostring( hVM, -1 );
	const SQChar *pszValue = nullptr;
	sq_getstring( hVM, -1, &pszValue );
	if ( type == OT_TABLE || type == OT_ARRAY )
	{
		HSQOBJECT obj;
		sq_getstackobj( hVM, -2, &obj );
		const void *pId = obj._unVal.pRefCounted;
		sq_pop( hVM, 1 );
		if ( std::ranges::contains( seen, pId ) )
		{
			Msg( "%s (seen)\n", SQTypeToString( type ) );
			return;
		}
		seen.push_back( pId );
		Msg( "{\n" );
		sq_pushnull( hVM );
		while ( SQ_SUCCEEDED( sq_next( hVM, -2 ) ) )
		{
			for ( int i = 0; i <= indent; i++ )
				Msg( "  " );
			sq_push( hVM, -2 );
			sq_tostring( hVM, -1 );
			const SQChar *pszKey = nullptr;
			sq_getstring( hVM, -1, &pszKey );
			Msg( "%s: ", pszKey );
			sq_pop( hVM, 2 );
			DumpValue( hVM, indent + 1, seen );
			sq_pop( hVM, 2 );
		}
		sq_pop( hVM, 1 );
		for ( int i = 0; i < indent; i++ )
			Msg( "  " );
		Msg( "}\n" );
		return;
	}
	Msg( "%s\n", pszValue );
	sq_pop( hVM, 1 );
}

void IScriptVM::DumpState()
{
	std::vector< const void * > seen;
	sq_pushroottable( m_hVM );
	DumpValue( m_hVM, 0, seen );
	sq_pop( m_hVM, 1 );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteState( ks::byte_writer *pBuffer )
{
#ifdef VSQUIRREL_DEBUG_SERIALIZATION
	Msg( "BEGIN WRITE\n" );
#endif
	m_pWriter = pBuffer;
	sq_collectgarbage( m_hVM );

	m_pWriter->write< int >( SAVEVERSION );
	m_pWriter->write< int64 >( (int64)m_iUniqueIdSerialNumber );
	WriteVM( m_hVM );

	m_pWriter = nullptr;

	SQCollectable *t = m_hVM->_sharedstate->_gc_chain;
	while(t) 
	{
		t->UnMark();
		t = t->_next;
	}

	m_PtrMap.clear();
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::ReadState( ks::byte_reader *pBuffer )
{
#ifdef VSQUIRREL_DEBUG_SERIALIZATION
#ifdef VSQUIRREL_DEBUG_SERIALIZATION_HEAPCHK
	g_pMemAlloc->CrtCheckMemory();
	int flags = g_pMemAlloc->CrtSetDbgFlag( _CRTDBG_REPORT_FLAG );
	g_pMemAlloc->CrtSetDbgFlag( flags | _CRTDBG_DELAY_FREE_MEM_DF | _CRTDBG_CHECK_ALWAYS_DF | _CRTDBG_CHECK_CRT_DF );
#endif
	Msg( "BEGIN READ\n" );
#endif

	if ( pBuffer->read< int >() != SAVEVERSION )
	{
		DevMsg( "Incompatible script version\n" );
		return;
	}
	sq_collectgarbage( m_hVM );
	m_pReader = pBuffer;
	uint64 uniqueIdSerialNumber = (uint64)m_pReader->read< int64 >();
	m_iUniqueIdSerialNumber = max( m_iUniqueIdSerialNumber, uniqueIdSerialNumber );
	( pBuffer->read< int >() == OT_THREAD );
	m_PtrMap.emplace( ReadPtr(), m_hVM );
	ReadVM( m_hVM );
	m_pReader = nullptr;
	m_PtrMap.clear();
	sq_collectgarbage( m_hVM );

#ifdef VSQUIRREL_DEBUG_SERIALIZATION_HEAPCHK
	g_pMemAlloc->CrtSetDbgFlag( flags );
#endif
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::RemoveOrphanInstances()
{

}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::SetOutputCallback( ScriptOutputFunc_t pFunc )
{

}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::SetErrorCallback( ScriptErrorFunc_t pFunc )
{

}



//---------------------------------------------------------
// Callbacks
//---------------------------------------------------------
void IScriptVM::PrintFunc(HSQUIRRELVM m_hVM,const SQChar* s,...)
{
	char string[2048];
	va_list		argptr;
	va_start (argptr,s);
	V_vsnprintf (string,sizeof(string),s,argptr);
	va_end (argptr);
	
	Msg( "%s", string );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInteger IScriptVM::ReleaseHook( SQUserPointer p, SQInteger size )
{
	InstanceContext_t *pInstanceContext = (InstanceContext_t *)p;
	pInstanceContext->pClassDesc->m_pfnDestruct( pInstanceContext->pInstance );
	delete pInstanceContext;
	return 0;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInteger IScriptVM::ExternalInstanceReleaseHook( SQUserPointer p, SQInteger size )
{
	InstanceContext_t *pInstanceContext = (InstanceContext_t *)p;
	delete pInstanceContext;
	return 0;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInteger IScriptVM::GetFunctionSignature( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	if ( sa.GetParamCount() != 3 )
	{
		return 0;
	}

	HSQOBJECT hFunction = sa.GetObjectHandle( 2 );
	if ( !sq_isclosure( hFunction ) )
	{
		return 0;
	}

	char result[ 512 ] = {0};
	const char *pszName = sa.GetString( 3 );
	SQClosure *pClosure = hFunction._unVal.pClosure;
	SQFunctionProto *pProto = pClosure->_function;

	V_strcat_safe( result,
		"function " );
	if ( pszName && *pszName )
	{
		V_strcat_safe( result,
			pszName );
	}
	else if ( sq_isstring( pProto->_name ) )
	{
		V_strcat_safe( result,
			pProto->_name._unVal.pString->_val );
	}
	else
	{
		V_strcat_safe( result,
			"<unnamed>" );
	}
	V_strcat_safe( result,
		"(" );

	for ( int i = 1; i < pProto->_nparameters; i++ )
	{
		if ( i != 1 )
		{
			V_strcat_safe( result,
				", " );
		}
		if ( sq_isstring( pProto->_parameters[i] ) )
		{
			V_strcat_safe( result,
				pProto->_parameters[i]._unVal.pString->_val );
		}
		else
		{
			V_strcat_safe( result,
				"arg" );
		}
	}
	V_strcat_safe( result,
		")" );

	result[ sizeof( result ) - 1 ] = 0;
	sa.Return( result );

	return 1;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInteger IScriptVM::GetDeveloper( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	sa.Return( ((IScriptVM *)sq_getsharedforeignptr( hVM ))->developer.GetInt() );
	return 1;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInteger IScriptVM::CallConstructor( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	int nActualParams = sa.GetParamCount();
	ScriptClassDesc_t *pClassDesc = *((ScriptClassDesc_t **)sa.GetUserData( nActualParams ));
	InstanceContext_t *pInstanceContext = new InstanceContext_t;
	pInstanceContext->pInstance = pClassDesc->m_pfnConstruct();
	pInstanceContext->pClassDesc = pClassDesc;
	sq_setinstanceup(hVM, 1, pInstanceContext);
	sq_setreleasehook( hVM, 1, &ReleaseHook );
	return 0;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInteger IScriptVM::TranslateCall( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	int nActualParams = sa.GetParamCount();
	ScriptFunctionBinding_t *pVMScriptFunction = *((ScriptFunctionBinding_t **)sa.GetUserData( nActualParams ));
	int nFormalParams = std::ssize( pVMScriptFunction->m_desc.m_Parameters );
	std::inplace_vector< ScriptVariant_t, 14 > params;
	ScriptVariant_t returnValue;
	bool bCallFree = false;

	params.assign( nFormalParams, {} );

	int i = 0;

	if ( nActualParams )
	{
		int iLimit = std::min( nActualParams, nFormalParams );
		ScriptDataType_t *pCurParamType = pVMScriptFunction->m_desc.m_Parameters.data();
		for ( i = 0; i < iLimit; i++, pCurParamType++ )
		{
			switch ( *pCurParamType )
			{
			case FIELD_FLOAT:		params[i] = sa.GetFloat( i + 2 ); break;
			case FIELD_CSTRING:		params[i] = sa.GetString( i + 2 ); break;
			case FIELD_VECTOR:		
				{
					Vector *pVector = (Vector *)sa.GetInstanceUp( i + 2, TYPETAG_VECTOR );
					if ( pVector )
					{
						params[i] = pVector;
						break;
					}
					else
					{
						sq_throwerror( hVM, "Vector argument expected" );
						return SQ_ERROR;
					}
				}
			case FIELD_INTEGER:		params[i] = sa.GetInt( i + 2 ); break;
			case FIELD_BOOLEAN:		params[i] = sa.GetBool( i + 2 ); break;
			case FIELD_CHARACTER:	params[i] = sa.GetString( i + 2 )[0]; break;
			case FIELD_HSCRIPT:
				{
					HSQOBJECT object = sa.GetObjectHandle( i+2 );
					if ( object._type == OT_NULL)
					{
						params[i] = (HSCRIPT)nullptr;
					}
					else
					{
						HSQOBJECT *pObject = new HSQOBJECT;
						*pObject = object;
						params[i] = (HSCRIPT)pObject;
						params[i].m_flags |= SV_FREE;
						bCallFree = true;
					}
					break;
				}
			default:				break;
			}
		}
	}

#ifdef _DEBUG
	for ( ; i < nFormalParams; i++ )
	{
		contract_assert( params[i].IsNull() );
	}
#endif

	InstanceContext_t *pContext;
	void *pObject;

	if ( pVMScriptFunction->m_flags & SF_MEMBER_FUNC )
	{
		pContext = (InstanceContext_t *)sa.GetInstanceUp(1,0);

		if ( !pContext )
		{
			sq_throwerror( hVM, "Accessed null instance" );
			return SQ_ERROR;
		}

		pObject = pContext->pInstance;

		if ( !pObject )
		{
			sq_throwerror( hVM, "Accessed null instance" );
			return SQ_ERROR;
		}

		if ( pContext->pClassDesc->pHelper )
		{
			pObject = pContext->pClassDesc->pHelper->GetProxied( pObject );
		}

		if ( !pObject )
		{
			sq_throwerror( hVM, "Accessed null instance" );
			return SQ_ERROR;
		}
	}
	else
	{
		pObject = nullptr;
	}

	(*pVMScriptFunction->m_pfnBinding)( pVMScriptFunction->m_pFunction, pObject, params.data(), std::ssize( params ), ( pVMScriptFunction->m_desc.m_ReturnType != FIELD_VOID ) ? &returnValue : nullptr );

	if ( pVMScriptFunction->m_desc.m_ReturnType != FIELD_VOID )
	{
		switch ( returnValue.m_type )
		{
		case FIELD_FLOAT:		sa.Return( (float)returnValue ); break;
		case FIELD_CSTRING:		sa.Return( (const char *)returnValue ); break;
		case FIELD_VECTOR:		
			{
				sq_pushobject( hVM, ((IScriptVM *)sq_getsharedforeignptr( hVM ))->m_hClassVector );
				sq_createinstance( hVM, -1 );
				sq_setinstanceup( hVM, -1, (SQUserPointer)returnValue.m_pVector );
				sq_setreleasehook( hVM, -1, &VectorRelease );
				sq_remove( hVM, -2 );
				break;
			}
		case FIELD_INTEGER:		sa.Return( (int)returnValue ); break;
		case FIELD_BOOLEAN:		sa.Return( (bool)returnValue ); break;
		case FIELD_CHARACTER:	contract_assert( 0 ); sq_pushnull( hVM ); break;
		case FIELD_HSCRIPT:
			{
				if ( returnValue.m_hScript )
				{
					sq_pushobject( hVM, *((HSQOBJECT *)returnValue.m_hScript) );
				}
				else
				{
					sq_pushnull( hVM );
				}
				break;
			}
		default:				sq_pushnull( hVM ); break;
		}
	}

	if ( bCallFree )
	{
		for ( i = 0; i < std::ssize( params ); i++ )
		{
			params[i].Free();
		}
	}

	if ( !sq_isnull( ((IScriptVM *)sq_getsharedforeignptr( hVM ))->m_ErrorString ) )
	{
		if ( sq_isstring( ((IScriptVM *)sq_getsharedforeignptr( hVM ))->m_ErrorString ) )
		{
			sq_throwerror( hVM, ((IScriptVM *)sq_getsharedforeignptr( hVM ))->m_ErrorString._unVal.pString->_val );
		}
		else
		{
			sq_throwerror( hVM, "Internal error" );
		}
		AssignCounted( ((IScriptVM *)sq_getsharedforeignptr( hVM ))->m_ErrorString, _null_ );
		return SQ_ERROR;
	}

	return ( pVMScriptFunction->m_desc.m_ReturnType != FIELD_VOID );
}



//-------------------------------------------------------------
void IScriptVM::QueryContinue( HSQUIRRELVM hVM, SQInteger type, const SQChar *, SQInteger, const SQChar * )
{
	// Squirrel 3 has no way to abort the running script from a hook (the 2.x VM had a query-suspend
	// callback), so an overlong script is reported once and runs to completion.
	if ( type != _SC('l') )
		return;
	IScriptVM *pVM = ((IScriptVM *)sq_getsharedforeignptr( hVM ));
	if ( pVM->m_TimeStartExecute != 0.0f && Plat_FloatTime() - pVM->m_TimeStartExecute > 0.03f )
	{
		DevMsg( "Script running too long\n" );
		// @TODO: Mark the offending closure so that it won't be executed again [5/13/2008 tom]
		pVM->m_TimeStartExecute = 0.0f;
	}
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInteger IScriptVM::InstanceToString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	InstanceContext_t *pContext = (InstanceContext_t *)sa.GetInstanceUp(1,0);
	char szBuf[64];

	if ( pContext && pContext->pInstance && pContext->pClassDesc->pHelper && pContext->pClassDesc->pHelper->ToString( pContext->pInstance, szBuf, std::size( szBuf ) ) )
	{
		sa.Return( szBuf );
	}
	else
	{
		HSQOBJECT hInstance = sa.GetObjectHandle( 1 );
		sq_pushstring( hVM, CFmtStr( "(instance : 0x%p)", (void*)_rawval(hInstance) ), -1 );
	}
	return 1;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInteger IScriptVM::InstanceIsValid( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	InstanceContext_t *pContext = (InstanceContext_t *)sa.GetInstanceUp(1,0);
	sq_pushbool( hVM, ( pContext && pContext->pInstance ) );
	return 1;
}





//-------------------------------------------------------------
//
//-------------------------------------------------------------
HSQOBJECT IScriptVM::CreateClass( ScriptClassDesc_t *pDesc )
{
	int oldtop = sq_gettop(m_hVM);
	sq_pushroottable(m_hVM);
	sq_pushstring(m_hVM,pDesc->m_pszScriptName,-1);
	if (pDesc->m_pBaseDesc)
	{
		sq_pushstring(m_hVM,pDesc->m_pBaseDesc->m_pszScriptName,-1);
		if (SQ_FAILED(sq_get(m_hVM,-3))) 
		{ // Make sure the base exists if specified by baseName.
			sq_settop(m_hVM,oldtop);
			return INVALID_HSQOBJECT;
		}
	}

	if (SQ_FAILED(sq_newclass(m_hVM,pDesc->m_pBaseDesc ? 1 : 0))) 
	{ // Will inherit from base class on stack from sq_get() above.
		sq_settop(m_hVM,oldtop);
		return INVALID_HSQOBJECT;
	}
	HSQOBJECT hObject;
	sq_getstackobj(m_hVM,-1, &hObject);
	sq_addref(m_hVM, &hObject);
	sq_settypetag(m_hVM,-1,pDesc);
	sq_createslot(m_hVM,-3);
	sq_pop(m_hVM,1);
	return hObject;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::RegisterFunctionGuts( ScriptFunctionBinding_t *pScriptFunction, ScriptClassDesc_t *pClassDesc)
{
	char szTypeMask[64];

	if ( std::ssize( pScriptFunction->m_desc.m_Parameters ) > std::size( szTypeMask ) - 1 )
	{
		contract_assert( false && "Too many agruments for script function %s\n" );
		return;
	}

	szTypeMask[0] = '.';
	char *pCurrent = &szTypeMask[1];
	for ( int i = 0; i < std::ssize( pScriptFunction->m_desc.m_Parameters ); i++, pCurrent++ )
	{
		switch ( pScriptFunction->m_desc.m_Parameters[i] )
		{
		case FIELD_CSTRING:	
			*pCurrent = 's';
			break;
		case FIELD_FLOAT:
		case FIELD_INTEGER:
			*pCurrent = 'n';
			break;
		case FIELD_BOOLEAN:
			*pCurrent = 'b';
			break;

		case FIELD_VECTOR:
			*pCurrent = 'x';
			break;

		case FIELD_HSCRIPT:
			*pCurrent = '.';
			break;

		case FIELD_CHARACTER:
		default:
			*pCurrent = FIELD_VOID;
			contract_assert( false && "Not supported" );
			break;
		}
	}
	contract_assert( pCurrent - szTypeMask < std::size( szTypeMask ) - 1 );
	*pCurrent = 0;
	sq_pushstring( m_hVM, pScriptFunction->m_desc.m_pszScriptName, -1 );
	ScriptFunctionBinding_t **pVMScriptFunction = (ScriptFunctionBinding_t **)sq_newuserdata(m_hVM, sizeof(ScriptFunctionBinding_t *));
	*pVMScriptFunction = pScriptFunction;
	sq_newclosure( m_hVM, &TranslateCall, 1 );
	HSQOBJECT hFunction;
	sq_getstackobj( m_hVM, -1, &hFunction );
	sq_setnativeclosurename(m_hVM, -1, pScriptFunction->m_desc.m_pszScriptName );
	sq_setparamscheck( m_hVM, std::ssize( pScriptFunction->m_desc.m_Parameters ) + 1, szTypeMask );
	sq_createslot( m_hVM, -3 );

	if ( developer.GetInt() )
	{
		const char *pszHide = SCRIPT_HIDE;
		if ( !pScriptFunction->m_desc.m_pszDescription || *pScriptFunction->m_desc.m_pszDescription != *pszHide )
		{
			char name[512] = {0};
			char signature[512] = {0};

			if ( pClassDesc )
			{
				V_strcat_safe( name,
					pClassDesc->m_pszScriptName );
				V_strcat_safe( name,
					"::" );
			}

			V_strcat_safe( name,
				pScriptFunction->m_desc.m_pszScriptName );

			V_strcat_safe( signature,
				FieldTypeToString( pScriptFunction->m_desc.m_ReturnType ) );
			V_strcat_safe( signature,
				" " );
			V_strcat_safe( signature,
				name );
			V_strcat_safe( signature,
				"(" );
			for ( int i = 0; i < std::ssize( pScriptFunction->m_desc.m_Parameters ); i++ )
			{
				if ( i != 0 )
				{
					V_strcat_safe( signature,
						", " );
				}

				V_strcat_safe( signature,
					FieldTypeToString( pScriptFunction->m_desc.m_Parameters[i] ) );
			}
			V_strcat_safe( signature,
				")" );

			sq_pushobject( m_hVM, LookupObject( "RegisterFunctionDocumentation", nullptr, false ) );
			sq_pushroottable( m_hVM );
			sq_pushobject( m_hVM, hFunction );
			sq_pushstring( m_hVM, name, -1 );
			sq_pushstring( m_hVM, signature, -1 );
			sq_pushstring( m_hVM, pScriptFunction->m_desc.m_pszDescription, -1 );
			sq_call( m_hVM, 5, false, /*false*/ true );
			sq_pop( m_hVM, 1 );
		}
	}
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::ReleaseScriptObject( HSCRIPT hScript )
{
	if ( hScript )
	{
		HSQOBJECT *pScript = (HSQOBJECT *)hScript;
		sq_release( m_hVM, pScript );
		delete pScript;
	}
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::PushVariant( const ScriptVariant_t &value, bool bCopy)
{
	switch ( value.m_type )
	{
	case FIELD_VOID:		sq_pushnull( m_hVM ); break;
	case FIELD_FLOAT:		sq_pushfloat( m_hVM, value ); break;
	case FIELD_CSTRING:		sq_pushstring( m_hVM, value, strlen( value.m_pszString ) ); break;
	case FIELD_VECTOR:
		{
			// @TODO: should make a pool of these and reuse [4/22/2008 tom]
			sq_pushobject( m_hVM, m_hClassVector );
			sq_createinstance( m_hVM, -1 );
			if ( !bCopy )
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)value.m_pVector );
			}
			else
			{
				sq_setinstanceup( m_hVM, -1, (SQUserPointer)new Vector( *value.m_pVector ) );
				sq_setreleasehook( m_hVM, -1, &VectorRelease );
			}
			sq_remove( m_hVM, -2 );
			break;
		}
	case FIELD_INTEGER:		sq_pushinteger( m_hVM, value ); break;
	case FIELD_BOOLEAN:		sq_pushbool( m_hVM, value.m_bool ); break;
	case FIELD_CHARACTER:	{ char sz[2]; sz[0] = value.m_char; sz[1] = 0; sq_pushstring( m_hVM, sz, 1 ); break; }
	case FIELD_HSCRIPT:		if ( value.m_hScript ) sq_pushobject( m_hVM, *((HSQOBJECT *)value.m_hScript) ); else sq_pushnull( m_hVM ); break;
	}
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::ConvertToVariant( HSQOBJECT object, ScriptVariant_t *pReturn )
{
	switch ( object._type )
	{
	case OT_NULL:		pReturn->m_type = FIELD_VOID; break;
	case OT_INTEGER:	*pReturn = object._unVal.nInteger; break;
	case OT_FLOAT:		*pReturn = object._unVal.fFloat; break;
	case OT_BOOL:		*pReturn = (object._unVal.nInteger != 0); break;
	case OT_STRING:		
		{ 
			int size = object._unVal.pString->_len + 1; 
			pReturn->m_type = FIELD_CSTRING;
			pReturn->m_pszString = new char[size]; 
			memcpy( (void *)pReturn->m_pszString, object._unVal.pString->_val, size ); 
			pReturn->m_flags |= SV_FREE;
		}
		break;
	case OT_INSTANCE:
		{
			SQUserPointer pVector;
			sq_pushobject( m_hVM, object );
			SQRESULT getResult = sq_getinstanceup( m_hVM, -1, &pVector, TYPETAG_VECTOR, SQFalse );
			sq_poptop( m_hVM );
			if ( getResult == SQ_OK )
			{
				pReturn->m_type = FIELD_VECTOR;
				pReturn->m_pVector = new Vector( *((Vector *)pVector) ); 
				pReturn->m_flags |= SV_FREE;
				break;
			}
		}
		// fall through
	default:
		{
			pReturn->m_type = FIELD_HSCRIPT;
			HSQOBJECT *pObject = new HSQOBJECT;
			*pObject = object;
			pReturn->m_hScript = (HSCRIPT)pObject;
		}
	}
	return true;
}

void IScriptVM::WritePtr( const void *p )
{
	m_pWriter->write< uint64 >( reinterpret_cast< std::uintptr_t >( p ) );
}

void *IScriptVM::ReadPtr()
{
	return reinterpret_cast< void * >( static_cast< std::uintptr_t >( m_pReader->read< uint64 >() ) );
}

void IScriptVM::WriteObject( const SQObjectPtr &object )
{
	switch ( object._type )
	{
		case OT_NULL:
			m_pWriter->write< int >(  OT_NULL  ); 
			break;
		case OT_INTEGER:
			m_pWriter->write< int >(  OT_INTEGER  ); 
			m_pWriter->write< int >(  object._unVal.nInteger  );
			break;
		case OT_FLOAT:
			m_pWriter->write< int >(  OT_FLOAT  ); 
			m_pWriter->write< float >(  object._unVal.fFloat );
			break;
		case OT_BOOL:			
			m_pWriter->write< int >(  OT_BOOL  ); 
			m_pWriter->write< int >(  object._unVal.nInteger  );
			break;
		case OT_STRING:			
			m_pWriter->write< int >(  OT_STRING  ); 
			m_pWriter->write< int >(  object._unVal.pString->_len  );
			m_pWriter->write_cstring( object._unVal.pString->_val );	
			break;
		case OT_TABLE:			WriteTable( object._unVal.pTable );					break;
		case OT_ARRAY:			WriteArray( object._unVal.pArray );					break;
		case OT_USERDATA:		WriteUserData( object._unVal.pUserData );			break;
		case OT_CLOSURE:		WriteClosure( object._unVal.pClosure );				break;
		case OT_NATIVECLOSURE:	WriteNativeClosure( object._unVal.pNativeClosure );	break;
		case OT_GENERATOR:		WriteGenerator( object._unVal.pGenerator );			break;
		case OT_USERPOINTER:	WriteUserPointer( object._unVal.pUserPointer );		break;
		case OT_THREAD:			WriteVM( object._unVal.pThread );					break;
		case OT_FUNCPROTO:		WriteFuncProto( object._unVal.pFunctionProto );		break;
		case OT_CLASS:			WriteClass( object._unVal.pClass );					break;
		case OT_INSTANCE:		WriteInstance( object._unVal.pInstance );			break;
		case OT_WEAKREF:		WriteWeakRef( object._unVal.pWeakRef );				break;
		default:				contract_assert( 0 ); break;
	}

#ifdef VSQUIRREL_DEBUG_SERIALIZATION
	SQObjectPtr res;
	m_hVM->ToString( object, res );
	Msg( "%d: %s\n", m_pWriter->tell(),  res._unVal.pString->_val );
#endif
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteVM( SQVM *pVM )
{
	unsigned i;

	m_pWriter->write< int >(  OT_THREAD  );
	WritePtr( pVM );

	if ( pVM->_uiRef & MARK_FLAG )
		return;
	pVM->_uiRef |= MARK_FLAG;

	WriteObject( pVM->_roottable );
	m_pWriter->write< int >(  pVM->_top  );
	m_pWriter->write< int >(  pVM->_stackbase  );
	m_pWriter->write< unsigned >(  pVM->_stack.size()  );
	for( i = 0; i < pVM->_stack.size(); i++ ) 
	{
		WriteObject( pVM->_stack[i] );
	}
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteArray( SQArray *pArray )
{
	m_pWriter->write< int >(  OT_ARRAY  );
	WritePtr( pArray );

	if ( pArray->_uiRef & MARK_FLAG )
		return;
	pArray->_uiRef |= MARK_FLAG;

	int len = pArray->_values.size();
	m_pWriter->write< int >(  len  );
	for ( int i = 0; i < len; i++ )
		WriteObject( pArray->_values[i] );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteTable( SQTable *pTable )
{
	m_pWriter->write< int >(  OT_TABLE  );
	WritePtr( pTable );

	if ( pTable->_uiRef & MARK_FLAG )
		return;
	pTable->_uiRef |= MARK_FLAG;

	m_pWriter->write< int >(  pTable->_delegate != nullptr  );
	if ( pTable->_delegate )
	{
		WriteObject( pTable->_delegate );
	}

	int len = (int)pTable->CountUsed();
	m_pWriter->write< int >(  len  );
	SQObjectPtr refpos, key, val;
	SQInteger idx;
	while ( ( idx = pTable->Next( false, refpos, key, val ) ) >= 0 )
	{
		WriteObject( key );
		WriteObject( val );
		refpos = idx;
	}
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteClass( SQClass *pClass )
{
	m_pWriter->write< int >(  OT_CLASS  );
	WritePtr( pClass );

	if ( !pClass || ( pClass->_uiRef & MARK_FLAG ) )
		return;
	pClass->_uiRef |= MARK_FLAG;

	bool bIsNative = ( pClass->_typetag != nullptr );
	unsigned i;
	if ( !bIsNative )
	{
		for( i = 0; i < pClass->_methods.size(); i++) 
		{
			if ( sq_isnativeclosure( pClass->_methods[i].val ) )
			{
				bIsNative = true;
				break;
			}
		}
	}
	m_pWriter->write< int >(  bIsNative  );
	if ( !bIsNative )
	{
		m_pWriter->write< int >(  pClass->_base != nullptr  );
		if ( pClass->_base )
		{
			WriteObject( pClass->_base );
		}

		WriteObject( pClass->_members );
		WriteObject( pClass->_attributes );
		m_pWriter->write< int >(  pClass->_defaultvalues.size()  );
		for( i = 0; i< pClass->_defaultvalues.size(); i++) 
		{
			WriteObject(pClass->_defaultvalues[i].val);
			WriteObject(pClass->_defaultvalues[i].attrs);
		}
		m_pWriter->write< int >(  pClass->_methods.size()  );
		for( i = 0; i < pClass->_methods.size(); i++) 
		{
			WriteObject(pClass->_methods[i].val);
			WriteObject(pClass->_methods[i].attrs);
		}
		m_pWriter->write< int >(  (int)std::size( pClass->_metamethods )  );
		for( i = 0; i < std::size( pClass->_metamethods ); i++) 
		{
			WriteObject(pClass->_metamethods[i]);
		}
	}
	else
	{
		if ( pClass->_typetag )
		{
			if ( pClass->_typetag == TYPETAG_VECTOR )
			{
				m_pWriter->write_cstring( "Vector" );
			}
			else
			{
				ScriptClassDesc_t *pDesc = (ScriptClassDesc_t *)pClass->_typetag;
				m_pWriter->write_cstring( ks::nz( pDesc->m_pszScriptName ) );
			}
		}
		else
		{
			// Have to grovel for the name
			SQObjectPtr key;
			if ( FindKeyForObject( m_hVM->_roottable, pClass, key ) )
			{
				m_pWriter->write_cstring( key._unVal.pString->_val );
			}
			else
			{
				contract_assert( 0 );
				m_pWriter->write_cstring( "" );
			}
		}
	}
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteInstance( SQInstance *pInstance )
{
	m_pWriter->write< int >(  OT_INSTANCE  );
	WritePtr( pInstance );

	if ( pInstance->_uiRef & MARK_FLAG )
		return;
	pInstance->_uiRef |= MARK_FLAG;

	WriteObject( pInstance->_class );

	unsigned nvalues = pInstance->_class->_defaultvalues.size();
	m_pWriter->write< int >(  nvalues  );
	for ( unsigned i =0; i< nvalues; i++ ) 
	{
		WriteObject( pInstance->_values[i] );
	}

	WritePtr( pInstance->_class->_typetag );

	if ( pInstance->_class->_typetag )
	{
		if ( pInstance->_class->_typetag == TYPETAG_VECTOR )
		{
			Vector *pVector = (Vector *)pInstance->_userpointer;
			m_pWriter->write< float >(  pVector->x  );
			m_pWriter->write< float >(  pVector->y  );
			m_pWriter->write< float >(  pVector->z  );
		}
		else
		{
			InstanceContext_t *pContext = ((InstanceContext_t *)pInstance->_userpointer);
			WriteObject( pContext->name );
			WritePtr( pContext->pInstance );
		}
	}
	else
	{
		WriteUserPointer( nullptr );
	}
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteGenerator( SQGenerator *pGenerator )
{
	ExecuteOnce( [&]{ Msg( "Save load of generators not well tested. caveat emptor\n" ); } );
	WriteObject( SQObjectPtr( pGenerator->_closure ) );

	m_pWriter->write< int >(  OT_GENERATOR  );
	WritePtr( pGenerator );

	if ( pGenerator->_uiRef & MARK_FLAG )
		return;
	pGenerator->_uiRef |= MARK_FLAG;
	
	WriteObject( SQObjectPtr( pGenerator->_closure ) );
	m_pWriter->write< int >(  pGenerator->_stack.size()  );
	for(SQUnsignedInteger i = 0; i < pGenerator->_stack.size(); i++) WriteObject(pGenerator->_stack[i]);
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteClosure( SQClosure *pClosure )
{
	m_pWriter->write< int >(  OT_CLOSURE  );
	WritePtr( pClosure );
	if ( pClosure->_uiRef & MARK_FLAG )
		return;
	pClosure->_uiRef |= MARK_FLAG;

	WriteObject( SQObjectPtr( pClosure->_function ) );
	WriteObject( WeakRefObject( pClosure->_env ) );
	WriteObject( WeakRefObject( pClosure->_root ) );
	WriteObject( pClosure->_base ? SQObjectPtr( pClosure->_base ) : SQObjectPtr() );

	const SQInteger nOuter = pClosure->_function->_noutervalues;
	m_pWriter->write< int >(  (int)nOuter  );
	for( SQInteger i = 0; i < nOuter; i++ ) WriteObject(pClosure->_outervalues[i]);
	const SQInteger nDefaults = pClosure->_function->_ndefaultparams;
	m_pWriter->write< int >(  (int)nDefaults  );
	for( SQInteger i = 0; i < nDefaults; i++ ) WriteObject(pClosure->_defaultparams[i]);
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteNativeClosure( SQNativeClosure *pNativeClosure )
{
	m_pWriter->write< int >(  OT_NATIVECLOSURE  );
	WritePtr( pNativeClosure );

	if ( pNativeClosure->_uiRef & MARK_FLAG )
		return;
	pNativeClosure->_uiRef |= MARK_FLAG;

	WriteObject( pNativeClosure->_name );
	return;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteUserData( SQUserData *pUserData )
{
	m_pWriter->write< int >(  OT_USERDATA  );
	WritePtr( pUserData );

	if ( pUserData->_uiRef & MARK_FLAG )
		return;
	pUserData->_uiRef |= MARK_FLAG;
	
	// Need to call back or something. Unsure, TBD. [4/3/2008 tom]
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteUserPointer( SQUserPointer pUserPointer )
{
	m_pWriter->write< int >(  OT_USERPOINTER  );
	// Need to call back or something. Unsure, TBD. [4/3/2008 tom]
	WritePtr( pUserPointer );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInteger IScriptVM::SqWriteFunc(SQUserPointer up,SQUserPointer data, SQInteger size)
{
	IScriptVM *pThis = (IScriptVM *)up;
	pThis->m_pWriter->write_bytes( data, size );
	return size;
}

void IScriptVM::WriteFuncProto( SQFunctionProto *pFuncProto )
{
	m_pWriter->write< int >(  OT_FUNCPROTO  );
	WritePtr( pFuncProto );

	// Using the map to track these as they're not collectables
	if ( !m_PtrMap.emplace( pFuncProto, pFuncProto ).second )
	{
		return;
	}

	pFuncProto->Save( m_hVM, this, &SqWriteFunc );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::WriteWeakRef( SQWeakRef *pWeakRef )
{
	m_pWriter->write< int >(  OT_WEAKREF  );
	WriteObject( pWeakRef->_obj );
}



//--------------------------------------------------------
template <typename T>
bool IScriptVM::BeginRead( T **ppOld, T **ppNew )
{
	*ppOld = (T *)ReadPtr();
	if ( *ppOld )
	{
		if ( void **pNew = ks::find_ptr( m_PtrMap, *ppOld ) )
		{
			*ppNew = (T*)*pNew;
			return false;
		}
	}
	*ppNew = nullptr;
	return true;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::MapPtr( void *pOld, void *pNew )
{
	contract_assert( !m_PtrMap.contains( pOld ) );
	m_PtrMap.emplace( pOld, pNew );
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::ReadObject( SQObjectPtr &objectOut, const char *pszName)
{
	SQObject object;
	bool bResult = true;
	object._type = (SQObjectType)m_pReader->read< int >();
	if ( _RAW_TYPE(object._type) < _RT_TABLE )
	{
		switch ( object._type )
		{
		case OT_NULL:
			object._unVal.pUserPointer = 0;
			break;
		case OT_INTEGER:
			object._unVal.nInteger = m_pReader->read< int >();
			break;
		case OT_FLOAT:
			object._unVal.fFloat = m_pReader->read< float >();
			break;
		case OT_BOOL:			
			object._unVal.nInteger = m_pReader->read< int >();
			break;
		case OT_STRING:
			{
				int len = m_pReader->read< int >();
				ks::ScratchArena<> scratch;
				char *pString = (char *)scratch.AllocBytes( len + 1 );
				m_pReader->read_cstring( pString, len + 1 );
				pString[len] = 0;
				object._unVal.pString = SQString::Create( m_hVM->_sharedstate, pString, len );
				break;
			}
		default:
			contract_assert( 0 );
			break;
		}
	}
	else
	{
		switch ( object._type )
		{
		case OT_TABLE:
			{
				object._unVal.pTable = ReadTable();
				break;
			}
		case OT_ARRAY:			
			{
				object._unVal.pArray = ReadArray();
				break;
			}
		case OT_USERDATA:
			{
				object._unVal.pUserData = ReadUserData();			
				break;
			}
		case OT_CLOSURE:
			{
				object._unVal.pClosure = ReadClosure();
				break;
			}
		case OT_NATIVECLOSURE:	
			{
				object._unVal.pNativeClosure = ReadNativeClosure();
				break;
			}
		case OT_GENERATOR:
			{
				object._unVal.pGenerator = ReadGenerator();
				break;
			}
		case OT_USERPOINTER:
			{
				object._unVal.pUserPointer = ReadUserPointer();
				break;
			}
		case OT_THREAD:			
			{
				object._unVal.pThread = ReadVM();
				break;
			}
		case OT_FUNCPROTO:
			{
				object._unVal.pFunctionProto = ReadFuncProto();
				break;
			}
		case OT_CLASS:			
			{
				object._unVal.pClass = ReadClass();			
				break;
			}
		case OT_INSTANCE:
			{
				object._unVal.pInstance = ReadInstance();
				if ( !object._unVal.pInstance )
				{
					// Look for a match in the current root table
					HSQOBJECT hExistingObject = LookupObject( pszName, nullptr, false );
					if ( sq_isinstance( hExistingObject ) )
					{
						object._unVal.pInstance = hExistingObject._unVal.pInstance;	
					}
				}
				break;
			}
		case OT_WEAKREF:		
			{
				object._unVal.pWeakRef = ReadWeakRef();
				break;
			}
		default:				
			{
				object._unVal.pUserPointer = nullptr;
				contract_assert( 0 );
			}
		}
		if ( !object._unVal.pUserPointer )
		{
			DevMsg( "Failed to restore a Squirrel object of type %s\n", SQTypeToString( object._type ) );
			object._type = OT_NULL;
			bResult = false;
		}
	}

#ifdef VSQUIRREL_DEBUG_SERIALIZATION
	lastType = object._type;
	SQObjectPtr res;
	if ( ISREFCOUNTED(object._type) )
	{
		SQ_VALIDATE_REF_COUNT( object._unVal.pRefCounted );
		object._unVal.pRefCounted->_uiRef++;
	}
	m_hVM->ToString( object, res );
	if ( ISREFCOUNTED(object._type) )
	{
		object._unVal.pRefCounted->_uiRef--;
		SQ_VALIDATE_REF_COUNT( object._unVal.pRefCounted );
	}
	Msg( "%d: %s [%d]\n", m_pReader->tell(),  res._unVal.pString->_val, ( ISREFCOUNTED(object._type) ) ? object._unVal.pRefCounted->_uiRef : -1 );
#ifdef VSQUIRREL_DEBUG_SERIALIZATION_HEAPCHK
	_heapchk();
#endif
#endif
	objectOut = object;
	return bResult;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQVM *IScriptVM::ReadVM()
{
	SQVM *pVM = sq_newthread( m_hVM, MIN_STACK_OVERHEAD + 2 );
	m_hVM->Pop();
	return pVM;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
void IScriptVM::ReadVM( SQVM *pVM )
{
	unsigned i;

	ReadObject( pVM->_roottable );
	pVM->_top = m_pReader->read< int >();
	pVM->_stackbase  =  m_pReader->read< int >();
	unsigned stackSize = m_pReader->read< unsigned >();
	pVM->_stack.resize( stackSize );
	for( i = 0; i < pVM->_stack.size(); i++ ) 
	{
		ReadObject( pVM->_stack[i] );
	}
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQTable *IScriptVM::ReadTable()
{
	SQTable *pOld;
	SQTable *pTable;

	if ( !BeginRead( &pOld, &pTable ) )
	{
		return pTable;
	}

	pTable = SQTable::Create(_ss(m_hVM), 0);

	MapPtr( pOld, pTable );

	if ( m_pReader->read< int >() )
	{
		SQObjectPtr delegate;
		ReadObject( delegate );
		pTable->SetDelegate( delegate._unVal.pTable );
	}
	else
	{
		pTable->_delegate = nullptr;
	}
	int n = m_pReader->read< int >();
	while ( n-- )
	{
		SQObjectPtr key, value;
		ReadObject( key );
		if ( !ReadObject( value, ( key._type == OT_STRING ) ? key._unVal.pString->_val : nullptr ) )
		{
			DevMsg( "Failed to read Squirrel table entry %s\n", ( key._type == OT_STRING ) ? key._unVal.pString->_val : SQTypeToString( key._type ) );
		}
		if ( key._type != OT_NULL )
		{
			pTable->NewSlot( key, value );
		}
	}
	return pTable;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQArray *IScriptVM::ReadArray()
{
	SQArray *pOld;
	SQArray *pArray;
	if ( !BeginRead( &pOld, &pArray ) )
	{
		return pArray;
	}

	pArray = SQArray::Create(_ss(m_hVM), 0);

	MapPtr( pOld, pArray );

	int n = m_pReader->read< int >();
	pArray->Reserve( n );

	while ( n-- )
	{
		SQObjectPtr value;
		ReadObject( value );
		pArray->Append( value );
	}
	return pArray;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQClass *IScriptVM::ReadClass()
{
	SQClass *pOld;
	SQClass *pClass;
	if ( !BeginRead( &pOld, &pClass ) )
	{
		return pClass;
	}

	SQClass *pBase = nullptr;
 		bool bIsNative = !!m_pReader->read< int >();
	// If it's not a C++ defined type...
	if ( !bIsNative )
	{
		if ( m_pReader->read< int >() )
		{
			SQObjectPtr base;
			ReadObject( base );
			pBase = base._unVal.pClass;
		}

		SQClass *pClass = SQClass::Create( _ss(m_hVM), pBase );
		MapPtr( pOld, pClass );

		SQObjectPtr members;
		ReadObject( members );
		pClass->_members->Release();
		pClass->_members = members._unVal.pTable;
		__ObjAddRef( members._unVal.pTable );

		ReadObject( pClass->_attributes );
		unsigned i, n;

		n = m_pReader->read< unsigned >();
		pClass->_defaultvalues.resize( n );
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pClass->_defaultvalues[i].val);
			ReadObject(pClass->_defaultvalues[i].attrs);
		}

		n = m_pReader->read< unsigned >();
		pClass->_methods.resize( n );
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pClass->_methods[i].val);
			ReadObject(pClass->_methods[i].attrs);
		}

		n = m_pReader->read< unsigned >();
		for ( i = 0; i < n; i++ ) 
		{
			SQObjectPtr metamethod;
			ReadObject( metamethod );
			if ( i < std::size( pClass->_metamethods ) )
				pClass->_metamethods[i] = metamethod;
		}
		return pClass;
	}
	else
	{
		ks::ScratchArena<> scratch;
		char *pszName = (char *)scratch.AllocBytes( 1024 );
		m_pReader->read_cstring( pszName, 1024 );
		pszName[1023] = 0;

		SQObjectPtr value;
		if ( m_hVM->_roottable._unVal.pTable->Get( SQString::Create( _ss(m_hVM ), pszName ), value ) && sq_isclass( value ) )
		{
			MapPtr( pOld, value._unVal.pClass );
			return value._unVal.pClass;
		}
		MapPtr( pOld, nullptr );
	}
	return nullptr;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInstance *IScriptVM::ReadInstance()
{
	SQInstance *pOld;
	SQInstance *pInstance;
	if ( !BeginRead( &pOld, &pInstance ) )
	{
		return pInstance;
	}

	SQObjectPtr pClass;
	ReadObject( pClass );

	unsigned i, n;
	if ( pClass._unVal.pClass )
	{
		pInstance = SQInstance::Create( _ss(m_hVM), pClass._unVal.pClass );

		n = m_pReader->read< unsigned >();
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pInstance->_values[i]);
		}
		ReadPtr(); // ignored in this path
		if ( pInstance->_class->_typetag )
		{
			if ( pInstance->_class->_typetag == TYPETAG_VECTOR )
			{
				Vector *pValue = new Vector;
				pValue->x = m_pReader->read< float >();
				pValue->y = m_pReader->read< float >();
				pValue->z = m_pReader->read< float >();
				pInstance->_userpointer = pValue;
			}
			else
			{
				InstanceContext_t *pContext = new InstanceContext_t;
				pContext->pInstance = nullptr;
				ReadObject( pContext->name );
				pContext->pClassDesc = (ScriptClassDesc_t *)( pInstance->_class->_typetag );
				void *pOldInstance = ReadPtr();
				if ( sq_isstring(pContext->name) )
				{
					char *pszName = pContext->name._unVal.pString->_val;
					if ( pContext->pClassDesc->pHelper )
					{
						HSQOBJECT *pInstanceHandle = new HSQOBJECT;
						pInstanceHandle->_type = OT_INSTANCE;
						pInstanceHandle->_unVal.pInstance = pInstance;
						pContext->pInstance = pContext->pClassDesc->pHelper->BindOnRead( (HSCRIPT)pInstanceHandle, pOldInstance, pszName );
						if ( pContext->pInstance )
						{
							SQ_VALIDATE_REF_COUNT( pInstance );
							pInstance->_uiRef++;
							sq_addref( m_hVM, pInstanceHandle );
							pInstance->_uiRef--;
							SQ_VALIDATE_REF_COUNT( pInstance );
						}
						else
						{
							delete pInstanceHandle;
						}
					}

					if ( !pContext->pInstance )
					{
						// Look for a match in the current root table
						HSQOBJECT hExistingObject = LookupObject( pszName, nullptr, false );
						if ( sq_isinstance(hExistingObject) && hExistingObject._unVal.pInstance->_class == pInstance->_class )
						{
							delete pInstance;
							return hExistingObject._unVal.pInstance;	
						}

						pContext->pInstance = nullptr;
					}
				}
				pInstance->_userpointer = pContext;
			}
		}
		else 
		{
			( m_pReader->read< int >() == OT_USERPOINTER );
			pInstance->_userpointer = ReadUserPointer();
			contract_assert( pInstance->_userpointer == nullptr );
		}

		MapPtr( pOld, pInstance );
	}
	else
	{
		MapPtr( pOld, nullptr );
		n = m_pReader->read< unsigned >();
		for ( i = 0; i < n; i++ ) 
		{
			SQObjectPtr ignored;
			ReadObject(ignored);
		}
		void *pOldTypeTag = ReadPtr(); // ignored in this path

		if ( pOldTypeTag )
		{
			if ( pOldTypeTag == TYPETAG_VECTOR )
			{
				m_pReader->read< float >();
				m_pReader->read< float >();
				m_pReader->read< float >();
			}
			else
			{
				SQObjectPtr ignored;
				ReadObject( ignored );
				ReadPtr();
			}
		}
		else 
		{
			( m_pReader->read< int >() == OT_USERPOINTER );
			ReadUserPointer();
		}
		pInstance = nullptr;
	}
	return pInstance;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQGenerator *IScriptVM::ReadGenerator()
{
	SQGenerator *pOld;
	SQGenerator *pGenerator;
	if ( !BeginRead( &pOld, &pGenerator ) )
	{
		return pGenerator;
	}

	SQObjectPtr closure;
	ReadObject( closure );

	pGenerator = SQGenerator::Create( _ss(m_hVM), closure._unVal.pClosure );
	MapPtr( pOld, pGenerator );

	unsigned i, n;
	n = m_pReader->read< unsigned >();
	pGenerator->_stack.resize( n );
	for ( i = 0; i < n; i++ ) 
	{
		ReadObject(pGenerator->_stack[i]);
	}
	return pGenerator;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQClosure *IScriptVM::ReadClosure()
{
	SQClosure *pOld;
	SQClosure *pClosure;
	if ( !BeginRead( &pOld, &pClosure ) )
	{
		return pClosure;
	}

	SQObjectPtr proto;
	ReadObject( proto );
	SQObjectPtr env, root, base;
	ReadObject( env );
	ReadObject( root );
	ReadObject( base );
	pClosure = SQClosure::Create( _ss(m_hVM), proto._unVal.pFunctionProto, ( sq_type( root ) == OT_WEAKREF ) ? root._unVal.pWeakRef : _table( m_hVM->_roottable )->GetWeakRef( OT_TABLE ) );
	MapPtr( pOld, pClosure );

	if ( sq_type( env ) == OT_WEAKREF )
	{
		pClosure->_env = env._unVal.pWeakRef;
		__ObjAddRef( pClosure->_env );
	}
	if ( sq_type( base ) == OT_CLASS )
	{
		pClosure->_base = base._unVal.pClass;
		__ObjAddRef( pClosure->_base );
	}

	unsigned i, n;
	n = m_pReader->read< unsigned >();
	contract_assert( (SQInteger)n == pClosure->_function->_noutervalues );
	for ( i = 0; i < n; i++ ) 
	{
		SQObjectPtr value;
		ReadObject( value );
		if ( (SQInteger)i < pClosure->_function->_noutervalues )
			pClosure->_outervalues[i] = value;
	}

	n = m_pReader->read< unsigned >();
	contract_assert( (SQInteger)n == pClosure->_function->_ndefaultparams );
	for ( i = 0; i < n; i++ ) 
	{
		SQObjectPtr value;
		ReadObject( value );
		if ( (SQInteger)i < pClosure->_function->_ndefaultparams )
			pClosure->_defaultparams[i] = value;
	}

	return pClosure;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQNativeClosure *IScriptVM::ReadNativeClosure()
{
	SQNativeClosure *pOld;
	SQNativeClosure *pClosure;
	if ( !BeginRead( &pOld, &pClosure ) )
	{
		return pClosure;
	}

	SQObjectPtr name;
	ReadObject( name );
	SQObjectPtr value;
	if ( m_hVM->_roottable._unVal.pTable->Get( name, value ) && sq_isnativeclosure(value) )
	{
		MapPtr( pOld, value._unVal.pNativeClosure );
		return value._unVal.pNativeClosure;
	}
	MapPtr( pOld, nullptr );
	return nullptr; // @TBD [4/15/2008 tom]
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQUserData *IScriptVM::ReadUserData()
{
	ReadPtr();
	return nullptr; // @TBD [4/15/2008 tom]
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQUserPointer *IScriptVM::ReadUserPointer()
{
	ReadPtr();
	return nullptr; // @TBD [4/15/2008 tom]
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQInteger IScriptVM::SqReadFunc(SQUserPointer up,SQUserPointer data, SQInteger size)
{
 		IScriptVM *pThis = (IScriptVM *)up;
 		pThis->m_pReader->read_bytes( data, size );
 		return size;
 	}


 
//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQFunctionProto *IScriptVM::ReadFuncProto()
{
	SQFunctionProto *pOld;
	SQFunctionProto *pResult;
	if ( !BeginRead( &pOld, &pResult ) )
	{
		return pResult;
	}

	SQObjectPtr result;
	SQFunctionProto::Load( m_hVM, this, &SqReadFunc, result );
	pResult = result._unVal.pFunctionProto;
	SQ_VALIDATE_REF_COUNT( pResult );
	pResult->_uiRef++;
	result.Null();
	pResult->_uiRef--;
	SQ_VALIDATE_REF_COUNT( pResult );
	MapPtr( pOld, pResult );
	return pResult;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
SQWeakRef *IScriptVM::ReadWeakRef( )
{
	SQObjectPtr obj;
	ReadObject( obj );
	if ( !obj._unVal.pRefCounted )
	{
		return nullptr;
	}

	// Need to up ref count if read order has weak ref loading first
	contract_assert( ISREFCOUNTED(obj._type) );
	SQRefCounted *pRefCounted = obj._unVal.pRefCounted;
	SQ_VALIDATE_REF_COUNT( pRefCounted );
	pRefCounted->_uiRef++;

	SQWeakRef *pResult = obj._unVal.pRefCounted->GetWeakRef( obj._type );

	obj.Null();
	pRefCounted->_uiRef--;
	SQ_VALIDATE_REF_COUNT( pRefCounted );

	return pResult;
}



//-------------------------------------------------------------
//
//-------------------------------------------------------------
bool IScriptVM::FindKeyForObject( const SQObjectPtr &table, void *p, SQObjectPtr &key )
{
	SQTable *pTable = table._unVal.pTable;
	SQObjectPtr refpos, k, v;
	SQInteger idx;
	while ( ( idx = pTable->Next( false, refpos, k, v ) ) >= 0 )
	{
		refpos = idx;
		if ( v._unVal.pUserPointer == p )
		{
			key = k;
			return true;
		}
		if ( sq_istable( v ) )
		{
			if ( FindKeyForObject( v, p, key ) )
			{
				return true;
			}
		}
	}
	return false;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

IScriptVM *ScriptCreateSquirrelVM()
{
	return new IScriptVM;
}

void ScriptDestroySquirrelVM( IScriptVM *pVM )
{
	delete pVM;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
