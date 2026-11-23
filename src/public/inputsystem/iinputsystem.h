#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.platwindow;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.map_ops;
#include "inputsystem/InputEnums.h"
#include "inputsystem/ButtonCode.h"
#include "inputsystem/AnalogCode.h"
import std;
#include "input_device.h"
#include "inputsystem/posix_stubs.h"

class ILauncherMgr;

///-----------------------------------------------------------------------------
/// A handle to a cursor icon
///-----------------------------------------------------------------------------
struct InputCursorHandle_t__ { int unused; };
using InputCursorHandle_t = InputCursorHandle_t__ *;
inline constexpr auto INPUT_CURSOR_HANDLE_INVALID = ( (InputCursorHandle_t)0 );


///-----------------------------------------------------------------------------
/// An enumeration describing well-known cursor icons
///-----------------------------------------------------------------------------
enum InputStandardCursor_t
{
	INPUT_CURSOR_NONE	= 0,
	INPUT_CURSOR_ARROW,
	INPUT_CURSOR_IBEAM,   
	INPUT_CURSOR_HOURGLASS,
	INPUT_CURSOR_CROSSHAIR,
	INPUT_CURSOR_WAITARROW,
	INPUT_CURSOR_UP,
	INPUT_CURSOR_SIZE_NW_SE,
	INPUT_CURSOR_SIZE_NE_SW,
	INPUT_CURSOR_SIZE_W_E,
	INPUT_CURSOR_SIZE_N_S,
	INPUT_CURSOR_SIZE_ALL,
	INPUT_CURSOR_NO,
	INPUT_CURSOR_HAND,

	INPUT_CURSOR_COUNT
};



///-----------------------------------------------------------------------------
/// Main interface for input. This is a low-level interface, creating an
/// OS-independent queue of low-level input events which were sampled since
/// the last call to PollInputState. It also contains facilities for cursor
/// control and creation.
///-----------------------------------------------------------------------------
class IInputSystem
{
public:
	//--------------------------------------------------------
	// Lifetime: the startup code calls Connect, Init, Shutdown, Disconnect in a fixed order.
	//--------------------------------------------------------
	bool Connect();
	void Disconnect();
	InitReturnVal_t Init();
	void Shutdown();

	/// Attach, detach input system from a particular window
	/// This window should be the root window for the application
	/// Only 1 window should be attached at any given time.
	void AttachToWindow( void* hWnd );
	void DetachFromWindow( );

	/// Enables/disables input. PollInputState will not update current 
	/// button/analog states when it is called if the system is disabled.
	void EnableInput( bool bEnable );

	/// Enables/disables the windows message pump. PollInputState will not
	/// Peek/Dispatch messages if this is disabled
	void EnableMessagePump( bool bEnable );

	/// Polls the current input state
	void PollInputState( bool bIsInGame = false );

	/// Gets the time of the last polling in ms
	int GetPollTick() const;

	/// Is a button down? "Buttons" are binary-state input devices (mouse buttons, keyboard keys)
	bool IsButtonDown( ButtonCode_t code ) const;

	/// Returns the tick at which the button was pressed and released
	int GetButtonPressedTick( ButtonCode_t code ) const;
	int GetButtonReleasedTick( ButtonCode_t code ) const;

	/// Gets the value of an analog input device this frame
	/// Includes joysticks, mousewheel, mouse
	int GetAnalogValue( AnalogCode_t code ) const;

	/// Gets the change in a particular analog input device this frame
	/// Includes joysticks, mousewheel, mouse
	int GetAnalogDelta( AnalogCode_t code ) const;

	/// Returns the input events since the last poll
	int GetEventCount() const;
	const InputEvent_t* GetEventData( ) const;

	// Motion Controller status
	bool	   MotionControllerActive() const;
	Quaternion GetMotionControllerOrientation() const; // Pointer direction
	float	   GetMotionControllerPosX() const;
	float	   GetMotionControllerPosY() const;
	int		   GetMotionControllerDeviceStatus() const;
	uint64		   GetMotionControllerDeviceStatusFlags() const;
	void	   SetMotionControllerDeviceStatus( int nStatus );
	void	   SetMotionControllerCalibrationInvalid( void );
	void	   StepMotionControllerCalibration( void );
	void	   ResetMotionControllerScreenCalibration( void );

	/// Posts a user-defined event into the event queue; this is expected
	/// to be called in overridden wndprocs connected to the root panel.
	void PostUserEvent( const InputEvent_t &event );

	/// Returns the number of joysticks
	int GetJoystickCount() const;

	/// Enable/disable joystick, it has perf costs
	void EnableJoystickInput( int nJoystick, bool bEnable );

	/// Enable/disable diagonal joystick POV (simultaneous POV buttons down)
	void EnableJoystickDiagonalPOV( int nJoystick, bool bEnable );

	/// Sample the joystick and append events to the input queue
	void SampleDevices( void );

	// FIXME: Currently force-feedback is only supported on the Xbox 360
	void SetRumble( float fLeftMotor, float fRightMotor, int userId = INVALID_USER_ID );
	void StopRumble( int userId = INVALID_USER_ID );

	/// Resets the input state
	void ResetInputState();

	/// Convert back + forth between ButtonCode/AnalogCode + strings
	const char *ButtonCodeToString( ButtonCode_t code ) const;
	const char *AnalogCodeToString( AnalogCode_t code ) const;
	ButtonCode_t StringToButtonCode( const char *pString ) const;
	AnalogCode_t StringToAnalogCode( const char *pString ) const;

	/// Sleeps until input happens. Pass a negative number to sleep infinitely
	void SleepUntilInput( int nMaxSleepTimeMS = -1 );

	/// Convert back + forth between virtual codes + button codes
	// FIXME: This is a temporary piece of code
	ButtonCode_t VirtualKeyToButtonCode( int nVirtualKey ) const;
	int ButtonCodeToVirtualKey( ButtonCode_t code ) const;
	ButtonCode_t ScanCodeToButtonCode( int lParam ) const;

	/// How many times have we called PollInputState?
	int GetPollCount() const;

	/// Sets the cursor position
	void SetCursorPosition( int x, int y );

	/// Tells the input system to generate UI-related events, defined
	/// in inputsystem/inputenums.h (see IE_FirstUIEvent)
	/// We could have multiple clients that care about UI-related events
	/// so we refcount the clients with an Add/Remove strategy. If there
	/// are no interested clients, the UI events are not generated
	void AddUIEventListener();
	void RemoveUIEventListener();

	/// Returns the currently attached window
	PlatWindow_t GetAttachedWindow() const;

	/// Creates a cursor using one of the well-known cursor icons
	InputCursorHandle_t GetStandardCursor( InputStandardCursor_t id );

	/// Loads a cursor defined in a file
	InputCursorHandle_t LoadCursorFromFile( const char *pFileName, const char *pPathID = nullptr );

	/// Sets the cursor icon
	void SetCursorIcon( InputCursorHandle_t hCursor );

	/// Gets the cursor position
	void GetCursorPosition( int *pX, int *pY );

	/// Mouse capture
	void EnableMouseCapture( PlatWindow_t hWnd );
	void DisableMouseCapture();
	
	// Mouse visibility, tell inputsystem when we hide stuff rather than querying the OS which is expensive on OSX
	void SetMouseCursorVisible( bool bVisible );


	void DisableHardwareCursor( void );
	void EnableHardwareCursor( void );
	
	/// Reset the current cursor icon.  Used to reset the icon in the case of alt+tabs where the cursor has been forced to a different
	/// icon because it was outside of the client rect during the reload.
	void ResetCursorIcon();

	// read and clear accumulated raw input values
	void GetRawMouseAccumulators( float& accumX, float& accumY );

	// ========================================================================
	// Platform Input Device Interface
	//
	// This section provides a way to determine what Input/controller setup(s) are available on a
	//  given platform (PC, MAC, PS3, XBox) and what input device is currently selected/in use on
	//  the local client
	//
	//  Modules outside of the inputsystem need this information for tasks such as statistics, 
	//  achievements, and player rankings which take into account what input controller setup the 
	//  player is using on a per-platform basis.
	//
	//  The platform can be specified because a dedicate server may be running on a different 
	//    platform than the clients connected to it.
	// 
	// The master list of input devices and platforms used here is located in src\common\input_device.h 
	//
	// The methods here allow the user to write platform agnostic code to iterate through and
	//  and process the list of input devices specific to the current (or specified) platform 
	//  without seeing devices not applicable to that platform.
	// 
	// Terminology:
	//   Connected Device    = Input setup is connected and available for use, can be more than one
	//   Current Device		 = Input setup being actively used
	// 

	// ================================================================
	// Input Device Functions specific to the local client and hardware
	// ================================================================

	// Manage the list of input devices that are connected
	InputDevice_t GetConnectedInputDevices( void );				// returns the bitfield of all connected devices
	bool IsInputDeviceConnected( InputDevice_t device );
	void SetInputDeviceConnected( InputDevice_t device, bool connected = true );
	InputDevice_t IsOnlySingleDeviceConnected( void );

	// Access the currently selected Input device
	InputDevice_t GetCurrentInputDevice( void );				// returns the enum referring to the one currently selected device
	bool IsDeviceReadingInput( InputDevice_t device ) const;			// returns whether the passed in device is the current device.  Returns true if no current device is defined.
	void SetCurrentInputDevice( InputDevice_t device );
	void ResetCurrentInputDevice( void );						// sets the input device to the platform default

	void SampleInputToFindCurrentDevice( bool );  // looks for the next 'significant' button press to determine and set the current input device
	bool IsSamplingForCurrentDevice( void );
	IInputSystem();
	~IInputSystem();
	IInputSystem( const IInputSystem & ) = delete;
	IInputSystem &operator=( const IInputSystem & ) = delete;

	void InitPlatfromInputDeviceInfo( void );

private:

	enum
	{
		STICK1_AXIS_X,
		STICK1_AXIS_Y,
		STICK2_AXIS_X,
		STICK2_AXIS_Y,
		MAX_STICKAXIS
	};
	
	enum
	{
		INPUT_STATE_QUEUED = 0,
		INPUT_STATE_CURRENT,

		INPUT_STATE_COUNT,
	};

public:
	
	struct JoystickInfo_t
	{
		void *m_pDevice;  // Really an SDL_Gamepad*, NULL if not present.
		void *m_pHaptic;  // Really an SDL_Haptic*
		float m_fCurrentRumble;
		bool m_bRumbleEnabled;

		int m_nButtonCount;
		int m_nAxisFlags;
		int m_nDeviceId;
		bool m_bHasPOVControl;
		bool m_bDiagonalPOVControlEnabled;
		unsigned int m_nFlags;
		unsigned int m_nLastPolledButtons;
		unsigned int m_nLastPolledAxisButtons;
		unsigned int m_nLastPolledPOVState;
		unsigned long m_pLastPolledAxes[MAX_JOYSTICK_AXES];
	};
private:
	struct xdevice_t
	{
		int					userId;
		byte				type;			
		byte				subtype;
		word				flags;
		bool				active;
		XINPUT_STATE		states[2];
		int					newState;
		// track Xbox stick keys from previous frame
		xKey_t				lastStickKeys[MAX_STICKAXIS];
		int					stickThreshold[MAX_STICKAXIS];
		float				stickScale[MAX_STICKAXIS];
		int					quitTimeout;
		int					dpadLock;
		// rumble
		XINPUT_VIBRATION	vibration;
		bool				pendingRumbleUpdate;
	};

	struct appKey_t
	{
		int repeats;
		int	sample;
	};

	struct InputState_t
	{
		// Analog states
		std::bitset<BUTTON_CODE_LAST> m_ButtonState;
		int m_ButtonPressedTick[ BUTTON_CODE_LAST ];
		int m_ButtonReleasedTick[ BUTTON_CODE_LAST ];
		int m_pAnalogDelta[ ANALOG_CODE_LAST ];
		int m_pAnalogValue[ ANALOG_CODE_LAST ];
		std::vector< InputEvent_t > m_Events;
		bool m_bDirty;
	};

public:
	// Initializes all Xbox controllers
	void InitializeXDevices( void );

	// Opens an Xbox controller
	void OpenXDevice( xdevice_t* pXDevice, int userId );

	// Closes an Xbox controller
	void CloseXDevice( xdevice_t* pXDevice );

	// Samples the Xbox controllers
	void PollXDevices( void );

	// Samples console mouse
	void PollXMouse();

	// Samples console keyboard
	void PollXKeyboard();

	// Helper function used by ReadXDevice to handle stick direction events
	void HandleXDeviceAxis( xdevice_t *pXDevice, int nAxisValue, xKey_t negativeKey, xKey_t positiveKey, int axisID );

	// Samples an Xbox controller and queues input events
	void ReadXDevice( xdevice_t* pXDevice );

	// Submits force feedback data to an Xbox controller
	void WriteToXDevice( xdevice_t* pXDevice );

	// Sets rumble values for an Xbox controller
	void SetXDeviceRumble( float fLeftMotor, float fRightMotor, int userId );


	void QueueMoveControllerRumble( float fRightMotor );

	// Posts an Xbox key event, ignoring key repeats 
	void PostXKeyEvent( int nUserId, xKey_t xKey, int nSample );

	// Dispatches all joystick button events through the game's window procs
	void ProcessEvent( UINT uMsg, WPARAM wParam, LPARAM lParam );

	// Initializes joysticks
	void InitializeJoysticks( void );

	// Samples the joystick
	void PollJoystick( void );

	// Update the joystick button state
	void UpdateJoystickButtonState( int nJoystick );

	// Update the joystick POV control
	void UpdateJoystickPOVControl( int nJoystick );

	// Record button state and post the event
	void JoystickButtonEvent( ButtonCode_t button, int sample );

private:

	// Purpose: Get raw joystick sample along axis
	void AxisAnalogButtonEvent( ButtonCode_t buttonCode, bool state, int nLastSampleTick );

	// Chains the window message to the previous wndproc
	LRESULT ChainWindowMessage( HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam );

	// Post an event to the queue
	void PostEvent( int nType, int nTick, int nData = 0, int nData2 = 0, int nData3 = 0 );

	// Deals with app deactivation (sends a bunch of button released messages)
	void ActivateInputSystem( bool bActivated );

	// Determines all mouse button presses
	int ButtonMaskFromMouseWParam( WPARAM wParam, ButtonCode_t code = BUTTON_CODE_INVALID, bool bDown = false ) const;

	// Updates the state of all mouse buttons
	void UpdateMouseButtonState( int nButtonMask, ButtonCode_t dblClickCode = BUTTON_CODE_INVALID );

	// Copies the input state record over
	void CopyInputState( InputState_t *pDest, const InputState_t &src, bool bCopyEvents );

	// Post an button press/release event to the queue
	void PostButtonPressedEvent( InputEventType_t nType, int nTick, ButtonCode_t scanCode, ButtonCode_t virtualCode );
	void PostButtonReleasedEvent( InputEventType_t nType, int nTick, ButtonCode_t scanCode, ButtonCode_t virtualCode );

	// Release all buttons
	void ReleaseAllButtons( int nFirstButton = 0, int nLastButton = BUTTON_CODE_LAST - 1 );

	// Zero analog state
	void ZeroAnalogState( int nFirstState, int nLastState );

	// Converts xbox keys to button codes
	ButtonCode_t XKeyToButtonCode( int nUserId, int nXKey ) const;

	// Computes the sample tick
	int ComputeSampleTick();

	// Clears the input state, doesn't generate key-up messages
	void ClearInputState( bool bPurgeState );

	// Called for mouse move events. Sets the current x and y and posts events for the mouse moving.
	void UpdateMousePositionState( InputState_t &state, short x, short y );

	// Should we generate UI events?
	bool ShouldGenerateUIEvents() const;

	// Generates LocateMouseClick messages
	void LocateMouseClick( LPARAM lParam );

	// Initializes, shuts down cursors
	void InitCursors();
	void ShutdownCursors();


	// Poll input state for different OSes.
public:
	void PollInputState_Linux();
	void JoystickHotplugAdded( int joystickIndex );
	void JoystickHotplugRemoved( int joystickId );
	void JoystickButtonPress( int joystickId, int button ); // button is a SDL_CONTROLLER_BUTTON;
	void JoystickButtonRelease( int joystickId, int button ); // same as above.
	void JoystickAxisMotion( int joystickId, int axis, int value );


private:

	ILauncherMgr *m_pLauncherMgr;

	WNDPROC m_ChainedWndProc;
	HWND m_hAttachedHWnd;
	HWND m_hLastIMEHWnd;
	bool m_bEnabled;
	bool m_bPumpEnabled;
	bool m_bIsPolling;
	bool m_bIMEComposing;
	bool m_bIsInGame;

	// Current button state
	InputState_t m_InputState[INPUT_STATE_COUNT];

	DWORD m_StartupTimeTick;
	int m_nLastPollTick;
	int m_nLastSampleTick;
	int m_nPollCount;

	// Mouse button bitmask in MOUSE_FIRST order (bit 0 = MOUSE_LEFT), maintained
	// from SDL button events and handed to UpdateMouseButtonState().
	int m_nMouseButtonState;

	// Mouse wheel hack
	UINT m_uiMouseWheel;

	// Joystick info
	unsigned short m_JoysticksEnabled;	// bit per joystick
	int m_nJoystickCount;
	bool m_bXController;

	float m_flLastControllerPollTime;
public:
	JoystickInfo_t m_pJoystickInfo[ MAX_JOYSTICKS ];

private:

	// Xbox controller info
	appKey_t	m_appXKeys[ INPUT_XUSER_MAX_COUNT ][ XK_MAX_KEYS ];
	xdevice_t	m_XDevices[ INPUT_XUSER_MAX_COUNT ];

	// Used to determine whether to generate UI events
	int			m_nUIEventClientCount;

	// raw mouse input
	bool m_bRawInputSupported;
	int	 m_mouseRawAccumX, m_mouseRawAccumY;

	// Current mouse capture window
	PlatWindow_t m_hCurrentCaptureWnd;

	// For the 'SleepUntilInput' feature
	HANDLE m_hEvent;

	// Cursors, foiled again!
	InputCursorHandle_t m_pDefaultCursors[ INPUT_CURSOR_COUNT ];
	ks::idict< InputCursorHandle_t >	m_UserCursors;

	CSysModule   *m_pXInputDLL;
	CSysModule   *m_pRawInputDLL;

	// NVNT falcon module
	CSysModule	 *m_pNovintDLL;

private:
	bool		m_bCursorVisible;
	bool		m_bMotionControllerActive;
	Quaternion	m_qMotionControllerOrientation;
	float		m_fMotionControllerPosX;
	float		m_fMotionControllerPosY;
	Vector		m_vecMotionControllerPos;
	int			m_nMotionControllerStatus;
	uint64		m_nMotionControllerStatusFlags;

public:

	InputCursorHandle_t m_hCursor;

	// describes all connected devices.  A bitmask of InputDevice entries
	InputDevice_t m_currentlyConnectedInputDevices; 
	// describes the current default input device
	InputDevice_t m_currentInputDevice;
	// number of different input devices on this platform

	bool m_setCurrentInputDeviceOnNextButtonPress;

};

extern IInputSystem *g_pInputSystem;;
