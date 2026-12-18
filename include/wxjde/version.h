/**
 * @file version.h
 * @brief wxJsonDataEntry version macros and build-information helpers.
 * @details Exposes compile-time version constants and inline functions for
 *          retrieving the library version and target architecture string.
 * 
 * Copyright:   (c) Claudio Fabiano Rossato
 * License:     MIT
 */
#pragma once

#include <wx/string.h>

/** @brief wxJsonDataEntry major version number. */
#define WXJDE_VERSION_MAJOR 0
/** @brief wxJsonDataEntry minor version number. */
#define WXJDE_VERSION_MINOR 1
/** @brief wxJsonDataEntry patch version number. */
#define WXJDE_VERSION_PATCH 0

/** @brief wxJsonDataEntry version in @c major.minor.patch format. */
#define WXJDE_VERSION_STRING "0.1.0"

/** @brief Numeric encoding of the version components for comparisons. */
#define WXJDE_VERSION_NUMBER \
	((WXJDE_VERSION_MAJOR * 10000) + (WXJDE_VERSION_MINOR * 100) + WXJDE_VERSION_PATCH)

/**
 * @brief Checks whether the compiled library version is at least the requested version.
 * @param major Required major version.
 * @param minor Required minor version.
 * @param patch Required patch version.
 */
#define WXJDE_CHECK_VERSION(major, minor, patch) \
	(WXJDE_VERSION_NUMBER >= (((major) * 10000) + ((minor) * 100) + (patch)))

namespace wxJDE
{
	/**
	 * @brief Returns the library version as a string.
	 * @return Version in @c major.minor.patch format.
	 */
	inline wxString GetVersionString()
	{
		return wxString::FromAscii(WXJDE_VERSION_STRING);
	}

    /**
     * @brief Returns the target architecture identifier detected at compile time.
     * @return One of @c x64, @c x86, @c ARM64, @c ARM or @c Unknown.
     */
 inline wxString GetBuildArchString()
    {
#if defined(_M_X64) || defined(__x86_64__)
        return wxS("x64");
#elif defined(_M_IX86) || defined(__i386__)
        return wxS("x86");
#elif defined(_M_ARM64) || defined(__aarch64__)
        return wxS("ARM64");
#elif defined(_M_ARM) || defined(__arm__)
        return wxS("ARM");
#else
        return wxS("Unknown");
#endif
    }
}
