/*-----------------------------------------------------------------------------
 | Title:       export.h
 | Purpose:     Cross-platform symbol import/export macros for wxJsonDataEntry.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#pragma once

#if defined(WXJDE_STATIC)
    #define WXJDE_API
#elif defined(_WIN32) || defined(__CYGWIN__)
    #if defined(WXJDE_EXPORTS)
        #define WXJDE_API __declspec(dllexport)
    #else
        #define WXJDE_API __declspec(dllimport)
    #endif
#elif defined(__GNUC__) && __GNUC__ >= 4
    #define WXJDE_API __attribute__((visibility("default")))
#else
    #define WXJDE_API
#endif