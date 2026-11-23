#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.color;
import ks.core.wchartypes;
import ks.platform;

inline constexpr const char *VPROF_EXPORT_INTERFACE_VERSION = "VProfExport001";
import std;

class IVProfExport
{
public:
	enum
	{
		MAX_BUDGETGROUP_TIMES = 512
	};

	class CExportedBudgetGroupInfo
	{
	public:
		const char *m_pName;
		int m_BudgetFlags;	// Combination of BUDGETFLAG_ defines (in vprof.h)
		Color m_Color;
	};

};
