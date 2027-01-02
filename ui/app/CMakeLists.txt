add_library(workrave-app OBJECT)

if (WITH_TESTS)
  add_executable(timer-defaults-test tests/TimerDefaultsTest.cc GUIConfig.cc)
  set_target_properties(timer-defaults-test PROPERTIES USE_STUBS ON)
  target_code_coverage(timer-defaults-test)
  target_include_directories(timer-defaults-test PRIVATE include)
  if (HAVE_CORE_NEXT)
    target_link_libraries(timer-defaults-test PRIVATE workrave-libs-core-next)
  else()
    target_link_libraries(timer-defaults-test PRIVATE workrave-libs-core)
  endif()
  target_link_libraries(timer-defaults-test PRIVATE GTest::gtest_main)
  workrave_add_test(timer-defaults-test)

  if (PLATFORM_OS_WINDOWS)
    add_executable(windows-resources-test tests/WindowsResourcesTest.cc)
    target_include_directories(windows-resources-test PRIVATE platforms/windows)
    target_link_libraries(windows-resources-test PRIVATE ole32 gdi32 user32 windowscodecs uuid)
    target_compile_definitions(windows-resources-test PRIVATE
      TEST_IMAGE_PATH="${CMAKE_SOURCE_DIR}/ui/data/images/timer-micro-break.png")
    add_test(NAME windows-resources COMMAND windows-resources-test)
  endif()

  if (PLATFORM_OS_UNIX)
    add_executable(sound-theme-test tests/SoundThemeTest.cc SoundTheme.cc)
    target_code_coverage(sound-theme-test)
    target_include_directories(sound-theme-test PRIVATE include)
    target_link_libraries(sound-theme-test PRIVATE workrave-libs-audio workrave-libs-config workrave-libs-utils)
    set(test_appdir "${CMAKE_CURRENT_BINARY_DIR}/sound-test-appdir")
    file(COPY ../data/sounds/subtle ../data/sounds/classic DESTINATION "${test_appdir}/usr/share/sounds/workrave")
    add_test(NAME sound-theme COMMAND sound-theme-test
      "${test_appdir}" "${CMAKE_CURRENT_SOURCE_DIR}/../data/sounds/subtle/break-prelude.wav")

    if (HAVE_APP_GTK)
      add_executable(login-session-test tests/LoginSessionTest.cc toolkits/gtkmm/LoginSession.cc)
      target_code_coverage(login-session-test)
      target_include_directories(login-session-test
                                 PRIVATE
                                 ${CMAKE_CURRENT_SOURCE_DIR}/include
                                 ${CMAKE_CURRENT_SOURCE_DIR}/toolkits/gtkmm
                                 ${CMAKE_BINARY_DIR}
                                 ${GTK_INCLUDE_DIRS})
      target_link_directories(login-session-test PRIVATE ${GTK_LIBRARY_DIRS})
      if (HAVE_CORE_NEXT)
        target_link_libraries(login-session-test PRIVATE workrave-libs-core-next)
      else()
        target_link_libraries(login-session-test PRIVATE workrave-libs-core)
      endif()
      target_link_libraries(login-session-test PRIVATE
        workrave-libs-audio
        workrave-libs-commonui
        workrave-libs-config
        workrave-libs-ui-prefwidgets
        workrave-libs-utils
        ${GTK_LIBRARIES}
        GTest::gtest_main)
      workrave_add_test(login-session-test)
    endif()
  endif()

  add_executable(taskbar-placement-test tests/TaskbarPlacementTest.cc)
  target_include_directories(taskbar-placement-test PRIVATE include platforms/windows)
  add_test(NAME taskbar-placement COMMAND taskbar-placement-test)

  add_executable(preferences-registry-test tests/PreferencesRegistryTest.cc PreferencesRegistry.cc)
  target_include_directories(preferences-registry-test
                            PRIVATE
                            ${CMAKE_CURRENT_SOURCE_DIR}
                            ${CMAKE_CURRENT_SOURCE_DIR}/include
                            ${CMAKE_BINARY_DIR})
  target_link_libraries(preferences-registry-test PRIVATE workrave-libs-ui-prefwidgets)
  add_test(NAME preferences-registry COMMAND preferences-registry-test)
endif()

target_sources(workrave-app PRIVATE
  AppHold.cc
  Application.cc
  ApplicationFactory.cc
  GUIConfig.cc
  Menus.cc
  Prelude.cc
  PreferencesRegistry.cc
  SoundTheme.cc
  TimerBoxControl.cc
  )

if (PLATFORM_OS_UNIX)
  target_sources(workrave-app PRIVATE
    ApplicationUnix.cc
  )

  ## TODO
  add_compile_definitions(GNOMELOCALEDIR="${CMAKE_INSTALL_PREFIX}/${DATADIR}/locale")

  # Desktop file
  intltool_merge_desktop(
    ${CMAKE_CURRENT_SOURCE_DIR}/org.workrave.Workrave.desktop.in
    ${CMAKE_CURRENT_BINARY_DIR}/org.workrave.Workrave.desktop)
  add_custom_target(generate_desktop_file ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/org.workrave.Workrave.desktop)

  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.workrave.Workrave.desktop DESTINATION ${DATADIR}/applications)
  target_include_directories(workrave-app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/platforms/unix)

  # Toolkit neutral unix support, shared by the gtkmm and Qt toolkits.
  if (HAVE_DBUSMENU)
    target_sources(workrave-app PRIVATE platforms/unix/DbusMenu.cc)
    target_include_directories(workrave-app PUBLIC
      ${DBUSMENU_INCLUDE_DIRS}
      ${CMAKE_SOURCE_DIR}/ui/applets/indicator/include)
    target_link_directories(workrave-app PUBLIC ${DBUSMENU_LIBRARY_DIRS})
    target_link_libraries(workrave-app PUBLIC ${DBUSMENU_LIBRARIES})
  endif()

  if (HAVE_APPINDICATOR AND WITH_UI_GTK)
    target_sources(workrave-app PRIVATE
      platforms/unix/AppIndicatorMenu.cc
      platforms/unix/GioMenu.cc)
    target_include_directories(workrave-app PUBLIC ${APPINDICATOR_INCLUDE_DIRS})
    target_link_directories(workrave-app PUBLIC ${APPINDICATOR_LIBRARY_DIRS})
    target_link_libraries(workrave-app PUBLIC ${APPINDICATOR_LIBRARIES})
  endif()

  if (HAVE_WAYLAND)
    # zwlr_layer_surface_v1::get_popup's argument is typed as the xdg-shell
    # protocol's xdg_popup interface, so the generated layer-shell code
    # references xdg_popup_interface without defining it. Generate the
    # xdg-shell bindings too and compile them in so that symbol resolves.
    # WAYLAND_PROTOCOLS_DATADIR is set by the top-level Wayland detection.

    # Generated once here; both toolkit adapters use the same client bindings.
    add_custom_command(
      OUTPUT  ${CMAKE_CURRENT_BINARY_DIR}/wlr-layer-shell-unstable-v1.c
              ${CMAKE_CURRENT_BINARY_DIR}/wlr-layer-shell-unstable-v1-client.h
      COMMAND ${WAYLAND_SCANNER} private-code ${CMAKE_CURRENT_SOURCE_DIR}/platforms/unix/protocols/wlr-layer-shell-unstable-v1.xml ${CMAKE_CURRENT_BINARY_DIR}/wlr-layer-shell-unstable-v1.c
      COMMAND ${WAYLAND_SCANNER} client-header ${CMAKE_CURRENT_SOURCE_DIR}/platforms/unix/protocols/wlr-layer-shell-unstable-v1.xml ${CMAKE_CURRENT_BINARY_DIR}/wlr-layer-shell-unstable-v1-client.h
      DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/platforms/unix/protocols/wlr-layer-shell-unstable-v1.xml
      VERBATIM
    )

    add_custom_command(
      OUTPUT  ${CMAKE_CURRENT_BINARY_DIR}/xdg-shell.c
              ${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-client.h
      COMMAND ${WAYLAND_SCANNER} private-code ${WAYLAND_PROTOCOLS_DATADIR}/stable/xdg-shell/xdg-shell.xml ${CMAKE_CURRENT_BINARY_DIR}/xdg-shell.c
      COMMAND ${WAYLAND_SCANNER} client-header ${WAYLAND_PROTOCOLS_DATADIR}/stable/xdg-shell/xdg-shell.xml ${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-client.h
      DEPENDS ${WAYLAND_PROTOCOLS_DATADIR}/stable/xdg-shell/xdg-shell.xml
      VERBATIM
    )

    target_sources(workrave-app PRIVATE
      platforms/unix/WaylandLayerShell.cc
      ${CMAKE_CURRENT_BINARY_DIR}/wlr-layer-shell-unstable-v1.c
      ${CMAKE_CURRENT_BINARY_DIR}/xdg-shell.c)

    # PUBLIC: the toolkit adapters include WaylandLayerShell.hh, which pulls in
    # the generated client header.
    target_include_directories(workrave-app PUBLIC
      ${CMAKE_CURRENT_SOURCE_DIR}/platforms/unix
      ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(workrave-app PUBLIC Wayland::Client)
  endif()

  # Desktop Application Autostart
  # This enables application autostart and indicates autostart parameters across
  # all Linux desktop managers.
  # https://specifications.freedesktop.org/autostart-spec/autostart-spec-latest.html
  intltool_merge_desktop(
    ${CMAKE_CURRENT_SOURCE_DIR}/org.workrave.Workrave-autostart.desktop.in
    ${CMAKE_CURRENT_BINARY_DIR}/org.workrave.Workrave-autostart.desktop)
  add_custom_target(generate_desktop_autostart_file ALL
    DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/org.workrave.Workrave-autostart.desktop)

  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.workrave.Workrave-autostart.desktop
    DESTINATION ${XDGAUTOSTARTDIR}
    RENAME org.workrave.Workrave.desktop)
endif()

if (PLATFORM_OS_WINDOWS)
  target_sources(workrave-app PRIVATE
    ApplicationWindows.cc
    platforms/windows/DesktopWindow.cc
    platforms/windows/WindowsCompat.cc
    platforms/windows/WindowsForceFocus.cc
    platforms/windows/WindowsLocker.cc
    platforms/windows/WindowsPopupMenu.cc
    platforms/windows/WindowsTaskbarApplet.cc
    platforms/windows/TaskbarLayout.cc
    platforms/windows/WindowsStatusIcon.cc
    platforms/windows/WindowsFocusAssist.cc
    platforms/windows/Remote.cc
  )

  target_link_libraries(workrave-app PUBLIC user32 gdi32 advapi32 ole32 oleaut32 uuid uiautomationcore comctl32)

  if (HAVE_HARPOON)
    target_sources(workrave-app PRIVATE platforms/windows/WindowsHarpoonLocker.cc)
  endif()

  target_include_directories(workrave-app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/platforms/windows
    )

  if (MSVC)
    target_link_libraries(workrave-app PRIVATE ${WIN32_LIBRARIES})
  endif()
endif()

if (PLATFORM_OS_MACOS)
  target_sources(workrave-app PRIVATE
    ApplicationMacOS.cc
    platforms/macos/MacOSLocker.cc
    platforms/macos/MacOSDock.mm
    platforms/macos/MacOSSleepMonitor.mm
    #platforms/macos/MacOSAppletWindow.cc
    #platforms/macos/MacOSStatusBarView.mm
    #platforms/macos/MacOSTimeBar.mm
   )

  set_source_files_properties(Locale.cc
                              platforms/macos/MacOSLocker.cc
                              platforms/macos/MacOSDock.mm
                              platforms/macos/MacOSSleepMonitor.mm
                              PROPERTIES COMPILE_FLAGS "-x objective-c++ -fobjc-arc")
  set_source_files_properties(Locale.cc
                              platforms/macos/MacOSLocker.cc
                              platforms/macos/MacOSDock.mm
                              platforms/macos/MacOSSleepMonitor.mm
                              PROPERTIES SKIP_LINTING ON)

  target_include_directories(workrave-app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/platforms/macos)
endif()

if (HAVE_DBUS)
  rpc_generate_dbus_source(${CMAKE_CURRENT_SOURCE_DIR}/Menus.hh ${CMAKE_CURRENT_BINARY_DIR} RpcDBusControlBinding
    TARGET workrave-app
    PREGENERATED_DIR ${CMAKE_CURRENT_SOURCE_DIR}/gen
    ADAPTER_NAMESPACE workrave::ui::rpc)
  rpc_generate_dbus_source(${CMAKE_CURRENT_SOURCE_DIR}/GenericDBusApplet.hh ${CMAKE_CURRENT_BINARY_DIR} RpcDBusAppletBinding
    TARGET workrave-app
    PREGENERATED_DIR ${CMAKE_CURRENT_SOURCE_DIR}/gen
    ADAPTER_NAMESPACE workrave::ui::rpc)
  target_sources(workrave-app PRIVATE
    GenericDBusApplet.cc
    RpcDBusApplicationServer.cc
    ${CMAKE_CURRENT_BINARY_DIR}/RpcDBusAppletBindingDBus.cc
    ${CMAKE_CURRENT_BINARY_DIR}/RpcDBusControlBindingDBus.cc)

  if (RPC_DBUS_BACKEND STREQUAL "qt")
    target_link_libraries(workrave-app PRIVATE workrave-libs-rpc-dbus-qt)
  elseif (RPC_DBUS_BACKEND STREQUAL "gio")
    target_link_libraries(workrave-app PRIVATE workrave-libs-rpc-dbus-gio)
  endif()
endif()

if (HAVE_DBUS)
  dbus_add_activation_service(${CMAKE_CURRENT_SOURCE_DIR}/org.workrave.Workrave.service.in ${BINDIR})
endif()

if (HAVE_GSETTINGS)
  gsettings_add_schemas(${CMAKE_CURRENT_SOURCE_DIR})
endif()

target_include_directories(workrave-app
  PRIVATE
  ${CMAKE_CURRENT_BINARY_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}
  PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/../libs/commonui/include)

target_link_libraries(workrave-app
  PRIVATE
  Boost::serialization
  workrave-libs-audio
  workrave-libs-config
  workrave-libs-input-monitor
  workrave-libs-session
  workrave-libs-utils
  workrave-libs-ui-prefwidgets
  workrave-libs-commonui)

if (HAVE_CORE_NEXT)
  target_link_libraries(workrave-app PRIVATE workrave-libs-core-next)
  if (HAVE_GRPC)
    # Core::init_rpc() (compiled into workrave-libs-core-next) references
    # RpcCoreServer's constructor, which is only defined here — see
    # libs/corenext/src/RpcCoreServer.hh for why that link edge can't be
    # declared directly on workrave-libs-core-next.
    target_link_libraries(workrave-app PRIVATE workrave-libs-core-next-rpc)
  endif()
else()
  target_link_libraries(workrave-app PRIVATE workrave-libs-core)
  if (HAVE_GRPC)
    target_link_libraries(workrave-app PRIVATE workrave-libs-core-rpc)
  endif()
endif()

if (HAVE_CORE_SHADOW)
  target_link_libraries(workrave-app PRIVATE workrave-libs-core-shadow)
endif()

if (HAVE_CRASH_REPORT)
  target_link_libraries(workrave-app PRIVATE workrave-libs-crash)
endif()

if (HAVE_GLIB)
  target_include_directories(workrave-app PRIVATE ${GLIB_INCLUDE_DIRS})
endif()

install(FILES workrave.metainfo.xml DESTINATION ${DATADIR}/metainfo RENAME org.workrave.Workrave.metainfo.xml)

################################################################################
################################################################################
################################################################################

if (HAVE_APP_QT)
  qt_add_executable(workrave main.cc $<TARGET_OBJECTS:workrave-app>)

  # Debian-derived distributions omit CMake targets for their dynamically
  # loaded QML plugins. Older Qt finalizers nevertheless scan for those
  # targets and emit a warning for every QML import. The scan is needed to
  # link static QML plugins and by Qt's deployment helpers, neither of which
  # applies to Workrave's Linux build when Qt itself is shared.
  if (PLATFORM_OS_UNIX)
    get_target_property(_qt_core_target_type Qt${QT_VERSION_MAJOR}::Core TYPE)
    if (_qt_core_target_type STREQUAL "SHARED_LIBRARY")
      set_target_properties(workrave PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
    endif()
  endif()
else()
  add_executable(workrave main.cc $<TARGET_OBJECTS:workrave-app>)
endif()

target_code_coverage(workrave)

set_target_properties(workrave PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
    XCODE_ATTRIBUTE_ENABLE_HARDENED_RUNTIME YES
)

target_link_libraries(workrave
  PRIVATE
  workrave-app
  workrave-libs-audio
  workrave-libs-utils
  workrave-libs-ui-prefwidgets)

if (HAVE_CRASH_REPORT)
  target_link_libraries(workrave PRIVATE workrave-libs-crash)
endif()

if (HAVE_CORE_NEXT)
  target_link_libraries(workrave PRIVATE workrave-libs-core-next)
  if (HAVE_GRPC)
    target_link_libraries(workrave PRIVATE workrave-libs-core-next-rpc)
  endif()
else()
  target_link_libraries(workrave PRIVATE workrave-libs-core)
  if (HAVE_GRPC)
    target_link_libraries(workrave PRIVATE workrave-libs-core-rpc)
  endif()
endif()

if (HAVE_CORE_SHADOW)
  target_link_libraries(workrave PRIVATE workrave-libs-core-shadow)
endif()

if (HAVE_APP_GTK)
  target_include_directories(workrave PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/toolkits/gtkmm)
  target_link_libraries(workrave PRIVATE workrave-toolkit-gtkmm)
  target_sources(workrave PRIVATE $<TARGET_OBJECTS:workrave-toolkit-gtkmm>)
elseif (HAVE_APP_QT)
  target_include_directories(workrave PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/toolkits/qt)
  target_link_libraries(workrave PRIVATE workrave-toolkit-qt)
  target_sources(workrave PRIVATE $<TARGET_OBJECTS:workrave-toolkit-qt>)
endif()

If (PLATFORM_OS_WINDOWS)
  set(WR_VERSION ${WORKRAVE_VERSION})
  set(WR_RESOURCE_VERSION ${WORKRAVE_RESOURCE_VERSION})
  set(WR_TOP_SOURCE_DIR ${CMAKE_SOURCE_DIR})
  set(WR_CURRENT_BIN_DIR ${CMAKE_CURRENT_BINARY_DIR})

  string(REPLACE "," "." WR_VERSION_VERSION_NUMERIC ${WR_RESOURCE_VERSION})

  configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/resource.rc.in
    ${CMAKE_CURRENT_BINARY_DIR}/resource.rc)

  configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/workrave.manifest.in
    ${CMAKE_CURRENT_BINARY_DIR}/workrave.manifest)

  target_sources(workrave PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/resource.rc)
endif()

if (MINGW)
  if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    add_custom_command(TARGET workrave POST_BUILD
        # COMMAND ${CMAKE_NM} -nosC --line-numbers $<TARGET_FILE:workrave> > ${CMAKE_CURRENT_BINARY_DIR}/workrave.debug
        COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:workrave>" workrave-debug.exe
        COMMAND ${CMAKE_OBJCOPY} --only-keep-debug
            $<TARGET_FILE:workrave> ${CMAKE_CURRENT_BINARY_DIR}/workrave.debug
        COMMAND ${CMAKE_OBJCOPY} --strip-debug --strip-unneeded
            $<TARGET_FILE:workrave>
        COMMAND ${CMAKE_OBJCOPY} --add-gnu-debuglink=workrave.debug
            $<TARGET_FILE:workrave>
    )
  endif()

  if (DUMP_SYMS)
    add_custom_command(TARGET workrave POST_BUILD
                       COMMAND "${DUMP_SYMS}" "$<TARGET_FILE:workrave>" -o "${CMAKE_BINARY_DIR}/workrave.sym"
                       VERBATIM)
    if(TARGET dump_syms)
      add_dependencies(workrave dump_syms)
    endif()
  endif()

  if ("${CMAKE_BUILD_TYPE}" STREQUAL "Debug" AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/workrave.debug DESTINATION ${BINDIR})
  endif()
endif()

if (APPLE)
  set_target_properties(workrave
    PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "${PROJECT_NAME}"
    MACOSX_BUNDLE_INFO_STRING "${PROJECT_NAME}"
    MACOSX_BUNDLE_ICON_FILE Workrave.icns
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.workrave.${PROJECT_NAME}"
    MACOSX_BUNDLE_LONG_VERSION_STRING "${WORKRAVE_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${WORKRAVE_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${WORKRAVE_VERSION}"
    MACOSX_BUNDLE_COPYRIGHT "Copyright (c) 2001-2026 Rob Caelers, Raymond Penners, Ray Satiro"
    )

  # Run as an agent app: no Dock icon and no Cmd-Tab entry. ToolkitMacOS
  # switches the activation policy to Regular while the Preferences or About
  # dialog is open, making the app visible in the Dock at that time.
  get_target_property(_workrave_info_plist_template workrave MACOSX_BUNDLE_INFO_PLIST)
  if (NOT _workrave_info_plist_template)
    set(_workrave_info_plist_template "${CMAKE_ROOT}/Modules/MacOSXBundleInfo.plist.in")
  endif()
  file(READ "${_workrave_info_plist_template}" _workrave_info_plist)
  string(REPLACE "</dict>" "\t<key>LSUIElement</key>\n\t<true/>\n</dict>" _workrave_info_plist "${_workrave_info_plist}")
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/WorkraveInfo.plist.in" "${_workrave_info_plist}")
  set_target_properties(workrave PROPERTIES MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/WorkraveInfo.plist.in")

  set_source_files_properties(BreakWindow.cc PreludeWindow.cc MouseMonitor.cc ToolkitPlatformMac.cc PROPERTIES COMPILE_FLAGS "-x objective-c++ -fobjc-arc")
endif()

configure_file(project.vcxproj.user.in ${CMAKE_CURRENT_BINARY_DIR}/Workrave.vcxproj.user @ONLY)

if (PLATFORM_OS_UNIX)
  ## TODO
  add_compile_definitions(GNOMELOCALEDIR="${CMAKE_INSTALL_PREFIX}/${DATADIR}/locale")
endif()

if (PLATFORM_OS_WINDOWS)
  if (MSVC)
    target_link_libraries(workrave PRIVATE ${WIN32_LIBRARIES})
  endif()

  if (MINGW)
    target_link_libraries(workrave PRIVATE winmm shlwapi kernel32 user32 gdi32 winspool comdlg32  advapi32 shell32 ole32 oleaut32 uuid odbc32 odbccp32 wtsapi32)
    target_link_libraries(workrave PRIVATE dxerr8 dsound dxguid comctl32)
  endif()
  if (MSVC)
    target_link_libraries(workrave PRIVATE wtsapi32 dsound dxguid)
  endif()

  if (PLATFORM_OS_WINDOWS_NATIVE)
    set_target_properties(workrave PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS")
  endif()

  if ("${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
    if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
      target_compile_options(workrave PRIVATE -gcodeview)
      target_link_options(workrave PRIVATE -Wl,-pdb=)
    endif()
  else()
    if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
      target_compile_options(workrave PRIVATE -gcodeview)
      target_link_options(workrave PRIVATE -Wl,-pdb=)
      ##TODO: set_target_properties(workrave PROPERTIES COMPILE_FLAGS "-Wl,--subsystem,windows")
      set_target_properties(workrave PROPERTIES LINK_FLAGS "-Wl,--subsystem,windows")
    elseif (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
      set_target_properties(workrave PROPERTIES COMPILE_FLAGS "-mwindows")
      set_target_properties(workrave PROPERTIES LINK_FLAGS "-mwindows")
    endif()
  endif()
endif()

install(TARGETS workrave RUNTIME DESTINATION ${BINDIR} BUNDLE DESTINATION .)

add_subdirectory(toolkits)

add_subdirectory(devel)
