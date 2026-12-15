#!/usr/bin/env bash
# Installs drONE, drONE FX, drONE Lite and drONE FX Lite (VST3 + CLAP)
# for the current user (~/.vst3, ~/.clap) or system-wide with --system (/usr/lib/vst3, /usr/lib/clap).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
VST3="$HOME/.vst3"; CLAP="$HOME/.clap"
if [ "${1:-}" = "--system" ]; then VST3="/usr/lib/vst3"; CLAP="/usr/lib/clap"; fi
mkdir -p "$VST3" "$CLAP"
cp -R "$HERE/VST3/drONE.vst3" "$HERE/VST3/drONE FX.vst3" "$HERE/VST3/drONE Lite.vst3" "$HERE/VST3/drONE FX Lite.vst3" "$VST3/"
if [ -d "$HERE/CLAP" ]; then cp "$HERE"/CLAP/*.clap "$CLAP/"; fi
echo "Installed VST3 to $VST3 and CLAP to $CLAP"
