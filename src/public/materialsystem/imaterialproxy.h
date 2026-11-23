#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.platform;
import ks.tier1.keyvalues;

inline constexpr const char *IMATERIAL_PROXY_INTERFACE_VERSION = "_IMaterialProxy003";

class IMaterial;

// Not polymorphic: the client defines the operations (material_proxy_dispatch.cpp), switching over
// m_nProxyKind, the closed set of client material proxies.
class IMaterialProxy
{
public:
	[[gnu::weak]] bool Init( IMaterial* pMaterial, KeyValues *pKeyValues );
	[[gnu::weak]] void OnBind( void * );
	[[gnu::weak]] void Release();
	[[gnu::weak]] IMaterial *GetMaterial();
	[[gnu::weak]] bool CanBeCalledAsync() const;

	// The defaults of the operations above, which the client dispatches over its closed set of proxies
	// (game/client/material_proxy_kinds.cppm); a proxy class overrides them by declaring its own.
	bool Init_Impl( IMaterial* pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void * );
	void Release_Impl();
	IMaterial *GetMaterial_Impl();
	bool CanBeCalledAsync_Impl() const;

	unsigned short m_nProxyKind = 0;

protected:
	~IMaterialProxy() = default;
};
