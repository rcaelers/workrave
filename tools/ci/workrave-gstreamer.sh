#!/usr/bin/env bash
# Sourced by linuxdeploy's AppRun, including when run from an extracted image.
export APPDIR="${APPDIR:-$(dirname "$(realpath "$0")")}"
export GST_PLUGIN_SYSTEM_PATH_1_0="$APPDIR/usr/lib/gstreamer-1.0"
export GST_PLUGIN_SCANNER_1_0="$APPDIR/usr/bin/gst-plugin-scanner"
export GST_REGISTRY_1_0="${XDG_CACHE_HOME:-$HOME/.cache}/workrave/gstreamer-1.0.bin"
