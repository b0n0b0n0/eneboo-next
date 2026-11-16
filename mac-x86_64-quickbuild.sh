#!/bin/bash
# Fast incremental build of Eneboo for Intel macOS (x86_64 / darwin-g++-x86_64).
#
# Regenerates the Makefiles from the .pro files (picks up any added/removed
# source files or .pro changes) and then compiles only what changed. This is
# what you want while iterating on the code.
#
# Requires the Qt/qmake bootstrap and settings.pro to already exist -- run
# ./mac-x86_64-fullbuild.sh once first on a fresh checkout.
#
# Usage:
#   ./mac-x86_64-quickbuild.sh            # serial build (safest)
#   ./mac-x86_64-quickbuild.sh -j4        # extra args are forwarded to make

set -euo pipefail
cd "$(dirname "$0")"
ROOT="$PWD"
QTDIR="$ROOT/src/qt"

if [ ! -x "$QTDIR/bin/qmake" ]; then
  echo "error: $QTDIR/bin/qmake not found." >&2
  echo "       Run ./mac-x86_64-fullbuild.sh first to bootstrap Qt/qmake." >&2
  exit 1
fi
if [ ! -f "$ROOT/settings.pro" ]; then
  echo "error: settings.pro not found." >&2
  echo "       Run ./mac-x86_64-fullbuild.sh first to generate project settings." >&2
  exit 1
fi

export QTDIR
export PATH="$QTDIR/bin:$PATH"

echo "==> Quick build: Eneboo (macOS x86_64 / darwin-g++-x86_64)"

echo "--> Regenerating Makefiles from .pro files"
qmake -o Makefile user.pro

echo "--> Compiling changed sources"
make "$@"

echo "==> Build finished."
echo "    Executable: $QTDIR/bin/eneboo ($(lipo -info "$QTDIR/bin/eneboo" 2>&1 | sed 's/.*: //'))"
echo
echo "To run it (on this Mac, via Rosetta):"
echo "  open -a XQuartz   # make sure X11 is running"
echo "  $QTDIR/bin/eneboo"
echo "  # XQuartz sets DISPLAY itself (a launchd socket path, not ':0')."
echo "  # If it's not set in your shell: launchctl getenv DISPLAY"
