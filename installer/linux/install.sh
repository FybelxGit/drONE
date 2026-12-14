#!/usr/bin/env bash
# Installs drONE + drONE FX for the current user (~/.vst3) or system-wide with --system.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
DEST="$HOME/.vst3"; [ "${1:-}" = "--system" ] && DEST="/usr/lib/vst3"
mkdir -p "$DEST"
cp -R "$HERE/VST3/drONE.vst3" "$HERE/VST3/drONE FX.vst3" "$HERE/VST3/drONE Lite.vst3" "$HERE/VST3/drONE FX Lite.vst3" "$DEST/"
echo "Installed to $DEST"
