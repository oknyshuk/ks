#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "iclientrenderable.h"
#include "iclientnetworkable.h"
#include "iclientthinkable.h"
#include "string_t.h"
import ks.math.compressed_vector;
import ks.math.vector;

struct Ray_t;
class CGameTrace;
typedef CGameTrace trace_t;
class CMouthInfo;
class IClientEntityInternal;
struct SpatializationInfo_t;


//-----------------------------------------------------------------------------
// Purpose: All client entities must implement this interface.
//-----------------------------------------------------------------------------
class IClientEntity : public IClientUnknown, public IClientRenderable, public IClientNetworkable, public IClientThinkable
{
public:
	// Delete yourself.
	void			Release( void );

	// Network origin + angles
	const Vector&	GetAbsOrigin( void ) const;
	const QAngle&	GetAbsAngles( void ) const;

	CMouthInfo		*GetMouth( void );

	// Retrieve sound spatialization info for the specified sound on this entity
	// Return false to indicate sound is not audible
	bool			GetSoundSpatialization( SpatializationInfo_t& info );

	bool			IsBlurred( void );

	// every interface of the entity carries the kind of the object
	void SetObjKind( ClientObjKind kind )
	{
		m_unknownKind = m_renderableKind = m_networkableKind = m_thinkableKind = kind;
	}
};

//-----------------------------------------------------------------------------
// The hooks of the client: one function per method of client_objects.h, which runs it for the client's
// object of the interface (the object's ClientObjKind says which class it is). Installed once by the client
// (game/client/client_hooks.cpp); the engine's forwarders (engine/staticpropmgr.cpp) call it for every object
// that is not the engine's own. Null until the client is loaded (a dedicated server has none).
//-----------------------------------------------------------------------------
// ", a, b" for the parameters ( a, b ), nothing for ( )
#define KS_CLIENT_TAIL( ... ) __VA_OPT__( , ) __VA_ARGS__
#define KS_CLIENT_HOOK_MEMBER( Iface, Id, Ret, Name, Const, Params, Args ) \
	Ret ( *Id )( Const Iface *pSelf KS_CLIENT_TAIL Params );

struct ClientObjectHooks
{
	KS_CLIENT_OBJECT_METHODS( KS_CLIENT_HOOK_MEMBER )
};

extern const ClientObjectHooks *g_pClientObjectHooks;
