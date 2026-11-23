// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "bsptreedata.h"
#include "declare_class.h"
#include "gamebspfile.h"
#include "iclientalphaproperty.h"
#include "icliententity.h"
#include "ivrenderview.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "materialsystem/imesh.h"
#include "model_types.h"
#include "netmessages.h"
module ks.client:detailobjectsystem;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.memalloc;
import ks.core.random;
import ks.core.scratcharena;
import ks.core.types;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.fltx4;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vector4d;
import ks.math.vmatrix;
import ks.platform;
import ks.simd;
import ks.tier1.byte_reader;
import ks.tier1.convar;
import ks.tier1.envelope;
import ks.tier1.exprevaluator;
import ks.tier1.functors;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.map_ops;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.tier1.vector_ops;
import ks.vstdlib.callqueue;
import ks.vstdlib.jobthread;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import :achievements_and_stats_interface;
import :core_types;
import :effects;
import :entity_core;
import :entity_list;
import :env_lighting;
import :precache;

class CDetailObjectSystem;

// The classes of detailobjectsystem.cpp that a closed set lists (a partition, so the set can see them).

struct DetailModelAdvInfo_t
{
	// precaculated angles for shaped sprites
	Vector m_vecAnglesForward[3];
	Vector m_vecAnglesRight[3];		// better to save this mem and calc per sprite ?
	Vector m_vecAnglesUp[3];

	// direction we're avoiding the player
	Vector m_vecCurrentAvoid;

	// yaw to sway on
	float m_flSwayYaw;

	// size of the shape
	float m_flShapeSize;

	int m_iShapeAngle;
	float m_flSwayAmount;

};

struct SpriteInfo_t
{
	unsigned short	m_nSpriteIndex;
	float16			m_flScale;
};

class CDetailModel : public IClientUnknown, public IClientRenderable
{
	DECLARE_CLASS_NOBASE( CDetailModel );

public:
	CDetailModel();
	~CDetailModel() noexcept;

	// gm_LightStylesMap is keyed by address, so a move re-keys this model's entry.
	CDetailModel( CDetailModel &&src ) noexcept;
	CDetailModel &operator=( CDetailModel &&src ) noexcept;
	CDetailModel( const CDetailModel & ) = delete;
	CDetailModel &operator=( const CDetailModel & ) = delete;

	// Initialization
	bool InitCommon( int index, const Vector& org, const QAngle& angles );
	bool Init( int index, const Vector& org, const QAngle& angles, model_t* pModel, 
		ColorRGBExp32 lighting, int lightstyle, unsigned char lightstylecount, int orientation );

	bool InitSprite( int index, bool bFlipped, const Vector& org, const QAngle& angles,
					 unsigned short nSpriteIndex, 
					 ColorRGBExp32 lighting, int lightstyle, unsigned char lightstylecount,
					 int orientation, float flScale, unsigned char type,
					 unsigned char shapeAngle, unsigned char shapeSize, unsigned char swayAmount );

	bool IsTranslucent() const;

	// IClientUnknown overrides.
public:
	IClientUnknown*		GetIClientUnknown();
	ICollideable*		GetCollideable();		IClientNetworkable*	GetClientNetworkable();
	IClientRenderable*	GetClientRenderable();
	IClientEntity*		GetIClientEntity();
	CBaseEntity*		GetBaseEntity();
	IClientThinkable*	GetClientThinkable();
	IClientModelRenderable*	GetClientModelRenderable();
	CClientAlphaProperty*	GetClientAlphaProperty();
	// IClientRenderable overrides.
public:

	int					GetBody();
	const Vector&		GetRenderOrigin( );
	const QAngle&		GetRenderAngles( );
	const matrix3x4_t &	RenderableToWorldTransform();
	bool				ShouldDraw();
	uint8				OverrideAlphaModulation( uint8 nAlpha );
	uint8				OverrideShadowAlphaModulation( uint8 nAlpha );
	void				OnThreadedDrawSetup();
	const model_t*		GetModel( ) const;
	int					DrawModel( int flags, const RenderableInstance_t &instance );
	bool				SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime );
	void				SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights );
	bool				UsesFlexDelayedWeights();
	void				DoAnimationEvents( void );
	void				GetRenderBounds( Vector& mins, Vector& maxs );
	IPVSNotify*			GetPVSNotifyInterface();
	void				GetRenderBoundsWorldspace( Vector& mins, Vector& maxs );
	bool				ShouldReceiveProjectedTextures( int flags );
	bool				GetShadowCastDistance( float *pDist, ShadowType_t shadowType ) const;
	bool				GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const;
	int				    GetRenderFlags( void );
	bool				LODTest();

	ClientShadowHandle_t	GetShadowHandle() const;
	ClientRenderHandle_t&	RenderHandle();
	void				GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType );
	bool IsShadowDirty( );
	void MarkShadowDirty( bool bDirty );
	IClientRenderable *GetShadowParent();
	IClientRenderable *FirstShadowChild();
	IClientRenderable *NextShadowPeer();
	ShadowType_t		ShadowCastType();
	void CreateModelInstance();
	ModelInstanceHandle_t GetModelInstance();
	int					LookupAttachment( const char *pAttachmentName );
	bool				GetAttachment( int number, matrix3x4_t &matrix );
	bool				GetAttachment( int number, Vector &origin, QAngle &angles );
	bool				ComputeLightingOrigin( int nAttachmentIndex, Vector modelLightingCenter, const matrix3x4_t &matrix, Vector &transformedLightingCenter );

	float *				GetRenderClipPlane();
	int					GetSkin();
	void				RecordToolMessage();
	bool				ShouldDrawForSplitScreenUser( int nSlot );

	void GetColorModulation( float* color );

	// Computes the render angles for screen alignment
	void ComputeAngles( void );

	// Calls the correct rendering func
	void DrawSprite( CMeshBuilder &meshBuilder, uint8 nAlpha );

	// Returns the number of quads the sprite will draw
	int QuadsToDraw() const;

	// Draw functions for the different types of sprite
	void DrawTypeSprite( CMeshBuilder &meshBuilder, uint8 nAlpha );

	void DrawTypeShapeCross( CMeshBuilder &meshBuilder, uint8 nAlpha );
	void DrawTypeShapeTri( CMeshBuilder &meshBuilder, uint8 nAlpha );

	// check for players nearby and angle away from them
	void UpdatePlayerAvoid( void );

	void InitShapedSprite( unsigned char shapeAngle, unsigned char shapeSize, unsigned char swayAmount );
	void InitShapeTri();
	void InitShapeCross();

	void DrawSwayingQuad( CMeshBuilder &meshBuilder, Vector vecOrigin, Vector vecSway, Vector2D texul, Vector2D texlr, unsigned char *color,
		Vector width, Vector height );

	int GetType() const;

	bool IsDetailModelTranslucent();

	// IHandleEntity stubs.
public:

	//---------------------------------
	struct LightStyleInfo_t
	{
		unsigned int	m_LightStyle:24;
		unsigned int	m_LightStyleCount:8;
	};

protected:
	void MoveFrom( CDetailModel &src );
	void ReleaseLightStyle();

	Vector	m_Origin;
	QAngle	m_Angles;

	ColorRGBExp32	m_Color;

	unsigned char	m_Orientation:2;
	unsigned char	m_Type:2;
	unsigned char	m_bHasLightStyle:1;
	unsigned char	m_bFlipped:1;
	unsigned char	m_bIsTranslucent:1;

	static std::map<CDetailModel *, LightStyleInfo_t> gm_LightStylesMap;

	union
	{
		model_t* m_pModel;
		SpriteInfo_t m_SpriteInfo;
	};

	// pointer to advanced properties
	std::unique_ptr< DetailModelAdvInfo_t > m_pAdvInfo;
};

struct DetailPropSpriteDict_t 
{
	Vector2D	m_UL;		// Coordinate of upper left
	Vector2D	m_LR;		// Coordinate of lower right
	Vector2D	m_TexUL;	// Texcoords of upper left
	Vector2D	m_TexLR;	// Texcoords of lower left
};

struct FastSpriteX4_t
{
	// mess with this structure without care and you'll be in a world of trouble. layout matters.
	FourVectors m_Pos;
	fltx4 m_HalfWidth;
	fltx4 m_Height;
	uint8 m_RGBColor[4][4];
	DetailPropSpriteDict_t *m_pSpriteDefs[4];

	void ReplicateFirstEntryToOthers( void )
	{
		m_HalfWidth = ReplicateX4( SubFloat( m_HalfWidth, 0 ) );
		m_Height = ReplicateX4( SubFloat( m_Height, 0 ) );

		for( int i = 1; i < 4; i++ )
			for( int j = 0; j < 4; j++ )
			{
				m_RGBColor[i][j] = m_RGBColor[0][j];
			}
		m_Pos.x = ReplicateX4( SubFloat( m_Pos.x, 0 ) );
		m_Pos.y = ReplicateX4( SubFloat( m_Pos.y, 0 ) );
		m_Pos.z = ReplicateX4( SubFloat( m_Pos.z, 0 ) );
	}

};

struct FastSpriteQuadBuildoutBufferX4_t
{
	// mess with this structure without care and you'll be in a world of trouble. layout matters.
	FourVectors m_Coords[4];
	uint8 m_RGBColor[4][4];
	fltx4 m_Alpha;
	DetailPropSpriteDict_t *m_pSpriteDefs[4];
	Vector4D m_Normal;
};

class CFastDetailLeafSpriteList : public CClientLeafSubSystemData
{
	friend class CDetailObjectSystem;
	int m_nNumSprites;
	int m_nNumSIMDSprites;									// #sprites/4, rounded up
	// simd pointers into larger array - don't free individually or you will be sad
	FastSpriteX4_t *m_pSprites;

	// state for partially drawn sprite lists
	int m_nNumPendingSprites;
	int m_nStartSpriteIndex;

	CFastDetailLeafSpriteList( void );
	void TouchData( void );

};

inline constexpr auto CACHED_SPRITE_SUB_SPLIT_COUNT = 16;

class CDetailObjectSystem : public IDetailObjectSystem
{
public:
	char const *Name_Impl();

	// constructor, destructor
	CDetailObjectSystem();
	~CDetailObjectSystem() noexcept;

	bool IsPerFrame_Impl();

	bool Init_Impl();
	void PostInit_Impl();
	void Shutdown_Impl();

	// Level init, shutdown
	void LevelInitPreEntity_Impl();
	void LevelInitPostEntity_Impl();
	void LevelShutdownPreEntity_Impl();
	void LevelShutdownPostEntity_Impl();

	void OnSave_Impl();
	void OnRestore_Impl();
	void SafeRemoveIfDesired_Impl();

    // Gets a particular detail object
	IClientRenderable* GetDetailModel_Impl( int idx );
	int GetDetailModelCount_Impl() const;
	void BuildRenderingData_Impl( DetailRenderableList_t &list, const SetupRenderInfo_t &info, float flDetailDist, const DistanceFadeInfo_t &fadeInfo );
	float ComputeDetailFadeInfo_Impl( DistanceFadeInfo_t *pInfo );

	// Renders all opaque detail objects in a particular set of leaves
	void RenderOpaqueDetailObjects( int nLeafCount, LeafIndex_t *pLeafList );

	// Renders all translucent detail objects in a particular set of leaves
	void RenderTranslucentDetailObjects_Impl( const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeafCount, LeafIndex_t *pLeafList );

	// Renders all translucent detail objects in a particular leaf up to a particular point
	void RenderTranslucentDetailObjectsInLeaf_Impl( const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeaf, const Vector *pVecClosestPoint );
	void RenderFastTranslucentDetailObjectsInLeaf( CFastDetailLeafSpriteList *pData, const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeaf, const Vector &vecClosestPoint, bool bFirstLeaf );

	// Call this before rendering translucent detail objects
	void BeginTranslucentDetailRendering_Impl( );

	DetailPropLightstylesLump_t& DetailLighting( int i );
	DetailPropSpriteDict_t& DetailSpriteDict( int i );

	void RenderFastSprites( const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeafCount, LeafIndex_t const * pLeafList );

	uint8 ComputeDistanceFade( float *pDistSqr, const DistanceFadeInfo_t &info, const Vector &vecViewOrigin, const Vector &vecRenderOrigin ) const;

	void UpdateDetailFadeValues();

private:
	struct DetailModelDict_t
	{
		model_t* m_pModel;
	};

	struct EnumContext_t
	{
		Vector m_vViewOrigin;
		int	m_BuildWorldListNumber;
	};

	struct SortInfo_t
	{
		int m_nIndex : 24;
		int m_nAlpha : 8;
		float m_flDistance;
	};

	int BuildOutSortedSprites( CFastDetailLeafSpriteList *pData,
								const DistanceFadeInfo_t &info,
								Vector const &viewOrigin,
								Vector const &viewForward,
								Vector const &viewRight,
								Vector const &viewUp );

	void UnserializeFastSprite( FastSpriteX4_t *pSpritex4, int nSubField, DetailObjectLump_t const &lump, bool bFlipped, Vector const &posOffset );

	// Unserialization
	void ScanForCounts( ks::byte_reader& buf, int *pNumOldStyleObjects, 
						int *pNumFastSpritesToAllocate, int *nMaxOldInLeaf,
						int *nMaxFastInLeaf ) const;

	void UnserializeModelDict( ks::byte_reader& buf );
	void UnserializeDetailSprites( ks::byte_reader& buf );
	void UnserializeModels( ks::byte_reader& buf );
	void UnserializeModelLighting( ks::byte_reader& buf );

	Vector GetSpriteMiddleBottomPosition( DetailObjectLump_t const &lump ) const;
	// Count the number of detail sprites in the leaf list
	int CountSpritesInLeafList( int nLeafCount, LeafIndex_t *pLeafList ) const;

	// Count the number of detail sprite quads in the leaf list
	int CountSpriteQuadsInLeafList( int nLeafCount, LeafIndex_t *pLeafList ) const;

	int CountFastSpritesInLeafList( int nLeafCount, LeafIndex_t const *pLeafList, int *nMaxInLeaf ) const;

	void FreeSortBuffers( void );

	// Sorts sprites in back-to-front order
	static bool SortLessFunc( const SortInfo_t &left, const SortInfo_t &right );
	int SortSpritesBackToFront( int nLeaf, const Vector &viewOrigin, const DistanceFadeInfo_t &fadeInfo, SortInfo_t *pSortInfo );

	// For fast detail object insertion
	IterationRetval_t EnumElement( int userId, int context );

	std::vector< DetailModelDict_t >			m_DetailObjectDict;
	std::vector< CDetailModel >				m_DetailObjects;
	std::vector< DetailPropSpriteDict_t >		m_DetailSpriteDict;
	std::vector< DetailPropSpriteDict_t >		m_DetailSpriteDictFlipped;
	std::vector< DetailPropLightstylesLump_t >	m_DetailLighting;
	FastSpriteX4_t *m_pFastSpriteData;

	// Necessary to get sprites to batch correctly
	CMaterialReference m_DetailSpriteMaterial;
	CMaterialReference m_DetailWireframeMaterial;

	// State stored off for rendering detail sprites in a single leaf
	int m_nSpriteCount;
	int m_nFirstSprite;
	int m_nSortedLeaf;
	int m_nSortedFastLeaf;
	SortInfo_t *m_pSortInfo;
	SortInfo_t *m_pFastSortInfo;
	FastSpriteQuadBuildoutBufferX4_t *m_pBuildoutBuffer;

	bool m_bFirstLeaf;
	float m_flDetailFadeStart;
	float m_flDetailFadeEnd;

	IMesh *m_pCachedSpriteMesh[MAX_MAP_LEAFS][CACHED_SPRITE_SUB_SPLIT_COUNT];
	std::vector< IMesh** > m_nCachedSpriteMeshPtrs;

	CUniformRandomStream m_randomStream;

	void DestroyCachedSpriteMeshes( void );

};
