// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

#include "reflect_annotations.h"

// Client material proxies are a closed set (ProxyKinds, material_proxy_kinds.cppm). A proxy class carries
// the name materials use for it:
//   class [[= MaterialProxyName{ .name = "Abs" } ]] CAbsProxy : public CFunctionProxy
// and CreateMaterialProxy finds it by that name.
struct MaterialProxyName { ks::reflect::name_t name; };

// Instantiates the proxy registered under proxyName (case-insensitive), or nullptr.
IMaterialProxy *CreateMaterialProxy( const char *proxyName );
