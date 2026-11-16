PRJ_MODULE      = FLBase
exists(../../settings.pro):include(../../settings.pro)
else:error("settings.pro missing, unable to build")
TEMPLATE = lib
# Keeps generated moc_*.cpp out of aqsobjects/, which aqsobjects.pri globs
# into SOURCES with "aqsobjects/*.cpp" - without this, moc output from a
# previous build sits right next to the sources it was generated from and
# gets picked up a second time by that glob, double-adding it to the next
# regenerated Makefile's OBJECTS list and producing duplicate-symbol link
# errors.
MOC_DIR = .moc
CONFIG += warn_off \
    create_prl \
    link_prl \
    qt 
!mac:!darwin_x11:CONFIG += plugin
unix:CONFIG += x11
win32 { 
    CONFIG += dll shared
    DLLDESTDIR = $$PREFIX/bin
}
shared {
	win32:DEFINES	+= AQ_DLL
} else {
	win32:DEFINES += AQ_NO_DLL
}
DESTDIR = $$PREFIX/lib
TARGET = flbase
INCLUDEPATH += $$ROOT/src/qt/src/kernel
INCLUDEPATH += $$ROOT/src/qt/tools/designer/uilib
INCLUDEPATH += $$ROOT \
    $$ROOT/src/flbase \
    $$ROOT/src/lrelease \
    $$ROOT/src/barcode \
    $$ROOT/src/advance \
    $$ROOT/src/posprinter \
    $$ROOT/src/flmail \
    $$ROOT/src/serialport \
    $$ROOT/src

win32 {
    INCLUDEPATH += $$ROOT/src/qsa/src/qsa
    INCLUDEPATH += $$ROOT/src/qsa/src/ide
}

mac|darwin_x11 {
    INCLUDEPATH += $$ROOT/src/qsa/src/qsa
    INCLUDEPATH += $$ROOT/src/qsa/src/ide
}
enable_qwt:INCLUDEPATH += $$ROOT/src/qwt/src
enable_digidoc:INCLUDEPATH += $$ROOT/src/libdigidoc \
    $$ROOT/src/libdigidoc/libxml2 \
    $$ROOT/src/libdigidoc/libxml2/include \
    $$ROOT/src/libdigidoc/libxml2/libxml \
    $$ROOT/src/libdigidoc/openssl \
    $$ROOT/src/libdigidoc/openssl/ssl \
    $$ROOT/src/libdigidoc/openssl/include \
    $$ROOT/src/libdigidoc/openssl/crypto
DEPENDPATH += $$ROOT/src/lrelease \
    $$ROOT/src/barcode \
    $$ROOT/src/advance \
    $$ROOT/src/flmail
LIBS += -L$$PREFIX/lib \
    -lqui \
    -lbarcode \
    -ladvance \
    -lflmail \
    -llrelease \
    -lxsltproc
mac:LIBS *= -ldl -lxml2 -lxslt -lexslt
darwin_x11 {
    # Overridable via settings.pro (e.g. the x86_64 build points these at
    # its own cross-built prefix instead of Apple Silicon Homebrew's).
    isEmpty(OPENSSL_PREFIX):OPENSSL_PREFIX = /opt/homebrew/opt/openssl
    isEmpty(FREETYPE_PREFIX):FREETYPE_PREFIX = /opt/homebrew/opt/freetype
    # libxml2/libxslt: pinned to the same Homebrew build that xmlsec1-openssl
    # below is linked against (-L here takes priority over the bare -lxml2
    # -lxslt -lexslt that follows). Without this, -lxml2/-lxslt silently
    # resolved to macOS's own ancient /usr/lib/libxml2.2.dylib, which loads
    # into the same process as xmlsec1's modern Homebrew libxml2 and
    # corrupts memory the instant a libxml2 xmlDocPtr built by one build is
    # touched by the other (e.g. xmlAddIDInternal segfaulting on a doc's ID
    # hash table) - the two are not ABI-compatible despite the same name.
    isEmpty(LIBXML2_PREFIX):LIBXML2_PREFIX = /opt/homebrew/opt/libxml2
    isEmpty(LIBXSLT_PREFIX):LIBXSLT_PREFIX = /opt/homebrew/opt/libxslt
    INCLUDEPATH += $$LIBXML2_PREFIX/include/libxml2
    LIBS += -L$$LIBXML2_PREFIX/lib -L$$LIBXSLT_PREFIX/lib
    LIBS *= -ldl -lxml2 -lxslt -lexslt
    INCLUDEPATH += $$OPENSSL_PREFIX/include
    LIBS += -L$$OPENSSL_PREFIX/lib -lcrypto
    # FreeType: used by FLKutFreeType to render custom display fonts (e.g.
    # Androgyne) in PDF reports. Qt3 here has no Xft/fontconfig support (see
    # FLKutFreeType.cpp), so FontFamily='...' alone can't reach an arbitrary
    # installed OTF/TTF - this is a small, report-engine-local workaround,
    # not a change to Qt's own font system.
    INCLUDEPATH += $$FREETYPE_PREFIX/include/freetype2
    LIBS += -L$$FREETYPE_PREFIX/lib -lfreetype
    # xmlsec1 (openssl backend): used by FLVerifactuSigner for the XAdES-EPES
    # enveloped signature VeriFactu requires on registros de facturacion.
    # Native Homebrew arch: pulled in via pkg-config (brew install
    # libxmlsec1), since that drags in its own set of defines plus
    # libxslt/libxml2/crypto flags. x86_64 cross-build: Homebrew has no
    # x86_64 slice, so XMLSEC1_PREFIX points at xmlsec1 (+ its libxml2/
    # libxslt, built the same way) cross-compiled from source into
    # .deps-x86_64 - see that directory's own README.
    isEmpty(XMLSEC1_PREFIX) {
        QMAKE_CXXFLAGS += $$system(pkg-config --cflags xmlsec1-openssl)
        LIBS += $$system(pkg-config --libs xmlsec1-openssl)
    } else {
        DEFINES += XMLSEC_FUNCTION=__func__ XMLSEC_NO_FTP=1 XMLSEC_NO_HTTP=1 \
            XMLSEC_NO_MD5=1 XMLSEC_NO_RIPEMD160=1 XMLSEC_NO_MLDSA=1 \
            XMLSEC_NO_MLKEM=1 XMLSEC_NO_SLHDSA=1 XMLSEC_NO_GOST=1 \
            XMLSEC_NO_GOST2012=1 XMLSEC_NO_CRYPTO_DYNAMIC_LOADING=1 \
            XMLSEC_CRYPTO_OPENSSL=1
        # The cross-built static libxml2.a calls iconv_open/iconv/iconv_close
        # directly (its own build links -liconv too - see its own xmllint/
        # xmlcatalog targets); the Homebrew dylib pulls that in transitively
        # at runtime, but a static archive needs it listed explicitly here.
        LIBS += -liconv
        INCLUDEPATH += $$XMLSEC1_PREFIX/include/xmlsec1
        LIBS += -L$$XMLSEC1_PREFIX/lib -lxmlsec1-openssl -lxmlsec1
    }
}
enable_qwt:LIBS += -lqwt
enable_digidoc:LIBS += -llibdigidoc \
    -lcrypto
enable_digidoc:mac:LIBS += -lssl -lxml2
enable_digidoc:enable_win64:DEFINES += NOCRYPT OPENSSL_NO_ASM

# qrcodegen.c (3rdparty/qrcodegen) is written in C99 (block-scoped "for (int
# i = ...)" loop variables, several per function) - the project's default C
# dialect for plain .c sources is gnu89, under which those become illegal
# redefinitions. This is the only plain .c file in flbase.pro's SOURCES, so
# raising the whole target's C standard is safe.
QMAKE_CFLAGS += -std=gnu99

load(qsa)
VERSION = 2.5
include(../serialport/serialport.pri)
include(../posprinter/posprinter.pri)
SOURCES += AQApplication.cpp \
    $$ROOT/AQConfig.cpp \
    FLAbout.cpp \
    FLApplication.cpp \
    FLCompoundKey.cpp \
    FLDataTable.cpp \
    FLFieldMetaData.cpp \
    FLFormDB.cpp \
    FLFormRecordDB.cpp \
    FLFormSearchDB.cpp \
    FLGroupByQuery.cpp \
    FLManager.cpp \
    FLParameterQuery.cpp \
    FLRelationMetaData.cpp \
    FLReportEngine.cpp \
    FLReportViewer.cpp \
    FLKutTemplate.cpp \
    FLKutRenderer.cpp \
    FLKutFreeType.cpp \
    FLConnectDBDialog.cpp \
    FLSqlCursor.cpp \
    FLSqlQuery.cpp \
    FLTableMetaData.cpp \
    FLUtil.cpp \
    FLObjectFactory.cpp \
    FLFieldDB.cpp \
    FLTableDB.cpp \
    FLWidgetAction.cpp \
    FLCodBar.cpp \
    FLMemCache.cpp \
    FLTranslations.cpp \
    FLTranslator.cpp \
    FLManagerModules.cpp \
    FLScriptEditor.cpp \
    FLVar.cpp \
    FLSha1.cpp \
    FLVerifactu.cpp \
    FLVerifactuSigner.cpp \
    FLQrCode.cpp \
    3rdparty/qrcodegen/qrcodegen.c \
    FLDiskCache.cpp \
    FLSqlSavePoint.cpp \
    FLAccessControl.cpp \
    FLAccessControlLists.cpp \
    FLAccessControlFactory.cpp \
    FLSqlDatabase.cpp \
    FLSqlDriver.cpp \
    FLSqlConnections.cpp \
    FLSmtpClient.cpp \
    FLImageViewer.cpp \
    FLPicture.cpp \
    FLNetwork.cpp \
    FLStylePainter.cpp \
    FLTable.cpp \
    FLJasperViewer.cpp \
    FLJasperEngine.cpp \
    FLReportPages.cpp \
    FLModulesStaticLoader_p.cpp \
    FLSettings.cpp
SOURCES += FLDigiDoc.cpp
HEADERS += AQGlobal.h \
    AQApplication.h \
    FLAbout.h \
    FLAction.h \
    FLApplication_p.h \
    FLCompoundKey.h \
    FLDataTable.h \
    FLFieldMetaData.h \
    FLFormDB.h \
    FLFormRecordDB.h \
    FLFormSearchDB.h \
    FLGroupByQuery.h \
    FLManager.h \
    FLParameterQuery.h \
    FLRelationMetaData.h \
    FLReportEngine.h \
    FLReportViewer.h \
    FLKutTemplate.h \
    FLKutRenderer.h \
    FLKutFreeType.h \
    FLConnectDBDialog.h \
    FLSqlCursor.h \
    FLSqlQuery.h \
    FLTableMetaData.h \
    FLUtil.h \
    FLObjectFactory.h \
    FLFieldDB.h \
    FLTableDB.h \
    FLWidgetAction.h \
    FLCodBar.h \
    FLMemCache.h \
    FLTranslations.h \
    FLTranslator.h \
    FLManagerModules.h \
    FLScriptEditor.h \
    FLVar.h \
    FLSha1.h \
    FLVerifactu.h \
    FLVerifactuSigner.h \
    FLQrCode.h \
    3rdparty/qrcodegen/qrcodegen.h \
    FLDiskCache.h \
    FLSqlSavePoint.h \
    FLAccessControl.h \
    FLAccessControlLists.h \
    FLAccessControlFactory.h \
    FLSqlDatabase.h \
    FLSqlDriver.h \
    FLSqlConnections.h \
    FLSmtpClient.h \
    FLImageViewer.h \
    FLPicture.h \
    FLNetwork.h \
    FLStylePainter.h \
    FLTable.h \
    FLJasperViewer.h \
    FLJasperEngine.h \
    FLJasperEngine_p.h \
    FLReportPages.h \
    FLPageCollection.h \
    FLModulesStaticLoader_p.h \
    FLSettings.h
HEADERS += FLDigiDoc.h
FORMS += FLWidgetAbout.ui \
    FLWidgetConnectDB.ui \
    FLWidgetFieldDB.ui \
    FLWidgetTableDB.ui \
    FLWidgetScriptEditor.ui \
    FLStaticLoaderUI.ui
IMAGES += images/infosial.png \
    images/about.png \
    images/cascada.png \
    images/exit.png \
    images/font.png \
    images/last.png \
    images/ok.png \
    images/remove.png \
    images/aboutqt.png \
    images/cerrar.png \
    images/first.png \
    images/help_index.png \
    images/mosaico.png \
    images/previous.png \
    images/button_ok.png \
    images/button_cancel.png \
    images/estilo.png \
    images/home.png \
    images/next.png \
    images/reload.png \
    images/date.png \
    images/bomba.png \
    images/filesaveas.png \
    images/logo_abanq.png \
    images/mini_logo_abanq.png \
    images/icono_abanq.png \
    images/bug.png \
    images/unlock.png \
    images/lock.png \
    images/file_open.png \
    images/eraser.png \
    images/paste.png \
    images/locked.png \
    images/goto.png \
    images/settings.png \
    images/table.png \
    images/minus.png \
    images/plus.png \
    images/down.png \
    images/up.png \
    images/bottom.png \
    images/top.png \
    images/document-new.png \
    images/load.png \
    images/printer.png \
    images/folder.png \
    images/check_x_on.png \
    images/export.png \
    images/import.png \
    images/fileexport.png \
    images/image-svg.png \
    images/spreadsheet.png \
    images/folder_update.png \
    images/consola.png \
    images/fileclose.png \
    images/font-bold.png \
    images/font-italic.png \
    images/font-underline.png
    
include(aqsobjects/aqsobjects.pri)
include(../../tools/qsac/qsac.pri)
include(../../tools/packager/packager.pri)
include(../../tools/aqzip/aqzip.pri)
include(../../tools/aqods/aqods.pri)
exists(../../tools/roller/roller.pri):include(../../tools/roller/roller.pri)


