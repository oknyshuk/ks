#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.wchartypes;
import ks.platform;


import ks.core.types;
import std;

struct model_t;
class CPaintTextureData;

//owned by the client
class IPaintmapDataManager
{
public:
	IPaintmapDataManager( const IPaintmapDataManager & ) = delete;
	IPaintmapDataManager &operator=( const IPaintmapDataManager & ) = delete;
	IPaintmapDataManager( void );
	~IPaintmapDataManager( void );

	void RemoveAllPaint( void );
	void RemovePaint( const model_t *pModel );
	void PaintAllSurfaces( BYTE color );

	void BeginPaintmapsDataAllocation( int iPaintmapCount );

	void AllocatePaintmapData( int iPaintmapID, int iCorrespondingLightMapWidth, int iCorrespondingLightMapHeight );

	void DestroyPaintmapsData( void );

	BYTE* GetPaintmapData( int paintmap );
	
	void GetPaintmapSize( int paintmap, int& width, int& height );

	void OnRestorePaintmaps();

	void UpdatePaintmapTextures();

	void GetPaintmapDataRLE( std::vector< uint32 > &data ) const;
	void LoadPaintmapDataRLE( const std::vector< uint32 > &data );

	CPaintTextureData *m_pPaintTextureDataArray;
	int m_iPaintmaps;
	bool m_bShouldRegister;
};


