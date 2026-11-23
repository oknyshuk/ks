#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
class IPhysicsObject;
// A non-owning, optional handle to any object with (public)
//	int ShouldMoveTo( IPhysicsObject *pObject, const Vector &position );
class IPhysicsPlayerControllerEvent
{
public:
	IPhysicsPlayerControllerEvent() = default;
	IPhysicsPlayerControllerEvent( std::nullptr_t ) {}

	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, IPhysicsPlayerControllerEvent > )
	IPhysicsPlayerControllerEvent( T *pHandler )
	{
		if ( !pHandler )
			return;
		m_pHandler = pHandler;
		m_pfnShouldMoveTo = []( void *p, IPhysicsObject *pObject, const Vector &position ) -> int { return static_cast< T * >( p )->ShouldMoveTo( pObject, position ); };
	}

	explicit operator bool() const { return m_pHandler != nullptr; }

	int ShouldMoveTo( IPhysicsObject *pObject, const Vector &position ) const { return m_pfnShouldMoveTo( m_pHandler, pObject, position ); }

private:
	void *m_pHandler = nullptr;
	int ( *m_pfnShouldMoveTo )( void *, IPhysicsObject *, const Vector & ) = nullptr;
};

enum PlayerContactState_t
{
	PLAYER_CONTACT_PHYSICS = 1,
	PLAYER_CONTACT_GAMEOBJECT = 2,
};

class IPhysicsPlayerController
{
public:

	void Update( const Vector &position, const Vector &velocity, float secondsToArrival, bool onground, IPhysicsObject *ground );
	void SetEventHandler( IPhysicsPlayerControllerEvent handler );
	bool IsInContact( void );
	void MaxSpeed( const Vector &maxVelocity );

	// allows game code to change collision models
	void SetObject( IPhysicsObject *pObject );
	// UNDONE: Refactor this and shadow controllers into a single class/interface through IPhysicsObject
	int GetShadowPosition( Vector *position, QAngle *angles );
	void StepUp( float height );
	void Jump();
	void GetShadowVelocity( Vector *velocity );
	IPhysicsObject *GetObject();
	void GetLastImpulse( Vector *pOut );

	void SetPushMassLimit( float maxPushMass );
	void SetPushSpeedLimit( float maxPushSpeed );
	
	float GetPushMassLimit();
	float GetPushSpeedLimit();
	bool WasFrozen();
	// returns bitfield e.g. 0 (no contacts), 1 (has physics contact), 2 (contact matching nGameFlags), 3 (both 1 & 2)
	uint32 GetContactState( uint16 nGameFlags );

	IPhysicsPlayerController( IPhysicsObject *pObject );
	~IPhysicsPlayerController();
	IPhysicsPlayerController( const IPhysicsPlayerController & ) = delete;
	IPhysicsPlayerController &operator=( const IPhysicsPlayerController & ) = delete;

	// JoltObjectListener
	void OnJoltPhysicsObjectDestroyed( IPhysicsObject *pObject );
	// JoltPhysicsController
	void OnPreSimulate( float flDeltaTime );

private:
	void SetObjectInternal( IPhysicsObject *pObject );
	void SetGround( IPhysicsObject *pObject );

	IPhysicsObject *m_pObject = nullptr;
	IPhysicsPlayerControllerEvent m_pHandler;

	// Jolt space
	IPhysicsObject *m_pGround = nullptr;
	Vector m_groundPos { 0.0f, 0.0f, 0.0f };

	Vector m_targetPosition { 0.0f, 0.0f, 0.0f };		// Where we want to be
	Vector m_targetVelocity { 0.0f, 0.0f, 0.0f };		// How we want to be
	float m_secondsToArrival = std::numeric_limits<float>::epsilon();	// When we want to be

	float m_maxSpeed = 0.0f;
	float m_maxDampSpeed = 0.0f;
	float m_maxAngular = 0.0f;
	float m_maxDampAngular = 0.0f;
	float m_teleportDistance = 0.0f;
	bool m_isPhysicallyControlled = false;		// If true we're a bone follower on an NPC or something...
	bool m_allowTranslation = false;			// Should we translate?
	bool m_allowRotation = false;				// Should we rotate?

	float m_flPushableMassLimit = 1e4f;
	float m_flPushableSpeedLimit = 1e4f;

	uint16 m_savedMaterialIndex = 0;
};
