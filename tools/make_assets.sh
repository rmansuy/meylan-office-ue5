#!/bin/bash
# Makes the textures, the sounds, the materials and the level of the game in Content.
# Usage: tools/make_assets.sh [import] [furniture] [trees] [vehicles] [weapon] [pickups] [people] [animations] [materials] [level]    everything without argument
set -euo pipefail
project="$(cd "$(dirname "$0")/.." && pwd)"
engine="${UNREAL_ENGINE:-/Users/Shared/Epic Games/UE_5.9}"
log="$(mktemp)"
"$engine/Engine/Build/BatchFiles/Mac/Build.sh" MeylanOfficeEditor Mac Development -project="$project/MeylanOffice.uproject" -waitmutex | grep -E "error|Result:"
"$engine/Engine/Binaries/Mac/UnrealEditor-Cmd" "$project/MeylanOffice.uproject" -unattended -nosplash -nosound -EnablePlugins=IKRig,MoverExamples \
	-ExecutePythonScript="$project/tools/make_assets.py $*" -stdout -FullStdOutLogOutput > "$log" 2>&1 || true
grep -E "MADE |LogPython: Error|LogMaterial: (Error|Warning)|Failed to compile|LogMeylan" "$log" | cut -c1-400 || true
echo "Full log: $log"
for step in "${@:-level}"; do  # the level is the last one
	if ! grep -q "MADE $step" "$log"; then echo "The step \"$step\" failed." >&2; exit 1; fi
done
