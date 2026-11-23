import ks.core.basetypes;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#ifndef NETWORKVAR_H
#define NETWORKVAR_H

import std;


	#include "basehandle.h"



//
// Networkvar flags.
//
inline constexpr auto NETWORKVAR_IS_A_VECTOR = 0x0001; // Is it any type of network vector?
inline constexpr auto NETWORKVAR_VECTOR_XYZ_FLAG = 0x0002; // Is it a CNetworkVectorXYZ?
inline constexpr auto NETWORKVAR_VECTOR_XY_SEPARATEZ_FLAG = 0x0004; // Is it a CNetworkVectorXY_SeparateZ?



#include "declare_class.h"



// Zero the object -- necessary for network vars and possibly other cases.
template<typename T>
[[gnu::always_inline]] inline void EnsureValidValue( T &x ) { x = T(0); }
// For types that cannot compile the line above (such as QAngle, Vector, etc.)
// define a EnsureValidValue overload in the appropriate header files.


// when we box ints into floats, the comparison of floats doesn't work

template <typename T>
inline bool NetworkParanoidUnequal( const T &a, const T &b )
{
	return a != b;
}

template <>
inline bool NetworkParanoidUnequal( const float &a, const float &b )
{
	return std::bit_cast< uint32 >( a ) != std::bit_cast< uint32 >( b );
}

template <>
inline bool NetworkParanoidUnequal( const double &a, const double &b )
{
	return std::bit_cast< uint64 >( a ) != std::bit_cast< uint64 >( b );
}


// ---- network variables --------------------------------------------------------------------------
// A network variable is a member that tells the object it belongs to (its owner) when it changes,
// by calling the owner's NetworkStateChanged( pChanged ), or NetworkStateChanged() for a change to
// the whole of it. It is declared as an ordinary member whose default member initialiser hands it
// the owner:
//
//     ks::net::var< int > m_iHealth{ this };
//
// `this` there is the class declaring the member, and the variable records two things in 4 bytes
// (ks::net::binding): its own offset from that owner and the index of a function that calls the
// owner's NetworkStateChanged. Both are
// relative to the owner rather than to one object, so a copy made by copying the owner is bound to
// the copied owner. The payload is the first data member, so a network var's address is its
// payload's, which is what send tables and change offsets read.
//
// There is no type per variable: one class template per kind of value, parameterised by the value
// and by a policy (always send, or only once a derived class says so; see for_derived).
namespace ks::net
{

// Calls the owner's NetworkStateChanged. pOwner is the owner's address; a null pChanged means the
// whole owner changed.
using notify_fn = void ( * )( void *pOwner, void *pChanged );

template < class Owner >
concept owner = requires( Owner *pOwner, void *pChanged )
{
	pOwner->NetworkStateChanged( pChanged );
	pOwner->NetworkStateChanged();
};

template < class Owner >
void notify_owner( void *pOwner, void *pChanged )
{
	// gcc ice: check here, at body instantiation, not as a constraint on the binding constructors. A
	// constraint is evaluated while the declaration is parsed and forces lookup in the whole
	// (possibly lazily loaded) owner hierarchy.
	static_assert( owner< Owner >, "a network var owner needs NetworkStateChanged() and NetworkStateChanged( void * )" );
	Owner *pThis = static_cast< Owner * >( pOwner );
	if ( pChanged )
		pThis->NetworkStateChanged( pChanged );
	else
		pThis->NetworkStateChanged();
}

// The notify functions of all owner types of this binary, by a small index. Index 0 is "no owner".
// A member keeps the index, not the 8-byte pointer. The table is constant-initialized (zero), so a
// static object can bind before or after any other. Each shared library has its own table; an index
// is used only by code of the library that made it.
inline constexpr std::uint32_t kNotifierBits = 12;
inline constexpr std::uint32_t kNotifierMask = ( 1u << kNotifierBits ) - 1;
inline constexpr std::uint32_t kMaxOwnerOffset = ( 1u << ( 32 - kNotifierBits ) ) - 1;
inline notify_fn g_notifiers[ 1u << kNotifierBits ]{};
inline std::atomic< std::uint32_t > g_notifierCount{ 1 };

inline std::uint32_t register_notifier( notify_fn fn ) noexcept
{
	const std::uint32_t id = g_notifierCount.fetch_add( 1, std::memory_order_relaxed );
	if ( id > kNotifierMask )
		std::abort(); // more than 4095 owner types: make kNotifierBits larger
	g_notifiers[id] = fn;
	return id;
}

// One index per owner type, made the first time an owner of that type binds a member.
template < class Owner >
std::uint32_t notifier_id() noexcept
{
	static const std::uint32_t id = register_notifier( &notify_owner< Owner > );
	return id;
}

// The owner a network member is bound to: its address and its notifier index. Built implicitly from
// the owner's `this` (m_flFoo{ this }). Its converting constructor is the only template, so a member
// declaration never adds a member-template specialization to a class template that another module
// instantiated.
struct owner_ref
{
	template < class Owner >
	owner_ref( Owner *pOwner ) noexcept : self( pOwner ), notifier( notifier_id< Owner >() ) {}
	owner_ref( const owner_ref & ) noexcept = default;
	owner_ref &operator=( const owner_ref & ) noexcept = default;
	~owner_ref() noexcept = default;

	const void *self;
	std::uint32_t notifier;
};

// What a member keeps of its owner, in 4 bytes: the offset back to the owner (high 20 bits, up to
// 1 MB) and the notifier index (low 12 bits). Relative to the owner, so a copy made by copying the
// owner stays bound to the copied owner. Zero is "not bound".
class binding
{
public:
	constexpr binding() noexcept = default;
	binding( const void *pMember, const owner_ref &owner ) noexcept
	{
		const std::ptrdiff_t offset = static_cast< const char * >( pMember ) - static_cast< const char * >( owner.self );
		if ( offset < 0 || offset > std::ptrdiff_t( kMaxOwnerOffset ) )
			std::abort(); // a network var more than 1 MB from its owner
		m_bits = ( std::uint32_t( offset ) << kNotifierBits ) | owner.notifier;
	}
	constexpr binding( const binding & ) noexcept = default;
	constexpr binding &operator=( const binding & ) noexcept = default;
	constexpr ~binding() noexcept = default;

	bool bound() const { return ( m_bits & kNotifierMask ) != 0; }

	// pMember is the address the binding was made for.
	[[gnu::always_inline]] inline void notify( void *pMember, void *pChanged ) const
	{
		g_notifiers[ m_bits & kNotifierMask ]( static_cast< char * >( pMember ) - ( m_bits >> kNotifierBits ), pChanged );
	}

private:
	std::uint32_t m_bits = 0;
};

// The default policy: every change is reported.
struct always
{
	constexpr always() noexcept = default;
	constexpr always( const always & ) noexcept = default;
	constexpr always &operator=( const always & ) noexcept = default;
	constexpr ~always() noexcept = default;

	static constexpr bool sends() { return true; }
};

// A base class's variable that only some derived classes send. Changes reach the owner only after a
// derived class enables it with sent_by_derived. A flag, not a virtual, so a base without a vtable
// (CEntityCore) can declare one.
class for_derived
{
public:
	for_derived() noexcept = default;
	for_derived( const for_derived & ) noexcept = default;
	for_derived &operator=( const for_derived & ) noexcept = default;
	~for_derived() noexcept = default;

	bool sends() const { return m_bSends; }
	void send() { m_bSends = true; }

private:
	bool m_bSends = false;
};

// Each wrapper names its payload with a WireVar<Payload> base (see unwrap in reflect.h); the
// payload is its first data member, at the wrapper's address.
template < class T, class Policy = always >
class var : public ks::reflect::WireVar< T >
{
public:
	using value_type = T;

	explicit var( owner_ref owner )
	: m_binding( this, owner )
	{
		// Always initialize m_Value. Not doing this means that the initial behavior
		// is random. For float types this random behavior can persist arbitrarily
		// long because of our non-IEEE comparisons which may make NaN be equal to
		// everything.
		EnsureValidValue( m_Value );
	}

	// With an initial value, which is not a change: m_flFoo{ this, 1.0f }.
	var( owner_ref owner, const T &initial )
	: m_Value( initial ), m_binding( this, owner )
	{
	}

	// The binding is relative to the owner, so a copy of a member of a copied owner stays bound.
	var( const var & ) noexcept = default;
	~var() noexcept = default;

	// Assigning one variable to another is a change of this one; its binding stays.
	[[gnu::always_inline]] inline const T &operator=( const var &val ) noexcept
	{
		return Set( val.m_Value );
	}

	template < class C >
	[[gnu::always_inline]] inline const T &operator=( const C &val )
	{
		return Set( static_cast< const T >( val ) );
	}

	[[gnu::always_inline]] inline const T &SetDirect( const T &val )
	{
		state_changed();
		m_Value = val;
		return m_Value;
	}

	[[gnu::always_inline]] inline const T &Set( const T &val )
	{
		if ( NetworkParanoidUnequal( m_Value, val ) )
		{
			state_changed();
			m_Value = val;
		}
		return m_Value;
	}

	[[gnu::always_inline]] inline T &GetForModify()
	{
		state_changed();
		return m_Value;
	}

	template < class C >
	[[gnu::always_inline]] inline const T &operator+=( const C &val ) { return Set( m_Value + static_cast< const T >( val ) ); }
	template < class C >
	[[gnu::always_inline]] inline const T &operator-=( const C &val ) { return Set( m_Value - static_cast< const T >( val ) ); }
	template < class C >
	[[gnu::always_inline]] inline const T &operator/=( const C &val ) { return Set( m_Value / static_cast< const T >( val ) ); }
	template < class C >
	[[gnu::always_inline]] inline const T &operator*=( const C &val ) { return Set( m_Value * static_cast< const T >( val ) ); }
	template < class C >
	[[gnu::always_inline]] inline const T &operator^=( const C &val ) { return Set( m_Value ^ static_cast< const T >( val ) ); }
	template < class C >
	[[gnu::always_inline]] inline const T &operator|=( const C &val ) { return Set( m_Value | static_cast< const T >( val ) ); }
	template < class C >
	[[gnu::always_inline]] inline const T &operator&=( const C &val ) { return Set( m_Value & static_cast< const T >( val ) ); }

	[[gnu::always_inline]] inline const T &operator++() { return ( *this += 1 ); }
	[[gnu::always_inline]] inline T operator--() { return ( *this -= 1 ); }

	[[gnu::always_inline]] inline T operator++( int ) // postfix version..
	{
		T val = m_Value;
		( *this += 1 );
		return val;
	}

	[[gnu::always_inline]] inline T operator--( int ) // postfix version..
	{
		T val = m_Value;
		( *this -= 1 );
		return val;
	}

	[[gnu::always_inline]] inline operator const T &() const { return m_Value; }
	[[gnu::always_inline]] inline const T &Get() const { return m_Value; }
	[[gnu::always_inline]] inline const T *operator->() const { return &m_Value; }

	// What sent_by_derived calls.
	void send_for_derived() requires std::same_as< Policy, for_derived > { m_policy.send(); }

	T m_Value;

protected:
	// pChanged could be the Y or Z component of a vector, so possibly != to the payload.
	[[gnu::always_inline]] inline void state_changed( void *pChanged )
	{
		if ( m_policy.sends() )
			m_binding.notify( this, pChanged );
	}
	[[gnu::always_inline]] inline void state_changed() { state_changed( &m_Value ); }

private:
	binding m_binding;
	[[no_unique_address]] Policy m_policy;
};

// A networked array. Read elements with operator[] or Get(), set them with Set(). Each change
// reports the element that changed.
template < class T, int N, class Policy = always >
class array : public ks::reflect::WireVar< T[N] >
{
public:
	using value_type = T;

	explicit array( owner_ref owner )
	: m_binding( this, owner )
	{
	}

	array( const array & ) noexcept = default;
	~array() noexcept = default;
	// Copies the elements; the binding stays.
	array &operator=( const array &other ) noexcept
	{
		for ( int i = 0; i < N; ++i )
			Set( i, other.m_Value[i] );
		return *this;
	}

	const T &operator[]( int i ) const { return Get( i ); }

	const T &Get( int i ) const
	{
		contract_assert( i >= 0 && i < N );
		return m_Value[i];
	}

	T &GetForModify( int i )
	{
		contract_assert( i >= 0 && i < N );
		state_changed( i );
		return m_Value[i];
	}

	void Set( int i, const T &val )
	{
		contract_assert( i >= 0 && i < N );
		if ( std::memcmp( &m_Value[i], &val, sizeof( T ) ) )
		{
			state_changed( i );
			m_Value[i] = val;
		}
	}

	const T *Base() const { return m_Value; }
	int Count() const { return N; }

	void send_for_derived() requires std::same_as< Policy, for_derived > { m_policy.send(); }

	T m_Value[N];

private:
	void state_changed( int index )
	{
		if ( m_policy.sends() )
			m_binding.notify( this, &m_Value[index] );
	}

	binding m_binding;
	[[no_unique_address]] Policy m_policy;
};

// A networked fixed-size string. A change marks the whole owner, as it always has.
template < int N >
class string : public ks::reflect::WireVar< char[N] >
{
public:
	explicit string( owner_ref owner )
	: m_binding( this, owner )
	{
	}

	string( const string & ) noexcept = default;
	~string() noexcept = default;
	// Copies the text; the binding stays.
	string &operator=( const string &other ) noexcept
	{
		if ( this != &other )
			std::memcpy( GetForModify(), other.m_Value, N );
		return *this;
	}

	operator const char *() const { return m_Value; }
	const char *Get() const { return m_Value; }
	char *GetForModify()
	{
		m_binding.notify( this, nullptr );
		return m_Value;
	}

	char m_Value[N];

private:
	binding m_binding;
};

} // namespace ks::net


// The base of a class whose objects can be embedded network vars (ks::net::embedded). Its network
// vars report here and the embedding forwards to the containing class. A function pointer, not a
// virtual, so the class has no vtable. The binding belongs to the object's place, so copies do not
// carry it. Derive from it publicly.
namespace ks::net { template < class T > class embedded; }

class CEmbeddedNetworkVar
{
public:
	CEmbeddedNetworkVar() noexcept = default;
	CEmbeddedNetworkVar( const CEmbeddedNetworkVar & ) noexcept {}
	CEmbeddedNetworkVar &operator=( const CEmbeddedNetworkVar & ) noexcept { return *this; }
	~CEmbeddedNetworkVar() noexcept = default;

	void NetworkStateChanged() { NetworkStateChanged( nullptr ); }
	void NetworkStateChanged( void *pVar )
	{
		if ( m_binding.bound() )
			m_binding.notify( this, pVar );
	}

private:
	template < class T > friend class ks::net::embedded;
	ks::net::binding m_binding;
};

namespace ks::net
{

// A structure embedded in its owner; its network vars report through it to the owner. It derives
// from the structure and has no data member, so the emitters see through it (embedded_class_of).
template < class T >
class embedded : public T
{
	static_assert( std::derived_from< T, CEmbeddedNetworkVar >, "an embedded network var derives from CEmbeddedNetworkVar" );

	T &Data() { return *this; }
	const T &Data() const { return *this; }

public:
	explicit embedded( owner_ref owner )
	{
		CEmbeddedNetworkVar &self = *this;
		self.m_binding = ks::net::binding( &self, owner );
	}

	embedded( const embedded &other ) noexcept : T( other )
	{
		CEmbeddedNetworkVar &self = *this;
		const CEmbeddedNetworkVar &from = other;
		self.m_binding = from.m_binding;
	}

	embedded &operator=( const embedded & ) noexcept = default;
	~embedded() noexcept = default;

	// NOTE: Assignment from anything else is disabled because it doesn't call copy constructors of
	// scalar types within the aggregate, so they are not marked changed. Use CopyFrom.
	template < class U > embedded &operator=( U &&val ) = delete;

	operator const T &() const { return Data(); }

	template < typename U >
	void CopyFrom( U &&src )
	{
		Data() = std::forward< U >( src );
		this->NetworkStateChanged();
	}

	const T *Get() const { return &Data(); }
	T *Get() { return &Data(); }
};

// A member name as a template argument.
struct member_name
{
	char data[64]{};
	template < std::size_t N >
	consteval member_name( const char ( &s )[N] )
	{
		static_assert( N <= sizeof( data ), "member_name holds at most 63 characters" );
		for ( std::size_t i = 0; i + 1 < N; ++i ) data[i] = s[i];
	}
	constexpr member_name( const member_name & ) noexcept = default;
	constexpr member_name &operator=( const member_name & ) noexcept = default;
	constexpr ~member_name() noexcept = default;
	consteval std::string_view view() const { return std::string_view{ data }; }
};

// The network var of that name, found in the class or a base. A splice is not access-checked, so a
// derived class can switch on a variable its base declares private.
consteval std::meta::info find_member_named( std::meta::info t, std::string_view name )
{
	for ( auto m : std::meta::nonstatic_data_members_of( t, std::meta::access_context::unchecked() ) )
		if ( std::meta::has_identifier( m ) && std::meta::identifier_of( m ) == name ) return m;
	for ( auto b : std::meta::bases_of( t, std::meta::access_context::unchecked() ) )
	{
		const std::meta::info r = find_member_named( std::meta::type_of( b ), name );
		if ( r != std::meta::info{} ) return r;
	}
	return {};
}

consteval std::meta::info for_derived_member( std::meta::info t, std::string_view name )
{
	const std::meta::info r = find_member_named( t, name );
	if ( r == std::meta::info{} )
		throw std::meta::exception( "no network var of that name", t );
	return r;
}

// Declared by a derived class that sends some of its bases' for_derived variables:
//
//     [[no_unique_address]] ks::net::sent_by_derived< "m_fFlags", "m_vecVelocity" > m_sentByDerived{ this };
//
// It enables them during construction, once the bases exist. Empty, so it takes no space.
template < member_name... Names >
class sent_by_derived
{
public:
	template < class Derived >
	explicit sent_by_derived( Derived *pSelf )
	{
		( send< Names >( pSelf ), ... );
	}

	sent_by_derived( const sent_by_derived & ) noexcept = default;
	sent_by_derived &operator=( const sent_by_derived & ) noexcept = default;
	~sent_by_derived() noexcept = default;

private:
	template < member_name Name, class Derived >
	static void send( Derived *pSelf )
	{
		pSelf->[: for_derived_member( ^^Derived, Name.view() ) :].send_for_derived();
	}
};

} // namespace ks::net



#include "networkvar_vector.h"



namespace ks::net
{

// A color32 with per-channel access.
template < class Policy = always >
class color : public var< color32, Policy >
{
	using base = var< color32, Policy >;

public:
	using base::base;
	color( const color & ) noexcept = default;
	~color() noexcept = default;

	inline void Init( byte rVal, byte gVal, byte bVal )
	{
		SetR( rVal );
		SetG( gVal );
		SetB( bVal );
	}
	inline void Init( byte rVal, byte gVal, byte bVal, byte aVal )
	{
		SetR( rVal );
		SetG( gVal );
		SetB( bVal );
		SetA( aVal );
	}

	const color32 &operator=( const color32 &val ) { return base::Set( val ); }
	const color32 &operator=( const color &val ) { return base::Set( val.m_Value ); }

	inline byte GetR() const { return this->m_Value.r; }
	inline byte GetG() const { return this->m_Value.g; }
	inline byte GetB() const { return this->m_Value.b; }
	inline byte GetA() const { return this->m_Value.a; }
	inline void SetR( byte val ) { SetVal( this->m_Value.r, val ); }
	inline void SetG( byte val ) { SetVal( this->m_Value.g, val ); }
	inline void SetB( byte val ) { SetVal( this->m_Value.b, val ); }
	inline void SetA( byte val ) { SetVal( this->m_Value.a, val ); }

protected:
	inline void SetVal( byte &out, const byte &in )
	{
		if ( out != in )
		{
			this->state_changed();
			out = in;
		}
	}
};

// Network quaternion wrapper.
template < class Policy = always >
class quaternion : public var< Quaternion, Policy >
{
	using base = var< Quaternion, Policy >;

public:
	using base::base;
	quaternion( const quaternion & ) noexcept = default;
	~quaternion() noexcept = default;

	inline void Init( float ix = 0, float iy = 0, float iz = 0, float iw = 0 )
	{
		base::Set( Quaternion( ix, iy, iz, iw ) );
	}

	const Quaternion &operator=( const Quaternion &val ) { return base::Set( val ); }
	const Quaternion &operator=( const quaternion &val ) { return base::Set( val.m_Value ); }

	inline float GetX() const { return this->m_Value.x; }
	inline float GetY() const { return this->m_Value.y; }
	inline float GetZ() const { return this->m_Value.z; }
	inline float GetW() const { return this->m_Value.w; }
	inline float operator[]( int i ) const { return this->m_Value[i]; }

	using base::Set;
	inline void SetX( float val ) { DetectChange( this->m_Value.x, val ); }
	inline void SetY( float val ) { DetectChange( this->m_Value.y, val ); }
	inline void SetZ( float val ) { DetectChange( this->m_Value.z, val ); }
	inline void SetW( float val ) { DetectChange( this->m_Value.w, val ); }
	inline void Set( int i, float val ) { DetectChange( this->m_Value[i], val ); }

	bool operator==( const Quaternion &val ) const { return !NetworkParanoidUnequal( this->m_Value, val ); }
	bool operator!=( const Quaternion &val ) const { return NetworkParanoidUnequal( this->m_Value, val ); }

	const Quaternion operator+( const Quaternion &val ) const { return this->m_Value + val; }
	const Quaternion operator-( const Quaternion &val ) const { return this->m_Value - val; }
	const Quaternion operator*( const Quaternion &val ) const { return this->m_Value * val; }
	const Quaternion &operator*=( float val ) { return base::Set( this->m_Value * val ); }
	const Quaternion operator*( float val ) const { return this->m_Value * val; }
	const Quaternion operator/( const Quaternion &val ) const { return this->m_Value / val; }

private:
	inline void DetectChange( float &out, float in )
	{
		if ( NetworkParanoidUnequal( out, in ) )
		{
			this->state_changed();
			out = in;
		}
	}
};

// Network ehandle wrapper.
// EntityFromHandle is the game's (ehandle.cppm of each side): every call below depends on the
// template, so it is found where the template is instantiated.
template < class T, class Policy = always >
class handle : public var< CBaseHandle, Policy >
{
	using base = var< CBaseHandle, Policy >;

public:
	using base::base;
	handle( const handle & ) noexcept = default;
	~handle() noexcept = default;

	const T *operator=( const T *val ) { return Set( val ); }

	// Copies the handle itself.
	const T *operator=( const handle &val )
	{
		return static_cast< const T * >( EntityFromHandle( base::Set( val.m_Value ) ) );
	}

	bool operator!() const { return !EntityFromHandle( this->m_Value ); }

	operator T *() const { return static_cast< T * >( EntityFromHandle( this->m_Value ) ); }

	const T *Set( const T *val )
	{
		if ( this->m_Value != val )
		{
			this->state_changed();
			this->m_Value = val;
		}
		return val;
	}

	T *Get() const { return static_cast< T * >( EntityFromHandle( this->m_Value ) ); }
	T *operator->() const { return static_cast< T * >( EntityFromHandle( this->m_Value ) ); }

	bool operator==( const T *val ) const { return this->m_Value == val; }
	bool operator!=( const T *val ) const { return this->m_Value != val; }
};

} // namespace ks::net



#endif // NETWORKVAR_H
