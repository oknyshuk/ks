#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.basetypes;
import ks.core.wchartypes;
import ks.platform;
import ks.core.platform;
import ks.tier1.closed_set;
import ks.tier1.filename_table;

class CAudioSource;

class CSfxTable
{
public:
	CSfxTable();

	// gets sound name, possible decorated with prefixes (dispatches on m_Kind, SfxKinds below)
	const char	*getname( char *pBuf, std::size_t bufLen );
	// a sound of the sound dictionary: the name its file name handle stands for
	const char	*getname_Impl( char *pBuf, std::size_t bufLen );
	// gets the filename, the part after the optional prefixes
	const char			*GetFileName(char *pBuf, std::size_t bufLen );
	FileNameHandle_t	GetFileNameHandle();

	void				SetFileNameHandle( FileNameHandle_t hName );
	bool				IsPrecachedSound();
	void				OnNameChanged( const char *pName );

	std::uint16_t		m_Kind;
	FileNameHandle_t	m_fnHandle;		// key in the sound dictionary, null until named
	CAudioSource		*pSource;

	bool				m_bUseErrorFilename : 1;
	bool				m_bIsUISound : 1;
	bool				m_bIsLateLoad : 1;
	bool				m_bMixGroupsCached : 1;
	bool				m_bIsMusic : 1;

	byte				m_mixGroupCount;
	// UNDONE: Use a fixed bit vec here?
	byte				m_mixGroupList[8];

private:
	// Only set in debug mode so you can see the name.
	const char *m_pDebugName;
};

// The one entry S_DummySfx() hands out (snd_dma.cpp)
class CDummySfx : public CSfxTable
{
public:
	CDummySfx();

	const char *getname_Impl( char *pBuf, std::size_t bufLen );
	void setname( const char *pName );

private:
	char name[MAX_PATH];
};

// A voice channel (voice_sound_engine_interface.cpp)
class CVoiceSfx : public CSfxTable
{
public:
	CVoiceSfx();

	const char *getname_Impl( char *pBuf, std::size_t bufLen );
};

// The closed set of sound table entries: what the name of an entry comes from.
inline constexpr std::meta::info kSfxTables[] = {
	^^CSfxTable,
	^^CDummySfx,
	^^CVoiceSfx,
};
using SfxKinds = ks::closed_set< ^^CSfxTable, kSfxTables >;

inline CDummySfx::CDummySfx() { m_Kind = SfxKinds::kind_of< CDummySfx >; }
inline CVoiceSfx::CVoiceSfx() { m_Kind = SfxKinds::kind_of< CVoiceSfx >; }
