// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

export module ks.tier1.closed_set;

import std;

// A closed set of classes derived from a root, with dispatch over it: what replaces a virtual
// hierarchy whose concrete classes are all known.
//
//   inline constexpr std::meta::info kHudLeaves[] = { ^^CHudChat, ^^CHudMenu, ... };
//   using HudKinds = ks::closed_set< ^^CHudElement, kHudLeaves >;
//
// The leaves are the only hand-written part. Every class between a leaf and the root is found
// through bases_of; the kinds are numbered in depth-first pre-order from the root, so the
// classes derived from T are the contiguous range [ kind_of<T>, end_of<T> ) and is_a is two
// comparisons. (The leaves are listed because GCC, through 17.0, ICEs in members_of when the namespace's
// members come from module partitions, GCC PR 127371; once that is fixed the list can be found.)
//
// The kind of a class and is_a are also available without the set: closed_set_kinds is the same tree
// reduced to names and subtree ends, with no reflections at all. A TU that only asks for a kind (a
// factory registration, a cast) uses kind_set over it and never reads the classes:
//
//   inline constexpr ks::closed_set_kinds kHudIds = ks::closed_set_kinds::make( ^^CHudElement, kHudLeaves );
//   using HudIds = ks::kind_set< kHudIds >;   // HudIds::kind_of< T >, HudIds::is_a< T >( k )
//
// The set itself is built where it is used: importing a built index costs about as much as building
// it, because the classes it names come with it, so only the numeric half is worth sharing.
//
// A former virtual M becomes a plain member dispatcher M of the class that declared it, and every
// implementation, the declaring class' own included, is named M_Impl:
//
//   void CHudElement::Think() { HudKinds::dispatch< ^^CHudElement::Think_Impl >( this, m_kind ); }
//   void CHudChat::Think_Impl() { BaseClass::Think_Impl(); ... }
//
// For the kind's class T it calls the M_Impl (same type) nearest to T, like a virtual call. Only the
// declaring class has the name M, so a call of M through any static type dispatches, and a call of
// BaseClass::M_Impl runs the base's body directly.

export namespace ks
{
namespace closed_set_detail
{
// The direct base of c that leads to root (c's parent in the set's tree), whichever position it has
// among c's bases; null when c has none.
consteval std::meta::info parent_toward( std::meta::info c, std::meta::info root )
{
	std::meta::info found{};
	for ( std::meta::info b : std::meta::bases_of( c, std::meta::access_context::unchecked() ) )
	{
		const std::meta::info t = std::meta::type_of( b );
		if ( t == root || std::meta::is_base_of_type( root, t ) )
		{
			if ( found != std::meta::info{} )
				throw "closed_set: a class reaches the root through two bases";
			found = t;
		}
	}
	return found;
}

// A string usable as a template argument.
template < std::size_t N >
struct name
{
	char chars[N]{};
	consteval name( const char ( &s )[N] ) { std::ranges::copy( s, chars ); }
	constexpr std::string_view view() const { return { chars, N - 1 }; }
};

consteval std::uint64_t hash_name( std::string_view s )
{
	std::uint64_t h = 1469598103934665603ull;
	for ( unsigned char c : s )
		h = ( h ^ c ) * 1099511628211ull;
	return h;
}

inline constexpr std::uint32_t kNoMember = ~std::uint32_t{ 0 };

consteval bool derives( std::meta::info c, std::meta::info root )
{
	return c == root || std::meta::is_base_of_type( root, c );
}

struct node
{
	std::meta::info cls;
	std::size_t end;	// the first index after the subtree of cls
	bool leaf;			// cls is listed, i.e. can be the kind of an object
	std::uint16_t parent;	// the parent's index, in pre-order
};

// The root, every leaf, and every class between them, in depth-first pre-order from the root.
// Each class' parent is computed once; order and subtree ends come from index arithmetic.
consteval std::vector< node > collect( std::meta::info root, std::span< const std::meta::info > leaves )
{
	std::vector< std::meta::info > found{ root };
	std::vector< std::size_t > parent{ 0 };
	std::vector< unsigned char > listed{ 0 };
	auto index_of = [&]( std::meta::info c ) -> std::size_t
	{
		for ( std::size_t i = found.size(); i-- > 0; )
			if ( found[i] == c )
				return i;
		return found.size();
	};
	for ( std::meta::info leaf : leaves )
	{
		if ( !derives( leaf, root ) )
			throw "closed_set: a leaf does not derive from the root";
		std::vector< std::meta::info > chain;	// from the leaf up to the first class already found
		std::meta::info c = std::meta::dealias( leaf );
		std::size_t known = index_of( c );
		const std::size_t leaf_index = known;
		while ( known == found.size() )
		{
			chain.push_back( c );
			c = parent_toward( c, root );
			known = index_of( c );
		}
		for ( std::size_t k = chain.size(); k-- > 0; )
		{
			found.push_back( chain[k] );
			parent.push_back( known );
			listed.push_back( 0 );
			known = found.size() - 1;
		}
		listed[chain.empty() ? leaf_index : found.size() - 1] = 1;
	}

	const std::size_t n = found.size();
	std::vector< std::vector< std::size_t > > children( n );
	for ( std::size_t i = 1; i < n; ++i )
		children[parent[i]].push_back( i );

	std::vector< node > out( n );
	std::size_t next = 0;
	auto visit = [&]( this auto &self, std::size_t i, std::size_t parent_at ) -> void
	{
		const std::size_t at = next++;
		out[at].cls = found[i];
		out[at].leaf = listed[i] != 0;
		out[at].parent = static_cast< std::uint16_t >( parent_at );
		for ( std::size_t ch : children[i] )
			self( ch, at );
		out[at].end = next;
	};
	visit( 0, 0 );
	return out;
}

// A class' name for the numeric lookup. display_string_of is the only string reflection gives a
// template specialization, and it appends the declaration's module (@name:partition); strip that
// so the name is the same in the module that built the table and in a TU that asks for a kind.
consteval std::string class_key( std::meta::info c )
{
	const std::string_view s = std::meta::display_string_of( c );
	std::string out;
	out.reserve( s.size() );
	for ( std::size_t i = 0; i < s.size(); )
	{
		if ( s[i] != '@' )
		{
			out += s[i++];
			continue;
		}
		while ( i < s.size() && s[i] != '<' && s[i] != '>' && s[i] != ',' && s[i] != ')' && s[i] != ' ' )
			++i;
	}
	return out;
}

// A class of a set, as the numeric view sees it: its name (for the lookup) and its subtree end. The
// name is a pointer and a length rather than a string_view to keep the type structural.
struct kind_row
{
	const char *name;
	std::uint16_t length;
	std::uint16_t end;
	bool leaf;	// listed: a class an object can be made as (a factory may name it)
};

// A chained hash index over the rows by name, built in one pass.
struct chain_index
{
	std::span< const std::uint32_t > head;
	std::span< const std::uint32_t > next;
};

consteval chain_index make_index( std::span< const kind_row > rows )
{
	const std::size_t cap = std::bit_ceil( rows.size() * 2 + 1 );
	std::vector< std::uint32_t > head( cap, kNoMember ), next( rows.size(), kNoMember );
	for ( std::uint32_t i = 0; i < rows.size(); ++i )
	{
		const std::uint32_t b = static_cast< std::uint32_t >(
			hash_name( { rows[i].name, rows[i].length } ) & ( cap - 1 ) );
		next[i] = head[b];
		head[b] = i;
	}
	return { std::define_static_array( head ), std::define_static_array( next ) };
}
}

// The numeric half of a set: the kind of every class and its subtree end, with nothing reflective.
// Built once where the set is declared; a TU that only needs a kind imports this and not the classes.
struct closed_set_kinds
{
	std::span< const closed_set_detail::kind_row > rows;
	closed_set_detail::chain_index names;

	static consteval closed_set_kinds make( std::meta::info root, std::span< const std::meta::info > leaves )
	{
		const std::vector< closed_set_detail::node > tree = closed_set_detail::collect( root, leaves );
		std::vector< closed_set_detail::kind_row > rows;
		rows.reserve( tree.size() );
		for ( const closed_set_detail::node &n : tree )
		{
			const std::string name = closed_set_detail::class_key( n.cls );
			rows.push_back( { std::define_static_string( std::string_view( name.c_str(), name.size() + 1 ) ),
				static_cast< std::uint16_t >( name.size() ), static_cast< std::uint16_t >( n.end ), n.leaf } );
		}
		// Two classes with the same key would make kind_of ambiguous; catch it here, once, rather than
		// in every TU that imports the set.
		std::vector< std::string_view > keys;
		keys.reserve( rows.size() );
		for ( const closed_set_detail::kind_row &r : rows )
			keys.push_back( { r.name, r.length } );
		std::ranges::sort( keys );
		if ( std::ranges::adjacent_find( keys ) != keys.end() )
			throw "closed_set: two classes of the set share a name";

		const std::span< const closed_set_detail::kind_row > stored = std::define_static_array( rows );
		return { stored, closed_set_detail::make_index( stored ) };
	}
};

// The operations of a set that need only its numeric half: the kind of a class, its subtree end, and
// the is-a test. Use it when a TU does not otherwise dispatch over the set.
template < const closed_set_kinds &Kinds >
struct kind_set
{
	using kind_t = std::uint16_t;
	static constexpr std::size_t count = Kinds.rows.size();
	static_assert( count < std::numeric_limits< kind_t >::max() );

	static consteval std::size_t index_of_class( std::meta::info c )
	{
		const std::string name = closed_set_detail::class_key( c );
		const auto &index = Kinds.names;
		const auto mask = static_cast< std::uint32_t >( index.head.size() - 1 );
		for ( std::uint32_t i = index.head[closed_set_detail::hash_name( name ) & mask]; i != closed_set_detail::kNoMember;
			i = index.next[i] )
			if ( std::string_view( Kinds.rows[i].name, Kinds.rows[i].length ) == name )
				return i;
		throw "closed_set: the class is not in the set";
	}

	template < class T >
	static constexpr kind_t kind_of = static_cast< kind_t >( index_of_class( std::meta::dealias( ^^T ) ) );

	// kind_of for a class an object is made as: a class that is only a base of listed classes does not
	// compile (a factory of it would make an object that visit and destroy cannot find).
	template < class T >
	static constexpr kind_t leaf_kind_of = Kinds.rows[kind_of< T >].leaf
		? kind_of< T >
		: throw "closed_set: the class is not listed in the set (not a leaf), so no object can be made as it";

	template < class T >
	static constexpr kind_t end_of = Kinds.rows[kind_of< T >].end;

	// The class name as text (NUL-terminated), for diagnostics that used typeid. The kinds name their
	// classes, so this needs no RTTI.
	static constexpr std::string_view name_of( kind_t k ) { return { Kinds.rows[k].name, Kinds.rows[k].length }; }

	template < class T >
	static constexpr bool is_a( kind_t k ) { return k >= kind_of< T > && k < end_of< T >; }
};


// The kind of an object whose class has not given it one yet. A set whose classes carry no kind_stamp
// sets the kind by hand; its root starts at kNoKind, and dispatch traps on it (see closed_set::dispatch).
inline constexpr std::uint16_t kNoKind = std::numeric_limits< std::uint16_t >::max();

// What a vptr did for a set's kind: while the constructor or destructor of class T runs (its member
// initialisers included), the object's kind is the kind of T, so a dispatcher called there runs the
// M_Impl nearest to T, as a virtual call does. The first data member of every class of the set:
//
//   class CFoo : public CBar
//   {
//       [[no_unique_address]] ks::kind_stamp< CFoo > m_kindStamp{ this };
//       ...
//
// Bases are built before it, so its constructor runs after CBar's and before CFoo's other members, and
// stores kind_of<CFoo>; it is destroyed after ~CFoo's body and the other members, and stores the kind of
// CBar back. The leaf's stamp is the last constructor to store, so a whole object has its leaf's kind.
// Zero bytes; one store per level. The set provides the stores, found by argument-dependent lookup:
//   void ks_kind_enter( T * ) noexcept;   // kind = kind_of< T >
//   void ks_kind_leave( T * ) noexcept;   // kind = kind_of< the parent of T in the set >
template < class T >
class kind_stamp
{
public:
	// Only an exact `this` (a stamp of a base's type in a derived class does not compile).
	template < class U >
		requires std::same_as< U, T >
	explicit kind_stamp( U *owner ) noexcept
	{
		ks_kind_enter( owner );
	}
	kind_stamp( const kind_stamp & ) = delete;
	kind_stamp &operator=( const kind_stamp & ) = delete;
	~kind_stamp() noexcept { ks_kind_leave( owner() ); }

private:
	// The stamp holds no pointer: the owner is at a fixed distance, found by reflection, which also checks
	// that the stamp is T's first data member (a member initialised before it would see the base's kind).
	static consteval std::ptrdiff_t owner_offset()
	{
		const auto members = std::meta::nonstatic_data_members_of( ^^T, std::meta::access_context::unchecked() );
		if ( members.empty()
			|| std::meta::dealias( std::meta::remove_cv( std::meta::type_of( members[0] ) ) ) != ^^kind_stamp< T > )
			throw "kind_stamp: the stamp must be the first data member of its class";
		return std::meta::offset_of( members[0] ).bytes;
	}
	T *owner() noexcept
	{
		constexpr std::ptrdiff_t offset = owner_offset();
		return reinterpret_cast< T * >( reinterpret_cast< char * >( this ) - offset );
	}
};

namespace closed_set_detail
{
// Whether c's first data member is its kind_stamp.
consteval bool has_kind_stamp( std::meta::info c )
{
	const auto members = std::meta::nonstatic_data_members_of( c, std::meta::access_context::unchecked() );
	if ( members.empty() )
		return false;
	const std::meta::info t = std::meta::dealias( std::meta::remove_cv( std::meta::type_of( members[0] ) ) );
	return std::meta::has_template_arguments( t ) && std::meta::template_of( t ) == ^^kind_stamp;
}

// The first class below the root that has no kind_stamp, or the root when every one has one.
consteval std::meta::info first_unstamped( std::span< const node > nodes )
{
	for ( std::size_t i = 1; i < nodes.size(); ++i )
		if ( !has_kind_stamp( nodes[i].cls ) )
			return nodes[i].cls;
	return nodes.empty() ? std::meta::info{} : nodes[0].cls;
}
}

// A static_assert for a set that stamps its kinds: every class of the set below the root has a kind_stamp
// (a class without one would keep its base's kind, and dispatch as the base, silently).
template < std::meta::info Root, const auto &Leaves >
consteval bool every_class_stamped()
{
	const std::vector< closed_set_detail::node > nodes = closed_set_detail::collect( Root, Leaves );
	const std::meta::info c = closed_set_detail::first_unstamped( nodes );
	if ( c != Root )
		throw std::meta::exception( "closed_set: this class of a stamped set has no kind_stamp as its first data member", c );
	return true;
}

template < std::meta::info Root, const auto &Leaves >
struct closed_set
{
	using kind_t = std::uint16_t;

	static constexpr std::span< const closed_set_detail::node > nodes =
		std::define_static_array( closed_set_detail::collect( Root, Leaves ) );
	static constexpr std::size_t count = nodes.size();
	static constexpr std::span< const std::meta::info > classes =
		std::define_static_array( nodes | std::views::transform( &closed_set_detail::node::cls ) );
	static_assert( count < std::numeric_limits< kind_t >::max() );

	// Whether every class below the root carries a kind_stamp, so an object always has a valid kind.
	// Otherwise the kind is set by hand and starts at kNoKind, and dispatch checks it.
	static constexpr bool stamped = closed_set_detail::first_unstamped( nodes ) == Root;

	// The kind of a class of the set; a class outside it does not compile.
	template < class T >
	static constexpr kind_t kind_of = []
	{
		for ( std::size_t i = 0; i < count; ++i )
			if ( nodes[i].cls == std::meta::dealias( ^^T ) )
				return static_cast< kind_t >( i );
		throw "closed_set: the class is not in the set";
	}();

	// The first kind after the subtree of T.
	template < class T >
	static constexpr kind_t end_of = static_cast< kind_t >( nodes[kind_of< T >].end );

	template < class T >
	static constexpr bool is_a( kind_t k ) { return k >= kind_of< T > && k < end_of< T >; }

	// Every named member function of every class of the set, with the index of its class, in class
	// order: the one members_of pass the dispatchers and their checks share.
	struct member
	{
		std::meta::info fn;
		std::size_t cls;
	};
	static consteval std::vector< member > collect_members()
	{
		std::vector< member > out;
		for ( std::size_t i = 0; i < count; ++i )
			for ( std::meta::info x : std::meta::members_of( nodes[i].cls, std::meta::access_context::unchecked() ) )
				if ( std::meta::is_function( x ) && std::meta::has_identifier( x ) )
					out.push_back( { x, i } );
		return out;
	}
	static constexpr std::span< const member > members = std::define_static_array( collect_members() );

	// A chained hash index over members by identifier, built in one pass. Lookups walk one short
	// chain, so the scans below see only the members a virtual's name can match.
	static consteval auto make_by_name()
	{
		const std::size_t cap = std::bit_ceil( members.size() * 2 + 1 );
		std::vector< std::uint32_t > head( cap, closed_set_detail::kNoMember ), next( members.size(), closed_set_detail::kNoMember );
		for ( std::uint32_t i = 0; i < members.size(); ++i )
		{
			const std::uint32_t b = static_cast< std::uint32_t >(
				closed_set_detail::hash_name( std::meta::identifier_of( members[i].fn ) ) & ( cap - 1 ) );
			next[i] = head[b];
			head[b] = i;
		}
		return std::pair{ std::define_static_array( head ), std::define_static_array( next ) };
	}
	static constexpr auto by_name = make_by_name();
	static consteval std::vector< member > named( std::string_view name )
	{
		std::vector< member > out;
		const auto mask = static_cast< std::uint32_t >( by_name.first.size() - 1 );
		for ( std::uint32_t i = by_name.first[closed_set_detail::hash_name( name ) & mask]; i != closed_set_detail::kNoMember;
			i = by_name.second[i] )
			if ( std::meta::identifier_of( members[i].fn ) == name )
				out.push_back( members[i] );
		std::ranges::reverse( out );
		return out;
	}

	static consteval std::meta::info find_impl( std::meta::info owner, std::string_view name, std::meta::info sig )
	{
		std::string full( name );
		full += "_Impl";
		const std::size_t o = index_of_class( owner );
		for ( const member &m : named( full ) )
			if ( m.cls == o && std::meta::type_of( m.fn ) == sig )
				return m.fn;
		throw "closed_set: no M_Impl of that signature";
	}

	static consteval std::size_t index_of_class( std::meta::info c )
	{
		for ( std::size_t i = 0; i < count; ++i )
			if ( nodes[i].cls == c )
				return i;
		throw "closed_set: the class is not in the set";
	}

	// Whether a class at or above cls and below owner declares a member named name of type type.
	static consteval bool declared_between( std::size_t owner, std::size_t cls, std::string_view name, std::meta::info type )
	{
		for ( const member &m : named( name ) )
			if ( m.cls > owner && m.cls <= cls && cls < nodes[m.cls].end && std::meta::type_of( m.fn ) == type )
				return true;
		return false;
	}

	// The classes, from impl's owner down, that declare impl's name with impl's type: impl and its
	// overrides, in pre-order. A kind runs the last of them whose subtree contains it.
	static consteval std::vector< member > collect_overriders( std::meta::info impl )
	{
		const std::string_view name = std::meta::identifier_of( impl );
		const std::meta::info type = std::meta::type_of( impl );
		const std::size_t owner = index_of_class( std::meta::parent_of( impl ) );
		std::vector< member > out{ { impl, owner } };
		for ( const member &m : named( name ) )
			if ( m.cls > owner && m.cls < nodes[owner].end && std::meta::type_of( m.fn ) == type )
				out.push_back( m );
		return out;
	}
	template < std::meta::info Impl >
	static constexpr std::span< const member > overriders = std::define_static_array( collect_overriders( Impl ) );

	// For every kind, the overriders index of the nearest override at or above its class.
	// Narrow to one byte when the set fits; single-override dispatchers skip the table entirely.
	template < std::meta::info Impl >
	static consteval auto make_nearest()
	{
		constexpr auto o = overriders< Impl >;
		using index_t = std::conditional_t< ( o.size() < 255 ), std::uint8_t, std::uint16_t >;
		constexpr index_t none = std::numeric_limits< index_t >::max();
		std::vector< index_t > direct( count, none ), out( count, none );
		for ( std::size_t j = 0; j < o.size(); ++j )
			direct[o[j].cls] = static_cast< index_t >( j );
		for ( std::size_t i = 0; i < count; ++i )
			out[i] = direct[i] != none ? direct[i] : ( i ? out[nodes[i].parent] : none );
		return std::define_static_array( out );
	}
	template < std::meta::info Impl >
	static constexpr auto nearest = make_nearest< Impl >();

	template < std::meta::info Impl >
	static auto nearest_at( kind_t k )
	{
		constexpr auto o = overriders< Impl >;
		if constexpr ( o.size() == 1 )
		{
			constexpr std::size_t lo = o[0].cls;
			constexpr std::size_t hi = nodes[lo].end;
			return ( k >= lo && k < hi ) ? std::uint8_t{ 0 } : std::uint8_t{ 0xff };
		}
		else
			return nearest< Impl >[k];
	}

	// What `override` would have rejected, as a message naming the class; empty if nothing:
	//   - a class below the owner declaring plain M of impl's type (it hides the dispatcher);
	//   - an M_Impl below the owner of a type no M_Impl of the owner has (a drifted override),
	//     unless a class between it and the owner declares its own dispatcher M of that type (a
	//     separate method that shares the name).
	static consteval std::string check( std::meta::info impl )
	{
		const std::string_view impl_name = std::meta::identifier_of( impl );
		if ( !impl_name.ends_with( "_Impl" ) )
			return std::string( "closed_set: " ) + std::string( impl_name ) + " must be named M_Impl";
		const std::string_view plain = impl_name.substr( 0, impl_name.size() - 5 );
		const std::meta::info type = std::meta::type_of( impl );
		const std::size_t owner = index_of_class( std::meta::parent_of( impl ) );
		auto owner_has = [&]( std::meta::info t )
		{
			for ( const member &m : named( impl_name ) )
				if ( m.cls == owner && std::meta::type_of( m.fn ) == t )
					return true;
			return false;
		};
		for ( const member &m : named( plain ) )
		{
			if ( m.cls <= owner || m.cls >= nodes[owner].end )
				continue;
			if ( std::meta::type_of( m.fn ) == type )
				return std::string( "closed_set: " ) + std::string( std::meta::display_string_of( nodes[m.cls].cls ) )
					+ "::" + std::string( plain ) + " hides the dispatcher of "
					+ std::string( std::meta::display_string_of( nodes[owner].cls ) ) + "; name it " + std::string( impl_name );
		}
		for ( const member &m : named( impl_name ) )
		{
			if ( m.cls <= owner || m.cls >= nodes[owner].end )
				continue;
			const std::meta::info t = std::meta::type_of( m.fn );
			if ( t != type && !owner_has( t ) && !declared_between( owner, m.cls, plain, t ) )
				return std::string( "closed_set: " ) + std::string( std::meta::display_string_of( nodes[m.cls].cls ) )
					+ "::" + std::string( impl_name ) + " has type " + std::string( std::meta::display_string_of( t ) )
					+ ", which no " + std::string( std::meta::display_string_of( nodes[owner].cls ) ) + "::"
					+ std::string( impl_name ) + " has";
		}
		return {};
	}

	// The body of the dispatcher M that replaces a virtual of a class of the set:
	//   void CHudElement::Think() { HudKinds::dispatch< ^^CHudElement::Think_Impl >( this, m_kind ); }
	// The kind maps to the nearest override, and the dense equality chain below becomes a
	// direct jump table: one load, one jump, a direct call.
	template < std::meta::info Impl, class Self, class... Args >
	static decltype( auto ) dispatch( Self *self, kind_t k, Args &&...args )
	{
		static_assert( check( Impl ).empty(), check( Impl ) );
		// A kind set by hand that was never set (kNoKind) or is out of range: trap, rather than read past the
		// table. A stamped set cannot have one, so it pays nothing.
		if constexpr ( !stamped )
			if ( k >= count ) [[unlikely]]
				__builtin_trap();
		constexpr auto o = overriders< Impl >;
		const auto oi = nearest_at< Impl >( k );
		template for ( constexpr std::size_t j : std::views::iota( std::size_t{ 0 }, o.size() ) )
		{
			if ( oi != j )
				continue;
			constexpr member m = o[j];
			if constexpr ( std::meta::is_deleted( m.fn ) )
				std::unreachable();
			else
			{
				using C = typename[:nodes[m.cls].cls:];
				using Target = std::conditional_t< std::is_const_v< Self >, const C, C >;
				return static_cast< Target * >( self )->[:m.fn:]( std::forward< Args >( args )... );
			}
		}
		std::unreachable();
	}

	// dispatch for an overloaded M, whose M_Impl cannot be named by ^^: the class that declares M,
	// M's name and its signature.
	//   return EntKinds::dispatch_overload< ^^CBaseEntity, "KeyValue", bool( const char *, const char * ) >( this, m_kind, k, v );
	template < std::meta::info Owner, closed_set_detail::name Name, class Sig, class Self, class... Args >
	static decltype( auto ) dispatch_overload( Self *self, kind_t k, Args &&...args )
	{
		constexpr std::meta::info fallback = find_impl( Owner, Name.view(), ^^Sig );
		return dispatch< fallback >( self, k, std::forward< Args >( args )... );
	}

	// f.template operator()< T >() for the class of kind k (a listed class: the kind of an object).
	template < class F >
	static decltype( auto ) visit( kind_t k, F &&f )
	{
		template for ( constexpr std::size_t i : std::views::iota( std::size_t{ 0 }, count ) )
			if constexpr ( nodes[i].leaf )
				if ( k == i )
					return f.template operator()< typename[:nodes[i].cls:] >();
		std::unreachable();
	}

	// Deletes an object of the set as the class of its kind: the way to destroy one through a pointer to a
	// base (nothing in a set has a virtual destructor, so `delete` on a base pointer would skip the leaf).
	template < class Object >
	static void destroy( Object *p, kind_t k )
	{
		visit( k, [p]< class T >()
		{
			if constexpr ( std::is_base_of_v< Object, T > )
				delete static_cast< T * >( p );
			else
				std::unreachable();	// the object is not of a class derived from Object
		} );
	}
};
}
