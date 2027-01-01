#!/bin/bash
# Makes a version of the game for Linux, in Saved/Share/MeylanOffice-Linux.tar.gz.
# To start on Linux, with Unreal Engine 5.9 (see README.md).
# Usage: UNREAL_ENGINE=~/UnrealEngine tools/package_linux.sh [Shipping|Development]
set -euo pipefail
project="$(cd "$(dirname "$0")/.." && pwd)"
engine="${UNREAL_ENGINE:-$HOME/UnrealEngine}"
share="$project/Saved/Share"

if [ "$(uname -s)" != Linux ]; then
	echo "This script works on Linux only: on a Mac, use tools/package.sh." >&2
	exit 1
fi
if [ ! -f "$engine/Engine/Build/BatchFiles/RunUAT.sh" ]; then
	echo "Unreal Engine 5.9 is not in \"$engine\". Give its folder:" >&2
	echo "  UNREAL_ENGINE=/path/to/UnrealEngine tools/package_linux.sh" >&2
	exit 1
fi

bash "$engine/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$project/MeylanOffice.uproject" -platform=Linux \
	-clientconfig="${1:-Shipping}" -build -cook -stage -pak -archive -archivedirectory="$share" -nodebuginfo -unattended -utf8output

mkdir -p "$share/Linux/Licences"
for from in furniture trees cars arsenal pickups people sounds music; do cp "$project/Import/$from/LICENSE.txt" "$share/Linux/Licences/$from.txt"; done
chmod +x "$share/Linux/MeylanOffice.sh"
# A tar, not a zip: it keeps what may be started.
tar -C "$share" -czf "$share/MeylanOffice-Linux.tar.gz" --transform 's,^Linux,MeylanOffice,' Linux
echo
echo "Done: $share/MeylanOffice-Linux.tar.gz"
