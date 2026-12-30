#!/bin/bash
# Compiles what changed, then starts the game in a window. Quit with Cmd+Q.
set -euo pipefail
project="$(cd "$(dirname "$0")/.." && pwd)"
engine="${UNREAL_ENGINE:-/Users/Shared/Epic Games/UE_5.9}"
"$engine/Engine/Build/BatchFiles/Mac/Build.sh" MeylanOfficeEditor Mac Development -project="$project/MeylanOffice.uproject" -waitmutex | grep -E "error|Result:"
# High quality everywhere, and the best one for the light: lower, the ceilings are grainy.
# The light and the shadows of the leaves have their own settings: faster, or finer, than these levels.
exec "$engine/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project/MeylanOffice.uproject" \
	-game -windowed -ResX=1600 -ResY=900 -nosplash -ExecCmds="Scalability 2, sg.GlobalIlluminationQuality 3, r.Lumen.ScreenProbeGather.DownsampleFactor 32, r.Lumen.TraceMeshSDFs.Allow 0, r.Shadow.Virtual.MaxPhysicalPages 4096, r.Shadow.Virtual.DynamicRes.MaxResolutionLodBias 0, r.Shadow.Virtual.ResolutionLodBiasDirectional -1.5, DisableAllScreenMessages" "$@"
