// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#pragma once

import std;
import ks.platform;

class CChoreoEvent;
class CChoreoChannel;
class CChoreoActor;
class CChoreoScene;

//-----------------------------------------------------------------------------
// Purpose: During choreo playback, events are triggered by calling back from
//  the scene through this handle. It refers (non-owning) to any object with
//	void StartEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );
//	// Only called for events with HasEndTime() == true
//	void EndEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );
//	// Called for events which have been started but aren't done yet
//	void ProcessEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );
//	// Called for events that are part of a pause condition
//	bool CheckEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );
//  or is empty (no callbacks).
//-----------------------------------------------------------------------------
class IChoreoEventCallback
{
public:
	IChoreoEventCallback() = default;
	IChoreoEventCallback( std::nullptr_t ) {}

	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, IChoreoEventCallback > )
	IChoreoEventCallback( T *pCallback )
	{
		if ( !pCallback )
			return;
		m_pCallback = pCallback;
		m_pfnStartEvent = []( void *p, float t, CChoreoScene *scene, CChoreoEvent *event ) { static_cast< T * >( p )->StartEvent( t, scene, event ); };
		m_pfnEndEvent = []( void *p, float t, CChoreoScene *scene, CChoreoEvent *event ) { static_cast< T * >( p )->EndEvent( t, scene, event ); };
		m_pfnProcessEvent = []( void *p, float t, CChoreoScene *scene, CChoreoEvent *event ) { static_cast< T * >( p )->ProcessEvent( t, scene, event ); };
		m_pfnCheckEvent = []( void *p, float t, CChoreoScene *scene, CChoreoEvent *event ) -> bool { return static_cast< T * >( p )->CheckEvent( t, scene, event ); };
	}

	explicit operator bool() const { return m_pCallback != nullptr; }

	void StartEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event ) const { m_pfnStartEvent( m_pCallback, currenttime, scene, event ); }
	void EndEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event ) const { m_pfnEndEvent( m_pCallback, currenttime, scene, event ); }
	void ProcessEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event ) const { m_pfnProcessEvent( m_pCallback, currenttime, scene, event ); }
	bool CheckEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event ) const { return m_pfnCheckEvent( m_pCallback, currenttime, scene, event ); }

private:
	using EventFn = void ( * )( void *, float, CChoreoScene *, CChoreoEvent * );
	void *m_pCallback = nullptr;
	EventFn m_pfnStartEvent = nullptr;
	EventFn m_pfnEndEvent = nullptr;
	EventFn m_pfnProcessEvent = nullptr;
	bool ( *m_pfnCheckEvent )( void *, float, CChoreoScene *, CChoreoEvent * ) = nullptr;
};
