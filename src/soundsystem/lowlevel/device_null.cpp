#include <SDL3/SDL.h>	// before any import: device_kinds.h sees the SDL device
#include "device_kinds.h"
import ks.core.dbg;
import ks.core.platform;
import ks.core.wchartypes;
import ks.platform;
import ks.tier1.strtools;
import std;
#include "soundsystem/lowlevel.h"

std::atomic<int> g_nDetectedAudioError(0);
std::atomic<int> g_nDetectedBufferStarvation( 0 );
uint g_nDeviceStamp = 0x100;

// The null device's behaviour is IAudioDevice2's default implementation.
const wchar_t *IAudioDevice2::GetDeviceID_Impl() const
{
	static wchar_t deviceID[4] = {0};
	return deviceID;
}

void IAudioDevice2::OutputDebugInfo_Impl() const
{
	Msg( "Sound Disabled.\n" );
}

CAudioDeviceNull2::CAudioDeviceNull2() : IAudioDevice2( AudioDeviceKinds::kind_of< CAudioDeviceNull2 > )
{
	m_pName = "Sound Disabled";
	m_nChannels = 2;
	m_nSampleBits = 16;
	m_nSampleRate = int(MIX_DEFAULT_SAMPLING_RATE);
	m_bIsActive = false;
	m_bIsHeadphone = false;
	m_bSupportsBufferStarvationDetection = false;
	m_bIsCaptureDevice = false;
}

// IAudioDevice2 dispatch.
void IAudioDevice2::OutputBuffer( int nChannels, CAudioMixBuffer *pChannelArray )
{
	AudioDeviceKinds::dispatch< ^^IAudioDevice2::OutputBuffer_Impl >( this, m_kind, nChannels, pChannelArray );
}

void IAudioDevice2::Shutdown( void )
{
	AudioDeviceKinds::dispatch< ^^IAudioDevice2::Shutdown_Impl >( this, m_kind );
}

int IAudioDevice2::QueuedBufferCount()
{
	return AudioDeviceKinds::dispatch< ^^IAudioDevice2::QueuedBufferCount_Impl >( this, m_kind );
}

int IAudioDevice2::EmptyBufferCount()
{
	return AudioDeviceKinds::dispatch< ^^IAudioDevice2::EmptyBufferCount_Impl >( this, m_kind );
}

void IAudioDevice2::CancelOutput( void )
{
	AudioDeviceKinds::dispatch< ^^IAudioDevice2::CancelOutput_Impl >( this, m_kind );
}

void IAudioDevice2::WaitForComplete()
{
	AudioDeviceKinds::dispatch< ^^IAudioDevice2::WaitForComplete_Impl >( this, m_kind );
}

void IAudioDevice2::UpdateFocus( bool bWindowHasFocus )
{
	AudioDeviceKinds::dispatch< ^^IAudioDevice2::UpdateFocus_Impl >( this, m_kind, bWindowHasFocus );
}

void IAudioDevice2::ClearBuffer()
{
	AudioDeviceKinds::dispatch< ^^IAudioDevice2::ClearBuffer_Impl >( this, m_kind );
}

const wchar_t *IAudioDevice2::GetDeviceID() const
{
	return AudioDeviceKinds::dispatch< ^^IAudioDevice2::GetDeviceID_Impl >( this, m_kind );
}

void IAudioDevice2::OutputDebugInfo() const
{
	AudioDeviceKinds::dispatch< ^^IAudioDevice2::OutputDebugInfo_Impl >( this, m_kind );
}

bool IAudioDevice2::SetShouldPlayWhenNotInFocus( bool bPlayEvenWhenNotInFocus )
{
	return AudioDeviceKinds::dispatch< ^^IAudioDevice2::SetShouldPlayWhenNotInFocus_Impl >( this, m_kind, bPlayEvenWhenNotInFocus );
}

void IAudioDevice2::Destroy( IAudioDevice2 *pDevice )
{
	if ( !pDevice )
		return;

	AudioDeviceKinds::visit( pDevice->m_kind, [&]< class T >() { delete static_cast< T * >( pDevice ); } );
}


IAudioDevice2 *Audio_CreateNullDevice()
{
	return new CAudioDeviceNull2;
}

int Audio_EnumerateDevices( eSubSystems_t nSubsystem, audio_device_description_t *pDeviceListOut, int nListCount )
{
	int nDeviceCount = 0;
	switch( nSubsystem )
	{
	case AUDIO_SUBSYSTEM_SDL:
		nDeviceCount = Audio_EnumerateSDLDevices( pDeviceListOut, nListCount );
		break;
	case AUDIO_SUBSYSTEM_NULL:
		nDeviceCount = 1;
		if ( nListCount > 0 )
		{
			pDeviceListOut[0].InitAsNullDevice();
			V_strcpy_safe( pDeviceListOut[0].m_friendlyName, "Sound Disabled" );
		}
		break;
	}
	return nDeviceCount;
}

int CAudioDeviceList::FindDeviceById( const wchar_t *pId, finddevice_t nFind )
{
	for ( int i = 0; i < std::ssize( m_list ); i++ )
	{
		if ( nFind == FIND_AVAILABLE_DEVICE_ONLY && !m_list[i].m_bIsAvailable )
			continue;
		if ( !V_wcscmp( pId, m_list[i].m_deviceName ) )
			return i;
	}
	return -1;
}


audio_device_description_t *CAudioDeviceList::FindDeviceById( const char *pId )
{
	wchar_t tempName[256];
	V_strtowcs( pId, -1, tempName, std::size( tempName ) );
	int nDevice = FindDeviceById( tempName, FIND_AVAILABLE_DEVICE_ONLY );
	if ( nDevice >= 0 && nDevice < std::ssize( m_list ) )
		return &m_list[nDevice];
	return nullptr;
}


void CAudioDeviceList::BuildDeviceList( eSubSystems_t nPreferredSubsystem )
{
	m_nDeviceStamp = g_nDeviceStamp;
	audio_device_description_t initList[32];
	int nCount = Audio_EnumerateDevices( nPreferredSubsystem, initList, std::size( initList ) );

	// No XAudio2?  Fall back to direct sound.
	if ( nCount == 0 && nPreferredSubsystem == AUDIO_SUBSYSTEM_XAUDIO )
	{
		nPreferredSubsystem = AUDIO_SUBSYSTEM_DSOUND;
		nCount = Audio_EnumerateDevices( nPreferredSubsystem, initList, std::size( initList ) );
	}

	m_nSubsystem = nPreferredSubsystem;
	// No sound devices?  Add a NULL device.
	if ( nCount == 0 )
	{
		nCount = Audio_EnumerateDevices( AUDIO_SUBSYSTEM_NULL, initList, std::size( initList ) );
	}
	if ( m_list.empty() )
	{
		m_list.assign( initList, initList + nCount );
		for ( int i = 0; i < std::ssize( m_list ); i++ )
		{
			m_list[i].m_bIsAvailable = true;
		}
	}
	else
	{
		for ( int i = 0; i < std::ssize( m_list ); i++ )
		{
			m_list[i].m_bIsAvailable = false;
			m_list[i].m_bIsDefault = false;
		}
		for ( int i = 0; i < nCount; i++ )
		{
			int nIndex = FindDeviceById( initList[i].m_deviceName, FIND_ANY_DEVICE );
			if ( nIndex >= 0 )
			{
				m_list[nIndex] = initList[i];
			}
			else
			{
				m_list.push_back( initList[i] );
			}
		}
	}
	UpdateDefaultDevice();
}

bool CAudioDeviceList::UpdateDeviceList()
{
	if ( m_nDeviceStamp == g_nDeviceStamp )
		return false;

	BuildDeviceList( m_nSubsystem );
	return true;
}

void CAudioDeviceList::UpdateDefaultDevice()
{
	m_nDefaultDevice = -1;
	int nFirst = -1;
	for ( int i = 0; i < std::ssize( m_list ); i++ )
	{
		if ( m_list[i].m_bIsAvailable )
		{
			if ( nFirst < 0 )
			{
				nFirst = i;
			}
			if ( m_list[i].m_bIsDefault )
			{
				m_nDefaultDevice = i;
				break;
			}
		}
	}
	if ( m_nDefaultDevice < 0 )
	{
		m_nDefaultDevice = nFirst;
	}
}

IAudioDevice2 *CAudioDeviceList::CreateDevice( audio_device_init_params_t &params )
{
	contract_assert( IsValid() );
	int nSubsystem = m_nSubsystem;

	if ( params.m_bOverrideDevice )
	{
		nSubsystem = params.m_nOverrideSubsystem;
	}

	nSubsystem = AUDIO_SUBSYSTEM_SDL;

	if ( nSubsystem == AUDIO_SUBSYSTEM_SDL )
	{
		IAudioDevice2 *pDevice = Audio_CreateSDLDevice( params );
		if ( pDevice )
			return pDevice;

		Warning("Failed to initialize SDL device!\n");
		nSubsystem = AUDIO_SUBSYSTEM_NULL;
	}

	// failed
	return Audio_CreateNullDevice();
}

const wchar_t *CAudioDeviceList::GetDeviceToCreate( audio_device_init_params_t &params )
{
	if ( params.m_bOverrideDevice )
	{
		int nIndex = FindDeviceById( params.m_overrideDeviceName, FIND_AVAILABLE_DEVICE_ONLY );
		if ( nIndex >= 0 )
		{
			return m_list[nIndex].m_deviceName;
		}
	}
	contract_assert( m_nDefaultDevice >= 0 && m_nDefaultDevice < std::ssize( m_list ) );
	return m_list[m_nDefaultDevice].m_deviceName;
}


int SpeakerConfigValueToChannelCount( int nSpeakerConfig )
{
	// headphone or stereo
	switch( nSpeakerConfig )
	{
	case -1:
		return 0;
	case 0: // headphone
	case 2: // stereo
		return 2;
	case 4: // quad surround
		return 4;

	case 5: // 5.1 surround
		return 6;

	case 7: // 7.1 surround 
		return 8;
	}

	// doesn't map to anything, return stereo
	contract_assert( false && "Bad speaker config requested\n" );
	return 2;
}

int ChannelCountToSpeakerConfigValue( int nChannelCount, bool bIsHeadphone )
{
	switch( nChannelCount )
	{
	case 2:
		return bIsHeadphone ? 0 : 2;
	case 4:
		return 4;
	case 6:
		return 5;
	case 8:
		return 7;
	}
	contract_assert( false && "Bad channel count\n" );
	return 2;
}

bool Audio_PollErrorEvents()
{
	int nError = g_nDetectedAudioError.exchange(0);

	return nError != 0;
}
