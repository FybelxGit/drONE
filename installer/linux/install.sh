#!/usr/bin/env bash
# Installs drONE in all three looks (Analog, Ink, Mythic), each as drONE, drONE FX, drONE Lite and drONE FX Lite (VST3 + CLAP)
# for the current user (~/.vst3, ~/.clap) or system-wide with --system (/usr/lib/vst3, /usr/lib/clap).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
VST3="$HOME/.vst3"; CLAP="$HOME/.clap"
if [ "${1:-}" = "--system" ]; then VST3="/usr/lib/vst3"; CLAP="/usr/lib/clap"; fi
mkdir -p "$VST3" "$CLAP"
# version 1.1 and older were called "drONE", "drONE FX", ... (now "drONE Analog ...", same plug-in IDs)
for n in "drONE" "drONE FX" "drONE Lite" "drONE FX Lite"; do rm -rf "$VST3/$n.vst3" "$CLAP/$n.clap"; done
cp -R "$HERE"/VST3/*.vst3 "$VST3/"
if [ -d "$HERE/CLAP" ]; then cp "$HERE"/CLAP/*.clap "$CLAP/"; fi
echo "Installed VST3 to $VST3 and CLAP to $CLAP"
