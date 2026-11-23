#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.wchartypes;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import std;

// the file cache can support persisting some calcs
struct SceneCachedData_t
{
	unsigned int	msecs;
	float			m_fLastSpeakSecs;
	int				numSounds;
	int				sceneId;
};

class ISceneFileCache
{
public:
	//--------------------------------------------------------
	// Lifetime: the startup code calls Connect, Init, Shutdown, Disconnect in a fixed order.
	//--------------------------------------------------------
	bool Connect();
	void Disconnect();
	InitReturnVal_t Init();
	void Shutdown();


	// async implemenation
	std::size_t		GetSceneBufferSize( char const *filename );
	bool		GetSceneData( char const *filename, byte *buf, std::size_t bufsize );

	// persisted scene data, returns true if valid, false otherwise
	bool		GetSceneCachedData( char const *pFilename, SceneCachedData_t *pData );
	short		GetSceneCachedSound( int iScene, int iSound );
	const char	*GetSceneString( short stringId );

	// Physically reloads image from disk
	void		Reload();

	ISceneFileCache() = default;
	ISceneFileCache( const ISceneFileCache & ) = delete;
	ISceneFileCache &operator=( const ISceneFileCache & ) = delete;

private:
	// alternate implementation - uses a resident baked image of the file cache, contains all the compiled VCDs
	// single i/o read at startup to mount the image
	int			FindSceneInImage( const char *pSceneName );
	bool		GetSceneDataFromImage( const char *pSceneName, int iIndex, byte *pData, std::size_t *pLength );

	std::vector< std::byte >	m_SceneImageFile;
};

// The one scene file cache (SceneFileCache.cpp)
extern ISceneFileCache g_SceneFileCache;
