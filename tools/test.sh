#!/bin/bash
# Runs the tests. Usage: tools/test.sh [rules] [unreal] [window]    all without argument
#   rules    the rules of the game, alone: a few seconds
#   unreal   what shows them with Unreal, without a window: about a minute
#   window   the real game for 20 seconds: the keys and the mouse must come back when it loses them. Touch nothing meanwhile
set -euo pipefail
cd "$(dirname "$0")/.."
project="$PWD"
engine="${UNREAL_ENGINE:-/Users/Shared/Epic Games/UE_5.9}"
what="${*:-rules unreal window}"

if [[ " $what " == *" rules "* ]]; then
	mkdir -p Intermediate/Tests
	rules=Source/MeylanOffice/Rules
	clang++ -std=c++20 -Wall -Wextra -g -O1 -fsanitize=address,undefined -I"$rules" \
		Tests/*.cpp "$rules"/*/*.cpp -o Intermediate/Tests/rules
	Intermediate/Tests/rules
fi

if [[ " $what " == *" unreal "* ]]; then
	"$engine/Engine/Build/BatchFiles/Mac/Build.sh" MeylanOfficeEditor Mac Development \
		-project="$project/MeylanOffice.uproject" -waitmutex | grep -E "error|Result:"
	log="$(mktemp)"
	"$engine/Engine/Binaries/Mac/UnrealEditor-Cmd" "$project/MeylanOffice.uproject" -unattended -nosplash -nosound -nullrhi \
		-ExecCmds="Automation RunTests Meylan; Quit" -stdout -FullStdOutLogOutput > "$log" 2>&1 || true
	grep -E "Test Completed|LogAutomationController: Error" "$log" | sed -E 's/^\[[^]]*\]\[[^]]*\]//' | cut -c1-260 || true
	passed=$(grep -c "Test Completed. Result={Success}" "$log" || true)
	expected=$(grep -h "^IMPLEMENT_SIMPLE_AUTOMATION_TEST" Source/MeylanOffice/Tests/*.cpp | wc -l | tr -d ' ')
	echo "Unreal: $passed of $expected tests passed (log: $log)"
	[ "$passed" = "$expected" ]
fi

if [[ " $what " == *" window "* ]]; then
	log="$(mktemp)"
	"$engine/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project/MeylanOffice.uproject" -game -windowed \
		-ResX=960 -ResY=540 -nosplash -nosound -stdout -FullStdOutLogOutput -MeylanMouseCheck > "$log" 2>&1 || true
	grep -o "Mouse check: .*" "$log" || echo "Mouse check: nothing was written (log: $log)"
	grep -q "Mouse check: all good" "$log"
fi
