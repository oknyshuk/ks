#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2013 Valve Corporation

// Purpose: Provide interface to the custom texture generator

#include "materialsystem/icompositetexture.h"



class ICompositeTextureGenerator
{
public:
	bool Process( void );
	bool Process_Impl( void ) = delete;
	bool ForceRegenerate( ICompositeTexture *pTexture );
	bool ForceRegenerate_Impl( ICompositeTexture *pTexture ) = delete;
};
