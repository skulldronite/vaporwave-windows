#!/bin/bash
# Builds the custom-renderer app and prints compact errors.
cd "$(dirname "$0")"
MSB="/c/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/MSBuild.exe"
"$MSB" VaporwaveCR.vcxproj -p:Configuration=Release -p:Platform=x64 -m -v:minimal "$@" 2>&1 | grep -E "error|warning C4|->" | sed -e 's/ \[C:.*//' | cut -c1-300 | awk '!seen[$0]++' | head -50
