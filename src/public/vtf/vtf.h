#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.serialization;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import std;
#include "bitmap/imageformat.h"

#include "vtf/vtf_declarations.h"

// #define VTF_FILE_FORMAT_ONLY to just include the vtf header and none of the code declaration



//-----------------------------------------------------------------------------
// Cubemap edge-matching helpers used by IVTFTexture's implementation
//-----------------------------------------------------------------------------
struct ResourceEntryInfo;
struct VTFFileHeader_t;
class S3RGBA;

class CEdgePos
{
public:
	CEdgePos() {}
	CEdgePos( int ix, int iy )
	{
		x = ix;
		y = iy;
	}

	void operator +=( const CEdgePos &other ) 
	{ 
		x += other.x;
		y += other.y;
	}

	void operator /=( int val )
	{ 
		x /= val;
		y /= val;
	}

	CEdgePos operator >>( int shift )
	{ 
		return CEdgePos( x >> shift, y >> shift );
	}

	CEdgePos operator *( int shift )
	{ 
		return CEdgePos( x * shift, y * shift );
	}

	CEdgePos operator -( const CEdgePos &other ) 
	{ 
		return CEdgePos( x - other.x, y - other.y );
	}

	CEdgePos operator +( const CEdgePos &other ) 
	{ 
		return CEdgePos( x + other.x, y + other.y );
	}

	bool operator!=( const CEdgePos &other )
	{
		return !( *this == other );
	}

	bool operator==( const CEdgePos &other )
	{
		return x==other.x && y==other.y;
	}

	int x, y;
};


class CEdgeIncrements
{
public:
	CEdgePos iFace1Start, iFace1End;
	CEdgePos iFace1Inc, iFace2Inc;
	CEdgePos iFace2Start, iFace2End;
};


class CEdgeMatch
{
public:
	int m_iFaces[2];	// Which faces are touching.
	int m_iEdges[2];	// Which edge on each face is touching.
	int m_iCubeVerts[2];// Which of the cube's verts comprise this edge?
	bool m_bFlipFace2Edge;
};


class CCornerMatch
{
public:
	// The info for the 3 edges that match at this corner.
	int m_iFaces[3];
	int m_iFaceEdges[3];
};


class CEdgeFaceIndex
{
public:
	int m_iEdge;
	int m_iFace;
};


inline constexpr auto NUM_EDGE_MATCHES = 12;
inline constexpr auto NUM_CORNER_MATCHES = 8;


//-----------------------------------------------------------------------------
// Interface to get at various bits of a VTF texture (implemented in vtf.cpp).
//-----------------------------------------------------------------------------
class IVTFTexture
{
public:
	// Initializes the texture and allocates space for the bits
	// In most cases, you shouldn't force the mip count.
	bool Init( int nWidth, int nHeight, int nDepth, ImageFormat fmt, int nFlags, int iFrameCount, int nForceMipCount = -1 );

	// Methods to set other texture fields
	void SetBumpScale( float flScale );
	void SetReflectivity( const Vector &vecReflectivity );

	// Methods to initialize the low-res image
	void InitLowResImage( int nWidth, int nHeight, ImageFormat fmt );

	// set the resource data (for writers). pass size=0 to delete data. if pdata is not null,
	// the resource data will be copied from *pData
	void *SetResourceData( uint32 eType, void const *pData, std::size_t nDataSize );

	// find the resource data and return a pointer to it. The data pointed to by this pointer will
	// go away when the ivtftexture does. retruns null if resource not present
	void *GetResourceData( uint32 eType, std::size_t *pDataSize ) const;

	// Locates the resource entry info if it's present, easier than crawling array types
	bool HasResourceEntry( uint32 eType ) const;

	// Retrieve available resource types of this IVTFTextures
	//		arrTypesBuffer			buffer to be filled with resource types available.
	//		numTypesBufferElems		how many resource types the buffer can accomodate.
	// Returns:
	//		number of resource types available (can be greater than "numTypesBufferElems"
	//		in which case only first "numTypesBufferElems" are copied to "arrTypesBuffer")
	unsigned int GetResourceTypes( uint32 *arrTypesBuffer, int numTypesBufferElems ) const;

	// When unserializing, we can skip a certain number of mip levels,
	// and we also can just load everything but the image data
	// NOTE: If you load only the buffer header, you'll need to use the
	// VTFBufferHeaderSize() method below to only read that much from the file
	// NOTE: If you skip mip levels, the height + width of the texture will
	// change to reflect the size of the largest read in mip level
	bool Unserialize( ks::byte_reader &buf, bool bHeaderOnly = false, int nSkipMipLevels = 0 );
	bool Serialize( ks::byte_writer &buf );

	// These are methods to help with optimization:
	// Once the header is read in, they indicate where to start reading
	// other data (measured from file start), and how many bytes to read....
	void LowResFileInfo( int *pStartLocation, int *pSizeInBytes) const;
	void ImageFileInfo( int nFrame, int nFace, int nMip, int *pStartLocation, int *pSizeInBytes) const;
	int FileSize( int nMipSkipCount = 0 ) const;

	// Attributes...
	int Width() const;
	int Height() const;
	int Depth() const;
	int MipCount() const;

	// returns the size of one row of a particular mip level
	int RowSizeInBytes( int nMipLevel ) const;

	// returns the size of one face of a particular mip level
	int FaceSizeInBytes( int nMipLevel ) const;

	ImageFormat Format() const;
	int FaceCount() const;
	int FrameCount() const;
	int Flags() const;

	float BumpScale() const;

	int LowResWidth() const;
	int LowResHeight() const;
	ImageFormat LowResFormat() const;

	// NOTE: reflectivity[0] = blue, [1] = greem, [2] = red
	const Vector &Reflectivity() const;

	bool IsCubeMap() const;
	bool IsNormalMap() const;
	bool IsVolumeTexture() const;

	// Computes the dimensions of a particular mip level
	void ComputeMipLevelDimensions( int iMipLevel, int *pMipWidth, int *pMipHeight, int *pMipDepth ) const;

	// Computes the size (in bytes) of a single mipmap of a single face of a single frame 
	int ComputeMipSize( int iMipLevel ) const;

	// Computes the size of a subrect (specified at the top mip level) at a particular lower mip level
	void ComputeMipLevelSubRect( Rect_t* pSrcRect, int nMipLevel, Rect_t *pSubRect ) const;

	// Computes the size (in bytes) of a single face of a single frame
	// All mip levels starting at the specified mip level are included
	int ComputeFaceSize( int iStartingMipLevel = 0 ) const;

	// Computes the total size (in bytes) of all faces, all frames
	int ComputeTotalSize() const;

	// Returns the base address of the image data
	uint8 *ImageData();

	// Returns a pointer to the data associated with a particular frame, face, and mip level
	uint8 *ImageData( int iFrame, int iFace, int iMipLevel );

	// Returns a pointer to the data associated with a particular frame, face, mip level, and offset
	uint8 *ImageData( int iFrame, int iFace, int iMipLevel, int x, int y, int z = 0 );

	// Returns the base address of the low-res image data
	uint8 *LowResImageData();

	// Converts the textures image format. Use IMAGE_FORMAT_DEFAULT
	// if you want to be able to use various tool functions below
	void ConvertImageFormat( ImageFormat fmt, bool bNormalToDUDV, bool bNormalToDXT5GA = false );

	// NOTE: The following methods only work on textures using the
	// IMAGE_FORMAT_DEFAULT!

	// Generate spheremap based on the current cube faces (only works for cubemaps)
	// The look dir indicates the direction of the center of the sphere
	// NOTE: Only call this *after* cube faces have been correctly
	// oriented (using FixCubemapFaceOrientation)
	void GenerateSpheremap( LookDir_t lookDir = LOOK_DOWN_Z );

	// Generate spheremap based on the current cube faces (only works for cubemaps)
	// The look dir indicates the direction of the center of the sphere
	// NOTE: Only call this *after* cube faces have been correctly
	// oriented (using FixCubemapFaceOrientation)
	void GenerateHemisphereMap( uint8 *pSphereMapBitsRGBA, int targetWidth, 
		int targetHeight, LookDir_t lookDir, int iFrame );

	// Fixes the cubemap faces orientation from our standard to the
	// standard the material system needs.
	void FixCubemapFaceOrientation( );

	// Generates mipmaps from the base mip levels
	void GenerateMipmaps();

	// Put 1/miplevel (1..n) into alpha.
	void PutOneOverMipLevelInAlpha();

	// Scale alpha by miplevel/mipcount
	void PremultAlphaWithMipFraction();
	
	// Computes the reflectivity
	void ComputeReflectivity( );

	// Computes the alpha flags
	void ComputeAlphaFlags();

	// Generate the low-res image bits
	bool ConstructLowResImage();

	// Gets the texture all internally consistent assuming you've loaded
	// mip 0 of all faces of all frames
	void PostProcess(bool bGenerateSpheremap, LookDir_t lookDir = LOOK_DOWN_Z, bool bAllowFixCubemapOrientation = true, bool bLoadedMiplevels = false);

	// Blends adjacent pixels on cubemap borders, since the card doesn't do it. If the texture
	// is S3TC compressed, then it has to do it AFTER the texture has been compressed to prevent
	// artifacts along the edges.
	//
	// If bSkybox is true, it assumes the faces are oriented in the way the engine draws the skybox
	// (which happens to be different from the way cubemaps have their faces).
	void MatchCubeMapBorders( int iStage, ImageFormat finalFormat, bool bSkybox );

	// Sets threshhold values for alphatest mipmapping
	void SetAlphaTestThreshholds( float flBase, float flHighFreq );

	bool IsPreTiled() const;


	// Sets post-processing flags (settings are copied, pointer passed to distinguish between structure versions)
	void SetPostProcessingSettings( VtfProcessingOptions const *pOptions );

	IVTFTexture();
	~IVTFTexture();
	IVTFTexture( const IVTFTexture & ) = delete;
	IVTFTexture &operator=( const IVTFTexture & ) = delete;

	// Normalize the top mip level if necessary
	void NormalizeTopMipLevel();

	void Compute2DGradient();

private:
	// Unserialization
	bool ReadHeader( ks::byte_reader &buf, VTFFileHeader_t &header );

	void BlendCubeMapEdgePalettes(
		int iFrame,
		int iMipLevel,
		const CEdgeMatch *pMatch );

	void BlendCubeMapCornerPalettes(
		int iFrame,
		int iMipLevel,
		const CCornerMatch *pMatch );

	void MatchCubeMapS3TCPalettes(
		CEdgeMatch edgeMatches[NUM_EDGE_MATCHES],
		CCornerMatch cornerMatches[NUM_CORNER_MATCHES]
		);
	
	void SetupFaceVert( int iMipLevel, int iVert, CEdgePos &out );
	void SetupEdgeIncrement( CEdgePos &start, CEdgePos &end, CEdgePos &inc );

	void SetupTextureEdgeIncrements( 
		int iMipLevel,
		int iFace1Edge,
		int iFace2Edge,
		bool bFlipFace2Edge,
		CEdgeIncrements *incs );
	
	void BlendCubeMapFaceEdges(
		int iFrame,
		int iMipLevel,
		const CEdgeMatch *pMatch );

	void BlendCubeMapFaceCorners(
		int iFrame,
		int iMipLevel,
		const CCornerMatch *pMatch );

	void BuildCubeMapMatchLists( CEdgeMatch edgeMatches[NUM_EDGE_MATCHES], CCornerMatch cornerMatches[NUM_CORNER_MATCHES], bool bSkybox );

	// Allocate image data blocks with an eye toward re-using memory
	bool AllocateImageData( int nMemorySize );
	bool AllocateLowResImageData( int nMemorySize );

	// Compute the mip count based on the size + flags
	int ComputeMipCount( ) const;

	// Unserialization of low-res data
	bool LoadLowResData( ks::byte_reader &buf );

	// Unserialization of new resource data
	bool LoadNewResources( ks::byte_reader &buf );

	// Unserialization of image data
	bool LoadImageData( ks::byte_reader &buf, const VTFFileHeader_t &header, int nSkipMipLevels );

	// Shutdown
	void Shutdown();
	void ReleaseResources();

	// Makes a single frame of spheremap
	void ComputeSpheremapFrame( unsigned char **ppCubeFaces, unsigned char *pSpheremap, LookDir_t lookDir );

	// Makes a single frame of spheremap
	void ComputeHemispheremapFrame( unsigned char **ppCubeFaces, unsigned char *pSpheremap, LookDir_t lookDir );

	// Serialization of image data
	bool WriteImageData( ks::byte_writer &buf );

	// Computes the size (in bytes) of a single mipmap of a single face of a single frame 
	int ComputeMipSize( int iMipLevel, ImageFormat fmt ) const;

	// Computes the size (in bytes) of a single face of a single frame
	// All mip levels starting at the specified mip level are included
	int ComputeFaceSize( int iStartingMipLevel, ImageFormat fmt ) const;

	// Computes the total size of all faces, all frames
	int ComputeTotalSize( ImageFormat fmt ) const;

	// Computes the location of a particular face, frame, and mip level
	int GetImageOffset( int iFrame, int iFace, int iMipLevel, ImageFormat fmt ) const;

	// Locates the resource entry info if it's present
	ResourceEntryInfo *FindResourceEntryInfo( unsigned int eType );
	ResourceEntryInfo const *FindResourceEntryInfo( unsigned int eType ) const;
	
	// Inserts the resource entry info if it's not present
	ResourceEntryInfo *FindOrCreateResourceEntryInfo( unsigned int eType );

	// Removes the resource entry info if it's present
	bool RemoveResourceEntryInfo( unsigned int eType );

private:
	// This is to make sure old-format .vtf files are read properly
	int				m_nVersion[2];

	int				m_nWidth;
	int				m_nHeight;
	int 			m_nDepth;
	ImageFormat		m_Format;

	int				m_nMipCount;
	int				m_nFaceCount;
	int				m_nFrameCount;

	int				m_nImageAllocSize;
	int				m_nFlags;
	unsigned char	*m_pImageData;

	Vector			m_vecReflectivity;
	float			m_flBumpScale;
	
	// FIXME: Do I need this?
	int				m_iStartFrame;

	// Low res data
	int				m_nLowResImageAllocSize;
	ImageFormat		m_LowResImageFormat;
	int				m_nLowResImageWidth;
	int				m_nLowResImageHeight;
	unsigned char	*m_pLowResImageData;

	// Used while fixing mipmap edges.
	std::vector< S3RGBA > m_OriginalData;

	// Alpha threshholds
	float			m_flAlphaThreshhold;
	float			m_flAlphaHiFreqThreshhold;

	std::vector< ResourceEntryInfo > m_arrResourcesInfo;

	struct ResourceMemorySection
	{
		ResourceMemorySection() { std::memset( this, 0, sizeof( *this ) ); }

		int				m_nDataAllocSize;
		int				m_nDataLength;
		unsigned char	*m_pData;

		bool AllocateData( int nMemorySize );
		bool LoadData( ks::byte_reader &buf );
		bool WriteData( ks::byte_writer &buf ) const;
	};
	std::vector< ResourceMemorySection > m_arrResourcesData;
	std::vector< ResourceMemorySection > m_arrResourcesData_ForReuse;	// Maintained to keep allocated memory blocks when unserializing from files

	VtfProcessingOptions m_Options;
};

//-----------------------------------------------------------------------------
// Class factory
//-----------------------------------------------------------------------------
IVTFTexture *CreateVTFTexture();
void DestroyVTFTexture( IVTFTexture *pTexture );

//-----------------------------------------------------------------------------
// Allows us to only load in the first little bit of the VTF file to get info
// Clients should read this much into a byte_reader and then pass it in to
// Unserialize
//-----------------------------------------------------------------------------
int VTFFileHeaderSize( int nMajorVersion = -1, int nMinorVersion = -1 );

//-----------------------------------------------------------------------------
// 360 Conversion
//-----------------------------------------------------------------------------
typedef bool (*CompressFunc_t)( ks::byte_reader &inputBuffer, ks::byte_writer &outputBuffer );
bool ConvertVTFTo360Format( const char *pDebugName, ks::byte_reader &sourceBuf, ks::byte_writer &targetBuf, CompressFunc_t pCompressFunc, int nMaxMip = 0 );
bool ConvertVTFToPS3Format( const char *pDebugName, ks::byte_reader &sourceBuf, ks::byte_writer &targetBuf, CompressFunc_t pCompressFunc, int nMaxMip = 0 );
bool SRGBCorrectImage( uint8 *pImage,int imageSize, ImageFormat	imageFormat);

//-----------------------------------------------------------------------------
// 360 Preload
//-----------------------------------------------------------------------------
bool GetVTFPreload360Data( const char *pDebugName, ks::byte_reader &fileBufferIn, ks::byte_writer &preloadBufferOut );
bool GetVTFPreloadPS3Data( const char *pDebugName, ks::byte_reader &fileBufferIn, ks::byte_writer &preloadBufferOut );

import std;

//-----------------------------------------------------------------------------
// Disk format for VTF files ver. 7.2 and earlier
//
// NOTE: After the header is the low-res image data
// Then follows image data, which is sorted in the following manner
//
//	for each mip level (starting with 1x1, and getting larger)
//		for each animation frame
//			for each face
//				store the image data for the face
//
// NOTE: In memory, we store the data in the following manner:
//	for each animation frame
//		for each face
//			for each mip level (starting with the largest, and getting smaller)
//				store the image data for the face
//
// This is done because the various image manipulation function we have
// expect this format
//-----------------------------------------------------------------------------
// Disk format for VTF files ver. 7.3
//
// NOTE: After the header is the array of ResourceEntryInfo structures,
// number of elements in the array is defined by "numResources".
// there are entries for:
//		eRsrcLowResImage	=	low-res image data
//		eRsrcSheet			=	sheet data
//		eRsrcImage			=	image data
// {
//	for each mip level (starting with 1x1, and getting larger)
//		for each animation frame
//			for each face
//				store the image data for the face
//
// NOTE: In memory, we store the data in the following manner:
//	for each animation frame
//		for each face
//			for each mip level (starting with the largest, and getting smaller)
//				store the image data for the face
// }
//
//-----------------------------------------------------------------------------


#include "datamap.h"

#pragma pack(1)

// version number for the disk texture cache
inline constexpr auto VTF_MAJOR_VERSION = 7;
inline constexpr auto VTF_MINOR_VERSION = 5;

//-----------------------------------------------------------------------------
// !!!!CRITICAL!!!! BEFORE YOU CHANGE THE FORMAT
//
// The structure sizes ARE NOT what they appear, regardless of Pack(1).
// The "VectorAligned" causes invisible padding in the FINAL derived structure.
// 
// Each VTF format has been silently plagued by this.
//
// LOOK AT A 7.3 FILE. The 7.3 structure ends at 0x48 as you would expect by
// counting structure bytes. But, the "Infos" start at 0x50! because the PC
// compiler pads, the 360 compiler does NOT.
//-----------------------------------------------------------------------------

struct VTFFileBaseHeader_t
{
	char fileTypeString[4]; // "VTF" Valve texture file
	int version[2]; 		// version[0].version[1]
	int headerSize;
};

struct VTFFileHeaderV7_1_t : public VTFFileBaseHeader_t 
{
	uint16	width;
	uint16	height;
	uint32	flags;
	uint16	numFrames;
	uint16	startFrame;
	// must manually align in order to maintain pack(1) expected layout with existing binaries
	char			pad1[4];
	Vector			reflectivity;
	char			pad2[4];
	float			bumpScale;
	ImageFormat		imageFormat;
	uint8	numMipLevels;
	ImageFormat		lowResImageFormat;
	uint8	lowResImageWidth;
	uint8	lowResImageHeight;	
};

struct VTFFileHeaderV7_2_t : public VTFFileHeaderV7_1_t
{

	uint16 depth;
};

template <typename T1, typename T2> [[gnu::always_inline]] inline constexpr auto BYTE_POS( T1 byteVal, T2 shft ) { return uint32( uint32(uint8(byteVal)) << uint8(shft * 8) ); }
#define MK_VTF_RSRC_ID(a, b, c)		uint32( BYTE_POS(a, 0) | BYTE_POS(b, 1) | BYTE_POS(c, 2) )
#define MK_VTF_RSRCF(d)				BYTE_POS(d, 3)

// Special section for stock resources types
enum ResourceEntryType
{
	// Legacy stock resources, readin/writing are handled differently (i.e. they do not have the length tag word!)
	VTF_LEGACY_RSRC_LOW_RES_IMAGE	= MK_VTF_RSRC_ID( 0x01, 0, 0 ),	// Low-res image data
	VTF_LEGACY_RSRC_IMAGE			= MK_VTF_RSRC_ID( 0x30, 0, 0 ),	// Image data

	// New extended resource
	VTF_RSRC_SHEET = MK_VTF_RSRC_ID( 0x10, 0, 0 ),			// Sheet data
};

// Bytes with special meaning when set in a resource type
enum ResourceEntryTypeFlag
{
	RSRCF_HAS_NO_DATA_CHUNK	= MK_VTF_RSRCF( 0x02 ),	// Resource doesn't have a corresponding data chunk
	RSRCF_MASK				= MK_VTF_RSRCF( 0xFF )	// Mask for all the flags
};

// Header details constants
enum HeaderDetails
{
	MAX_RSRC_DICTIONARY_ENTRIES = 32,		// Max number of resources in dictionary
	MAX_X360_RSRC_DICTIONARY_ENTRIES = 4,	// 360 needs this to be slim, otherwise preload size suffers
};

struct ResourceEntryInfo
{
	union
	{ 
		uint32	eType;		// Use MK_VTF_??? macros to be endian compliant with the type
		uint8	chTypeBytes[4];
	};
	uint32		resData;	// Resource data or offset from the beginning of the file
};

struct VTFFileHeaderV7_3_t : public VTFFileHeaderV7_2_t
{

	char			pad4[3];
	uint32	numResources;

	// must manually align in order to maintain pack(1) expected layout with existing binaries
	char			pad5[8];
	
	// AFTER THE IMPLICIT PADDING CAUSED BY THE COMPILER....
	// *** followed by *** ResourceEntryInfo resources[0];
	// Array of resource entry infos sorted ascending by type
};

struct VTFFileHeader_t : public VTFFileHeaderV7_3_t
{
};

inline constexpr auto VTF_X360_MAJOR_VERSION = 0x0360;
inline constexpr auto VTF_X360_MINOR_VERSION = 8;
struct VTFFileHeaderX360_t : public VTFFileBaseHeader_t 
{
	uint32	flags;
	uint16	width;					// actual width of data in file
	uint16	height;					// actual height of data in file
	uint16	depth;					// actual depth of data in file
	uint16	numFrames;
	uint16	preloadDataSize;		// exact size of preload data (may extend into image!)
	uint8	mipSkipCount;			// used to resconstruct mapping dimensions
	uint8	numResources;
	Vector			reflectivity;			// Resides on 16 byte boundary!
	float			bumpScale;
	ImageFormat		imageFormat;
	uint8	lowResImageSample[4];
	uint32	compressedSize;

	// *** followed by *** ResourceEntryInfo resources[0];
};

// PS3 version of the vtf file header. This is just a copy of the 360 file header
inline constexpr auto VTF_PS3_MAJOR_VERSION = 0x0333;
inline constexpr auto VTF_PS3_MINOR_VERSION = 8;
struct alignas( 16 ) VTFFileHeaderPS3_t : public VTFFileBaseHeader_t 
{
	uint32	flags;
	uint16	width;					// actual width of data in file
	uint16	height;					// actual height of data in file
	uint16	depth;					// actual depth of data in file
	uint16	numFrames;
	uint16	preloadDataSize;		// exact size of preload data (may extend into image!)
	uint8	mipSkipCount;			// used to resconstruct mapping dimensions
	uint8	numResources;
	Vector			reflectivity;			// Resides on 16 byte boundary!
	float			bumpScale;
	ImageFormat		imageFormat;
	uint8	lowResImageSample[4];
	uint32	compressedSize;

	uint8 _padding_ps3[4];			// padding it to 64 bytes

	// *** followed by *** ResourceEntryInfo resources[0];
};

///////////////////////////
//  Resource Extensions  //
///////////////////////////

// extended texture lod control:
#define VTF_RSRC_TEXTURE_LOD_SETTINGS ( MK_VTF_RSRC_ID( 'L','O','D' ) )
struct TextureLODControlSettings_t
{
	// What to clamp the dimenstions to, mip-map wise, when at picmip 0. keeps texture from
	// exceeding (1<<m_ResolutionClamp) at picmip 0.  at picmip 1, it won't exceed
	// (1<<(m_ResolutionClamp-1)), etc.
	uint8 m_ResolutionClampX;
	uint8 m_ResolutionClampY;

	uint8 m_ResolutionClampX_360;
	uint8 m_ResolutionClampY_360;
};

// Extended flags and settings:
#define VTF_RSRC_TEXTURE_SETTINGS_EX ( MK_VTF_RSRC_ID( 'T','S','0' ) )
struct TextureSettingsEx_t
{
	enum Flags0			// flags0 byte mask
	{
		UNUSED = 0x01,
	};

	uint8 m_flags0;		// a bitwise combination of Flags0
	uint8 m_flags1;		// set to zero. for future expansion.
	uint8 m_flags2;		// set to zero. for future expansion.
	uint8 m_flags3;		// set to zero. for future expansion.
};

#define VTF_RSRC_TEXTURE_CRC ( MK_VTF_RSRC_ID( 'C','R','C' ) )

#pragma pack()
