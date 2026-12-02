#!/bin/bash
# Full, from-scratch build of Eneboo for native macOS arm64, using the
# project's bundled Qt 3.3.8 over X11/XQuartz instead of Carbon/Cocoa (see
# src/qt/mkspecs/darwin-g++). This is the one to run on a fresh checkout,
# or after ./mac-arm64-clean.sh --full.
#
# It is safe to re-run: each phase is skipped if its output already exists.
# Pass --force to wipe and redo the slow Qt/qmake bootstrap too.
#
# Why this exists instead of the classic ./build.sh: build.sh's mac target
# (macx-g++) builds against Carbon/Cocoa, which no longer exists in modern
# macOS SDKs. This project ships a second Qt platform spec, darwin-g++,
# that targets X11 on Darwin instead (via XQuartz) -- build.sh does not
# know about it, so this script drives that path directly.
#
# Usage:
#   ./mac-arm64-fullbuild.sh            # build (skips phases already done)
#   ./mac-arm64-fullbuild.sh --force    # re-bootstrap Qt/qmake from scratch too

set -euo pipefail
cd "$(dirname "$0")"
ROOT="$PWD"
QTDIR="$ROOT/src/qt"
# Exported for the whole script: qmake.conf's install_name reads $$(QTDIR),
# and Qt's Makefiles are generated in later steps too, not only in configure.
export QTDIR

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
  echo "error: XQuartz (/opt/X11) not found. Eneboo needs it to run (and its"
  echo "       headers/libs to link against). Install it with:"
  echo "         brew install --cask xquartz"
  echo "       then log out and back in (X11 needs a fresh login session)."
  MISSING=1
else
  echo "    XQuartz (/opt/X11): OK"
fi

if ! xcode-select -p >/dev/null 2>&1; then
  echo "error: Xcode command line tools not found. Install with:"
  echo "         xcode-select --install"
  MISSING=1
else
  echo "    Xcode command line tools: OK"
fi

if ! command -v gs >/dev/null 2>&1; then
  echo "warning: Ghostscript ('gs') not found. Not needed to build, but"
  echo "         required at RUNTIME to render reports to PDF. Install with:"
  echo "           brew install ghostscript"
else
  echo "    Ghostscript (gs, used at runtime for PDF reports): OK"
fi

if [ "$MISSING" = "1" ]; then
  echo
  echo "Fix the above and re-run this script."
  exit 1
fi

# ---------------------------------------------------------------------------
say "2/6  Bootstrapping qmake + the bundled Qt 3.3.8 (X11)"
# ---------------------------------------------------------------------------
if [ "$FORCE" = "1" ] && [ -x "$QTDIR/bin/qmake" ]; then
  echo "--> --force: removing previous Qt/qmake build"
  find "$QTDIR/bin" -mindepth 1 -maxdepth 1 -not -name syncqt -exec rm -rf {} +
  # Remove only build outputs (git-ignored files). Tracked files in these
  # folders (fonts, READMEs, plugin sources) are part of the repo.
  (cd "$ROOT" && git clean -fdXq -- src/qt/lib src/qt/include src/qt/plugins)
  rm -f "$QTDIR/.qmake.cache"
fi

if [ -x "$QTDIR/bin/qmake" ] && [ -f "$QTDIR/lib/libqt-mt.dylib.3.3.8" ]; then
  echo "    Already bootstrapped ($QTDIR/lib/libqt-mt.dylib.3.3.8 exists) -- skipping."
  echo "    Use --force to rebuild Qt itself from scratch."
else
  echo "--> Running Qt's own configure (Open Source/GPL edition, non-interactive)"
  (
    cd "$QTDIR"
    ./configure -platform darwin-g++ -prefix "$QTDIR" \
      -thread -stl -no-pch -no-exceptions -release -shared
  )

  # No separate syncqt step here: configure's own run above already
  # invoked bin/syncqt (with the -inc argument it requires) to populate
  # include/ -- calling it again with no arguments just hits its
  # "Usage: syncqt -inc <includedir>" and aborts the build.

  # configure's own make may drop bin/qmake; recreate the link it expects.
  [ -e "$QTDIR/bin/qmake" ] || ln -sf ../qmake/qmake "$QTDIR/bin/qmake"

  echo "--> Building libqt-mt + moc/uic (this is the slow part, 15-30+ minutes)"
  (cd "$QTDIR/src" && "$QTDIR/bin/qmake" -o Makefile qt.pro && make)
fi

if [ ! -f "$QTDIR/lib/libqt-mt.dylib.3.3.8" ]; then
  echo "error: Qt build did not produce $QTDIR/lib/libqt-mt.dylib.3.3.8 -- check the log above." >&2
  exit 1
fi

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
echo "    Qt build: OK"

# ---------------------------------------------------------------------------
say "3/6  Generating project settings (settings.pro, AQConfig.{h,cpp})"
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
SETTINGSEOF
  echo "    Wrote settings.pro"
fi

if [ -f "$ROOT/AQConfig.h" ] && [ -f "$ROOT/AQConfig.cpp" ] && [ "$FORCE" != "1" ]; then
  echo "    AQConfig.{h,cpp} already exist -- skipping (pass --force to regenerate)"
else
  cat > "$ROOT/AQConfig.h" <<'HEOF'
// ** AQConfig.h  Generated for the macOS arm64 / X11 build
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
#define ENB_DATOS_COMP              "Eneboo 2.5.0 - macOS arm64 (darwin-g++/X11)"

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
// ** AQConfig.cpp  Generated for the macOS arm64 / X11 build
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
say "4/6  Building Eneboo (flbase, flmail, advance, plugins, ...)"
# src/libmysql must be a symlink to libmysql_macosx (the build can replace it with an empty dir).
if [ ! -f "$ROOT/src/libmysql/libmysql.pro" ]; then
  rm -rf "$ROOT/src/libmysql" && ln -s libmysql_macosx "$ROOT/src/libmysql"
fi
# ---------------------------------------------------------------------------
export QTDIR
export PATH="$QTDIR/bin:$PATH"
(cd "$ROOT" && qmake -o Makefile user.pro && make)

if [ ! -x "$QTDIR/bin/eneboo" ]; then
  echo "error: build did not produce $QTDIR/bin/eneboo -- check the log above." >&2
  exit 1
fi

# ---------------------------------------------------------------------------
say "5/6  Installing runtime resources (share/eneboo)"
# ---------------------------------------------------------------------------
# AQConfig::init() (above) points aqData at "<exe dir>/../share/eneboo" --
# i.e. $QTDIR/share/eneboo, since the eneboo binary lives in $QTDIR/bin.
# This is where FLManager::createSystemTable() reads each system table's
# .mtd definition (flfiles, flserial, flsettings, ...) from at first
# connect; without it present, those tables are silently never created
# (no error -- FL_DEBUG is off in this release build) and every later
# query against them fails with "relation ... does not exist" forever.
# build.sh does this same copy at the end of a normal build; our script
# needs to do it too since it doesn't go through build.sh.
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
echo "To run it:"
echo "  open -a XQuartz   # make sure X11 is running"
echo "  $QTDIR/bin/eneboo"
echo "  # XQuartz sets DISPLAY itself (a launchd socket path, not ':0')."
echo "  # If it's not set in your shell: launchctl getenv DISPLAY"
echo
echo "After editing code, use ./mac-arm64-quickbuild.sh for fast rebuilds."
