// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// The operations of IMaterialProxy, dispatched over the closed set of client material proxies
// (ProxyKinds, material_proxy_kinds.cppm), and the factory that finds a proxy class by its MaterialProxyName.

module;
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialproxy.h"
#include "imaterialproxydict.h"
module ks.client;
import :material_proxy_kinds;

import std;
import ks.platform;
import ks.tier1.keyvalues;

namespace
{
bool EqualsNoCase( std::string_view a, std::string_view b )
{
	return std::ranges::equal( a, b, []( char x, char y ) { return std::tolower( static_cast< unsigned char >( x ) ) == std::tolower( static_cast< unsigned char >( y ) ); } );
}

// The MaterialProxyName of a class of the set, or an empty name.
consteval ks::reflect::name_t ProxyNameOf( std::meta::info c )
{
	for ( std::meta::info a : std::meta::annotations_of_with_type( c, ^^MaterialProxyName ) )
		return std::meta::extract< MaterialProxyName >( a ).name;
	return {};
}
}

// Declared in the global module: defined with C++ language linkage so they stay attached to it.
extern "C++"
{
IMaterialProxy *CreateMaterialProxy( const char *proxyName )
{
	IMaterialProxy *pProxy = nullptr;
	template for ( constexpr std::meta::info c : ProxyKinds::classes )
	{
		constexpr ks::reflect::name_t name = ProxyNameOf( c );
		if constexpr ( !name.empty() )
		{
			using T = typename[: c :];
			if ( !pProxy && EqualsNoCase( name.data, proxyName ) )
			{
				T *p = new T;
				p->m_nProxyKind = ProxyKinds::kind_of< T >;
				pProxy = p;
			}
		}
	}
	return pProxy;
}

bool IMaterialProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	return ProxyKinds::dispatch< ^^IMaterialProxy::Init_Impl >( this, m_nProxyKind, pMaterial, pKeyValues );
}

void IMaterialProxy::OnBind( void *pArg )
{
	ProxyKinds::dispatch< ^^IMaterialProxy::OnBind_Impl >( this, m_nProxyKind, pArg );
}

// Frees the proxy's resources (Release_Impl) and deletes it as its own class.
void IMaterialProxy::Release()
{
	ProxyKinds::dispatch< ^^IMaterialProxy::Release_Impl >( this, m_nProxyKind );
	ProxyKinds::visit( m_nProxyKind, [this]< class T >()
	{
		if constexpr ( std::is_same_v< T, IMaterialProxy > )
			std::unreachable();
		else
			delete static_cast< T * >( this );
	} );
}

IMaterial *IMaterialProxy::GetMaterial()
{
	return ProxyKinds::dispatch< ^^IMaterialProxy::GetMaterial_Impl >( this, m_nProxyKind );
}

bool IMaterialProxy::CanBeCalledAsync() const
{
	return ProxyKinds::dispatch< ^^IMaterialProxy::CanBeCalledAsync_Impl >( this, m_nProxyKind );
}

bool IMaterialProxy::Init_Impl( IMaterial *, KeyValues * ) { return false; }
void IMaterialProxy::OnBind_Impl( void * ) {}
void IMaterialProxy::Release_Impl() {}
IMaterial *IMaterialProxy::GetMaterial_Impl() { return nullptr; }
bool IMaterialProxy::CanBeCalledAsync_Impl() const { return false; }
}

void CEntityMaterialProxy::OnBind_Impl( void *pRenderable )
{
	if ( CBaseEntity *pEnt = EntityOfRenderable( pRenderable ) )
		OnBindEntity( pEnt );
}

void CEntityMaterialProxy::OnBindEntity( CBaseEntity *pEnt )
{
	ProxyKinds::dispatch< ^^CEntityMaterialProxy::OnBindEntity_Impl >( this, m_nProxyKind, pEnt );
}
