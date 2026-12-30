#!/bin/bash -ex

set -exo pipefail

if [[ ! $DOCKER_IMAGE =~ "windows" ]]; then
    git config --global --add safe.directory "${SOURCES_DIR:-/workspace/source}"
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
            cmake "${SOURCES_DIR}" -G Ninja -DCMAKE_INSTALL_PREFIX=/usr -DAPPIMAGE_APPDIR="${OUTPUT_DIR}/AppData" "${cmake_args[@]}"
        else
            cmake ${SOURCES_DIR} -G Ninja -DCMAKE_INSTALL_PREFIX=${OUTPUT_DIR}/${config} "${cmake_args[@]}"
        fi
    fi

    ninja -j "${WORKRAVE_BUILD_JOBS:-8}" "${MAKE_FLAGS[@]}"

    if [ -n "${CONF_APPIMAGE}" ]; then
        # Use the compiler toolchain's strip, including when cross compiling.
        DESTDIR=${OUTPUT_DIR}/AppData ninja "${MAKE_FLAGS[@]}" install/strip
    else
        ninja "${MAKE_FLAGS[@]}" install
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

parse_arguments "$@"

# Keep target selection separate from the architecture executing this script.
# The cross image sets both values; native builds default to the running CPU.
if [ -n "${CONF_APPIMAGE}" ]; then
    APPIMAGE_ARCH=${CONF_TARGET_ARCH:-$(uname -m)}
    case "$APPIMAGE_ARCH" in
        amd64|x86_64) APPIMAGE_ARCH=x86_64 ;;
        arm64|aarch64) APPIMAGE_ARCH=aarch64 ;;
        *) echo "Unsupported AppImage architecture: $APPIMAGE_ARCH" >&2; exit 1 ;;
    esac
    BUILD_DIR=${BUILD_DIR}/appimage-${APPIMAGE_ARCH}
    OUTPUT_DIR=${OUTPUT_DIR}/appimage-${APPIMAGE_ARCH}
    CMAKE_FLAGS+=("-DAPPIMAGE_TARGET_ARCH=${APPIMAGE_ARCH}")
fi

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

if [ -n "${CONF_TOOLCHAIN_FILE}" ]; then
    CMAKE_FLAGS+=("-DCMAKE_TOOLCHAIN_FILE=${CONF_TOOLCHAIN_FILE}")
elif [[ $DOCKER_IMAGE =~ "windows" || $WORKRAVE_ENV =~ "-msys2" ]]; then
    OUT_DIR=""

    MSYSTEM="CLANG64"
    TOOLCHAIN_FILE=${SOURCES_DIR}/cmake/toolchains/msys2.cmake
    echo Building on MSYS2

    if [[ -n "$DOSIGN" ]]; then
        # Signing is done by `ship sign`; SHIP is set by build_ship in ci/ship.sh.
        if [[ ! -x "${SHIP:-}" ]]; then
            echo "DOSIGN is set but SHIP does not point to the ship binary" 1>&2
            exit 1
        fi
        CMAKE_FLAGS+=("-DWITH_SIGN=ON")
        CMAKE_FLAGS+=("-DWITH_SIGN_TOOL=${SHIP}")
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
if [ -n "${CONF_APPIMAGE}" ]; then
    # Install the runtime plugins for the payload architecture, also on cross builders.
    if grep -q '^#define HAVE_GSTREAMER' config.h; then
        case "$APPIMAGE_ARCH" in
            x86_64) gst_arch=amd64 ;;
            aarch64) gst_arch=arm64 ;;
        esac
        gst_packages=("gstreamer1.0-plugins-base:$gst_arch" "gstreamer1.0-plugins-good:$gst_arch" "gstreamer1.0-alsa:$gst_arch")
        if [[ "$gst_arch" == "$(dpkg --print-architecture)" ]]; then
            gst_packages+=(gstreamer1.0-tools)
        fi
        if ! dpkg-query -s "${gst_packages[@]}" >/dev/null 2>&1; then
            apt-get update
            DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "${gst_packages[@]}"
        fi
    fi
    ninja "${MAKE_FLAGS[@]}" appimage

    if grep -Eq '^[[:space:]]*(export[[:space:]]+)?GDK_BACKEND=' "${OUTPUT_DIR}/AppData/AppRun" "${OUTPUT_DIR}"/AppData/apprun-hooks/*.sh; then
        echo "AppImage launcher overrides GDK_BACKEND" >&2
        exit 1
    fi

    if grep -q '^#define HAVE_GSTREAMER' config.h; then
        (
            export APPDIR="${OUTPUT_DIR}/AppData" XDG_CACHE_HOME="${BUILD_DIR}/gst-test"
            grep -q 'workrave-gstreamer.sh' "$APPDIR/AppRun"
            # shellcheck source=tools/ci/workrave-gstreamer.sh
            source "$APPDIR/apprun-hooks/workrave-gstreamer.sh"
            test -x "$GST_PLUGIN_SCANNER_1_0"
            # Cross builds cannot run the target scanner or plugins on the host.
            if [[ "$gst_arch" == "$(dpkg --print-architecture)" ]]; then
                export LD_LIBRARY_PATH="$APPDIR/usr/lib:$APPDIR/usr/lib/${APPIMAGE_ARCH}-linux-gnu"
                for sink in autoaudiosink pulsesink alsasink; do
                    gst-inspect-1.0 "$sink" >/dev/null
                done
                gst-launch-1.0 -q playbin uri="file://$APPDIR/usr/share/sounds/workrave/subtle/break-prelude.wav" audio-sink=fakesink
            fi
        )
    fi

    appImageFile=${BUILD_DIR}/${OUT_DIR}/Workrave-${APPIMAGE_ARCH}.AppImage
    if [ ! -f "$appImageFile" ]; then
        echo "AppImage target did not produce $appImageFile" >&2
        exit 1
    fi
    filename=workrave-linux-${APPIMAGE_ARCH}-${baseFilenamePostfix}.AppImage
    cp "$appImageFile" "${DEPLOY_DIR}/${filename}"
    "${SCRIPTS_DIR}/ci/artifact.sh" -f "$filename" -k appimage -c "${CONFIG}" -p linux
fi

if [[ $MSYSTEM == "CLANG64" ]]; then
    echo Deploying
    baseWindowsFilename=workrave-windows-${baseFilenamePostfix}
    if [[ "$CONF_UI" == "Qt" ]]; then
        baseWindowsFilename=workrave-next-windows-${baseFilenamePostfix}
    fi

    # The gtkmm and Qt toolkits' dist/windows/CMakeLists.txt name their
    # installer/portable targets differently (workrave-installer.exe vs
    # workrave-next-installer.exe, etc.) so the same build can carry both
    # side by side; pick the names matching whichever toolkit this build
    # was configured with (CONF_UI, defaults to Gtk+3 like WITH_UI itself).
    if [[ "$CONF_UI" == "Qt" ]]; then
        installerBaseName=workrave-next-installer
        portableBaseName=workrave-next-portable
    else
        installerBaseName=workrave-installer
        portableBaseName=workrave-portable
    fi

    # Portable

    portableFilename=${baseWindowsFilename}-portable.zip

    ninja "${MAKE_FLAGS[@]}" portable

    if [[ -e ${OUTPUT_DIR}/${portableBaseName}.zip ]]; then
        cp ${OUTPUT_DIR}/${portableBaseName}.zip ${DEPLOY_DIR}/${portableFilename}
        ${SCRIPTS_DIR}/ci/artifact.sh -f ${portableFilename} -k portable -c ${CONFIG} -p windows
    fi

    # Installer

    ninja "${MAKE_FLAGS[@]}" installer

    if [[ -e ${OUTPUT_DIR}/${installerBaseName}.exe ]]; then

        filename=${baseWindowsFilename}.exe
        symbolsFilename=${baseWindowsFilename}.sym

        cp ${OUTPUT_DIR}/${installerBaseName}.exe ${DEPLOY_DIR}/${filename}
        if [[ -e ${OUTPUT_DIR}/workrave.sym ]]; then
            cp ${OUTPUT_DIR}/workrave.sym ${DEPLOY_DIR}/${symbolsFilename}
        fi

        ${SCRIPTS_DIR}/ci/artifact.sh -f ${filename} -k installer -c $CONFIG -p windows

        if [[ -e ${symbolsFilename} ]]; then
            ${SCRIPTS_DIR}/ci/artifact.sh -f ${symbolsFilename} -k symbols -c $CONFIG -p windows
        fi
    fi
fi
