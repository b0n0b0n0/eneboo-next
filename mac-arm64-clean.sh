#!/bin/bash
# Removes build artifacts for the macOS arm64 / X11 (darwin-g++) target.
#
# By default this only removes compiled objects, moc output and generated
# Makefiles, so the next build is a normal incremental rebuild. The
# bootstrapped Qt/qmake build (the slow part, usually 15-30+ minutes) is
# kept. Pass --full to also remove that and start completely from scratch.
#
# Usage:
#   ./mac-arm64-clean.sh            # quick clean (keeps the Qt/qmake bootstrap)
#   ./mac-arm64-clean.sh --full     # deep clean (also removes Qt/qmake + generated settings)

set -euo pipefail
cd "$(dirname "$0")"
ROOT="$PWD"

FULL=0
for arg in "$@"; do
  case "$arg" in
    --full|--all)
      FULL=1
      ;;
    -h|--help)
      echo "Usage: $0 [--full]"
      echo "  (no args)  Remove compiled objects, moc output and generated Makefiles."
      echo "             Keeps the bootstrapped qmake/Qt build so the next build is fast."
      echo "  --full     Also remove the bootstrapped Qt/qmake build and the generated"
      echo "             settings.pro / AQConfig.{h,cpp}, for a true from-scratch rebuild."
      exit 0
      ;;
    *)
      echo "error: unknown option '$arg' (see --help)" >&2
      exit 1
      ;;
  esac
done

echo "==> Cleaning Eneboo build (macOS arm64 / darwin-g++)"

echo "--> Removing object/moc directories (.obj, .moc)"
find "$ROOT" -path "$ROOT/.git" -prune -o -type d -name .obj -print0 2>/dev/null | xargs -0 rm -rf
find "$ROOT" -path "$ROOT/.git" -prune -o -type d -name .moc -print0 2>/dev/null | xargs -0 rm -rf

echo "--> Removing generated Makefiles"
find "$ROOT" -path "$ROOT/.git" -prune -o -type f -name Makefile -print0 2>/dev/null | xargs -0 rm -f

echo "--> Removing qmake caches (*.cache), keeping the Qt bootstrap's own cache"
find "$ROOT" -path "$ROOT/.git" -prune -o -path "$ROOT/src/qt/.qmake.cache" -prune -o -type f -name '*.cache' -print0 2>/dev/null | xargs -0 rm -f

if [ "$FULL" = "1" ]; then
  echo "--> [--full] Removing bootstrapped Qt/qmake build output"
  echo "    (src/qt/bin/*, src/qt/lib, src/qt/include, src/qt/plugins)"
  find "$ROOT/src/qt/bin" -mindepth 1 -maxdepth 1 -not -name syncqt -exec rm -rf {} + 2>/dev/null || true
  rm -rf "$ROOT/src/qt/lib" "$ROOT/src/qt/include" "$ROOT/src/qt/plugins" "$ROOT/src/qt/.qmake.cache"

  echo "--> [--full] Removing generated settings.pro / AQConfig.{h,cpp}"
  rm -f "$ROOT/settings.pro" "$ROOT/AQConfig.h" "$ROOT/AQConfig.cpp"

  echo "==> Deep clean complete. Next build: ./mac-arm64-fullbuild.sh"
else
  echo "--> Keeping the bootstrapped Qt/qmake build (src/qt/bin, src/qt/lib)."
  echo "    Use --full to remove it too and start completely from scratch."
  echo "==> Clean complete. Next build: ./mac-arm64-quickbuild.sh (or -full)"
fi
