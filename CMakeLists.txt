cmake_minimum_required(VERSION 3.16)

project(wxJsonDataEntry
    VERSION 0.1.0
    DESCRIPTION "Declarative JSON-driven data entry dialogs, panels and wizards for wxWidgets"
    LANGUAGES CXX
)

# Options
option(BUILD_SHARED_LIBS "Build wxJsonDataEntry as a shared library" ON)
option(WXJDE_BUILD_EXAMPLES "Build wxJsonDataEntry example applications" ON)
option(WXJDE_FETCH_JSONCPP "Fetch JsonCpp automatically if not found on the system" ON)

# C++17 standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile_commands.json for IDE / clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
    if(POLICY CMP0091)
        cmake_policy(SET CMP0091 NEW)
        set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
    endif()

    if(NOT BUILD_SHARED_LIBS)
        option(WXJDE_STATIC_RUNTIME "Use static MSVC runtime (/MT, /MTd)" ON)
        
        if(WXJDE_STATIC_RUNTIME)
            set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        endif()
    endif()

endif()

# ---------------------------------------------------------------------------
# Dependencies: wxWidgets
# ---------------------------------------------------------------------------
find_package(wxWidgets REQUIRED COMPONENTS core base adv propgrid)
include(${wxWidgets_USE_FILE})


# ---------------------------------------------------------------------------
# Dependencies: JsonCpp
# ---------------------------------------------------------------------------

set(WXJDE_JSONCPP_TARGET "")

# Try to find a local CMake package
find_package(jsoncpp CONFIG QUIET)

foreach(_target JsonCpp::JsonCpp jsoncpp_lib jsoncpp_static)
    if(TARGET ${_target})
        set(WXJDE_JSONCPP_TARGET ${_target})
        break()
    endif()
endforeach()

# Try pkg-config (mainly useful on Linux)
if(NOT WXJDE_JSONCPP_TARGET AND UNIX)
    find_package(PkgConfig QUIET)

    if(PkgConfig_FOUND)
        pkg_check_modules(JSONCPP QUIET IMPORTED_TARGET jsoncpp)

        if(TARGET PkgConfig::JSONCPP)
            set(WXJDE_JSONCPP_TARGET PkgConfig::JSONCPP)
        endif()
    endif()
endif()

# If not found, optionally download JsonCpp
if(NOT WXJDE_JSONCPP_TARGET)

    if(WXJDE_FETCH_JSONCPP)

        message(STATUS "wxJsonDataEntry: JsonCpp not found locally.")
        message(STATUS "wxJsonDataEntry: Downloading JsonCpp 1.9.8...")

        include(FetchContent)

        set(JSONCPP_WITH_TESTS OFF CACHE BOOL "" FORCE)
        set(JSONCPP_WITH_POST_BUILD_UNITTEST OFF CACHE BOOL "" FORCE)
        set(JSONCPP_WITH_PKGCONFIG_SUPPORT OFF CACHE BOOL "" FORCE)
        set(JSONCPP_WITH_CMAKE_PACKAGE OFF CACHE BOOL "" FORCE)
        set(BUILD_OBJECT_LIBS OFF CACHE BOOL "" FORCE)

        if(POLICY CMP0135)
            cmake_policy(SET CMP0135 NEW)
        endif()

        FetchContent_Declare(
            jsoncpp
            URL https://github.com/open-source-parsers/jsoncpp/archive/refs/tags/1.9.8.zip
        )

        if(BUILD_SHARED_LIBS)
            set(CMAKE_POSITION_INDEPENDENT_CODE ON)
        endif()

        FetchContent_MakeAvailable(jsoncpp)

        foreach(_target jsoncpp_static jsoncpp_lib JsonCpp::JsonCpp)
            if(TARGET ${_target})
                set(WXJDE_JSONCPP_TARGET ${_target})
                break()
            endif()
        endforeach()

    else()

        message(FATAL_ERROR
            "JsonCpp not found. Install JsonCpp or enable "
            "WXJDE_FETCH_JSONCPP."
        )

    endif()

endif()

# Final check
if(NOT WXJDE_JSONCPP_TARGET)
    message(FATAL_ERROR
        "JsonCpp could not be found or built. "
        "Please install JsonCpp or check your internet connection."
    )
endif()

message(STATUS "wxJsonDataEntry: Using JsonCpp target: ${WXJDE_JSONCPP_TARGET}")

# ---------------------------------------------------------------------------
# Library target
# ---------------------------------------------------------------------------
set(WXJDE_HEADERS
    include/wxjde/export.h
    include/wxjde/jsonsetdef.h
    include/wxjde/macroregistry.h
    include/wxjde/propfactory.h
    include/wxjde/controller.h
    include/wxjde/dataentry.h
    include/wxjde/wizard.h
    include/wxjde/hyperlink_prop.h
    include/wxjde/version.h
)

set(WXJDE_SOURCES
    src/internal/utils.h
    src/internal/utils.cpp
    src/internal/disableif.h
    src/internal/disableif.cpp
    src/jsonsetdef.cpp
    src/macroregistry.cpp
    src/propfactory.cpp
    src/controller.cpp
    src/dataentry.cpp
    src/wizard.cpp
    src/hyperlink_prop.cpp
)

add_library(wxJsonDataEntry ${WXJDE_SOURCES} ${WXJDE_HEADERS})
add_library(wxJDE::wxJsonDataEntry ALIAS wxJsonDataEntry)

target_include_directories(wxJsonDataEntry
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(wxJsonDataEntry
    PUBLIC
        ${wxWidgets_LIBRARIES}
        ${WXJDE_JSONCPP_TARGET}
)

if(BUILD_SHARED_LIBS)
    target_compile_definitions(wxJsonDataEntry PRIVATE WXJDE_EXPORTS)
    set_target_properties(wxJsonDataEntry PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
else()
    target_compile_definitions(wxJsonDataEntry PUBLIC WXJDE_STATIC)
endif()

# Warnings & platform flags
if(MSVC)

    target_compile_options(wxJsonDataEntry PRIVATE /W4 /utf-8)
    target_compile_definitions(wxJsonDataEntry PRIVATE
        _CRT_SECURE_NO_WARNINGS
    )

else()

    target_compile_options(wxJsonDataEntry PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )

endif()

set_target_properties(wxJsonDataEntry PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)

# ---------------------------------------------------------------------------
# Documentation files (IDE only)
# ---------------------------------------------------------------------------
set(WXJDE_DOCS
    README.md
    docs/developer_guide.md
    docs/schema_reference.md
)

target_sources(wxJsonDataEntry PRIVATE
    ${WXJDE_DOCS}
)

source_group("Docs" FILES ${WXJDE_DOCS})

# ---------------------------------------------------------------------------
# Examples
# ---------------------------------------------------------------------------
if(WXJDE_BUILD_EXAMPLES AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/CMakeLists.txt")
    add_subdirectory(examples)
endif()

# ---------------------------------------------------------------------------
# Install rules
# ---------------------------------------------------------------------------
include(GNUInstallDirs)

install(TARGETS wxJsonDataEntry
    EXPORT wxJsonDataEntryTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY include/wxjde
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
