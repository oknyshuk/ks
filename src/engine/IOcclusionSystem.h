#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
import ks.math.compressed_vector;
import ks.math.vector;
import ks.math.vmatrix;
import ks.math.vplane;
import ks.platform;
import std;
#include "occlusion_edgelist.h"

struct model_t;


//-----------------------------------------------------------------------------
// Occlusion system interface
//-----------------------------------------------------------------------------
class IOcclusionSystem
{
public:
	IOcclusionSystem();
	~IOcclusionSystem();
	IOcclusionSystem( const IOcclusionSystem& ) = delete;
	IOcclusionSystem& operator=( const IOcclusionSystem& ) = delete;

	// Activate/deactivate an occluder brush model
	void ActivateOccluder( int nOccluderIndex, bool bActive );

	// Sets the view transform
	void SetView( const Vector &vecCameraPos, float flFOV, const VMatrix &worldToCamera, 
		const VMatrix &cameraToProjection, const VPlane &nearClipPlane );
	int GetViewId() const;

	// Test for occlusion (bounds specified in abs space)
	bool IsOccluded( int occlusionViewId, const Vector &vecAbsMins, const Vector &vecAbsMaxs );

	// Sets global occlusion parameters
	void SetOcclusionParameters( float flMaxOccludeeArea, float flMinOccluderArea );
	float MinOccluderArea() const;

	// Render debugging overlay
	void DrawDebugOverlays();

private:
	// Used by ViewData ring buffer
	static constexpr int OCCLUSION_SYSTEM_VIEWDATA_MAX = 32;

	struct AxisAlignedPlane_t
	{
		int m_nAxis;
		float m_flSign;
		float m_flDist;
	};

	struct ViewData_t
	{
		bool m_bEdgeListDirty;
		VMatrix m_WorldToProjection;
		VMatrix m_WorldToCamera;
		float m_flXProjScale;
		float m_flYProjScale;
		float m_flProjDistScale;
		float m_flProjDistOffset;
		Vector m_vecCameraPosition;		// in world space
		cplane_t m_NearClipPlane;
		float m_flNearPlaneDist;
		float m_flFOVFactor;
	};

	// Recomputes the edge list for occluders
	void RecomputeOccluderEdgeList( ViewData_t& viewData );

	// Is the point inside the near plane?
	bool IsPointInsideNearPlane( const ViewData_t& viewData, const Vector &vecPos ) const;
	void IntersectWithNearPlane( const ViewData_t& viewData, const Vector &vecStart, const Vector &vecEnd, Vector &outPos ) const;

	// Clips a polygon to the near clip plane
	int ClipPolygonToNearPlane( const ViewData_t& viewData, Vector **ppVertices, int nVertexCount, Vector **ppOutVerts, bool *pClipped ) const;

	// Project world-space verts + add into the edge list
	void AddPolygonToEdgeList( const ViewData_t& viewData, CEdgeList &edgeList, Vector **ppPolygon, int nCount, int nSurfID, bool bClipped );

	// Computes the plane equation of a polygon in screen space from a camera-space plane
	void ComputeScreenSpacePlane( const ViewData_t& viewData, const cplane_t &cameraSpacePlane, cplane_t *pScreenSpacePlane );

	// Used to clip the screen space polygons to the screen
	void ResetClipTempVerts();
	int ClipPolygonToAxisAlignedPlane( Vector **ppVertices, int nVertexCount, 
								const AxisAlignedPlane_t &plane, Vector **ppOutVerts ) const;

	// Is the point within an axis-aligned plane?
	bool IsPointInsideAAPlane( const Vector &vecPos, const AxisAlignedPlane_t &plane ) const;
	void IntersectWithAAPlane( const Vector &vecStart, const Vector &vecEnd, const AxisAlignedPlane_t &plane, Vector &outPos ) const;

	// Stitches up clipped vertices
	void StitchClippedVertices( Vector *pVertices, int nCount );

	// Per-frame information
	int			m_nCurrentViewId;
	// ring buffer
	ViewData_t	m_viewData[OCCLUSION_SYSTEM_VIEWDATA_MAX];
	
	CEdgeList m_EdgeList;
	CWingedEdgeList m_WingedEdgeList;
	std::vector< Vector > m_ClippedVerts;

	float m_flMaxOccludeeArea;
	float m_flMinOccluderArea;

	// Stats
	int m_nTests;
	int m_nOccluded;
};


//-----------------------------------------------------------------------------
// Singleton accessor
//-----------------------------------------------------------------------------
IOcclusionSystem *OcclusionSystem();
