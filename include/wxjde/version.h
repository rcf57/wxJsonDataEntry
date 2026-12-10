/*-----------------------------------------------------------------------------
 | Title:       version.h
 | Purpose:     Version macros and helpers for wxJsonDataEntry.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#pragma once

#include <wx/string.h>

#define WXJDE_VERSION_MAJOR 0
#define WXJDE_VERSION_MINOR 1
#define WXJDE_VERSION_PATCH 0

#define WXJDE_VERSION_STRING "0.1.0"

#define WXJDE_VERSION_NUMBER \
	((WXJDE_VERSION_MAJOR * 10000) + (WXJDE_VERSION_MINOR * 100) + WXJDE_VERSION_PATCH)

#define WXJDE_CHECK_VERSION(major, minor, patch) \
	(WXJDE_VERSION_NUMBER >= (((major) * 10000) + ((minor) * 100) + (patch)))

namespace wxJDE
{
	inline wxString GetVersionString()
	{
		return wxString::FromAscii(WXJDE_VERSION_STRING);
	}

	inline wxString GetBuildArchString()
	{
		return (sizeof(void*) == 8) ? wxS("64-bit") : wxS("32-bit");
	}
}
