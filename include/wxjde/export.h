/**
 * @file export.h
 * @brief Platform-dependent import/export decoration for wxJsonDataEntry symbols.
 * @details Defines @c WXJDE_API according to whether the library is built as a
 *          static library, exported from a shared library, or consumed by a client.
 *
 * Copyright:   (c) Claudio Fabiano Rossato
 * License:     MIT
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