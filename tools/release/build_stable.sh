#!/bin/bash
# build_stable.sh: the Mac and Windows packages of the checked-out commit, built, tested and packed on one Apple Silicon Mac.
#
#   tools/release/build_stable.sh [--platforms mac,windows] [--out DIR] [--skip-tests]
#
#   mac      openbfme-<version>-macos-arm64.zip: the game and the launcher (tools/release/package_macos.py, a fresh build)
#   windows  openbfme-<version>-windows-x64.zip: the game alone (build_windows.sh's pinned cross build, then package.sh)
# Before packaging, the unit tests run on the Mac build. Every zip is unpacked again and checked; the Mac game is also started (the headless
# boot test: the engine library loads and makes a game world). The Windows game cannot start here: the "Windows game package" workflow
# starts it on a real Windows machine for every push.
#
# No game files go into the zips. For a private Windows installer with your own game files: docs/WINDOWS_FROM_MAC.md.
# The tree must be committed and clean: the packagers refuse anything else, so a zip is always the build of a commit.
# Needs Xcode, CMake, Ninja, Python 3 and Godot 4.7.2 (GODOT, default /Applications/Godot.app). The export templates (TEMPLATES) and the
# Windows compiler are downloaded once into workspace/tools and build/windows, and checked against pinned SHA-256 values.
# JOBS: compile jobs (default: three quarters of the cores).
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
GODOT=${GODOT:-/Applications/Godot.app/Contents/MacOS/Godot}
TEMPLATES=${TEMPLATES:-$ROOT/workspace/tools/Godot_v4.7.2-stable_export_templates.tpz}
TEMPLATES_SHA256=f298490b8d44d934be425a5a65a51bf15f422428b229a06a6e11d9ffea248011
JOBS=${JOBS:-$(($(sysctl -n hw.ncpu) * 3 / 4))}
PLATFORMS=mac,windows
OUT=""
TESTS=1
fail() { echo "STABLE BUILD FAIL: $*" >&2; exit 1; }
while [ $# -gt 0 ]; do
  case "$1" in
    --platforms) PLATFORMS=${2:?--platforms needs a value}; shift 2 ;;
    --out) OUT=${2:?--out needs a value}; shift 2 ;;
    --skip-tests) TESTS=0; shift ;;
    -h|--help) sed -n '2,17p' "$0"; exit 0 ;;
    *) fail "unknown argument $1" ;;
  esac
done
case "$PLATFORMS" in mac|windows|mac,windows|windows,mac) ;; *) fail "--platforms is mac, windows or mac,windows" ;; esac
[ "$(uname -sm)" = "Darwin arm64" ] || fail "this script needs an Apple Silicon Mac"
for tool in cmake ninja git python3 curl xcrun; do command -v "$tool" >/dev/null || fail "$tool is not on PATH"; done
"$GODOT" --version 2>/dev/null | grep -q '^4\.7\.2\.stable' || fail "$GODOT is not Godot 4.7.2 stable"

cd "$ROOT"
git submodule update --init engine/thirdparty/godot-cpp
[ -z "$(git status --porcelain)" ] || fail "commit your changes first: a package is the build of a commit"
VERSION=$(git describe --tags --match 'v[0-9]*' --exclude '*-playtest.*' --always --abbrev=10)
OUT=${OUT:-$ROOT/workspace/stable/$VERSION}
[ ! -e "$OUT" ] || [ -z "$(ls -A "$OUT")" ] || fail "$OUT is not empty"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
WORK=$(mktemp -d "$OUT/.work.XXXXXX")
trap 'rm -rf "$WORK"' EXIT

if [ ! -f "$TEMPLATES" ]; then
  mkdir -p "$(dirname "$TEMPLATES")"
  curl -fL --retry 3 -o "$TEMPLATES.part" \
    https://github.com/godotengine/godot/releases/download/4.7.2-stable/Godot_v4.7.2-stable_export_templates.tpz
  mv "$TEMPLATES.part" "$TEMPLATES"
fi
echo "$TEMPLATES_SHA256  $TEMPLATES" | shasum -a 256 -c - >/dev/null || fail "$TEMPLATES is not the official 4.7.2 template archive"

if command -v ccache >/dev/null; then
  # package_macos.py gives its build a private HOME: name the cache folder, or it would start empty every time
  export CCACHE_DIR=${CCACHE_DIR:-$(ccache --get-config cache_dir)} CCACHE_NOHASHDIR=1 CCACHE_BASEDIR=$ROOT
  export CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache
fi
SOURCE_DATE_EPOCH=$(git log -1 --format=%ct)
export SOURCE_DATE_EPOCH

# The five MP3 decode cases need the reference fixtures, which LAME on Apple Silicon does not reproduce (docs/MACOS.md). Copy the
# "mp3-reference-fixtures" files of a "Pull request checks" run into workspace/audio_fixtures to run them; without valid files they are
# left out by name and reported. Every other case runs either way, and the workflows run the five on Linux and Windows.
export OPENBFME_AUDIO_FIXTURES=${OPENBFME_AUDIO_FIXTURES:-$ROOT/workspace/audio_fixtures}
MP3_ARGS=()
if ! python3 tools/audio/gen_mp3_fixtures.py --check-only --out "$OPENBFME_AUDIO_FIXTURES" >/dev/null 2>&1; then
  MP3_ARGS=("-tce=audio decode: MP3 *,audio decode: corrupted MP3 fixtures *")
fi

# the Mac library: the tests' build, and what the exporting Godot loads for the Windows package
TARGETS="openbfme"
[ $TESTS = 0 ] || TARGETS="openbfme openbfme_tests"
cmake -S engine -B engine/build-macos -G Ninja -DCMAKE_BUILD_TYPE=Release -DOPENBFME_BUILD_TESTS=ON -DOPENBFME_BUILD_GODOT=ON \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 -DOPENBFME_AUDIO_FIXTURES="$OPENBFME_AUDIO_FIXTURES" -DOPENBFME_LAME=OFF
cmake --build engine/build-macos -j "$JOBS" --target $TARGETS
if [ $TESTS = 1 ]; then
  # as pr.yml's macOS job: without the three files of network timing tests, which depend on how busy the machine is
  python3 tools/release/run_doctest_parallel.py --jobs 4 engine/build-macos/openbfme_tests -- \
    -sfe="*test_netlag2.cpp,*test_mpdrop3_farewell.cpp,*test_onlinemenu1.cpp" ${MP3_ARGS[@]+"${MP3_ARGS[@]}"} || fail "the unit tests"
  [ ${#MP3_ARGS[@]} = 0 ] || echo "STABLE BUILD: NOT RUN: the five MP3 decode cases (no reference fixtures in $OPENBFME_AUDIO_FIXTURES)"
fi

case ",$PLATFORMS," in *,mac,*)
  python3 tools/release/package_macos.py --version "$VERSION" --godot "$GODOT" --templates "$TEMPLATES" --out "$WORK/mac" --jobs "$JOBS"
  zip="$WORK/mac/openbfme-$VERSION-macos-arm64.zip"
  python3 tools/release/audit_package.py --release macos-arm64 "$zip" || fail "the Mac zip's audit"
  mkdir "$WORK/mac-unpacked"
  ditto -x -k "$zip" "$WORK/mac-unpacked"
  app=$(find "$WORK/mac-unpacked" -maxdepth 2 -name OpenBFME.app)
  codesign --verify --deep --strict "$app" || fail "the Mac app's signature"
  # its own HOME: the check must neither read nor change the player's settings
  mkdir "$WORK/boot-home"
  HOME="$WORK/boot-home" perl -e 'alarm 90; exec @ARGV' "$app/Contents/MacOS/OpenBFME" --headless -- --appimage-boot-test > "$WORK/boot.log" 2>&1 \
    || { tail -30 "$WORK/boot.log"; fail "the packaged Mac game did not start"; }
  grep -qFx 'APPIMAGE BOOT PASS' "$WORK/boot.log" || { tail -30 "$WORK/boot.log"; fail "the packaged Mac game did not pass its boot test"; }
  echo "STABLE BUILD: the packaged Mac game starts"
  mv "$zip" "$OUT/"
esac

case ",$PLATFORMS," in *,windows,*)
  JOBS=$JOBS tools/release/build_windows.sh --no-tests --no-export
  # package.sh rebuilds the zip a second time and compares the two byte for byte
  tools/release/package.sh --platforms windows --no-launcher --templates "$TEMPLATES" --godot "$GODOT" --out "$WORK/windows" \
    --windows-dll godot/bin/openbfme.windows.template_debug.x86_64.dll
  mv "$WORK/windows/openbfme-$VERSION-windows-x64.zip" "$OUT/"
esac

(cd "$OUT" && shasum -a 256 openbfme-*.zip > "SHA256SUMS-$VERSION.txt")
cat "$OUT/SHA256SUMS-$VERSION.txt"
echo "STABLE BUILD OK: $OUT"
