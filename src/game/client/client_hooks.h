// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// The hooks of the client's object interfaces (public/client_objects.h, public/icliententity.h): for every method
// the function that finds the concrete class of the object by its ClientObjKind and runs the method there.
// This is textually included by the one translation unit of ks.client that sees every class of the closed set
// (detailobjectsystem.cpp: CDetailModel is private to it) and installs the hooks at load.
//
// Every class must declare the method it is asked for (or inherit it from a non-interface class);
// otherwise the call finds the interface's own forwarder and recurses. Checked at compile time: name
// lookup of `&T::Name` (any return type, overrides may be covariant) must not deduce an interface class.
// gcc ice: do not use members_of here; enumerating a module class's members makes GCC declare its
// implicit members lazily, which ICEs in import_export_decl.

namespace client_hooks
{
consteval bool is_interface_class( std::meta::info t )
{
	t = std::meta::remove_cv( t );
	return t == ^^IClientUnknown || t == ^^IClientRenderable || t == ^^IClientNetworkable || t == ^^IClientThinkable
		|| t == ^^IClientEntity || t == ^^IClientModelRenderable || t == ^^IHandleEntity;
}

template <class From, class To> using with_const_of = std::conditional_t<std::is_const_v<From>, const To, To>;

[[noreturn]] inline void BadObjectKind( const char *pszInterface )
{
	Error( "client object of an unknown kind called through %s\n", pszInterface );
	__builtin_trap();
}

template <class R, class P, class F> R visit_unknown( P *pSelf, F &&f )
{
	switch ( pSelf->m_unknownKind )
	{
	case ClientObjKind::Entity:				return f( static_cast<with_const_of<P, CBaseEntity> *>( pSelf ) );
	case ClientObjKind::DetailModel:		return f( static_cast<with_const_of<P, CDetailModel> *>( pSelf ) );
	case ClientObjKind::ParticleBinding:	return f( static_cast<with_const_of<P, CParticleEffectBinding> *>( pSelf ) );
	case ClientObjKind::NewParticleEffect:	return f( static_cast<with_const_of<P, CNewParticleEffect> *>( pSelf ) );
	case ClientObjKind::Beam:				return f( static_cast<with_const_of<P, Beam_t> *>( pSelf ) );
	case ClientObjKind::TempEntity:			return f( static_cast<with_const_of<P, CBaseTempEntity> *>( pSelf ) );
	default:								BadObjectKind( "IClientUnknown" );
	}
}

template <class R, class P, class F> R visit_renderable( P *pSelf, F &&f )
{
	switch ( pSelf->m_renderableKind )
	{
	case ClientObjKind::Entity:				return f( static_cast<with_const_of<P, CBaseEntity> *>( pSelf ) );
	case ClientObjKind::DetailModel:		return f( static_cast<with_const_of<P, CDetailModel> *>( pSelf ) );
	case ClientObjKind::ParticleBinding:	return f( static_cast<with_const_of<P, CParticleEffectBinding> *>( pSelf ) );
	case ClientObjKind::NewParticleEffect:	return f( static_cast<with_const_of<P, CNewParticleEffect> *>( pSelf ) );
	case ClientObjKind::Beam:				return f( static_cast<with_const_of<P, Beam_t> *>( pSelf ) );
	default:								BadObjectKind( "IClientRenderable" );
	}
}

template <class R, class P, class F> R visit_networkable( P *pSelf, F &&f )
{
	switch ( pSelf->m_networkableKind )
	{
	case ClientObjKind::Entity:				return f( static_cast<with_const_of<P, CBaseEntity> *>( pSelf ) );
	case ClientObjKind::TempEntity:			return f( static_cast<with_const_of<P, CBaseTempEntity> *>( pSelf ) );
	default:								BadObjectKind( "IClientNetworkable" );
	}
}

// only entities
template <class R, class P, class F> R visit_entity_only( P *pSelf, F &&f )
{
	return f( static_cast<with_const_of<P, CBaseEntity> *>( pSelf ) );
}

#define KS_CLIENT_CHECKED_CALL( Ret, Name, Const, Params, Args ) \
	[&]( auto *p ) -> Ret \
	{ \
		using Object = std::remove_cv_t<std::remove_pointer_t<decltype( p )>>; \
		using Owner = std::remove_pointer_t<decltype( []<class C, class R>( R ( C::* ) Params Const ) -> C * { return nullptr; }( &Object::Name ) )>; \
		static_assert( !is_interface_class( ^^Owner ), "the class does not declare the method: it would call the interface's forwarder" ); \
		return p->Name Args; \
	}

#define KS_CLIENT_HOOK_UNKNOWN( Iface, Id, Ret, Name, Const, Params, Args ) \
	[]( Const Iface *pSelf KS_CLIENT_TAIL Params ) -> Ret { return visit_unknown< Ret >( pSelf, KS_CLIENT_CHECKED_CALL( Ret, Name, Const, Params, Args ) ); },
#define KS_CLIENT_HOOK_RENDERABLE( Iface, Id, Ret, Name, Const, Params, Args ) \
	[]( Const Iface *pSelf KS_CLIENT_TAIL Params ) -> Ret { return visit_renderable< Ret >( pSelf, KS_CLIENT_CHECKED_CALL( Ret, Name, Const, Params, Args ) ); },
#define KS_CLIENT_HOOK_NETWORKABLE( Iface, Id, Ret, Name, Const, Params, Args ) \
	[]( Const Iface *pSelf KS_CLIENT_TAIL Params ) -> Ret { return visit_networkable< Ret >( pSelf, KS_CLIENT_CHECKED_CALL( Ret, Name, Const, Params, Args ) ); },
#define KS_CLIENT_HOOK_ENTITY( Iface, Id, Ret, Name, Const, Params, Args ) \
	[]( Const Iface *pSelf KS_CLIENT_TAIL Params ) -> Ret { return visit_entity_only< Ret >( pSelf, KS_CLIENT_CHECKED_CALL( Ret, Name, Const, Params, Args ) ); },

inline const ClientObjectHooks s_hooks = {
	KS_CLIENT_UNKNOWN_METHODS( KS_CLIENT_HOOK_UNKNOWN )
	KS_CLIENT_RENDERABLE_METHODS( KS_CLIENT_HOOK_RENDERABLE )
	KS_CLIENT_MODELRENDERABLE_METHODS( KS_CLIENT_HOOK_ENTITY )
	KS_CLIENT_NETWORKABLE_METHODS( KS_CLIENT_HOOK_NETWORKABLE )
	KS_CLIENT_THINKABLE_METHODS( KS_CLIENT_HOOK_ENTITY )
	KS_CLIENT_ENTITY_METHODS( KS_CLIENT_HOOK_ENTITY )
};

// the hooks of the engine's ICollideable methods for the client's collision property
#define KS_CLIENT_COLLIDEABLE_HOOK( Id, Ret, Name, Const, Params, Args ) \
	[]( Const ICollideable *pSelf KS_COLLIDEABLE_TAIL Params ) -> Ret { return static_cast< Const CCollisionProperty * >( pSelf )->Name Args; },
inline const CollideableHooks s_collideableHooks = { KS_COLLIDEABLE_METHODS( KS_CLIENT_COLLIDEABLE_HOOK ) };

// installed when the client is loaded
static const bool s_collideableInstalled = ( g_pClientCollideableHooks = &s_collideableHooks, true );
static const bool s_installed = ( g_pClientObjectHooks = &s_hooks, true );
}
