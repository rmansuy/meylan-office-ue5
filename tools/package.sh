#!/bin/bash
# Makes a version of the game for Mac, to start without Unreal, in Saved/Share/Mac.
# Usage: tools/package.sh [Shipping|Development]
set -euo pipefail
project="$(cd "$(dirname "$0")/.." && pwd)"
engine="${UNREAL_ENGINE:-/Users/Shared/Epic Games/UE_5.9}"
rm -rf "$project/Saved/StagedBuilds/Mac"
"$engine/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$project/MeylanOffice.uproject" -platform=Mac \
	-clientconfig="${1:-Shipping}" -build -cook -stage -pak -nodebuginfo -unattended -utf8output
# Not with -archive: on a Mac, it takes the application without its data.
rm -rf "$project/Saved/Share/Mac"
mkdir -p "$project/Saved/Share/Mac/Licences"
# Its name is MeylanOffice-Mac-Shipping, or only MeylanOffice for Development.
cp -R "$project/Saved/StagedBuilds/Mac/"MeylanOffice*.app "$project/Saved/Share/Mac/MeylanOffice.app"
for from in furniture trees cars arsenal pickups people sounds music; do cp "$project/Import/$from/LICENSE.txt" "$project/Saved/Share/Mac/Licences/$from.txt"; done
