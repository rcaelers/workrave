#!/bin/bash -ex

set -x

if [[ ! $DOCKER_IMAGE =~ "windows" ]]; then
    git config --global --add safe.directory /workspace/source
fi

BASEDIR=$(dirname "$0")
source ${BASEDIR}/config.sh

CMAKE_FLAGS=()
CMAKE_FLAGS32=()
MAKE_FLAGS=()
REL_DIR=

build() {
    config=$1
    rel_dir=$2
    cmake_args=("${!3}")

    if [ ! -d ${BUILD_DIR}/${config} ]; then
        mkdir -p ${BUILD_DIR}/${config}
    fi
    if [ ! -d ${OUTPUT_DIR}/${config} ]; then
        mkdir -p ${OUTPUT_DIR}/${config}
    fi

    if [ -n "${rel_dir}" -a ! -d "${BUILD_DIR}/${rel_dir}" ]; then
        echo Performing build at toplevel first
        rel_dir=
    fi

    cd ${BUILD_DIR}/${config}/${rel_dir}

    if [ -z "${rel_dir}" ]; then
        if [ -n "${CONF_APPIMAGE}" ]; then
            cmake ${SOURCES_DIR} -G Ninja -DCMAKE_INSTALL_PREFIX=/usr ${cmake_args[@]}
        else
            cmake ${SOURCES_DIR} -G Ninja -DCMAKE_INSTALL_PREFIX=${OUTPUT_DIR}/${config} "${cmake_args[@]}"
        fi

        # Check the header in the directory CMake just configured.
        if [[ ${CONF_VERIFY_WAYLAND:-} == true ]]; then
            if [[ ! -r config.h ]]; then
                echo "::error::Cannot read $PWD/config.h to verify Wayland support."
                exit 1
            fi
            if ! grep -qx '#define HAVE_WAYLAND' config.h; then
                echo "::error::Wayland support is disabled. Check wayland-client, wayland-scanner and wayland-protocols in the CMake output."
                exit 1
            fi
        fi
    fi

    ninja ${MAKE_FLAGS[@]}

    if [ -n "${CONF_APPIMAGE}" ]; then
        DESTDIR=${OUTPUT_DIR}/AppData ninja ${MAKE_FLAGS[@]} install
    else
        ninja ${MAKE_FLAGS[@]} install
    fi

    ctest --output-on-failure
}

parse_arguments() {
    while getopts "d:C:D:M:S:" o; do
        case "${o}" in
        d)
            DOCKER_IMAGE=${OPTARG}
            ;;
        C)
            REL_DIR=${OPTARG}
            ;;
        D)
            CMAKE_FLAGS+=("-D${OPTARG}")
            ;;
        M)
            MAKE_FLAGS+=("${OPTARG}")
            ;;
        S)
            MSYSTEM=${OPTARG}
            ;;
        esac
    done
    shift $((OPTIND - 1))
}

parse_arguments $*

if [[ ${CONF_ENABLE} ]]; then
    for i in ${CONF_ENABLE//,/ }; do
        CMAKE_FLAGS+=("-DWITH_$i=ON")
        echo Enabling $i
        if [[ $i == "SBOM" ]]; then
            CONF_SBOM=1
        fi
    done
fi

if [[ ${CONF_DISABLE} ]]; then
    for i in ${CONF_DISABLE//,/ }; do
        CMAKE_FLAGS+=("-DWITH_$i=OFF")
        echo Disabling $i
    done
fi

if [[ ${CONF_CONFIGURATION} ]]; then
    CMAKE_FLAGS+=("-DCMAKE_BUILD_TYPE=$CONF_CONFIGURATION")
fi

if [ "$(uname)" == "Darwin" ]; then
    CMAKE_FLAGS+=("-DCMAKE_PREFIX_PATH=$(brew --prefix qt)")
fi

if [[ $DOCKER_IMAGE =~ "mingw" || $DOCKER_IMAGE =~ "windows" || $WORKRAVE_ENV =~ "-msys2" ]]; then
    OUT_DIR=""

    MSYSTEM="CLANG64"
    CONF_SYSTEM=mingw64

    if [[ $WORKRAVE_ENV =~ "-msys2" || $WORKRAVE_ENV == "docker-windows-msys2" ]]; then
        TOOLCHAIN_FILE=${SOURCES_DIR}/cmake/toolchains/msys2.cmake
        echo Building on MSYS2

        if [[ -n "$SIGNTOOLSH" ]]; then
            CMAKE_FLAGS+=("-DISCC_FLAGS=/DSignTool=Certum;/SCertum=$SIGNTOOLPS1 \$f")
        fi
    else
        TOOLCHAIN_FILE=${SOURCES_DIR}/cmake/toolchains/${CONF_SYSTEM}-${CONF_COMPILER}.cmake
        echo Building on Linux cross compile environment
        CMAKE_FLAGS+=("-DISCC=/workspace/inno/app/ISCC.exe")
    fi
    CMAKE_FLAGS+=("-DCMAKE_TOOLCHAIN_FILE=${TOOLCHAIN_FILE}")
else
    if [[ $CONF_COMPILER == gcc-* ]]; then
        gccversion=$(echo $CONF_COMPILER | sed -e 's/.*-//')
        CMAKE_FLAGS+=("-DCMAKE_CXX_COMPILER=g++-$gccversion")
        CMAKE_FLAGS+=("-DCMAKE_C_COMPILER=gcc-$gccversion")
    elif [[ $CONF_COMPILER = 'gcc' ]]; then
        CMAKE_FLAGS+=("-DCMAKE_CXX_COMPILER=g++")
        CMAKE_FLAGS+=("-DCMAKE_C_COMPILER=gcc")
    elif [[ $CONF_COMPILER = 'clang' ]]; then
        CMAKE_FLAGS+=("-DCMAKE_CXX_COMPILER=clang++")
        CMAKE_FLAGS+=("-DCMAKE_C_COMPILER=clang")
    fi
fi

if [[ ${CONF_UI} ]]; then
    CMAKE_FLAGS+=("-DWITH_UI=${CONF_UI}")
fi

build "${OUT_DIR}" "${REL_DIR}" CMAKE_FLAGS[@]

EXTRA=
CONFIG=release
if [ "$CONF_CONFIGURATION" == "Debug" ]; then
    EXTRA="-Debug"
    CONFIG="debug"
fi

if [[ -z "$WORKRAVE_RELEASE" ]]; then
    echo "No tag build."
    baseFilenamePostfix=${WORKRAVE_LONG_GIT_VERSION}-${WORKRAVE_BUILD_DATE}${EXTRA}
else
    echo "Tag build : $WORKRAVE_RELEASE"
    baseFilenamePostfix=${WORKRAVE_VERSION}${EXTRA}
fi
baseFilename=workrave-${baseFilenamePostfix}
mkdir -p ${DEPLOY_DIR}

if [ -n "$CONF_SBOM" ]; then
    echo "Generating SBOM"
    set +x
    source ${SCRIPTS_DIR}/local/sbom.sh
    sbom
    set -x
fi

# Source tarball
if [ -n "${CONF_SOURCE_TARBALL}" ]; then
    git -C ${SOURCES_DIR} archive --prefix=${baseFilenamePostfix}/ HEAD | xz >${DEPLOY_DIR}/${baseFilename}.tar.xz
    ${SCRIPTS_DIR}/ci/artifact.sh -f ${baseFilename}.tar.xz -k source -c none -p all
fi

# AppImage
if [[ $DOCKER_IMAGE =~ "ubuntu" ]]; then
    if [ -n "${CONF_APPIMAGE}" ]; then
        if [ ! -d ${SOURCES_DIR}/_ext ]; then
            mkdir -p ${SOURCES_DIR}/_ext
        fi

        PLATFORM=$(uname -m)
        if [ ! -d ${SOURCES_DIR}/_ext/appimage-${PLATFORM} ]; then
            mkdir -p ${SOURCES_DIR}/_ext/appimage-${PLATFORM}
            cd ${SOURCES_DIR}/_ext/appimage-${PLATFORM}
            curl -L -O https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-${PLATFORM}.AppImage
            # https://github.com/AppImage/AppImageKit/issues/965#issuecomment-1333557171
            dd if=/dev/zero bs=1 count=3 seek=8 conv=notrunc of=linuxdeploy-${PLATFORM}.AppImage
            chmod +x linuxdeploy-${PLATFORM}.AppImage
            curl -L -O https://raw.githubusercontent.com/linuxdeploy/linuxdeploy-plugin-gtk/master/linuxdeploy-plugin-gtk.sh
            chmod +x linuxdeploy-plugin-gtk.sh
        fi

        # The GTK plugin writes an unconditional X11 override into AppRun.
        # Leave backend selection to Workrave's Force X11 preference (#791).
        sed -i '/^export GDK_BACKEND=x11\>/d' "${SOURCES_DIR}/_ext/appimage-${PLATFORM}/linuxdeploy-plugin-gtk.sh"

        EXTRA=
        CONFIG=release
        if [ "$CONF_CONFIGURATION" == "Debug" ]; then
            EXTRA="-Debug"
            CONFIG="debug"
        fi

        if [[ -z "$WORKRAVE_RELEASE" ]]; then
            echo "No tag build."
            version=${WORKRAVE_LONG_GIT_VERSION}-${WORKRAVE_BUILD_DATE}${EXTRA}
        else
            echo "Tag build : $WORKRAVE_RELEASE"
            version=${WORKRAVE_VERSION}${EXTRA}
        fi

        # The Ubuntu builders have GStreamer headers but may lack its runtime plugins.
        gst_packages=(gstreamer1.0-tools gstreamer1.0-plugins-base gstreamer1.0-plugins-good gstreamer1.0-alsa)
        if ! dpkg-query -s "${gst_packages[@]}" >/dev/null 2>&1; then
            apt-get update
            DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "${gst_packages[@]}"
        fi

        # GstSoundPlayer uses playbin with autoaudiosink. These modules are loaded
        # dynamically, so linuxdeploy cannot discover them from the executable.
        appdir="${OUTPUT_DIR}/AppData"
        plugins="$appdir/usr/lib/gstreamer-1.0"
        mkdir -p "$plugins" "$appdir/apprun-hooks"
        gst_plugins=$(pkg-config --variable=pluginsdir gstreamer-1.0)
        cp "$gst_plugins"/libgst{coreelements,playback,typefindfunctions,wavparse}.so \
            "$gst_plugins"/libgst{audioconvert,audioresample,volume,autodetect,pulseaudio,alsa}.so "$plugins/"
        scanner=$(dpkg-query -L libgstreamer1.0-0 | grep '/gst-plugin-scanner$')
        cp "${SCRIPTS_DIR}/ci/workrave-gstreamer.sh" "$appdir/apprun-hooks/"

        export LD_LIBRARY_PATH="$appdir/usr/lib:$appdir/usr/lib/${PLATFORM}-linux-gnu"

        cd "${OUTPUT_DIR}"
        VERSION="$version" "${SOURCES_DIR}/_ext/appimage-${PLATFORM}/linuxdeploy-${PLATFORM}.AppImage" \
            --appdir "$appdir" \
            --executable "$scanner" \
            --deploy-deps-only "$plugins" \
            --plugin gtk \
            --output appimage \
            --icon-file "$appdir/usr/share/icons/hicolor/scalable/apps/workrave.svg" \
            --desktop-file "$appdir/usr/share/applications/org.workrave.Workrave.desktop"

        if grep -Eq '^[[:space:]]*(export[[:space:]]+)?GDK_BACKEND=' "$appdir/AppRun" "$appdir"/apprun-hooks/*.sh; then
            echo "AppImage launcher overrides GDK_BACKEND" >&2
            exit 1
        fi

        # Exercise the staged plugins without needing a sound server on the builder.
        (
            grep -q 'workrave-gstreamer.sh' "$appdir/AppRun"
            export APPDIR="$appdir" XDG_CACHE_HOME="${BUILD_DIR}/gst-test"
            # shellcheck source=tools/ci/workrave-gstreamer.sh
            source "$appdir/apprun-hooks/workrave-gstreamer.sh"
            test -x "$GST_PLUGIN_SCANNER_1_0"
            for sink in autoaudiosink pulsesink alsasink; do
                gst-inspect-1.0 "$sink" >/dev/null
            done
            gst-launch-1.0 -q playbin uri="file://$appdir/usr/share/sounds/workrave/subtle/break-prelude.wav" audio-sink=fakesink
        )

        cp ${OUTPUT_DIR}/Workrave*.AppImage ${DEPLOY_DIR}/
        ${SCRIPTS_DIR}/ci/artifact.sh -f Workrave*.AppImage -k appimage -c ${CONFIG} -p linux
    fi
fi

# Sign Windows binaries
if [[ $WORKRAVE_ENV == "local-windows-msys2" && -n "$SIGNTOOLSH" ]]; then

    files_to_sign=$(find ${OUTPUT_DIR} -name "*[Ww]orkrave*.exe")

    echo "Signing files : $files_to_sign"

    export MSYS2_ARG_CONV_EXCL="/n;/t;/fd;/v"
    ## powershell -c "(New-Object Media.SoundPlayer C:/Windows/Media/Alarm05.wav).PlaySync();" &
    "$SIGNTOOLSH" $files_to_sign
    unset MSYS2_ARG_CONV_EXCL
fi

if [[ $MSYSTEM == "CLANG64" ]]; then
    echo Deploying
    baseWindowsFilename=workrave-windows-${baseFilenamePostfix}

    # Portable

    PORTABLE_DIR=${BUILD_DIR}/portable
    portableFilename=${baseWindowsFilename}-portable.zip

    mkdir -p "${PORTABLE_DIR}/Workrave"
    for d in ${OUTPUT_DIR}/bin ${OUTPUT_DIR}/bin32 ${OUTPUT_DIR}/lib ${OUTPUT_DIR}/etc/ ${OUTPUT_DIR}/share; do
        if [ -d "$d" ]; then
            # Theme archives contain symlinked assets. Ship their contents so
            # portable Windows packages do not require symbolic links.
            cp -aL "$d" "${PORTABLE_DIR}/Workrave"
        fi
    done
    cp -a ${OUTPUT_DIR}/*.txt ${PORTABLE_DIR}/Workrave
    cp -a ${SOURCES_DIR}/ui/app/toolkits/gtkmm/dist/windows/Workrave.lnk ${PORTABLE_DIR}/Workrave
    cp -a ${SOURCES_DIR}/ui/app/toolkits/gtkmm/dist/windows/workrave.ini ${PORTABLE_DIR}/Workrave/etc

    cd ${PORTABLE_DIR}
    zip -9 -r ${DEPLOY_DIR}/${portableFilename} .

    cd ${BUILD_DIR}
    ${SCRIPTS_DIR}/ci/artifact.sh -f ${portableFilename} -k portable -c ${CONFIG} -p windows

    # Installer

    ninja ${MAKE_FLAGS[@]} installer

    if [[ -e ${OUTPUT_DIR}/workrave-installer.exe ]]; then

        # if [[ $WORKRAVE_ENV != "local-windows-msys2" ]]; then
        #
        #     deployFilename=baseFilename=workrave-deploy-${baseFilenamePostfix}.tar.zst
        #
        #     issdir=${BUILD_DIR}/${config}/ui/app/toolkits/gtkmm/dist/windows/
        #     prefix="$(grep ^LicenseFile ${issdir}/setup.iss | sed -e 's/LicenseFile=\(.*\)/\1/' | rev | cut -d\\ -f2- | rev)\\"
        #     for iss in ${issdir}/*.iss; do
        #         cat $iss | sed -e "s|${prefix//\\/\\\\}||" >${OUTPUT_DIR}/$(basename $iss)
        #     done
        #
        #     tar cavf ${DEPLOY_DIR}/${deployFilename} -C $(dirname ${OUTPUT_DIR}) --exclude "**/workrave-installer.exe" ${OUTPUT_DIR}
        #     ${SCRIPTS_DIR}/ci/artifact.sh -f ${deployFilename} -k deploy -c $CONFIG -p windows
        # fi

        filename=${baseWindowsFilename}.exe
        symbolsFilename=${baseWindowsFilename}.sym

        cp ${OUTPUT_DIR}/workrave-installer.exe ${DEPLOY_DIR}/${filename}
        if [[ -e ${OUTPUT_DIR}/workrave.sym ]]; then
            cp ${OUTPUT_DIR}/workrave.sym ${DEPLOY_DIR}/${symbolsFilename}
        fi

        ${SCRIPTS_DIR}/ci/artifact.sh -f ${filename} -k installer -c $CONFIG -p windows

        if [[ -e ${symbolsFilename} ]]; then
            ${SCRIPTS_DIR}/ci/artifact.sh -f ${symbolsFilename} -k symbols -c $CONFIG -p windows
        fi
    fi
fi
