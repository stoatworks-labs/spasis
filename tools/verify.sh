#!/usr/bin/env bash
#
# Everything that can be checked locally, including the parts the release job
# does -- a check that only ever runs in CI, after a tag, is a check that will
# catch you after the tag.
set -euo pipefail

cd "$( dirname "$0" )/.."
BUILD="${BUILD_DIR:-build}"

# resolume-ofx-bridge, for ffgltest. It sits beside this repo's checkout -- and
# from a git worktree `..` is the worktrees folder, not Projects/resolume, so
# the main checkout is found through git's common dir as well. SPASIS_BRIDGE
# overrides both.
BRIDGE="${SPASIS_BRIDGE:-}"
if [[ -z "$BRIDGE" ]]; then
	for candidate in "../resolume-ofx-bridge" \
		"$( dirname "$( git rev-parse --path-format=absolute --git-common-dir 2>/dev/null )" )/../resolume-ofx-bridge"; do
		if [[ -d "$candidate/build" ]]; then
			BRIDGE="$candidate"
			break
		fi
	done
fi
BRIDGE="${BRIDGE:-../resolume-ofx-bridge}"

echo
echo "== shaders =="
# The static half, glslc, which needs no GPU. The driver half is part of sptest
# below. Both run here; CI can only run this one.
tools/check-shaders.sh

echo "== configure and build =="
cmake -B "$BUILD" -DCMAKE_BUILD_TYPE=Release > /dev/null
# Deliberately NOT piped into head/grep: a reader that exits early SIGPIPEs the
# build and leaves a stale bundle reporting success.
cmake --build "$BUILD" -j"$( getconf _NPROCESSORS_ONLN )"

echo
echo "== invariants =="
"./$BUILD/sptest"

if [[ "$( uname -s )" == "Darwin" ]]; then
	echo
	echo "== repeat: the same instant drawn three times is still one frame =="
	# Resolume renders each instant for its preview, its output and a thumbnail
	# with SetTime unchanged, and before 0.1.3 every one of those draws decayed
	# the persistence, deposited the trace again and stepped the meters. The
	# invariants above compare in memory; this goes through --frame and the PNG
	# on disk, with settings they do not use, and compares to the byte.
	repeat_dir="$( mktemp -d )"
	repeat_ok=1
	for settings in "--fps 50 --set Shape=1 --set Style=1" \
		"--set Gain=0.9 --set Thickness=0.8 --set Persistence=0.7" \
		"--set Style=2 --set Shape=2 --set Background=0.5"; do
		# shellcheck disable=SC2086 -- the settings are meant to split
		"./$BUILD/sptest" --frame "$repeat_dir/once.png" $settings >/dev/null || repeat_ok=0
		# shellcheck disable=SC2086
		"./$BUILD/sptest" --frame "$repeat_dir/thrice.png" $settings --repeat 3 >/dev/null || repeat_ok=0
		if cmp -s "$repeat_dir/once.png" "$repeat_dir/thrice.png"; then
			printf '   same picture: %s\n' "$settings"
		else
			printf '   *** drawing each frame three times changed the picture: %s\n' "$settings"
			repeat_ok=0
		fi
	done
	rm -rf "$repeat_dir"
	(( repeat_ok )) || exit 1
fi

echo
echo "== contact sheet =="
mkdir -p docs/sheet
"./$BUILD/sptest" --sheet docs/sheet 2

echo
echo "== movie mode =="
# The video pipeline's only entry point, smoke-tested by byte count rather than
# by eye. A --movie that silently emits nothing still lets ffmpeg "succeed" with
# a zero-length clip, and the first sign would be a black shot in a cut video.
if [[ "$( uname -s )" == "Darwin" ]]; then
	movie_bytes="$( "./$BUILD/sptest" --movie field-circle-scope 0.2 2 320 180 0.5 \
		2>/dev/null | wc -c | tr -d ' ' )"
	expect=$(( 12 * 320 * 180 * 4 ))
	if [[ "$movie_bytes" == "$expect" ]]; then
		printf '   12 frames, %s bytes, exact\n' "$movie_bytes"
	else
		printf '   expected %s bytes, got %s\n' "$expect" "$movie_bytes"
		exit 1
	fi
	# An unknown shot must FAIL rather than emit a default, or a typo in a shot
	# name in render.py becomes a video of the wrong display.
	if "./$BUILD/sptest" --movie not-a-shot 0.1 >/dev/null 2>&1; then
		echo "   an unknown shot was accepted"
		exit 1
	fi
	printf '   an unknown shot is refused\n'
fi

if [[ "$( uname -s )" == "Darwin" ]]; then
	echo
	echo "== universal binaries =="
	for bundle in "$BUILD"/*.bundle; do
		name="$( basename "$bundle" .bundle )"
		archs="$( lipo -archs "$bundle/Contents/MacOS/$name" )"
		printf '%-18s %s\n' "$name" "$archs"
		# lipo, never the build log: CMAKE_OSX_ARCHITECTURES set after the first
		# target exists is silently ignored and the log says nothing.
		[[ "$archs" == *arm64* && "$archs" == *x86_64* ]] \
			|| { echo "  NOT universal"; exit 1; }
	done

	echo
	echo "== CFBundleExecutable matches the binary on disk =="
	for bundle in "$BUILD"/*.bundle; do
		name="$( basename "$bundle" .bundle )"
		declared="$( /usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' \
			"$bundle/Contents/Info.plist" )"
		[[ -f "$bundle/Contents/MacOS/$declared" ]] \
			|| { echo "  $name declares $declared, which is not there"; exit 1; }
		printf '%-18s %s\n' "$name" "$declared"
	done

	SWEEP="$BRIDGE/build/ffgltest"
	echo
	echo "== instantiate sweep =="
	if [[ -x "$SWEEP" ]]; then
		for bundle in "$BUILD"/*.bundle; do
			printf '%-18s ' "$( basename "$bundle" .bundle )"
			"$SWEEP" "$bundle" 2>&1 | tail -1
		done
	else
		# Said out loud: this used to skip without a word, which is how it went
		# unrun from every worktree.
		echo "   skipped: ffgltest not built ($SWEEP) -- plugMain is UNVERIFIED"
	fi
fi

# ---------------------------------------------------------------------------
# Resolume's own preset menu.
#
# presets/arena.json is written by hand (spasis has no Preset control), and the XML CMake compiles in is built from presets/arena.json by
# stoatworks-backend/resolume-presets. It must be current. The kit lives outside
# this repo, so a machine without the backend checkout skips that half.
# ---------------------------------------------------------------------------
echo
echo "== Arena presets =="
KIT="${ARENA_PRESETS_KIT:-$HOME/Projects/infrastructure/stoatworks-backend/resolume-presets/arena_presets.py}"
if [[ ! -f "$KIT" ]]; then
	echo "   skipped: no kit at $KIT -- presets/arena/**.xml is UNCHECKED"
elif python3 "$KIT" build . --check >/dev/null 2>&1; then
	echo "   presets/arena/**.xml agrees with presets/arena.json"
else
	echo "   presets/arena/**.xml is stale: run $KIT build ."
	exit 1
fi

echo
echo "all good"
