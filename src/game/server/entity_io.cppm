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
#include "bone_setup.h"
#include "BaseAnimatingOverlay.h"
#include "iservernetworkable.h"
#include "baseplayer_shared.h"
#include "localflexcontroller.h"
#include "shattersurfacetypes.h"
#include "modelentities.h"
#include "cached_file_data.h"
#include "ihandleentity.h"
#include "datamodel/dmattributetypes.h"
#include "vote_controller.h"
#include "vphysics/constraints.h"
#include "basecombatweapon_shared.h"
#include "env_debughistory.h"
#include "soundflags.h"
#include "eventlist.h"
#include "bspflags.h"
#include "networkstringtabledefs.h"
#include "ispsharedmemory.h"
#include "stringregistry.h"
#include "vphysics/vehicles.h"
#include "tier2/resourceprecacher.h"
#include "trains.h"
#include "isaverestore.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "dt_utlvector_common.h"
#include "reflect_sendtable.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "gamestringpool.h"
#include "props_shared.h"
#include "bone_accessor.h"

module ks.server:entity_io;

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
import ks.game.iplayeranimstate;
import ks.math.vector2d;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.game.igamemovement;
import ks.game.postprocess_shared;
import ks.game.beam_flags;
import ks.tier1.fixed_pool;
import ks.tier1.envelope;
import ks.core.tslist;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import ks.tier1.registry;
import :core_types;
import :entity_core;
import :entity_handle;
import :shared_defs;

using namespace ::ks::reflect;

//-----------------------------------------------------------------------------
// Purpose: Used to request a value, or a set of values, from a set of entities.
//			used when a multi-input variable needs to refresh it's inputs
//-----------------------------------------------------------------------------
class CMultiInputVar
{
public:
	CMultiInputVar() : m_InputList(nullptr) {}
	~CMultiInputVar();

	struct inputitem_t
	{
		variant_t value;	// local copy of variable (maybe make this a variant?) 
		int	outputID;		// the ID number of the output that sent this
		inputitem_t *next;

		// allocate and free from MPool memory
		static void *operator new( std::size_t stAllocBlock );	
		static void *operator new( std::size_t stAllocateBlock, int nBlockUse, const char *pFileName, int nLine );
		static void operator delete( void *pMem );
		static void operator delete( void *pMem, int nBlockUse, const char *pFileName, int nLine ) { operator delete(pMem); }
	};

	inputitem_t *m_InputList;	// list of data
	int m_bUpdatedThisFrame;

	void AddValue( variant_t newVal, int outputID );
	
	DECLARE_SIMPLE_DATADESC();
};


// useful typedefs for allowed output data types
typedef CEntityOutputTemplate<variant_t,FIELD_INPUT>		COutputVariant;

typedef CEntityOutputTemplate<string_t,FIELD_STRING>		COutputString;

typedef CEntityOutputTemplate<EHANDLE,FIELD_EHANDLE>		COutputEHANDLE;

typedef CEntityOutputTemplate<Vector,FIELD_VECTOR>			COutputVector;

typedef CEntityOutputTemplate<Vector,FIELD_POSITION_VECTOR>	COutputPositionVector;

typedef CEntityOutputTemplate<color32,FIELD_COLOR32>		COutputColor32;

// gcc ice: the outputs are a closed set, instantiated once in buttons.cpp. Otherwise GCC 17 streams some TUs'
// typedef variants of a lazily instantiated specialization incomplete, which breaks LTO.
extern template class CEntityOutputTemplate<variant_t,FIELD_INPUT>;

extern template class CEntityOutputTemplate<int,FIELD_INTEGER>;

extern template class CEntityOutputTemplate<float,FIELD_FLOAT>;

extern template class CEntityOutputTemplate<string_t,FIELD_STRING>;

extern template class CEntityOutputTemplate<EHANDLE,FIELD_EHANDLE>;

extern template class CEntityOutputTemplate<color32,FIELD_COLOR32>;



//
// A variant class for use in response rule contexts.
// It provides implicit conversion between types.
// So, you can construct it as a string, but fetch it
// as an int, and so on.
// It caches these conversions to make them faster afterwards.
// If you construct from a string, it will make a copy of 
// that string, so it's okay to pass in extemporaneous stack strings.
//
class coerciblevariant_t
{
	// each of the types we store
	bool bVal;
	int iVal;
	float flVal;
	char * szVal; // generally this one is only computed on demand (because it eats memory)
	CHandle<CBaseEntity> eVal; // this can't be in the union because it has a constructor.

	// my native type -- but I can be implicitly converted to others.
	fieldtype_t fieldType;

	// store which types have been initialized
	enum 
	{
		kINIT_BOOLEAN = ( 1 << 0 ),
		kINIT_INT	  = ( 1 << 1 ),
		kINIT_FLOAT	  = ( 1 << 2 ),
		kINIT_STRING  = ( 1 << 3 ),
		kINIT_EHANDLE = ( 1 << 4 ),
	};
	unsigned int m_bvInitFields; 

	enum
	{
		DEFAULT_VARIANT_STRING_SIZE = 64 // how big my allocated strings are, when I make them.
	};

public:

	// constructor
	coerciblevariant_t() : fieldType(FIELD_VOID), iVal(0), bVal(false), szVal(nullptr), flVal(0), m_bvInitFields(0) {}
	~coerciblevariant_t();
	// assignment ctors (private because not used yet, please don't use them
private:
	coerciblevariant_t(const coerciblevariant_t &src);
	coerciblevariant_t& operator=(const coerciblevariant_t &src);
public:

	// convenience constructors
	coerciblevariant_t( bool b );
	coerciblevariant_t( const char * str );
	coerciblevariant_t( int i );
	coerciblevariant_t( float f );
	coerciblevariant_t( const EHANDLE &handle );
	coerciblevariant_t( CBaseEntity *ent );

	inline bool Bool( void ) ;// const						{ return( fieldType == FIELD_BOOLEAN ) ? bVal : false; }
	const char *String( void ) ;// const				{ return( fieldType == FIELD_STRING ) ? STRING(iszVal) : ToString(); }
	inline int Int( void ) ;// const						{ return( fieldType == FIELD_INTEGER ) ? iVal : 0; }
	inline float Float( void ) ;// const					{ return( fieldType == FIELD_FLOAT ) ? flVal : 0; }
	inline const CHandle<CBaseEntity> &Entity(void) ;// const;

	fieldtype_t FieldType( void ) { return fieldType; }

	void SetBool( bool b );
	void SetString( const char * str );
	void SetInt( int val );
	void SetFloat( float val );
	void SetEntity( CBaseEntity *val );

protected:

	// from my native type, make a float value if possible
	float ConvertFloat() const;

	// from my native type, make an int value if possible
	int ConvertInt() const;

	// from my native type, make a bool value if possible
	bool ConvertBool() const;

	// from my native type, make an entity if possible, NULL otherwise
	CBaseEntity * ConvertEntity() const;

private: 
	// zero out my contents -- called at top of each Set
	inline void Void( void );
};

// mark me as having no conversions, dump the string
// if there is one
void coerciblevariant_t::Void( void )
{
	m_bvInitFields = 0;

	if (szVal)
	{
		delete[] szVal;
		szVal = nullptr;
	}
}

// get my bool contents
bool coerciblevariant_t::Bool( void )
{
	if ( (m_bvInitFields & kINIT_BOOLEAN) == 0 )
	{
		// we need to convert
		bVal = ConvertBool();
		m_bvInitFields |= kINIT_BOOLEAN ;
	}

	return bVal;
}

// get my int contents
int coerciblevariant_t::Int( void )
{
	if ( (m_bvInitFields & kINIT_INT) == 0 )
	{
		// we need to convert
		iVal = ConvertInt();
		m_bvInitFields |= kINIT_INT ;
	}

	return iVal;
}

// get my float contents
float coerciblevariant_t::Float( void )
{
	if ( (m_bvInitFields & kINIT_FLOAT) == 0 )
	{
		// we need to convert
		flVal = ConvertFloat();
		m_bvInitFields |= kINIT_FLOAT ;
	}

	return flVal;
}

// get me as an entity
const CHandle<CBaseEntity> &coerciblevariant_t::Entity( void )
{
	if ( (m_bvInitFields & kINIT_EHANDLE) == 0 )
	{
		// we need to convert
		eVal = ConvertEntity();
		m_bvInitFields |= kINIT_EHANDLE ;
	}

	return eVal;
}

typedef coerciblevariant_t cvariant_t; // easier typing!


// Purpose: A global class that holds a prioritized queue of entity I/O events.
//			Events can be posted with a nonzero delay, which determines how long
//			they are held before being dispatched to their recipients.
//			The queue is serviced once per server frame.

struct EventQueuePrioritizedEvent_t : public ks::pooled< EventQueuePrioritizedEvent_t >
{
	float m_flFireTime;
	string_t m_iTarget;
	string_t m_iTargetInput;
	EHANDLE m_pActivator;
	EHANDLE m_pCaller;
	int m_iOutputID;
	EHANDLE m_pEntTarget;  // a pointer to the entity to target; overrides m_iTarget

	variant_t m_VariantValue;	// variable-type parameter

	EventQueuePrioritizedEvent_t *m_pNext;
	EventQueuePrioritizedEvent_t *m_pPrev;

	DECLARE_SIMPLE_DATADESC();

	private:
		static ks::fixed_pool s_Allocator;
		friend class ks::pooled< EventQueuePrioritizedEvent_t >;
};

class CEventQueue
{
public:
	// pushes an event into the queue, targeting a string name (m_iName), or directly by a pointer
	void AddEvent( const char *target, const char *action, variant_t Value, float fireDelay, CBaseEntity *pActivator, CBaseEntity *pCaller, int outputID = 0 );
	void AddEvent( CBaseEntity *target, const char *action, float fireDelay, CBaseEntity *pActivator, CBaseEntity *pCaller, int outputID = 0 );
	void AddEvent( CBaseEntity *target, const char *action, variant_t Value, float fireDelay, CBaseEntity *pActivator, CBaseEntity *pCaller, int outputID = 0 );

	void CancelEvents( CBaseEntity *pCaller );
	void CancelEventOn( CBaseEntity *pTarget, const char *sInputName );
	bool HasEventPending( CBaseEntity *pTarget, const char *sInputName );

	// services the queue, firing off any events who's time hath come
	void ServiceEvents( void );

	// debugging
	void ValidateQueue( void );

	// serialization

	CEventQueue();
	~CEventQueue();

	void Init( void );
	void Clear( void ); // resets the list

	void Dump( void );

private:

	void AddEvent( EventQueuePrioritizedEvent_t *event );
	void RemoveEvent( EventQueuePrioritizedEvent_t *pe );

	DECLARE_SIMPLE_DATADESC();
	EventQueuePrioritizedEvent_t m_Events;
	int m_iListCount;
};

extern CEventQueue g_EventQueue;


inline constexpr auto SF_ENVEXPLOSION_NODAMAGE = 0x00000001; // when set, ENV_EXPLOSION will not actually inflict damage

inline constexpr auto SF_ENVEXPLOSION_REPEATABLE = 0x00000002; // can this entity be refired?

inline constexpr auto SF_ENVEXPLOSION_NOFIREBALL = 0x00000004; // don't draw the fireball

inline constexpr auto SF_ENVEXPLOSION_NOSMOKE = 0x00000008; // don't draw the smoke

inline constexpr auto SF_ENVEXPLOSION_NODECAL = 0x00000010; // don't make a scorch mark

inline constexpr auto SF_ENVEXPLOSION_NOSPARKS = 0x00000020; // don't make sparks

inline constexpr auto SF_ENVEXPLOSION_NOSOUND = 0x00000040; // don't play explosion sound.

inline constexpr auto SF_ENVEXPLOSION_RND_ORIENT = 0x00000080; // randomly oriented sprites

inline constexpr auto SF_ENVEXPLOSION_NOFIREBALLSMOKE = 0x0100;

inline constexpr auto SF_ENVEXPLOSION_NOPARTICLES = 0x00000200;

inline constexpr auto SF_ENVEXPLOSION_NODLIGHTS = 0x00000400;

inline constexpr auto SF_ENVEXPLOSION_NOCLAMPMIN = 0x00000800; // don't clamp the minimum size of the fireball sprite

inline constexpr auto SF_ENVEXPLOSION_NOCLAMPMAX = 0x00001000; // don't clamp the maximum size of the fireball sprite

inline constexpr auto SF_ENVEXPLOSION_SURFACEONLY = 0x00002000; // don't damage the player if he's underwater.

inline constexpr auto SF_ENVEXPLOSION_GENERIC_DAMAGE = 0x00004000; // don't do BLAST damage

inline constexpr auto SF_ENVEXPLOSION_ICE = 0x00008000; // freeze stuff and do ice type effects

extern int	g_sModelIndexFireball;

extern int	g_sModelIndexSmoke;

void ExplosionCreate( const Vector &center, const QAngle &angles, 
	CBaseEntity *pOwner, int magnitude, int radius, bool doDamage, float flExplosionForce = 0.0f, bool bSurfaceOnly = false, bool bSilent = false, int iCustomDamageType = -1 );

void ExplosionCreate( const Vector &center, const QAngle &angles, 
					 CBaseEntity *pOwner, int magnitude, int radius, int nSpawnFlags, 
					 float flExplosionForce = 0.0f, CBaseEntity *pInflictor = nullptr, int iCustomDamageType = -1,  const EHANDLE *ignoredEntity = nullptr, Class_T ignoredClass = CLASS_NONE);

// this version lets you specify classes or entities to be ignored
void ExplosionCreate( const Vector &center, const QAngle &angles, 
					 CBaseEntity *pOwner, int magnitude, int radius, bool doDamage, 
					 const EHANDLE *ignoredEntity, Class_T ignoredClass,
					 float flExplosionForce = 0.0f, bool bSurfaceOnly = false, bool bSilent = false, int iCustomDamageType = -1 );






// One typedescription_t builder, shared by the datamap and prediction emitters (moved from :reflect_fields,
// which builds on this partition).
namespace ksr
{
struct FieldDesc
{
	fieldtype_t type = FIELD_VOID;
	const char *name = nullptr;
	const char *external = nullptr;
	int         offset = 0;
	int         bytes  = 0;
	int         count  = 1;
	short       flags  = 0;
	float       tolerance = 0.f;
	ISaveRestoreOps *ops = nullptr;
	inputfunc_t input = nullptr;
	// The nested map an embedded entry points at: DEFINE_EMBEDDED, DEFINE_PRED_TYPEDESCRIPTION.
	datamap_t  *td = nullptr;
};

// The macros are aggregate initialisers that stop early and leave the trailing members to
// static zero-initialisation. These land in a heap vector, so every one has to be set.
inline typedescription_t MakeField( const FieldDesc &d )
{
	typedescription_t t = {};
	t.fieldType        = d.type;
	t.fieldName        = d.name;
	t.fieldOffset      = d.offset;
	t.fieldSize        = static_cast<unsigned short>( d.count );
	t.flags            = d.flags;
	t.externalName     = d.external;
	t.pSaveRestoreOps  = d.ops;
	t.inputFunc        = ToInputStorage( d.input );
	t.td               = d.td;
	t.fieldSizeInBytes = d.bytes;
	t.override_field   = nullptr;
	t.override_count   = 0;
	t.fieldTolerance   = d.tolerance;
	return t;
}

} // namespace ksr

namespace ksr::dmap
{
// eventFuncs is not a constant expression, so the output ops pointer is attached at runtime.
typedescription_t make_field( const FieldDesc &d, bool output );

// DEFINE_INPUTFUNC stops after inputFunc, so fieldSizeInBytes and the offset stay 0. The
// function pointer itself is attached at the call site, where the reflection can be spliced.
// Input is repeatable, so the annotation is passed in rather than looked up.
template <std::meta::info F>
consteval FieldDesc input_desc_of( const Input &in )
{

	FieldDesc d;
	d.type     = in.type;
	d.name     = intern( std::meta::identifier_of( F ) );
	d.external = in.name.empty() ? intern( std::meta::identifier_of( F ) ) : intern( in.name );
	d.flags    = FTYPEDESC_INPUT;
	return d;
}



} // namespace ksr::dmap

namespace ksr::dmap
{
consteval bool is_output_type( std::meta::info t )
{
	// An array of outputs is still outputs: DEFINE_OUTPUT( m_Output[0], ... ) names one element of
	// a COutputEvent[8], and the array type itself derives from nothing.
	return derives_from( std::meta::remove_extent( std::meta::remove_cv( t ) ), ^^CBaseEntityOutput );
}

consteval bool is_output( std::meta::info m )
{
	return is_output_type( std::meta::type_of( m ) );
}

template <std::meta::info M, std::size_t Base = 0>
consteval FieldDesc desc_of( const Key &k )
{
	const std::meta::info t = std::meta::type_of( M );

	FieldDesc d;
	d.name     = intern( std::meta::identifier_of( M ) );
	d.external = k.name.empty() ? intern( std::meta::identifier_of( M ) ) : intern( k.name );
	// Keyfields index the member itself, so the offset carries no networkvar flags.
	d.offset   = static_cast<int>( Base + byte_offset_of( M ) );
	d.bytes    = static_cast<int>( ks::reflect::wire_size_of( t ) );

	if ( is_output( M ) )
	{
		d.type  = FIELD_CUSTOM;
		d.flags = FTYPEDESC_OUTPUT | FTYPEDESC_SAVE | FTYPEDESC_KEY;
		// DEFINE_OUTPUT stops at pSaveRestoreOps, so fieldSizeInBytes stays 0.
		d.bytes = 0;
		// One element of an output array, each with its own map name.
		if ( k.index >= 0 )
			d.offset += k.index * static_cast<int>( array_element_size( t ) );
	}
	else
	{
		d.type  = tag_of( M );
		d.flags = FTYPEDESC_KEY | FTYPEDESC_SAVE;
		if ( k.input )  d.flags |= FTYPEDESC_INPUT;
		// DEFINE_GLOBAL_KEYFIELD is DEFINE_KEYFIELD plus this one flag.
		if ( k.global ) d.flags |= FTYPEDESC_GLOBAL;
		if ( k.index >= 0 )
		{
			// One element of an array: the entry describes the element, at its own offset. The
			// array has to be reached through unwrap -- CNetworkArray holds it as m_Value[count],
			// and remove_extent on the wrapper yields the wrapper, whose size is the whole array.
			const std::meta::info e = std::meta::remove_extent( unwrap( t ) );
			d.type   = k.as != FIELD_VOID ? k.as : tag_of_type( std::meta::remove_cv( e ) );
			d.bytes  = static_cast<int>( std::meta::size_of( e ) );
			d.offset += k.index * static_cast<int>( std::meta::size_of( e ) );
			d.count  = 1;
		}
		else if ( is_array_member( t ) )
		{
			d.count = static_cast<int>( array_extent_of( t ) );
		}
	}
	return d;
}

consteval FieldDesc desc_from( std::meta::info m, const Key &k, int offset, const name_t &path )
{
	const std::meta::info t = std::meta::type_of( m );

	FieldDesc d;
	// The macro stringifies the whole member expression, so the path *is* the fieldName.
	d.name     = intern( path );
	d.external = k.name.empty() ? intern( std::meta::identifier_of( m ) ) : intern( k.name );
	d.offset   = offset;
	d.bytes    = static_cast<int>( ks::reflect::wire_size_of( t ) );

	if ( is_output( m ) )
	{
		d.type  = FIELD_CUSTOM;
		d.flags = FTYPEDESC_OUTPUT | FTYPEDESC_SAVE | FTYPEDESC_KEY;
		d.bytes = 0;
	}
	else
	{
		// A path leaf lives in a shared struct, so it cannot carry a member-level As; the
		// refinement is stated on the annotation instead.
		d.type  = k.as != FIELD_VOID ? k.as : tag_of( m );
		d.flags = FTYPEDESC_KEY | FTYPEDESC_SAVE;
		if ( k.input )  d.flags |= FTYPEDESC_INPUT;
		if ( k.global ) d.flags |= FTYPEDESC_GLOBAL;
	}
	return d;
}

template <class C>
std::vector<typedescription_t> &fields()
{
	static std::vector<typedescription_t> out = []
	{
		std::vector<typedescription_t> v;
		// Key is repeatable, so a member contributes one entry per annotation.
		template for ( constexpr auto m : members<Key, C> )
			template for ( constexpr auto k : std::define_static_array( all<Key>( m ) ) )
				v.push_back( make_field( desc_of<m, flattened_offset( ^^C, m )>( k ), is_output( m ) ) );

		// Entries reached through a dotted path, named at class level.
		template for ( constexpr auto ann : std::define_static_array( key_from_annotations( ^^C ) ) )
		{
			constexpr auto args = std::define_static_array( std::meta::template_arguments_of( ann ) );
			constexpr auto path = std::meta::extract<name_t>( args[0] );
			constexpr auto ref  = require_member( ^^C, path );
			constexpr Key  k    = std::meta::extract<Key>( args[1] );
			v.push_back( make_field( desc_from( ref.member, k, static_cast<int>( ref.offset ), path ),
			                         is_output( ref.member ) ) );
		}

		// Entity I/O is server-side: inputfunc_t is `void (CBaseEntity::*)(inputdata_t &)`, and on
		// the client nothing derives from that CBaseEntity, so the static_cast is ill-formed. Every
		// DEFINE_INPUTFUNC in a shared datadesc is guarded the same way.
		// Input is repeatable too: one handler can answer to several map names.
		template for ( constexpr auto f : std::define_static_array( tagged_functions<Input>( ^^C ) ) )
			template for ( constexpr auto in : std::define_static_array( all<Input>( f ) ) )
			{
				FieldDesc d = input_desc_of<f>( in );
				d.input = static_cast<inputfunc_t>( &[: f :] );
				v.push_back( MakeField( d ) );
			}
		// An empty datamap is not an empty array, exactly as for prediction. BEGIN_DATADESC_GUTS
		// opens the array with a dummy { FIELD_VOID, 0, ... } "so you can define empty tables" and
		// END_DATADESC reports dataNumFields = 1 for it; only when there *are* entries does it skip
		// past the dummy. 18 classes declare a datadesc purely to take their place in the baseMap
		// chain, and this is the faithful reproduction of one.
		if ( v.empty() )
			v.push_back( typedescription_t{} );
		return v;
	}();
	return out;
}

} // namespace ksr::dmap
