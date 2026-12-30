install(FILES WizModernImage.bmp DESTINATION dist)
install(FILES WizModernSmall.bmp DESTINATION dist)

if(MINGW OR VCPKG_TOOLCHAIN)
  file(GLOB POFILES ${CMAKE_SOURCE_DIR}/po/*.po)
  foreach (po_file ${POFILES})
    get_filename_component(language ${po_file} NAME_WE)

    install (FILES ${SYS_ROOT}/share/locale/${language}/LC_MESSAGES/gtk30-properties.mo DESTINATION share/locale/${language}/LC_MESSAGES)
    install (FILES ${SYS_ROOT}/share/locale/${language}/LC_MESSAGES/gtk30.mo DESTINATION share/locale/${language}/LC_MESSAGES)
    install (FILES ${SYS_ROOT}/share/locale/${language}/LC_MESSAGES/gdk-pixbuf.mo DESTINATION share/locale/${language}/LC_MESSAGES)
    install (FILES ${SYS_ROOT}/share/locale/${language}/LC_MESSAGES/glib20.mo DESTINATION share/locale/${language}/LC_MESSAGES)

    if (EXISTS ${SYS_ROOT}/share/locale/${language}/LC_MESSAGES/iso_3166.mo)
      install (FILES ${SYS_ROOT}/share/locale/${language}/LC_MESSAGES/iso_3166.mo DESTINATION share/locale/${language}/LC_MESSAGES)
    elseif(EXISTS /usr/share/locale/${language}/LC_MESSAGES/iso_3166.mo)
      install (FILES /usr/share/locale/${language}/LC_MESSAGES/iso_3166.mo DESTINATION share/locale/${language}/LC_MESSAGES)
      # TODO: else: give warning, once
    endif()

    if (EXISTS ${SYS_ROOT}/share/locale/${language}/LC_MESSAGES/iso_639.mo)
      install (FILES ${SYS_ROOT}/share/locale/${language}/LC_MESSAGES/iso_639.mo DESTINATION share/locale/${language}/LC_MESSAGES)
    elseif(EXISTS /usr/share/locale/${language}/LC_MESSAGES/iso_639.mo)
      install (FILES /usr/share/locale/${language}/LC_MESSAGES/iso_639.mo DESTINATION share/locale/${language}/LC_MESSAGES)
      # TODO: else: give warning, once
    endif()
  endforeach()
endif()

include(FetchContent)

  FetchContent_Declare_Logged(
  WindowsTheme
  "Windows 10 Light GTK theme"
  "GPL-3.0"
  URL https://github.com/B00merang-Project/Windows-10/archive/3a4116603b66a9adcb78f3987d7ea6f01de1cbce.tar.gz
  URL_HASH SHA256=10acbbfdd26f8f4973708a1fcb0036ba1decb8a684ea2747b64cc2ec8d57df3f
  )

  FetchContent_Declare_Logged(
  WindowsArtwork
  "Windows 10 Icon theme"
  "Unknown"
  URL https://github.com/B00merang-Artwork/Windows-10/archive/9f199c6b7c6050f36d0d15aaa6e9f4847e8b9066.tar.gz
  URL_HASH SHA256=33775825b2f2facbeaeb19d8ead0af444f3c02fad62208e91877312b89f52de6
  )

  FetchContent_Declare_Logged(
  FluentGtkTheme
  "Fluent Windows 11 GTK theme"
  "GPL-3.0"
  URL https://github.com/vinceliuice/Fluent-gtk-theme/archive/9fc52910aeda73804c41bfcebf2bbd29205a4756.tar.gz
  URL_HASH SHA256=09f6dbcbe25175b207ff94b174edbb3f98a199174609d43576803eab4a1ebbef
  )

FetchContent_GetProperties(WindowsTheme)
if(NOT windowstheme_POPULATED)
  FetchContent_MakeAvailable(WindowsTheme)
endif()

FetchContent_GetProperties(WindowsArtwork)
if(NOT windowsartwork_POPULATED)
  FetchContent_MakeAvailable(WindowsArtwork)
endif()

FetchContent_GetProperties(FluentGtkTheme)
if(NOT fluentgtktheme_POPULATED)
  FetchContent_MakeAvailable(FluentGtkTheme)
endif()

install (DIRECTORY ${windowstheme_SOURCE_DIR}/gtk-3.20 DESTINATION share/themes/Windows10/)
install (DIRECTORY ${fluentgtktheme_SOURCE_DIR}/src/gtk/assets DESTINATION share/themes/Windows11/gtk-3.0/)
install (DIRECTORY ${fluentgtktheme_SOURCE_DIR}/src/gtk/scalable DESTINATION share/themes/Windows11/gtk-3.0/assets/)
install (FILES ${fluentgtktheme_SOURCE_DIR}/src/gtk/3.0/gtk.css DESTINATION share/themes/Windows11/gtk-3.0/)
install (FILES ${fluentgtktheme_SOURCE_DIR}/src/gtk/3.0/gtk-Dark.css DESTINATION share/themes/Windows11/gtk-3.0/ RENAME gtk-dark.css)

if(MINGW OR VCPKG_TOOLCHAIN)
  install (DIRECTORY ${SYS_ROOT}/etc/gtk-3.0 DESTINATION etc)
  install (DIRECTORY ${SYS_ROOT}/lib/gdk-pixbuf-2.0/2.10.0 DESTINATION lib/gdk-pixbuf-2.0/ FILES_MATCHING PATTERN "*.dll" PATTERN "*.cache")

  # Current Pango builds no longer ship the old dynamically loaded modules.
  if (EXISTS "${SYS_ROOT}/lib/pango/1.8.0/modules")
    install (DIRECTORY ${SYS_ROOT}/lib/pango/1.8.0/modules DESTINATION lib/pango/1.8.0/modules FILES_MATCHING PATTERN "*.dll")
  endif()
  install (DIRECTORY ${SYS_ROOT}/etc/fonts DESTINATION etc)
  install (DIRECTORY ${SYS_ROOT}/share/glib-2.0/schemas/ DESTINATION share/glib-2.0/schemas/ FILES_MATCHING PATTERN "org.gtk*.xml")
  install (FILES ${SYS_ROOT}/share/glib-2.0/schemas/gschema.dtd DESTINATION share/glib-2.0/schemas/)
  install (CODE "execute_process (COMMAND glib-compile-schemas \"${CMAKE_INSTALL_PREFIX}/share/glib-2.0/schemas\")")

  if (VCPKG_TOOLCHAIN)
    set(ADWAITA_DIR ${SYS_ROOT}/share/adwaita-icon-theme/icons/Adwaita)
  else()
    set(ADWAITA_DIR ${SYS_ROOT}/share/icons/Adwaita)
  endif()

  foreach(size 16x16 24x24 32x32 48x48 64x64 96x96 128x128 scalable)
    foreach(icon places/user* places/folder* places/drive*
                 actions/window-close* actions/edit-redo* actions/edit-delete*
                 actions/go-first* actions/go-last* actions/go-previous* actions/go-next*)
      file(GLOB globs RELATIVE "${ADWAITA_DIR}" "${ADWAITA_DIR}/${size}/${icon}.*")
      foreach(icon_file ${globs})
        get_filename_component(dir ${icon_file} DIRECTORY)
        install(FILES ${ADWAITA_DIR}/${icon_file} DESTINATION ${DATADIR}/icons/Adwaita/${dir})
      endforeach()
    endforeach()
  endforeach()

  install(FILES "${ADWAITA_DIR}/index.theme" DESTINATION ${DATADIR}/icons/Adwaita)
  install(CODE "execute_process(COMMAND gtk-update-icon-cache \${DATADIR}/icons/Adwaita)")
endif()

if (VCPKG_TOOLCHAIN)
  install(FILES ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/glib/gdbus.exe DESTINATION "${CMAKE_INSTALL_PREFIX}/bin")
  install(FILES ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/glib/gspawn-win64-helper.exe DESTINATION "${CMAKE_INSTALL_PREFIX}/bin")
  install(FILES ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/glib/gspawn-win64-helper-console.exe DESTINATION "${CMAKE_INSTALL_PREFIX}/bin")
else()
  install(FILES ${SYS_ROOT}/bin/gdbus.exe DESTINATION "bin")
  install(FILES ${SYS_ROOT}/bin/gspawn-win64-helper.exe DESTINATION "bin")
  install(FILES ${SYS_ROOT}/bin/gspawn-win64-helper-console.exe DESTINATION "bin")
endif()

install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/settings.ini DESTINATION etc/gtk-3.0)

install(CODE "set(SYS_ROOT \"${SYS_ROOT}\")")
install(CODE "set(STRICT_WINDOWS_DEPENDENCIES ON)")
install(CODE "set(MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake/modules)")
install(CODE "set(BINARY_DIR \"${CMAKE_BINARY_DIR}\")")
install(CODE "set(DIST_PATH \"${CMAKE_CURRENT_BINARY_DIR}\")")
install(CODE "set(INSTALL_PATH \"${CMAKE_INSTALL_PREFIX}\")")
install(CODE "set(DEP_DIRS \"${CMAKE_INSTALL_PREFIX}/bin;${CMAKE_BINARY_DIR}/bin;${SYS_ROOT}/bin;${spdlog_BINARY_DIR}\")")
install(CODE "set(BINDIR \"${BINDIR}\")")
install(CODE "set(BINDIR32 \"${BINDIR32}\")")
install(CODE "set(HAVE_CRASHPAD \"${HAVE_CRASHPAD}\")")
install(CODE "set(HAVE_DBUS \"${HAVE_DBUS}\")")
install(CODE "set(HAVE_SBOM \"${HAVE_SBOM}\")")
install(CODE "set(SOURCE_DIR \"${CMAKE_SOURCE_DIR}\")")

install(CODE "set(WITH_SIGN ${WITH_SIGN})")
if (WITH_SIGN)
  install(CODE "set(SIGN_TOOL \"${SIGN_TOOL}\")")
endif()

if (HAVE_SBOM)
  find_program(BASH_CMD bash REQUIRED)
endif()

configure_file("${CMAKE_SOURCE_DIR}/cmake/win32/GenerateSBOM.cmake.in"
               "${CMAKE_CURRENT_BINARY_DIR}/GenerateSBOM.cmake" @ONLY)

if (MSVC)
  install(CODE "set(MSVC ${MSVC})")
  install(CODE "set(VCPKG_INSTALLED_DIR \"${VCPKG_INSTALLED_DIR}\")")
  install(CODE "set(VCPKG_TARGET_TRIPLET \"${VCPKG_TARGET_TRIPLET}\")")
  install(CODE "set(CONFIG ${CONFIG})")
  install(CODE "set(DEP_DIRS \"${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/$<$<CONFIG:Debug>:debug/>bin\")")
endif()

if (TARGET unfold)
  install(CODE [[list(PREPEND DEP_DIRS "$<TARGET_FILE_DIR:unfold>")]])
endif()
install(SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/InstallDependencies.cmake")
install(SCRIPT "${CMAKE_SOURCE_DIR}/cmake/modules/SignBinaries.cmake")
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/GenerateSBOM.cmake" COMPONENT SBOM EXCLUDE_FROM_ALL)
install(SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/PrepareInnoSetup.cmake")

string(REPLACE "/" "\\" INSTALL_WIN_PATH "${CMAKE_INSTALL_PREFIX}")

configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/setup.iss.in"
  "${CMAKE_CURRENT_BINARY_DIR}/setup.iss"
  @ONLY
)

set(INSTALLER_NAME "workrave-installer")
set(INSTALLER_TARGET "${INSTALLER_NAME}.exe")
set(ISCC_FILENAME_FLAGS "/F${INSTALLER_NAME}")

# When WITH_SIGN is ON, ISCC authenticode-signs the installer/uninstaller
# itself via the "Certum" SignTool it invokes for every file it produces.
set(ISCC_FLAGS "")
if (WITH_SIGN)
  set(ISCC_FLAGS "/DSignTool=Certum" "/SCertum=${SIGN_TOOL_ISCC}")
endif()

set(INSTALLER_BUILD_COMMANDS
    COMMAND "${ISCC}" setup.iss "/o${CMAKE_INSTALL_PREFIX}" "/DCHANNEL=${WORKRAVE_CHANNEL}" ${ISCC_FLAGS} ${ISCC_FILENAME_FLAGS})

# Sigstore-sign the resulting installer.exe, producing "<exe>.sigstore".
if (WITH_SIGN)
  list(APPEND INSTALLER_BUILD_COMMANDS
       COMMAND "${SIGN_TOOL}" sign cosign "${CMAKE_INSTALL_PREFIX}/${INSTALLER_TARGET}")
endif()

add_custom_command(OUTPUT ${INSTALLER_TARGET}
                   ${INSTALLER_BUILD_COMMANDS}
                   DEPENDS workrave
                   VERBATIM)

add_custom_target(installer DEPENDS ${INSTALLER_TARGET})

set(PORTABLE_NAME "Workrave")
set(PORTABLE_ZIP "${CMAKE_INSTALL_PREFIX}/workrave-portable.zip")

add_custom_command(OUTPUT "${PORTABLE_ZIP}"
                   COMMAND "${CMAKE_COMMAND}"
                           "-DINSTALL_PATH=${CMAKE_INSTALL_PREFIX}"
                           "-DDIST_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
                           "-DSTAGING_DIR=${CMAKE_CURRENT_BINARY_DIR}/portable"
                           "-DPORTABLE_NAME=${PORTABLE_NAME}"
                           "-DOUTPUT_ZIP=${PORTABLE_ZIP}"
                           "-DWITH_SIGN=${WITH_SIGN}"
                           "-DSIGN_TOOL=${SIGN_TOOL}"
                           -P "${CMAKE_CURRENT_SOURCE_DIR}/MakePortable.cmake"
                   DEPENDS workrave "${CMAKE_CURRENT_SOURCE_DIR}/MakePortable.cmake"
                   VERBATIM)

add_custom_target(portable DEPENDS "${PORTABLE_ZIP}")

if (MSVC)
  ExternalProject_Add(Zapper32Bit
    SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src
    BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR}/.32
    CMAKE_GENERATOR "Visual Studio 17 2022"
    CMAKE_ARGS -A Win32
    CMAKE_CACHE_ARGS
      -DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_TOOLCHAIN_FILE}
      -DCMAKE_INSTALL_PREFIX:FILEPATH=${CMAKE_INSTALL_PREFIX}
      -DVCPKG_TARGET_TRIPLET:STRING=x86-windows
  )
elseif (MINGW)
  set(CMAKE_COMMAND32 ${MSYS_CMD} -here -mingw32 -no-start -defterm -c "cmake \$*" cmake)
  ExternalProject_Add(Zapper32Bit
    SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src
    BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR}/.32
    CMAKE_COMMAND ${CMAKE_COMMAND32}
    CMAKE_CACHE_ARGS
      -DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_SOURCE_DIR}/cmake/toolchains/mingw32-gcc.cmake
      -DCMAKE_INSTALL_PREFIX:FILEPATH=${CMAKE_INSTALL_PREFIX}
  )
endif()
