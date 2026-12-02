#!/bin/bash
# Full, from-scratch build of Eneboo for Intel macOS (x86_64), cross-compiled
# from this Apple Silicon host via clang's -arch x86_64, targeting macOS
# Monterey (12.0) and later. Uses the project's bundled Qt 3.3.8 over
# X11/XQuartz, same as the arm64 build (see mac-arm64-fullbuild.sh) but
# through the darwin-g++-x86_64 mkspec instead of darwin-g++.
#
# This lives in its own checkout (not the arm64 one) because Qt 3.3.8's
# build system compiles in-place (.o files next to .cpp, shared lib/bin
# dirs) and isn't set up for two different-arch builds sharing one tree.
#
# Needs two external libs this host's Homebrew only has as arm64 (OpenSSL's
# libcrypto, FreeType): see .deps-x86_64/ (built straight from the same
# source releases Homebrew uses, via clang -arch x86_64 -- not from
# Homebrew itself). Re-run with --rebuild-deps to rebuild those from
# scratch (rarely needed; they don't change between runs of this script).
#
# It is safe to re-run: each phase is skipped if its output already exists.
# Pass --force to wipe and redo the slow Qt/qmake bootstrap too.
#
# Usage:
#   ./mac-x86_64-fullbuild.sh            # build (skips phases already done)
#   ./mac-x86_64-fullbuild.sh --force    # re-bootstrap Qt/qmake from scratch too

set -euo pipefail
cd "$(dirname "$0")"
ROOT="$PWD"
QTDIR="$ROOT/src/qt"
DEPS="$ROOT/.deps-x86_64"

FORCE=0
for arg in "$@"; do
  case "$arg" in
    --force)
      FORCE=1
      ;;
    -h|--help)
      echo "Usage: $0 [--force]"
      echo "  --force   Re-bootstrap Qt/qmake even if $QTDIR/bin/qmake already exists,"
      echo "            and regenerate settings.pro / AQConfig.{h,cpp}."
      exit 0
      ;;
    *)
      echo "error: unknown option '$arg' (see --help)" >&2
      exit 1
      ;;
  esac
done

say() { echo; echo "==> $*"; }

# ---------------------------------------------------------------------------
say "1/6  Checking host dependencies"
# ---------------------------------------------------------------------------
MISSING=0

if [ ! -d /opt/X11 ]; then
  echo "error: XQuartz (/opt/X11) not found. Install it with:"
  echo "         brew install --cask xquartz"
  echo "       then log out and back in (X11 needs a fresh login session)."
  MISSING=1
else
  echo "    XQuartz (/opt/X11): OK"
  if ! lipo -info /opt/X11/lib/libX11.dylib 2>/dev/null | /usr/bin/grep -q x86_64; then
    echo "error: /opt/X11/lib/libX11.dylib has no x86_64 slice -- reinstall XQuartz." >&2
    MISSING=1
  fi
fi

if ! xcode-select -p >/dev/null 2>&1; then
  echo "error: Xcode command line tools not found. Install with:"
  echo "         xcode-select --install"
  MISSING=1
else
  echo "    Xcode command line tools: OK"
fi

if [ ! -f "$DEPS/lib/libcrypto.a" ] || [ ! -f "$DEPS/lib/libfreetype.a" ]; then
  echo "error: $DEPS is missing libcrypto.a/libfreetype.a -- these are built"
  echo "       separately (see .deps-x86_64/README.txt) before running this script."
  MISSING=1
else
  echo "    x86_64 OpenSSL/FreeType ($DEPS): OK"
fi

if ! command -v gs >/dev/null 2>&1; then
  echo "warning: Ghostscript ('gs') not found. Not needed to build, but"
  echo "         required at RUNTIME to render reports to PDF."
else
  echo "    Ghostscript (gs, used at runtime for PDF reports): OK"
fi

if [ "$MISSING" = "1" ]; then
  echo
  echo "Fix the above and re-run this script."
  exit 1
fi

# ---------------------------------------------------------------------------
say "2/6  Generating project settings (settings.pro, AQConfig.{h,cpp})"
# ---------------------------------------------------------------------------
if [ -f "$ROOT/settings.pro" ] && [ "$FORCE" != "1" ]; then
  echo "    settings.pro already exists -- skipping (pass --force to regenerate)"
else
  cat > "$ROOT/settings.pro" <<SETTINGSEOF
include(./includes.pri)
PREFIX = $QTDIR
ROOT = $ROOT
INCLUDEPATH *= $QTDIR/include
INCLUDEPATH *= $QTDIR/src/tmp
CONFIG += warn_off
CONFIG *= enable_qwt
AQSSLVERSION = 0.9.8
DEFINES *= AQSTRSSLVERSION=\"098\"
OPENSSL_PREFIX = $DEPS
FREETYPE_PREFIX = $DEPS
LIBXML2_PREFIX = $DEPS
LIBXSLT_PREFIX = $DEPS
XMLSEC1_PREFIX = $DEPS
SETTINGSEOF
  echo "    Wrote settings.pro"
fi

if [ -f "$ROOT/AQConfig.h" ] && [ -f "$ROOT/AQConfig.cpp" ] && [ "$FORCE" != "1" ]; then
  echo "    AQConfig.{h,cpp} already exist -- skipping (pass --force to regenerate)"
else
  cat > "$ROOT/AQConfig.h" <<'HEOF'
// ** AQConfig.h  Generated for the macOS x86_64 / X11 build
// ** WARNING!    All changes made in this file will be lost on regeneration!

#ifndef AQCONFIG_H_
#define AQCONFIG_H_

#include "qplatformdefs.h"
#include "AQGlobal.h"

#define AQ_DIRAPP                   AQConfig::aqDirApp
#define AQ_PREFIX                   AQ_DIRAPP
#define AQ_QTDIR                    AQ_DIRAPP
#define AQ_KEYBASE                  AQConfig::aqKeyBase
#define AQ_DATA                     AQConfig::aqData
#define AQ_LIB                      AQConfig::aqLib
#define AQ_BIN                      AQConfig::aqBin
#define AQ_USRHOME                  AQConfig::aqUsrHome
#define AQ_VERSION                  "2.5.0"
#define AQ_CIN(C)                   C = C
#define AQPACKAGER_VERSION_CHECK(V) (qstrlen(V) > 0 && qstrcmp(AQPACKAGER_VERSION, V) == 0)
#define ENB_DATOS_COMP              "Eneboo 2.5.0 - macOS x86_64 (darwin-g++-x86_64/X11)"

class QApplication;
class FLApplication;

class AQ_EXPORT AQConfig
{
public:
  static QString aqDirApp;
  static QString aqKeyBase;
  static QString aqData;
  static QString aqLib;
  static QString aqBin;
  static QString aqUsrHome;

private:
  static void init(QApplication *);
  friend class FLApplication;
};

#endif /*AQCONFIG_H_*/
HEOF

  cat > "$ROOT/AQConfig.cpp" <<'CEOF'
// ** AQConfig.cpp  Generated for the macOS x86_64 / X11 build
// ** WARNING!    All changes made in this file will be lost on regeneration!

#include <qapplication.h>
#include <qdir.h>

#include "AQConfig.h"

AQ_EXPORT QString AQConfig::aqDirApp;
AQ_EXPORT QString AQConfig::aqKeyBase;
AQ_EXPORT QString AQConfig::aqData;
AQ_EXPORT QString AQConfig::aqLib;
AQ_EXPORT QString AQConfig::aqBin;
AQ_EXPORT QString AQConfig::aqUsrHome;

void AQConfig::init(QApplication *aqApp)
{
#if defined(Q_OS_MACX) && !defined(__DARWIN_X11__)
  aqDirApp = QDir::cleanDirPath(aqApp->applicationDirPath() + QString::fromLatin1("/../../../.."));
#else
  /* Qt/X11-on-Darwin: a plain bin/lib/share layout, not a macOS .app
     bundle (Contents/MacOS/...), so the same relative path as a regular
     Unix install applies here. */
  aqDirApp = QDir::cleanDirPath(aqApp->applicationDirPath() + QString::fromLatin1("/.."));
#endif
  aqKeyBase = QString::fromLatin1("Eneboo/");
  aqData = aqDirApp + QString::fromLatin1("/share/eneboo");
  aqLib = aqDirApp + QString::fromLatin1("/lib");
  aqBin = aqDirApp + QString::fromLatin1("/bin");
  aqUsrHome = QDir::cleanDirPath(QDir::home().absPath());
}
CEOF
  echo "    Wrote AQConfig.h / AQConfig.cpp"
fi

# ---------------------------------------------------------------------------
say "3/6  Bootstrapping qmake + the bundled Qt 3.3.8 (X11, x86_64)"
# ---------------------------------------------------------------------------
if [ "$FORCE" = "1" ] && [ -x "$QTDIR/bin/qmake" ]; then
  echo "--> --force: removing previous Qt/qmake build"
  find "$QTDIR/bin" -mindepth 1 -maxdepth 1 -not -name syncqt -exec rm -rf {} +
  rm -rf "$QTDIR/lib" "$QTDIR/include" "$QTDIR/plugins" "$QTDIR/.qmake.cache"
fi

if [ -x "$QTDIR/bin/qmake" ] && [ -f "$QTDIR/lib/libqt-mt.dylib.3.3.8" ]; then
  echo "    Already bootstrapped ($QTDIR/lib/libqt-mt.dylib.3.3.8 exists) -- skipping."
  echo "    Use --force to rebuild Qt itself from scratch."
else
echo "--> Patching the qmake bootstrap Makefile template for x86_64"
MKU="$QTDIR/qmake/Makefile.unix"
if ! grep -q "x86_64 bootstrap override" "$MKU" 2>/dev/null; then
  cat >> "$MKU" <<'MKEOF'

# x86_64 bootstrap override (added by mac-x86_64-fullbuild.sh)
CC = cc -arch x86_64 -mmacosx-version-min=12.0
CXX = c++ -arch x86_64 -mmacosx-version-min=12.0
LFLAGS += -arch x86_64 -mmacosx-version-min=12.0 -framework CoreFoundation
CXXFLAGS += -arch x86_64 -mmacosx-version-min=12.0
QOBJS += qsettings_mac.o qurl.o
MKEOF
fi
  echo "--> Running Qt's own configure (Open Source/GPL edition, non-interactive)"
  (
    cd "$QTDIR"
    ./configure -platform darwin-g++-x86_64 -prefix "$QTDIR" \
      -thread -stl -no-pch -no-exceptions -release -shared
  )

  # No separate syncqt step here: configure's own run above already
  # invoked bin/syncqt (with the -inc argument it requires) to populate
  # include/ -- calling it again here with no arguments just hits its
  # "Usage: syncqt -inc <includedir>" and aborts the build.

  # configure's own make may drop bin/qmake; recreate the link it expects.
  [ -e "$QTDIR/bin/qmake" ] || ln -sf ../qmake/qmake "$QTDIR/bin/qmake"
  echo "--> Building libqt-mt + moc (this is the slow part, 15-30+ minutes;"
  echo "    moc comes out as an x86_64 binary too and runs fine under Rosetta)"
  (cd "$QTDIR/src" && "$QTDIR/bin/qmake" -o Makefile qt.pro && make)
fi

if [ ! -f "$QTDIR/lib/libqt-mt.dylib.3.3.8" ]; then
  echo "error: Qt build did not produce $QTDIR/lib/libqt-mt.dylib.3.3.8 -- check the log above." >&2
  exit 1
fi
echo "    Qt build: OK"
lipo -info "$QTDIR/lib/libqt-mt.dylib.3.3.8" || true

if [ ! -x "$QTDIR/bin/uic" ]; then
  # Unlike moc, uic links against libqt-mt itself, so it can't be part
  # of qt.pro's own build (that library doesn't exist yet while it's
  # building) - it needs its own explicit build, once libqt-mt is done.
  echo "--> Building uic (tools/designer/uic)"
  (
    export QTDIR
    export PATH="$QTDIR/bin:$PATH"
    cd "$QTDIR/tools/designer/uic"
    qmake -o Makefile uic.pro && make
  )
fi
if [ ! -x "$QTDIR/bin/uic" ]; then
  echo "error: build did not produce $QTDIR/bin/uic -- check the log above." >&2
  exit 1
fi

if [ ! -f "$QTDIR/lib/libqui.a" ]; then
  # Same story as uic, same directory's other target: libqui (the
  # designer's "uilib", runtime .ui loader) is what flbase links
  # against (-lqui) - also never built by qt.pro itself.
  echo "--> Building libqui (tools/designer/uilib)"
  (
    export QTDIR
    export PATH="$QTDIR/bin:$PATH"
    cd "$QTDIR/tools/designer/uilib"
    qmake -o Makefile uilib.pro && make
  )
fi
if [ ! -f "$QTDIR/lib/libqui.a" ]; then
  echo "error: build did not produce $QTDIR/lib/libqui.a -- check the log above." >&2
  exit 1
fi

if ! ls "$QTDIR/lib/libqsa.dylib."* >/dev/null 2>&1; then
  # QSA (Qt Script for Applications, "quickinterpreter" and friends) --
  # flbase.pro's -lqsa. Same story again: it's its own tree outside
  # src/qt, never touched by qt.pro.
  echo "--> Building libqsa (src/qsa)"
  (
    export QTDIR
    export PATH="$QTDIR/bin:$PATH"
    cd "$ROOT/src/qsa/src"
    qmake -o Makefile src.pro && make
  )
fi
if ! ls "$QTDIR/lib/libqsa.dylib."* >/dev/null 2>&1; then
  echo "error: build did not produce $QTDIR/lib/libqsa.dylib.* -- check the log above." >&2
  exit 1
fi

# flbase/fllite etc. reach QSA's headers (<qsinterpreter.h> and friends)
# through plain "-I$(QTDIR)/include", not a dedicated INCLUDEPATH of
# their own: the .pro files' own attempt to add one is gated on the
# "mac" CONFIG scope, which (like everywhere else in this darwin_x11
# build) never applies. These are the same symlinks by the same names.
if [ ! -e "$QTDIR/include/qsinterpreter.h" ]; then
  echo "--> Symlinking QSA headers into $QTDIR/include"
  for pair in \
    "qsaglobal.h:qsa/qsaglobal.h" "qsargument.h:qsa/qsargument.h" \
    "qsconfig.h:qsa/qsconfig.h" "qseditor.h:qsa/qseditor.h" \
    "qsinputdialogfactory.h:qsa/qsinputdialogfactory.h" \
    "qsinterpreter.h:qsa/qsinterpreter.h" "qsobjectfactory.h:qsa/qsobjectfactory.h" \
    "qsproject.h:qsa/qsproject.h" "qsscript.h:qsa/qsscript.h" \
    "qsutilfactory.h:qsa/qsutilfactory.h" "qsworkbench.h:ide/qsworkbench.h" \
    "qswrapperfactory.h:qsa/qswrapperfactory.h"
  do
    ln -sf "../../qsa/src/${pair#*:}" "$QTDIR/include/${pair%%:*}"
  done
fi

# ---------------------------------------------------------------------------
say "4/6  Building Eneboo (flbase, flmail, advance, plugins, ...)"
# ---------------------------------------------------------------------------
# src/libmysql must be a symlink to libmysql_macosx (the build can replace it with an empty dir).
if [ ! -f "$ROOT/src/libmysql/libmysql.pro" ]; then
  rm -rf "$ROOT/src/libmysql" && ln -s libmysql_macosx "$ROOT/src/libmysql"
fi
export QTDIR
export PATH="$QTDIR/bin:$PATH"
(cd "$ROOT" && qmake -o Makefile user.pro && make)

if [ ! -x "$QTDIR/bin/eneboo" ]; then
  echo "error: build did not produce $QTDIR/bin/eneboo -- check the log above." >&2
  exit 1
fi
echo "    eneboo binary: $(lipo -info "$QTDIR/bin/eneboo" 2>&1)"

# ---------------------------------------------------------------------------
say "5/6  Installing runtime resources (share/eneboo)"
# ---------------------------------------------------------------------------
SHAREDIR="$QTDIR/share/eneboo"
mkdir -p "$SHAREDIR/images" "$SHAREDIR/forms" "$SHAREDIR/tables" \
         "$SHAREDIR/translations" "$SHAREDIR/scripts" "$SHAREDIR/queries" \
         "$SHAREDIR/reports" "$SHAREDIR/tmp" "$SHAREDIR/doc" "$SHAREDIR/packages" \
         "$SHAREDIR/fonts"

cp -f "$ROOT/src/fllite/images/icon"*.png "$SHAREDIR/images" 2>/dev/null
cp -f "$ROOT/src/images/reports/"*.png "$SHAREDIR/images" 2>/dev/null
cp -f "$ROOT/src/fonts/"*.otf "$SHAREDIR/fonts" 2>/dev/null
cp -f "$ROOT/src/forms/"*.ui "$SHAREDIR/forms" 2>/dev/null
cp -f "$ROOT/src/tables/"*.mtd "$SHAREDIR/tables" 2>/dev/null
cp -f "$ROOT/src/translations/"*.ts "$SHAREDIR/translations" 2>/dev/null
cp -f "$ROOT/src/scripts/"*.qs "$SHAREDIR/scripts" 2>/dev/null
cp -f "$ROOT/src/docs/"*.html "$SHAREDIR/doc" 2>/dev/null
cp -f "$ROOT/src/"*.xml "$SHAREDIR" 2>/dev/null
cp -f "$ROOT/src/"*.xpm "$SHAREDIR" 2>/dev/null
echo "    Installed $(ls "$SHAREDIR/tables" | wc -l | tr -d ' ') table definitions, $(ls "$SHAREDIR/forms" | wc -l | tr -d ' ') forms, $(ls "$SHAREDIR/scripts" | wc -l | tr -d ' ') scripts"

# ---------------------------------------------------------------------------
say "6/6  Done"
# ---------------------------------------------------------------------------
echo "    Executable: $QTDIR/bin/eneboo"
echo "    Libraries:  $QTDIR/lib/"
echo
echo "This binary is x86_64-only and its dylibs use @executable_path-relative"
echo "install names, so the whole \$QTDIR tree (bin/, lib/, share/) can be"
echo "copied as-is to an Intel Mac (e.g. macOS Monterey) and run from there --"
echo "it does not need to live at this same absolute path."
echo
echo "To run it (on this Mac, via Rosetta):"
echo "  open -a XQuartz   # make sure X11 is running"
echo "  $QTDIR/bin/eneboo"
echo "  # XQuartz sets DISPLAY itself (a launchd socket path, not ':0')."
echo "  # If it's not set in your shell: launchctl getenv DISPLAY"
echo
echo "After editing code, use ./mac-x86_64-quickbuild.sh for fast rebuilds."
