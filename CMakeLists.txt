cmake_minimum_required(VERSION 3.28)
cmake_policy(VERSION 3.28)

if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
if(POLICY CMP0100)
  cmake_policy(SET CMP0100 NEW)
endif()
if(POLICY CMP0167)
  cmake_policy(SET CMP0167 NEW)
endif()

#----------------------------------------------------------------------------------------------------
# Compiler cache
#
# Must be set before project() so CMAKE_<LANG>_COMPILER_LAUNCHER is picked up
# the first time each language's compiler is configured.

option(WITH_CCACHE "Use ccache to speed up recompilation, if found" ON)
set(HAVE_CCACHE OFF)
if (WITH_CCACHE)
  find_program(CCACHE_PROGRAM ccache)
  if (CCACHE_PROGRAM)
    set(HAVE_CCACHE ON)
    set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}" CACHE STRING "")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}" CACHE STRING "")
  endif()
endif()

project(Workrave)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake/modules")

# Require out of source build.
include(MacroEnsureOutOfSourceBuild)
macro_ensure_out_of_source_build(
 "${PROJECT_NAME} requires an out of source build. Please create a separate
 build directory and run 'cmake /path/to/${PROJECT_NAME} [options]' there."
 )

# Set Workrave version
set (WORKRAVE_VERSION "1.12.0-alpha.1" )
set (WORKRAVE_RESOURCE_VERSION "1,11,999,1" )
set (WORKRAVE_CHANNEL "alpha" )

set (CMAKE_BUILD_TYPE_INIT "Release")
set (CMAKE_INCLUDE_CURRENT_DIR OFF)

include(GNUInstallDirs)
include(CheckLibraryExists)
include(CheckStructHasMember)
include(CheckIncludeFiles)
include(CheckFunctionExists)
include(CheckCSourceCompiles)
include(FindPythonModule)
include(ExternalProject)
include(FindPkgConfig)

#-----------------------------------------------------------------------------------------------------
# Version

find_package(Git QUIET)
if(Git_FOUND)
  execute_process(
    COMMAND ${GIT_EXECUTABLE} rev-parse --is-inside-work-tree
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    RESULT_VARIABLE GIT_RESULT
    OUTPUT_QUIET
    ERROR_QUIET
  )
endif()

if(NOT DEFINED ENV{WORKRAVE_GIT_VERSION})
  if(Git_FOUND AND GIT_RESULT EQUAL 0)
    execute_process(
      COMMAND ${GIT_EXECUTABLE} describe --tags --abbrev=10
      WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
      OUTPUT_VARIABLE GIT_VERSION_OUTPUT
      RESULT_VARIABLE GIT_VERSION_RESULT
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )

    if(GIT_VERSION_RESULT EQUAL 0 AND GIT_VERSION_OUTPUT)
      string(REGEX REPLACE "-g.*" "" WORKRAVE_GIT_VERSION "${GIT_VERSION_OUTPUT}")
      message(STATUS "Using git version: ${WORKRAVE_GIT_VERSION}")
    endif()
  endif()
else()
  # Use environment variable
  set(WORKRAVE_GIT_VERSION "$ENV{WORKRAVE_GIT_VERSION}")
  message(STATUS "Using WORKRAVE_GIT_VERSION from environment: ${WORKRAVE_GIT_VERSION}")
endif()

if(NOT DEFINED ENV{WORKRAVE_COMMIT_HASH})
  if(Git_FOUND AND GIT_RESULT EQUAL 0)
    execute_process(
      COMMAND ${GIT_EXECUTABLE} rev-parse HEAD
      WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
      OUTPUT_VARIABLE GIT_HASH_OUTPUT
      RESULT_VARIABLE GIT_HASH_RESULT
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )

    if(GIT_HASH_RESULT EQUAL 0 AND GIT_HASH_OUTPUT)
      set(WORKRAVE_COMMIT_HASH "${GIT_HASH_OUTPUT}")
      message(STATUS "Using git commit hash: ${WORKRAVE_COMMIT_HASH}")
    endif()
  endif()
else()
  set(WORKRAVE_COMMIT_HASH "$ENV{WORKRAVE_COMMIT_HASH}")
  message(STATUS "Using WORKRAVE_COMMIT_HASH from environment: ${WORKRAVE_COMMIT_HASH}")
endif()

#----------------------------------------------------------------------------------------------------
# Build DateTime

if(NOT DEFINED ENV{WORKRAVE_BUILD_DATETIME})
  # Get current datetime in ISO format
  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    # Windows PowerShell command for ISO datetime
    execute_process(
      COMMAND powershell -Command "Get-Date -Format 'yyyy-MM-ddTHH:mm:sszzz'"
      OUTPUT_VARIABLE BUILD_DATETIME_OUTPUT
      RESULT_VARIABLE BUILD_DATETIME_RESULT
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )
  else()
    # Unix/Linux date command for ISO datetime
    execute_process(
      COMMAND date --iso-8601=seconds
      OUTPUT_VARIABLE BUILD_DATETIME_OUTPUT
      RESULT_VARIABLE BUILD_DATETIME_RESULT
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )
  endif()

  if(BUILD_DATETIME_RESULT EQUAL 0 AND BUILD_DATETIME_OUTPUT)
    set(WORKRAVE_BUILD_DATETIME "${BUILD_DATETIME_OUTPUT}")
    message(STATUS "Using generated build datetime: ${WORKRAVE_BUILD_DATETIME}")
  else()
    # Fallback to current date/time using CMake's string(TIMESTAMP)
    string(TIMESTAMP WORKRAVE_BUILD_DATETIME "%Y-%m-%dT%H:%M:%S%z")
    message(STATUS "Using CMake timestamp fallback: ${WORKRAVE_BUILD_DATETIME}")
  endif()
else()
  set(WORKRAVE_BUILD_DATETIME "$ENV{WORKRAVE_BUILD_DATETIME}")
  message(STATUS "Using WORKRAVE_BUILD_DATETIME from environment: ${WORKRAVE_BUILD_DATETIME}")
endif()

message(STATUS "WORKRAVE_VERSION: ${WORKRAVE_VERSION}")
message(STATUS "WORKRAVE_GIT_VERSION: ${WORKRAVE_GIT_VERSION}")
message(STATUS "WORKRAVE_COMMIT_HASH: ${WORKRAVE_COMMIT_HASH}")
message(STATUS "WORKRAVE_BUILD_DATETIME: ${WORKRAVE_BUILD_DATETIME}")

#----------------------------------------------------------------------------------------------------
# Macros

option(WITH_LOCALINSTALL "Install files under CMAKE_INSTALL_PREFIX instead of system locations" OFF)
option(LOCALINSTALL "Legacy alias for WITH_LOCALINSTALL" OFF)
if (LOCALINSTALL)
  set(WITH_LOCALINSTALL ON)
endif()

macro(pkgconfig_get_var OUT PKG VARNAME)
  unset(NEWPREFIX)
  if (WITH_LOCALINSTALL)
    set(NEWPREFIX "--define-variable=prefix=${CMAKE_INSTALL_PREFIX}")
  endif()

  execute_process(
    COMMAND ${PKG_CONFIG_EXECUTABLE} --variable=${VARNAME} ${NEWPREFIX} ${PKG}
    OUTPUT_VARIABLE _result
    RESULT_VARIABLE _null
  )

  if (_null)
  else()
    string(REGEX REPLACE "[\r\n]" " " _result "${_result}")
    string(REGEX REPLACE " +$" ""  _result "${_result}")
    separate_arguments(_result)
    set (${OUT} ${_result} CACHE INTERNAL "")
  endif()
endmacro()

function(make_install_destination_relative PATH_VAR PREFIX)
  if (DEFINED ${PATH_VAR} AND NOT "${${PATH_VAR}}" STREQUAL "" AND IS_ABSOLUTE "${${PATH_VAR}}" AND IS_ABSOLUTE "${PREFIX}")
    string(REGEX REPLACE "/+$" "" _prefix "${PREFIX}")
    string(FIND "${${PATH_VAR}}" "${_prefix}/" _prefix_pos)
    if (_prefix_pos EQUAL 0)
      string(LENGTH "${_prefix}/" _prefix_len)
      string(SUBSTRING "${${PATH_VAR}}" ${_prefix_len} -1 _relative_path)
      set(${PATH_VAR} "${_relative_path}" PARENT_SCOPE)
    endif()
  endif()
endfunction()

macro(pkgconfig_get_requires OUT PKG)
  unset(NEWPREFIX)
  if (WITH_LOCALINSTALL)
    set(NEWPREFIX "--define-variable=prefix=/")
  endif()

  execute_process(
    COMMAND ${PKG_CONFIG_EXECUTABLE} --print-requires ${NEWPREFIX} ${PKG}
    OUTPUT_VARIABLE _result
    RESULT_VARIABLE _null
  )

  if (_null)
  else()
    string(REGEX REPLACE "[\r\n]" " " _result "${_result}")
    string(REGEX REPLACE " +$" ""  _result "${_result}")
    separate_arguments(_result)
    set (${OUT} ${_result} CACHE INTERNAL "")
  endif()
endmacro()

macro(files_exists OUT DIRECTORY FILES)
set (${OUT} TRUE)
  foreach(file ${FILES})
    if (NOT EXISTS "${DIRECTORY}/${file}")
      set (${OUT} FALSE)
    endif()
  endforeach()
endmacro()

#----------------------------------------------------------------------------------------------------
# Compiler

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

set (CMAKE_C_STANDARD 11)
set (CMAKE_C_STANDARD_REQUIRED ON)

set (CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall")
set (CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall")

if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-unused-local-typedef")
  set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -O0")
  set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -O0")
elseif (${CMAKE_CXX_COMPILER_ID} STREQUAL "GNU")
  set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -O0")
  set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -O0")

  if (CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
    list(APPEND EXTRA_LIBRARIES stdc++fs)
  endif()
elseif (${CMAKE_CXX_COMPILER_ID} STREQUAL "Intel")
elseif (${CMAKE_CXX_COMPILER_ID} STREQUAL "MSVC")
endif()

include(CheckCXXCompilerFlag)
include(Sanitizers)
CHECK_CXX_COMPILER_FLAG("-fconcepts" COMPILER_SUPPORTS_FCONCEPTS)
if(COMPILER_SUPPORTS_FCONCEPTS)
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fconcepts")
else()
  CHECK_CXX_COMPILER_FLAG("-fconcepts-ts" COMPILER_SUPPORTS_FCONCEPTS_TS)
  if(COMPILER_SUPPORTS_FCONCEPTS)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fconcepts-ts")
  endif()
endif()

set(CMAKE_CXX_COMPILER_VERSION_MIN "9.1.0")
if (CMAKE_COMPILER_IS_GNUCXX AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS ${CMAKE_CXX_COMPILER_VERSION_MIN})
  # gcc-8.5.0 supports C++20 but doesn't support contains() in std:map.
  # For more details visit https://gcc.gnu.org/onlinedocs/gcc-8.5.0/libstdc++/api/a00560_source.html
  message(FATAL_ERROR "Please use gcc version ${CMAKE_CXX_COMPILER_VERSION_MIN} or above.")
endif()

#----------------------------------------------------------------------------------------------------
# Platform

set (PLATFORM_ARCH 32)
if (VCPKG_TOOLCHAIN)
  if(CMAKE_CXX_COMPILER MATCHES "x64/cl.exe")
    set (PLATFORM_ARCH 64)
  endif()
elseif (CMAKE_SIZEOF_VOID_P EQUAL 8)
  set (PLATFORM_ARCH 64)
endif()

if (WIN32 AND (NOT MSVC) AND ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang"))
  execute_process(COMMAND ${CMAKE_CXX_COMPILER} -print-target-triple OUTPUT_VARIABLE CLANG_TRIPLE)
  string(REGEX MATCH "x86_64-.*" _clang_is_x86 ${CLANG_TRIPLE})
  if (CLANG_TRIPLE MATCHES "x86_64")
    set(CMAKE_SYSTEM_PROCESSOR "amd64")
    message(STATUS "Clang detected as x86_64")
  else()
    set(CMAKE_SYSTEM_PROCESSOR "arm64")
    message(STATUS "Clang detected as arm64")
  endif()
endif()

if (WIN32 AND MSVC)
  if(VCPKG_TARGET_TRIPLET MATCHES "^x64-windows")
      set(CMAKE_SYSTEM_PROCESSOR AMD64)
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# Testing

option(WITH_TESTS "Enable unit tests" OFF)

if (WITH_TESTS)
  set (HAVE_TESTS ON)
  enable_testing()
  # Dashboard actions such as `ctest -T memcheck` need DartConfiguration.tcl
  # and memory-checker discovery in addition to ordinary test registration.
  # Keep CTest's switch local so WITH_TESTS controls our tests without enabling
  # BUILD_TESTING in third-party projects.
  block()
    set(BUILD_TESTING ON)
    include(CTest)
  endblock()
  add_test(NAME msys2-toolchain-root
    COMMAND "${CMAKE_COMMAND}"
      "-DTEST_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}/tests/msys2-root"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/toolchains/tests/Msys2RootTest.cmake")
endif()

include(code-coverage)
include(IWYU)
include(WorkraveTests)

#----------------------------------------------------------------------------------------------------
# Toolkit selection

set (WITH_UI "Gtk+3" CACHE STRING "UI Toolkit to use")
set (WITH_UI_VALUES "Qt" "Gtk+3")
set_property(CACHE WITH_UI PROPERTY STRINGS ${WITH_UI_VALUES})
list(FIND WITH_UI_VALUES ${WITH_UI} WITH_UI_INDEX)
if (${WITH_UI_INDEX} EQUAL -1)
  message(FATAL_ERROR "Option ${WITH_UI} not supported for WITH_UI, valid entries are ${WITH_UI_VALUES}")
endif()

set (WITH_UI_QT FALSE)
if ("${WITH_UI}" STREQUAL "Qt")
  set (WITH_UI_QT TRUE)
endif()

set (WITH_UI_GTK FALSE)
if ("${WITH_UI}" STREQUAL "Gtk+3")
  set (WITH_UI_GTK TRUE)
endif()

if (UNIX AND (NOT APPLE))
  option(WITH_WAYLAND "Enable Wayland support" ON)
else()
  set(WITH_WAYLAND OFF)
endif()

#----------------------------------------------------------------------------------------------------
# Locations

if (UNIX AND NOT APPLE)
  set (BINDIR bin)
  set (DATADIR share                                        CACHE PATH "datadir")
  set (LIBDIR "${CMAKE_INSTALL_LIBDIR}"                     CACHE PATH "libdir")
  set (PKGDATADIR share/workrave                            CACHE PATH "pkgdatadir")
  set (SOUNDSDIR "${DATADIR}/sounds/workrave")
  set (EXERCISESDIR "${PKGDATADIR}/exercises")
  set (IMAGESDIR "${PKGDATADIR}/images")
  set (LOCALEDIR "${DATADIR}/locale")
  set (SYSCONFDIR "${CMAKE_INSTALL_SYSCONFDIR}"             CACHE PATH "system conf. dir (etc)")
  set (XDGCONFDIR "${SYSCONFDIR}/xdg")
  set (XDGAUTOSTARTDIR "${XDGCONFDIR}/autostart")
elseif (APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "14.4" CACHE STRING "Minimum macOS deployment target")
  set (BUNDLEDIR Workrave.app/Contents)
  set (BINDIR ${BUNDLEDIR}/MacOS)
  set (RESOURCESDIR ${BUNDLEDIR}/Resources)
  set (DATADIR ${RESOURCESDIR}/share                        CACHE PATH "datadir")
  set (LIBDIR ${RESOURCESDIR}/lib                           CACHE PATH "libdir")
  set (PKGDATADIR ${DATADIR}                                CACHE PATH "pkgdatadir")
  set (SOUNDSDIR "${DATADIR}/sounds")
  set (EXERCISESDIR "${DATADIR}/exercises")
  set (IMAGESDIR "${DATADIR}/images")
  set (LOCALEDIR "${DATADIR}/locale")
elseif (WIN32)
  set (BINDIR bin)
  set (BINDIR32 bin32)
  set (DATADIR share                                        CACHE PATH "datadir")
  set (LIBDIR lib                                           CACHE PATH "libdir")
  set (PKGDATADIR share/workrave                            CACHE PATH "pkgdatadir")
  set (SOUNDSDIR "${DATADIR}/sounds")
  set (EXERCISESDIR "${DATADIR}/exercises")
  set (IMAGESDIR "${DATADIR}/images")
  set (LOCALEDIR "${DATADIR}/locale")
endif()

add_compile_definitions(
  WORKRAVE_PKGDATADIR="${CMAKE_INSTALL_PREFIX}/${PKGDATADIR}"
  WORKRAVE_DATADIR="${CMAKE_INSTALL_PREFIX}/${DATADIR}"
  WORKRAVE_BINDIR32="${BINDIR32}"
)

#----------------------------------------------------------------------------------------------------
# Windows code signing

if (WIN32)
  option(WITH_SIGN "Sign Windows binaries, installers and portable packages during the build" OFF)
  set(WITH_SIGN_TOOL "" CACHE FILEPATH
      "Path to the ship binary (tools/ship) that performs the signing: ship sign <kind> <file>")

  if (WITH_SIGN)
    if (NOT WITH_SIGN_TOOL OR NOT EXISTS "${WITH_SIGN_TOOL}")
      message(FATAL_ERROR "WITH_SIGN is ON but WITH_SIGN_TOOL (\"${WITH_SIGN_TOOL}\") does not point to the ship binary. "
                          "Build tools/ship and set WITH_SIGN_TOOL to the resulting ship executable.")
    endif()

    # Used as "${SIGN_TOOL}" sign cosign|authenticode <file> ...
    set(SIGN_TOOL "${WITH_SIGN_TOOL}")
    # Inno Setup's SignTool command line: $q is a double quote, $f the file.
    file(TO_NATIVE_PATH "${WITH_SIGN_TOOL}" SIGN_TOOL_WIN)
    set(SIGN_TOOL_ISCC "$q${SIGN_TOOL_WIN}$q sign authenticode $f")
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# Core selection

option (WITH_CORE_NEXT "Enable Core Next" OFF)

if (WITH_CORE_NEXT)
  set(HAVE_CORE_NEXT ON)
endif()

if (WITH_UI_QT)
  message("Using CoreNext With with Qt")
  set (HAVE_CORE_NEXT ON)
endif()

option (WITH_CORE_SHADOW "Build the Core helper for shadow behavior comparison" OFF)

if (WITH_CORE_SHADOW)
  if (NOT HAVE_CORE_NEXT)
    message(FATAL_ERROR "WITH_CORE_SHADOW requires corenext as the live backend (enable WITH_UI_QT or WITH_CORE_NEXT)")
  endif()
  set(HAVE_CORE_SHADOW ON)
  message(STATUS "Building Core shadow comparator helper")
endif()

#----------------------------------------------------------------------------------------------------
# SBOM

include(SBOM)

if (WIN32)
  option(WITH_SBOM "Enable generation of a Windows dependency SBOM" OFF)
  file(WRITE "${EXTERNAL_SBOM_FILE}" "")
  if (WITH_SBOM)
    set (HAVE_SBOM ON)
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# Pkg-config

if (WITH_UI_QT AND NOT WIN32 AND NOT VCPKG_TOOLCHAIN)
  find_package(PkgConfig REQUIRED)
endif()

#----------------------------------------------------------------------------------------------------
# Python

set(Python3_FIND_REGISTRY "LAST")
find_package(Python3 COMPONENTS Interpreter)

#----------------------------------------------------------------------------------------------------
# DBus

option(WITH_DBUS "Enable D-Bus using the generated libs/rpc backend" ON)

# D-Bus is implemented exclusively by libs/rpc. Bindings are generated for
# whichever core the selected UI uses.
if (WITH_DBUS)
  message(STATUS "D-Bus: using annotation-generated libs/rpc bindings")
  include(DBusActivation)
endif()

#----------------------------------------------------------------------------------------------------
# RPC (gRPC, via libs/rpc's annotation-driven codegen)

option(WITH_GRPC "Enable gRPC-based remoting" OFF)

if (WITH_GRPC)
  # Upstream Protobuf installations (including vcpkg) provide a package
  # configuration, while Debian/Ubuntu commonly provide only the libraries,
  # protoc, and CMake's built-in FindProtobuf module. Both discovery modes
  # expose the protobuf::libprotobuf and protobuf::protoc targets used below.
  find_package(Protobuf CONFIG QUIET)
  if (NOT Protobuf_FOUND)
    message(STATUS "Protobuf package configuration not found; using CMake's FindProtobuf module")
    find_package(Protobuf MODULE REQUIRED)
  endif()

  include(Grpc)
  workrave_configure_grpc()
  set(HAVE_GRPC ON)
  if (WORKRAVE_GRPC_SUPPORTS_UNIX_SOCKETS)
    set(HAVE_GRPC_UNIX_SOCKETS ON)
  endif()
endif()

if (WITH_DBUS)
  if (WITH_UI_QT)
    set(RPC_DBUS_BACKEND "qt")
  elseif (WITH_UI_GTK)
    set(RPC_DBUS_BACKEND "gio")
  else()
    message(FATAL_ERROR "Unable to select the generated DBus backend for WITH_UI=${WITH_UI}")
  endif()
  set(HAVE_DBUS ON)
  if (HAVE_CORE_NEXT)
    set(HAVE_CORE_NEXT_DBUS ON)
  else()
    set(HAVE_CORE_DBUS ON)
  endif()
endif()

if (WITH_GRPC OR WITH_DBUS)
  include(Rpc)
endif()

#----------------------------------------------------------------------------------------------------
# GTK

if (PKG_CONFIG_FOUND)
  pkg_check_modules(GTK3 gtk+-3.0>=3.24.0)
  if (GTK3_FOUND)
    set (HAVE_GTK3 ON)
  endif()

  pkg_check_modules(GTK4 gtk4>=4.10.0)
  if (GTK4_FOUND)
    set (HAVE_GTK4 ON)
  endif()
endif()

if ("${WITH_UI}" STREQUAL "Gtk+3")
  message(STATUS "Checking for: Gtk 3")

  pkg_check_modules(
    GTK REQUIRED
    gtkmm-3.0>=3.22.0
    gtk+-3.0>=3.22.0)

  pkg_check_modules(
    GLIB REQUIRED
    glib-2.0>=2.56.0
    gio-2.0>=2.56.0)

  if (CMAKE_COMPILER_IS_GNUCXX)
    set(CMAKE_REQUIRED_INCLUDES ${GTK_INCLUDE_DIRS})
    set(CMAKE_REQUIRED_LIBRARIES ${GTK_LIBRARIES})
    foreach(GLIBCXX_ABI_DEFINITION "" "-D_GLIBCXX_USE_CXX11_ABI")
      set(CMAKE_REQUIRED_DEFINITIONS ${GLIBCXX_ABI_DEFINITION})

      check_cxx_source_compiles(
        "#include <glibmm/ustring.h>
         #include <string>

         int
         main(int argc, char **argv)
         {
           Glib::ustring(std::string(\"c++\"));
           return 0;
         }"
        DUAL_ABI_RESOLVED
      )
      if (DEFINED DUAL_ABI_RESOLVED AND "${DUAL_ABI_RESOLVED}" STREQUAL "1")
        if (NOT ${GLIBCXX_ABI_DEFINITION} STREQUAL "")
          add_definitions(${GLIBCXX_ABI_DEFINITION})
        endif()
        break()
      endif()
    endforeach()

    if (NOT DEFINED DUAL_ABI_RESOLVED OR "${DUAL_ABI_RESOLVED}" STREQUAL "")
      message(FATAL_ERROR "Linked GTK libraries don't support C++11 and your compiler doesn't support dual ABI.") #https://gcc.gnu.org/onlinedocs/libstdc++/manual/using_dual_abi.html
    endif()
  endif()

  set (HAVE_GSETTINGS ON)
  set (HAVE_GLIB ON)
  set (HAVE_GTK ON)
  set (HAVE_APP_GTK ON)

  if (HAVE_DBUS)
    set (HAVE_DBUS_GIO ON)
  endif()

  find_package(GSettings)
endif()


#----------------------------------------------------------------------------------------------------
# Qt

if ("${WITH_UI}" STREQUAL "Qt")
  message(STATUS "Checking for: Qt")
  set(QT_NO_PRIVATE_MODULE_WARNING ON)
  find_package(QT NAMES Qt6 COMPONENTS Core REQUIRED)
  find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Widgets Core Gui GuiPrivate Svg LinguistTools Xml Quick QuickControls2 QuickWidgets REQUIRED)

  message(STATUS "Checking for Wayland ${WITH_WAYLAND}")
  if (WITH_WAYLAND)
    # Workrave's layer-shell integration accesses Qt Wayland private APIs, so
    # the public WaylandClient module by itself is not sufficient. Keep this
    # optional: distributions such as Ubuntu package the private development
    # files separately.
    find_package(ECM 5.68.0 NO_MODULE QUIET)
    if (ECM_FOUND)
      list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
      find_package(Wayland QUIET COMPONENTS Client)
    endif()
    find_package(Qt${QT_VERSION_MAJOR}WaylandClient QUIET)
    find_package(Qt${QT_VERSION_MAJOR}WaylandClientPrivate QUIET)

    set(_wayland_missing_targets "")
    foreach(_wayland_target Qt::WaylandClient Qt::WaylandClientPrivate Wayland::Client)
      if (NOT TARGET ${_wayland_target})
        list(APPEND _wayland_missing_targets ${_wayland_target})
      endif()
    endforeach()

    if (_wayland_missing_targets)
      list(JOIN _wayland_missing_targets ", " _wayland_missing_targets_text)
      message(WARNING
        "Qt Wayland integration disabled because required development targets are missing: "
        "${_wayland_missing_targets_text}. Install the Qt Wayland private development files "
        "to enable it.")
      set(WITH_WAYLAND OFF)
      set(HAVE_WAYLAND OFF)
    else()
      set(HAVE_WAYLAND ON)
    endif()
  endif()

  qt6_standard_project_setup()
  set(CMAKE_AUTORCC ON)

  get_target_property(QT_LRELEASE_EXECUTABLE Qt::lrelease LOCATION)

  if (TARGET Qt::lconvert)
    get_target_property(QT_LCONVERT_EXECUTABLE Qt::lconvert LOCATION)
  else()
    get_filename_component(QT_LRELEASE_PATH ${QT_LRELEASE_EXECUTABLE} DIRECTORY)
    find_program(QT_LCONVERT_EXECUTABLE
                 NAMES lconvert-qt6 lconvert
                 PATHS ${QT_LRELEASE_PATH}
                 NO_DEFAULT_PATH)
  endif()

  get_target_property(QT_QTPATHS_EXECUTABLE Qt6::qtpaths LOCATION)

  execute_process(COMMAND ${QT_QTPATHS_EXECUTABLE} --plugin-dir OUTPUT_VARIABLE QT_PLUGINS_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)
  message(STATUS "QT Plugin path: " ${QT_PLUGINS_DIR})

  if (HAVE_DBUS)
    find_package(Qt6DBus QUIET)
  endif()

  if (Qt6DBus_FOUND)
    if (HAVE_DBUS)
      set (HAVE_DBUS_QT ON)
    endif()
  elseif (HAVE_DBUS)
    message(FATAL_ERROR "The clang-generated DBus bindings require Qt6DBus")
  endif()

  execute_process(COMMAND ${QT_QTPATHS_EXECUTABLE} --query QT_INSTALL_BINS
                  OUTPUT_VARIABLE QT_BIN_DIR OUTPUT_STRIP_TRAILING_WHITESPACE
                  COMMAND_ERROR_IS_FATAL ANY)
  if (APPLE)
    execute_process(COMMAND ${QT_QTPATHS_EXECUTABLE} --query QT_INSTALL_LIBS
                    OUTPUT_VARIABLE QT_LIB_DIR OUTPUT_STRIP_TRAILING_WHITESPACE
                    COMMAND_ERROR_IS_FATAL ANY)
  endif()

  find_program(MACDEPLOYQT_EXECUTABLE macdeployqt HINTS "${QT_BIN_DIR}")
  find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${QT_BIN_DIR}")

  set (HAVE_QT ON)
  set (HAVE_APP_QT ON)

  if (Qt6_POSITION_INDEPENDENT_CODE)
    set (CMAKE_POSITION_INDEPENDENT_CODE ON)
  endif()

  if ((NOT APPLE) AND (NOT WIN32))
    # glib is required for ui/common/src/System.cc
    pkg_check_modules(
      GLIB REQUIRED
      glib-2.0>=2.28.0
      gio-2.0>=2.26.0)
    set (HAVE_GLIB ON)
  endif()
  if (WIN32 AND ${PLATFORM_ARCH} EQUAL 32)
    message(FATAL_ERROR "32 bit compilation of Qt UI not supported on Windows")
  endif()
endif()



#----------------------------------------------------------------------------------------------------
# GStreamer

if (UNIX AND NOT APPLE)
  option(WITH_GSTREAMER "Enable GStreamer audio" ON)

  if (WITH_GSTREAMER)
    message(STATUS "Checking for: GStreamer")

    pkg_check_modules(GSTREAMER QUIET gstreamer-1.0)
    if (GSTREAMER_FOUND)
      set (HAVE_GSTREAMER ON)
    else()
      pkg_check_modules(GSTREAMER QUIET gstreamer-0.10)
      if (GSTREAMER_FOUND)
        set (HAVE_GSTREAMER ON)
      else()
        set (WITH_GSTREAMER OFF)
      endif()
    endif()
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# Pulseaudio

if (UNIX AND NOT APPLE)
  option(WITH_PULSE "Enable Pulseaudio Mixer support" ON)

  if (WITH_PULSE)
    message(STATUS "Checking for: Pulseaudio")

    pkg_check_modules(PULSE glib-2.0 libpulse libpulse-mainloop-glib)

    if (PULSE_FOUND)
      set (HAVE_PULSE ON)
    else()
      set (WITH_PULSE OFF)
    endif()
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# Gnome

include(GDbusCodegen)

if (UNIX AND NOT APPLE)
  set (WITH_GNOME_CLASSIC_PANEL_DEFAULT ON)
else()
  set (WITH_GNOME_CLASSIC_PANEL_DEFAULT OFF)
endif()

option(WITH_GNOME_CLASSIC_PANEL "Enable Gnome 3 Classic panel applet support" ${WITH_GNOME_CLASSIC_PANEL_DEFAULT})
option(WITH_GNOME45 "Use GNOME 45 API" ON)
option(WITH_GNOME_SHELL "Enable Gnome Shell support" ON)

if (WITH_GNOME45)
  set (HAVE_GNOME45 ON)
endif()

if (WITH_GNOME_SHELL)
  message(STATUS "Checking for: Gnome Shell")

  find_package(GObjectIntrospection 0.9.12)

  if (INTROSPECTION_FOUND)
    set (HAVE_GNOME_SHELL ON)
    set (HAVE_INTROSPECTION ON)
  else()
    set (WITH_GNOME_SHELL OFF)
  endif()
endif()

if (WITH_GNOME_CLASSIC_PANEL AND HAVE_GTK)
  message(STATUS "Checking for: Gnome 3 classic panel applets")
  set (PANELAPPLET_FOUND NO)

  pkg_check_modules(PANELAPPLET QUIET libgnome-panel>=3.36.0 gio-2.0>=2.26.0)

  if (PANELAPPLET_FOUND)
    set (HAVE_GNOME3_PANEL_APPLET ON)
    set (HAVE_LIBGNOME_PANEL ON)
  else()
    pkg_check_modules(PANELAPPLET QUIET libpanel-applet>=3.16.1 gio-2.0>=2.26.0)

    if (PANELAPPLET_FOUND)
      set (HAVE_GNOME3_PANEL_APPLET ON)
      set (HAVE_LIBPANEL_APPLET ON)
    else()
        set (WITH_GNOME_CLASSIC_PANEL OFF)
    endif()
  endif()
endif()

if (HAVE_GNOME3_PANEL_APPLET)
  if (HAVE_LIBGNOME_PANEL)
    if (WITH_LOCALINSTALL)
      set(APPLET_DIR "${LIBDIR}/gnome-panel/modules")
    else()
      pkgconfig_get_var(APPLET_DIR libgnome-panel modulesdir)
    endif()
  elseif (HAVE_LIBPANEL_APPLET)
    set(APPLET_DIR "${LIBDIR}/gnome-applets")
    if (WITH_LOCALINSTALL)
      set(CONFIG_DIR "${DATADIR}/gnome-panel/applets")
    else()
      pkgconfig_get_var(CONFIG_DIR libpanel-applet libpanel_applet_dir)
    endif()
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# DBus Menu

if (UNIX AND NOT APPLE)
  option(WITH_DBUSMENU "Enable DBUS Menu support" ON)

  if (WITH_DBUSMENU)
    message(STATUS "Checking for: DBUS Menu")

    pkg_check_modules(DBUSMENU dbusmenu-glib-0.4)
    pkg_check_modules(DBUSMENU_GTK dbusmenu-gtk3-0.4)
    if (DBUSMENU_FOUND)
      set (HAVE_DBUSMENU ON)
    else()
      set (WITH_DBUSMENU OFF)
    endif()
  endif()
endif()


#----------------------------------------------------------------------------------------------------
# Indicator

if (UNIX AND NOT APPLE)
  option(WITH_INDICATOR "Enable Ayatana indicator support" ON)

  if (WITH_INDICATOR AND HAVE_DBUSMENU)
    message(STATUS "Checking for: Ayatana Indicators")

    find_package(GObjectIntrospection 0.9.12)
    set (HAVE_INTROSPECTION ${INTROSPECTION_FOUND})

    if (HAVE_INTROSPECTION)
      pkg_check_modules(INDICATOR ayatana-indicator3-0.4)
    endif()

    if (INDICATOR_FOUND)
      set (HAVE_INDICATOR ON)
      set (HAVE_INDICATOR_AYATANA ON)
    else()
      pkg_check_modules(INDICATOR indicator3-0.4)
      if (INDICATOR_FOUND)
        set (HAVE_INDICATOR ON)
        set (HAVE_INDICATOR_AYATANA OFF)
      else()
        set (WITH_INDICATOR OFF)
        set (HAVE_INDICATOR_AYATANA OFF)
      endif()
    endif()
  endif()

  if (HAVE_INDICATOR)
    if (WITH_LOCALINSTALL)
      set (INDICATORDIR "${LIBDIR}/indicators3/7")
      set (INDICATORICONSDIR "${LIBDIR}/libindicate/icons")
    else()
      if (HAVE_INDICATOR_AYATANA)
        set(INDICATOR_PKG ayatana-indicator3-0.4)
      else()
        set(INDICATOR_PKG indicator3-0.4)
      endif()

      pkgconfig_get_var(INDICATORPREFIX ${INDICATOR_PKG} prefix)

      if (HAVE_INDICATOR_AYATANA)
        pkgconfig_get_var(INDICATORDIR ayatana-indicator3-0.4 indicatordir)
        pkgconfig_get_var(INDICATORICONSDIR ayatana-indicator3-0.4 iconsdir)
      else()
        pkgconfig_get_var(INDICATORDIR indicator3-0.4 indicatordir)
        pkgconfig_get_var(INDICATORICONSDIR indicator3-0.4 iconsdir)
      endif()

      make_install_destination_relative(INDICATORDIR "${INDICATORPREFIX}")
      make_install_destination_relative(INDICATORICONSDIR "${INDICATORPREFIX}")
    endif()
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# AppIndicator

if (UNIX AND NOT APPLE)
  option(WITH_APPINDICATOR "Enable Appindicator support" ON)

  # gtkmm only: the Qt toolkit publishes its own status icon via QSystemTrayIcon,
  # so building the indicator too would put two icons in the tray.
  if (WITH_APPINDICATOR AND WITH_UI_GTK)
    message(STATUS "Checking for: AppIndicator")
    pkg_check_modules(APPINDICATOR ayatana-appindicator-glib)

    if (APPINDICATOR_FOUND)
      set (HAVE_APPINDICATOR ON)
      set (HAVE_APPINDICATOR_GLIB ON)
      set (HAVE_STATUSICON OFF)
    else()
      message(STATUS "ayatana-appindicator-glib not found, checking for: AppIndicator (classic)")
      pkg_check_modules(APPINDICATOR ayatana-appindicator3-0.1)

      if (APPINDICATOR_FOUND AND HAVE_DBUSMENU)
        set (HAVE_APPINDICATOR ON)
        set (HAVE_APPINDICATOR_GLIB OFF)
        set (HAVE_STATUSICON OFF)
      else()
        set (WITH_APPINDICATOR OFF)
        set (HAVE_APPINDICATOR OFF)
        set (HAVE_STATUSICON ON)
      endif()
    endif()
  else()
    set (WITH_APPINDICATOR OFF)
    set (HAVE_APPINDICATOR OFF)
    set (HAVE_STATUSICON ON)
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# MATE

if (UNIX AND NOT APPLE)
  option(WITH_MATE "Enable Mate applet support" ON)

  if (WITH_MATE)
    message(STATUS "Checking for: Mate")
    pkg_check_modules(MATE libmatepanelapplet-4.0>=1.20.0)

    if (MATE_FOUND)
      set (HAVE_MATE ON)
    else()
      set (WITH_MATE OFF)
    endif()
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# XFCE

if (UNIX AND NOT APPLE)
  option(WITH_XFCE4 "Enable Xfce applet support" ON)

  if (WITH_XFCE4)
    message(STATUS "Checking for: Xfce 4")
    pkg_check_modules(XFCE4 libxfce4panel-2.0>=4.12 libxfce4ui-2)

    if (XFCE4_FOUND)
      set (HAVE_XFCE4 ON)
      if (WITH_LOCALINSTALL)
        set(XFCE4LIBDIR "${LIBDIR}")
      else()
        pkgconfig_get_var(XFCE4LIBDIR libxfce4panel-2.0 libdir)
      endif()
    else()
      set (WITH_XFCE4 OFF)
    endif()
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# Lang info

check_cxx_source_compiles("
    #include <langinfo.h>
    int main(int argc, char **argv)
    {
        const char *r = nl_langinfo(_NL_TIME_FIRST_WEEKDAY);
        const char *s = nl_langinfo(_NL_TIME_WEEK_1STDAY);

        return 0;
    }
" HAVE_NL_TIME_FIRST_WEEKDAY_AND_WEEK_1STDAY)

#----------------------------------------------------------------------------------------------------
# Boost

if (MSVC)
  if (NOT DEFINED BOOST_ALL_DYN_LINK)
    set (BOOST_ALL_DYN_LINK TRUE)
  endif()

  set (BOOST_ALL_DYN_LINK "${BOOST_ALL_DYN_LINK}" CACHE BOOL "boost enable dynamic linking")
  if (BOOST_ALL_DYN_LINK)
    add_compile_definitions(BOOST_ALL_DYN_LINK)
  endif()
endif()

set (BOOST_COMPONENTS date_time program_options serialization)
#set (Boost_DEBUG ON)

if (WIN32)
  if (${PLATFORM_ARCH} EQUAL 64)
    set (Boost_ARCHITECTURE "-x64")
  elseif(${PLATFORM_ARCH} EQUAL 32)
    set (Boost_ARCHITECTURE "-x32")
  endif()
endif()

set (BOOST_MIN_VERSION "1.54.0")
if (CMAKE_COMPILER_IS_GNUCXX AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 10.0.0)
  set (BOOST_MIN_VERSION "1.73.0") #https://github.com/boostorg/signals2/commit/15fcf213563718d2378b6b83a1614680a4fa8cec
endif()

set(Boost_USE_STATIC_LIBS OFF)
set(Boost_USE_SHARED_LIBS ON)
find_package(Boost ${BOOST_MIN_VERSION} REQUIRED COMPONENTS ${BOOST_COMPONENTS})

if (HAVE_TESTS)
  find_package(GTest CONFIG REQUIRED)
endif()


#----------------------------------------------------------------------------------------------------
# Wayland

if (UNIX AND (NOT APPLE))
  if (WITH_WAYLAND)
    message(STATUS "Checking for: Wayland")

    pkg_check_modules(WAYLAND_CLIENT IMPORTED_TARGET wayland-client)

    find_program(WAYLAND_SCANNER wayland-scanner)
    if (NOT WAYLAND_SCANNER)
      message(WARNING "wayland-scanner not found")
    endif()

    # The xdg-shell bindings are generated from the protocol definitions
    # shipped by wayland-protocols (package wayland-protocols).
    pkg_check_modules(WAYLAND_PROTOCOLS wayland-protocols)
    if (WAYLAND_PROTOCOLS_FOUND)
      pkg_get_variable(WAYLAND_PROTOCOLS_DATADIR wayland-protocols pkgdatadir)
      # pkgconf >= 2.5 expands the ${pc_sysrootdir} in wayland-protocols.pc to "/",
      # giving "//usr/share/wayland-protocols".
      string(REGEX REPLACE "^//+" "/" WAYLAND_PROTOCOLS_DATADIR "${WAYLAND_PROTOCOLS_DATADIR}")
    endif()
    if (NOT WAYLAND_PROTOCOLS_DATADIR OR NOT EXISTS "${WAYLAND_PROTOCOLS_DATADIR}/stable/xdg-shell/xdg-shell.xml")
      message(WARNING "wayland-protocols (stable/xdg-shell/xdg-shell.xml) not found")
      set(WAYLAND_PROTOCOLS_FOUND OFF)
    endif()

    if (WAYLAND_CLIENT_FOUND AND WAYLAND_SCANNER AND WAYLAND_PROTOCOLS_FOUND)
      if (NOT TARGET Wayland::Client AND TARGET PkgConfig::WAYLAND_CLIENT)
        add_library(Wayland::Client INTERFACE IMPORTED)
        set_property(TARGET Wayland::Client PROPERTY INTERFACE_LINK_LIBRARIES PkgConfig::WAYLAND_CLIENT)
      endif()
      set (HAVE_WAYLAND ON)
    else()
      message(STATUS "Wayland support disabled: wayland-client, wayland-scanner and wayland-protocols are all required")
      set (WITH_WAYLAND OFF)
    endif()
  endif()
endif()


#----------------------------------------------------------------------------------------------------
# Translations

set (ALL_LINGUAS "")
file(STRINGS "${CMAKE_SOURCE_DIR}/po/LINGUAS" pofile)
foreach(line ${pofile})
  if ("${line}" MATCHES "^[a-zA-Z]")
    set (ALL_LINGUAS "${ALL_LINGUAS}${line} ")
  endif()
endforeach()
string(STRIP ${ALL_LINGUAS} ALL_LINGUAS)

find_package(Gettext)
find_program(GETTEXT_XGETTEXT_EXECUTABLE xgettext)

if (HAVE_QT)
  set (HAVE_LIBINTL OFF)
else()
  find_package(Libintl)

  # TODO: Gettext cannot be found in 32bit
  if (NOT (GETTEXT_FOUND AND LIBINTL_FOUND))
    message(FATAL_ERROR "Libintl not found")
  endif()
  set (HAVE_LIBINTL ON)
endif()

set (GETTEXT_PACKAGE "workrave")

# TODO: generate languages.iss for InnoSetup

#----------------------------------------------------------------------------------------------------
# Tracing

option(WITH_TRACING "Enable debug tracing" OFF)

if (WITH_TRACING)
  set (HAVE_TRACING ON)
  #SET(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -DTRACING")
endif()


#----------------------------------------------------------------------------------------------------
# platform - windows


if (WIN32)
  option(WITH_CRASHPAD "Use crashpad" OFF)
  option(WITH_CRASHPAD_STAGING "Use staging crashpad server" OFF)
  option(WITH_AUTO_UPDATE "Use unfold auto-update" OFF)
  option(WITH_UPDATER_STAGING "Use staging appcast and allow snapshot downloads" OFF)
  option(ISCC "Inno Setup Compiler")
  set(ISCC_FLAGS "" CACHE STRING "Inno Setup Compiler Arguments")

  cmake_file_api(
    QUERY
    API_VERSION 1
    CODEMODEL 2.3
    TOOLCHAINS 1
  )

  if (WITH_AUTO_UPDATE)
    set (HAVE_UNFOLD_AUTO_UPDATE ON)
  endif()

  if (WITH_CRASHPAD_STAGING)
    set (HAVE_CRASHPAD_STAGING ON)
  endif()

  if (WITH_UPDATER_STAGING)
    set (HAVE_UPDATER_STAGING ON)
  endif()

  set (PLATFORM_OS_WINDOWS ON)
  set (PLATFORM_OS_NAME "Windows")
  if (MSVC)
    set (PLATFORM_OS_WINDOWS_NATIVE 1)
  endif()

  if (WITH_UI_QT)
    set (HAVE_HARPOON OFF)
  else()
    set (HAVE_HARPOON ON)
  endif()

  if (NOT MSVC AND HAVE_HARPOON)
    find_program(MSYS2_SHELL
                NAMES msys2_shell.cmd
                PATHS
                "$ENV{RUNNER_TEMP}/msys64")
    if (MSYS2_SHELL)
      set(MSYS_CMD ${MSYS2_SHELL})
    else()
      include(FindMsys)
    endif()
    set(MSYS64_CMD ${MSYS_CMD} -here -clang64 -no-start -defterm -c)
  endif()

  find_library(SSP_LIBRARY libssp)

  if (NOT ISCC)
    get_filename_component(PROGRAM_FILES_PATH
      "[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion;ProgramFilesDir]" ABSOLUTE)

    file(GLOB ISCC_PATHS "${PROGRAM_FILES_PATH}/Inno Setup 7")
    find_program(INNOCC NAMES iscc.exe ISCC.exe PATHS ${ISCC_PATHS})
    set(ISCC "${INNOCC}")
  endif()

  set (HAVE_GSETTINGS OFF)
  set (HAVE_LANGUAGE_SELECTION TRUE)
  set (HAVE_STATUSICON ON)

  # The Windows UI uses Windows 10 DPI-awareness APIs with every compiler.
  add_compile_definitions(WINVER=0x0A00 _WIN32_WINNT=0x0A00)

  if (MSVC)
    add_compile_definitions(_CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_DEPRECATE _SCL_SECURE_NO_WARNINGS)

    set (MSVC_WARNINGS "/W2 /wd4127 /wd4250 /wd4413 /wd4800 /wd5045")
    set (CMAKE_CXX_FLAGS_DEBUG   "${CMAKE_CXX_FLAGS_DEBUG}   ${MSVC_WARNINGS}")
    set (CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} ${MSVC_WARNINGS}")

    add_compile_options($<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/bigobj$<SEMICOLON>/Zc:__cplusplus>)

    add_compile_definitions(
       NOMINMAX
       WIN32
       _WINDOWS)

    set(CMAKE_EXE_LINKER_FLAGS    "${CMAKE_EXE_LINKER_FLAGS} /MANIFEST:NO")
    set(CMAKE_MODULE_LINKER_FLAGS "${CMAKE_MODULE_LINKER_FLAGS} /MANIFEST:NO")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} /MANIFEST:NO")

  endif()

  if (VCPKG_TOOLCHAIN)
    set(SYS_ROOT ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET})
  endif()

  check_c_source_compiles(
    "#include <mmdeviceapi.h>
     #include <endpointvolume.h>

     IAudioEndpointVolume *audio_endpoint_volume = NULL;
     IMMDeviceEnumerator *device_enum = NULL;
     int main(){return 0;}"
     HAVE_MMDEVICEAPI_H
    )

  check_c_source_compiles(
    "#include <windows.h>
     #include <shlobj.h>

     IShellDispatch* pShellDispatch = NULL;
     int main(){return 0;}"
     HAVE_ISHELLDISPATCH
    )

  check_struct_has_member("MOUSEHOOKSTRUCT" hwnd "windows.h" HAVE_STRUCT_MOUSEHOOKSTRUCT)
  check_struct_has_member("MOUSEHOOKSTRUCTEX" mouseData "windows.h" HAVE_STRUCT_MOUSEHOOKSTRUCTEX)

  set(LIBS winmm wtsapi32 shlwapi dsound dxguid)
  foreach(lib ${LIBS})
   find_library(${lib}_PATH ${lib} RERQUIRED)
    if(${lib}_PATH)
      set(WIN32_LIBRARIES ${WIN32_LIBRARIES} ${${lib}_PATH})
    else()
      message(STATUS "Could not find ${lib}")
    endif()
  endforeach()

endif()

#----------------------------------------------------------------------------------------------------
# platform - macOS

if (APPLE)
  set (PLATFORM_OS_MACOS ON)
  set (PLATFORM_OS_NAME "MacOS")

  find_library(COCOA_LIBRARY Cocoa REQUIRED)
  find_library(IOKIT_LIBRARY IOKit REQUIRED)
  include_directories(/usr/local/include)
  include_directories(${CMAKE_SYSTEM_INCLUDE_PATH})

  set(WORKRAVE_SIGN_IDENTITY "" CACHE STRING "")
endif()

#----------------------------------------------------------------------------------------------------
# platform - Unix

if (UNIX AND NOT APPLE)
  set (PLATFORM_OS_UNIX ON)
  set (PLATFORM_OS_NAME "Unix")

  option(WITH_X11_MONITOR "Enable the legacy X11 event-based input monitor" OFF)

  set (HAVE_MONITORS "mutter,wayland,screensaver,record")
  if (WITH_X11_MONITOR)
    set (HAVE_X11_MONITOR ON)
    set (HAVE_MONITORS "${HAVE_MONITORS},x11events")
  endif()

  find_package(X11)

  check_library_exists(Xtst XRecordEnableContext "" HAVE_XRECORD)

  check_library_exists(Xext XScreenSaverRegister "" SCREENSAVER_IN_XEXT)
  if (SCREENSAVER_IN_XEXT)
    set (XSS_LIB "Xext")
  else()
    check_library_exists(Xss XScreenSaverRegister "" SCREENSAVER_IN_XSS)
    if (SCREENSAVER_IN_XSS)
      set (XSS_LIB "Xss")
    endif()
  endif()

  if (XSS_LIB)
    check_include_files(X11/extensions/scrnsaver.h HAVE_SCREENSAVER)
  endif()
endif()

#----------------------------------------------------------------------------------------------------
# Logging

include(FetchContent)

find_package(fmt 9.1.0 CONFIG QUIET)
if(${fmt_FOUND})
  find_package(spdlog 1.12.0 CONFIG QUIET)
else()
  FetchContent_Declare_Logged(
      fmt
      "an open-source formatting library providing a fast and safe alternative to C stdio and C++ iostreams"
      "MIT"
      GIT_REPOSITORY https://github.com/fmtlib/fmt.git
      GIT_SHALLOW TRUE
      GIT_TAG 12.1.0
    )
  FetchContent_MakeAvailable(fmt)
  target_compile_definitions(fmt INTERFACE FMT_HEADER_ONLY=1)
endif()

include(Fmt)
workrave_configure_fmt()

if((NOT ${spdlog_FOUND}) OR (NOT ${fmt_FOUND}))
  FetchContent_Declare_Logged(
      spdlog
      "Fast C++ logging library"
      "MIT"
      GIT_REPOSITORY https://github.com/gabime/spdlog.git
      GIT_SHALLOW TRUE
      GIT_TAG v1.17.0
    )
  if (WIN32)
    set(SPDLOG_INSTALL ON)
    set(SPDLOG_BUILD_SHARED ON)
  endif()
  set(SPDLOG_FMT_EXTERNAL ON)
  FetchContent_MakeAvailable(spdlog)
endif()

#----------------------------------------------------------------------------------------------------
# SQLite

find_package(SQLite3 3.37 REQUIRED)

if (TARGET SQLite3::SQLite3)
  set(SQLITE3_TARGET SQLite3::SQLite3)
else()
  set(SQLITE3_TARGET SQLite::SQLite3)
endif()

#----------------------------------------------------------------------------------------------------
# Crash reporting - Windows

set(HAVE_CRASH_REPORT OFF)
set(HAVE_CRASHPAD OFF)

if (WITH_CRASHPAD)
  if (MINGW)
    if (NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
      message(FATAL_ERROR "Crashpad requires a Clang MinGW toolchain")
    endif()
  endif()

  FetchContent_Declare_Logged(
    crashpad
    "A crash-reporting system"
    "Apache-2.0"
    GIT_REPOSITORY https://github.com/rcaelers/crashpad.git
    # GIT_SHALLOW TRUE
    GIT_TAG 2ee3985352352c4ad302635877561f7a6101da99
    PATCH_COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=<SOURCE_DIR>"
                  -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/patches/CrashpadMinGW.cmake"
    EXCLUDE_FROM_ALL
  )
  set(CRASHPAD_ENABLE_STACKTRACE ON CACHE BOOL "Enable stack traces in crashpad" FORCE)
  FetchContent_MakeAvailable(crashpad)

  # dump_syms is a host tool. Prefer an installed copy (or -DDUMP_SYMS=...),
  # otherwise use Mozilla's Windows binary instead of rebuilding it with Cargo.
  find_program(DUMP_SYMS NAMES dump_syms NO_CMAKE_FIND_ROOT_PATH)
  if (NOT DUMP_SYMS)
    FetchContent_Declare(
      dump_syms
      URL https://github.com/mozilla/dump_syms/releases/download/v2.3.9/dump_syms-x86_64-pc-windows-msvc.zip
      URL_HASH SHA256=bdf48486220708808a3e00aec78856ee1cce096189d47a1e2cb1c635f93bacc7
    )
    FetchContent_MakeAvailable(dump_syms)
    set(DUMP_SYMS "${dump_syms_SOURCE_DIR}/dump_syms.exe")
  endif()

  message(STATUS "Using dump_syms: ${DUMP_SYMS}")
  add_custom_target(dump_syms ALL DEPENDS ${DUMP_SYMS})

  set(HAVE_CRASHPAD ON)
  set(HAVE_CRASH_REPORT ON)
  if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-pdb=")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-pdb=")
    add_compile_options(-gcodeview)
  elseif(NOT "${CMAKE_CXX_COMPILER_ID}" STREQUAL "MSVC")
    message(STATUS "Crashpad requires Clang or MSVC")
  endif()
endif()

#----------------------------------------------------------------------------------------------------
#  misc checks

check_function_exists(setlocale HAVE_SETLOCALE)

#----------------------------------------------------------------------------------------------------
# Autoconf compatibility

# compiler definitions
add_compile_definitions(HAVE_CONFIG_H=1)
include_directories(${CMAKE_CURRENT_BINARY_DIR})

# Generate config.h
configure_file(${CMAKE_SOURCE_DIR}/cmake/config.h.in ${CMAKE_CURRENT_BINARY_DIR}/config.h)

#----------------------------------------------------------------------------------------------------
# Make dist.

set (ARCHIVE_NAME ${CMAKE_PROJECT_NAME}-${WORKRAVE_VERSION})
add_custom_target(dist
    COMMAND git archive --prefix=${ARCHIVE_NAME}/ HEAD
        | bzip2 > ${CMAKE_BINARY_DIR}/${ARCHIVE_NAME}.tar.bz2
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

#----------------------------------------------------------------------------------------------------
# GCC static analyzer

option(WITH_GCC_ANALYZER "Enable GCC static analysis (-fanalyzer)" OFF)
if (WITH_GCC_ANALYZER)
  include(CheckCompilerFlag)
  foreach (language IN ITEMS C CXX)
    if (CMAKE_${language}_COMPILER_ID STREQUAL "GNU")
      check_compiler_flag(${language} "-fanalyzer" ${language}_COMPILER_SUPPORTS_FANALYZER)
      if (NOT ${language}_COMPILER_SUPPORTS_FANALYZER)
        message(FATAL_ERROR "WITH_GCC_ANALYZER requires a GCC ${language} compiler that supports -fanalyzer")
      endif()
      add_compile_options("$<$<COMPILE_LANG_AND_ID:${language},GNU>:-fanalyzer>")
    endif()
  endforeach()
endif()

#----------------------------------------------------------------------------------------------------
# Workrave targets

add_subdirectory(po)
add_subdirectory(libs)
add_subdirectory(ui)

#----------------------------------------------------------------------------------------------------
# Install

if (WIN32)
  configure_file(README  README.txt  NEWLINE_STYLE WIN32)
  configure_file(NEWS    NEWS.txt    NEWLINE_STYLE WIN32)
  configure_file(AUTHORS AUTHORS.txt NEWLINE_STYLE WIN32)
  configure_file(COPYING COPYING.txt NEWLINE_STYLE WIN32)

  install(FILES ${CMAKE_BINARY_DIR}/README.txt
                ${CMAKE_BINARY_DIR}/NEWS.txt
                ${CMAKE_BINARY_DIR}/AUTHORS.txt
                ${CMAKE_BINARY_DIR}/COPYING.txt
          DESTINATION .)
endif()

#----------------------------------------------------------------------------------------------------
# App

if (WITH_UI_QT)
  add_subdirectory(ui/app/toolkits/qt/dist)
elseif (WITH_UI_GTK)
  add_subdirectory(ui/app/toolkits/gtkmm/dist)
endif()

#----------------------------------------------------------------------------------------------------
# SBOM discovery

if(HAVE_SBOM)
  # Sub-dependencies of unfold
  sbom_set_license("semver" "MIT")
  sbom_set_license("sigstore" "MIT")
  sbom_set_license("sigstore_protos" "Apache-2.0")
  sbom_set_license("googleapis_protos" "Apache-2.0")
  sbom_set_license("abseil" "Apache-2.0")
  sbom_set_license("protobuf" "BSD-3-Clause")

  # Crashpad submodules
  sbom_set_license("mini_chromium" "BSD-3-Clause")
  sbom_set_license("zlib" "Zlib")
  sbom_set_license("lss" "BSD-3-Clause")

  sbom_discover_packages()
endif()

#----------------------------------------------------------------------------------------------------
# Summary

function(feature_name name out)
	set(msg "${name}")
	string(LENGTH "${msg}" len)
	while("32" GREATER "${len}")
		set(msg " ${msg}")
		math(EXPR len "${len} + 1")
	endwhile()

	set(${out} "${msg}" PARENT_SCOPE)
endfunction()

function(feature_text name setting)
  set(str "")
  feature_name(${name} str)
  message(STATUS "${str} : ${${setting}}")
endfunction()

function(feature_string name setting)
  set(str "")
  feature_name(${name} str)
  message(STATUS "${str} : ${setting}")
endfunction()

function(feature_bool name setting)
  set(str "")
  feature_name(${name} str)
  if (${${setting}})
    message(STATUS "${str} : Yes")
  else()
    message(STATUS "${str} : No")
  endif()
endfunction()

message(STATUS "")
message(STATUS "Workrave ${WORKRAVE_VERSION}")
message(STATUS "")

feature_text("Workrave" WORKRAVE_VERSION)
feature_text("Install prefix" CMAKE_INSTALL_PREFIX)
feature_text("OS" PLATFORM_OS_NAME)
feature_text("UI" WITH_UI)
feature_bool("ccache" HAVE_CCACHE)
message(STATUS "")
feature_bool("GSettings configuration" HAVE_GSETTINGS)
if (PLATFORM_OS_UNIX)
feature_text("ActivityMonitors" HAVE_MONITORS)
feature_bool("Gnome 3 Applet"  HAVE_GNOME3_PANEL_APPLET)
feature_bool("Gnome Shell Extension" HAVE_GNOME_SHELL)
if (HAVE_GNOME45)
  feature_string("Gnome Shell API" ">=45")
else()
  feature_string("Gnome Shell API" "<45")
endif()
feature_bool("Indicator Applet" HAVE_INDICATOR)
feature_bool("XFCE Applet" HAVE_XFCE4)
feature_bool("MATE Applet" HAVE_MATE)
feature_bool("AppIndicator" HAVE_APPINDICATOR)
feature_bool("Legacy StatusIcon" HAVE_STATUSICON)
feature_bool("DBus Menus" HAVE_DBUSMENU)
feature_bool("GStreamer" HAVE_GSTREAMER)
feature_bool("Pulseaudio" HAVE_PULSE)
feature_bool("Wayland" HAVE_WAYLAND)
feature_bool("X11 event monitor" HAVE_X11_MONITOR)
endif()
feature_bool("DBUS" HAVE_DBUS)
feature_bool("gRPC" HAVE_GRPC)
if(HAVE_GRPC)
feature_bool("gRPC Unix sockets" HAVE_GRPC_UNIX_SOCKETS)
endif()
if(PLATFORM_OS_WINDOWS)
feature_bool("Crash reporting" HAVE_CRASHPAD)
feature_bool("Auto update" HAVE_UNFOLD_AUTO_UPDATE)
endif()
feature_bool("Debug logs" HAVE_TRACING)
feature_bool("Tests" HAVE_TESTS)
feature_string("Sanitizer" "${_workrave_sanitizer_description}")
