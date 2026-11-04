/***************************************************************************
 FLReportViewer.cpp
 -------------------
 See FLReportViewer.h.
 ***************************************************************************/

#include <qfiledialog.h>
#include <qmessagebox.h>
#include <qfileinfo.h>
#include <qfile.h>
#include <qtextstream.h>
#include <qdir.h>
#include <qprocess.h>
#include <qdatetime.h>
#include <qapplication.h>
#include <qclipboard.h>
#include <qtimer.h>

#include "FLReportViewer.h"
#include "FLReportEngine.h"
#include "FLSmtpClient.h"
#include "FLUtil.h"
#include "FLPicture.h"
#include "FLReportPages.h"
#include "FLSqlQuery.h"
#include "FLDiskCache.h"

#include "AQConfig.h"

FLReportViewer::FLReportViewer(QWidget *parent, const char *name, bool embedInParent, FLReportEngine *rptEngine) :
  QWidget(parent, name),
  soyGuaca_(false),
  reportPrinted_(false), rptEngine_(0), smtpClient_(0), autoClose_(false),
  embedInParent_(false), qry_(0),
  slotsPrintDisabled_(false), slotsExportDisabled_(false),
  colorMode_(0), numCopies_(1), printToPos_(false)
{
  if (!name)
    QObject::setName("FLReportViewer");

  embedInParent_ = (parent && embedInParent);

  setReportEngine(rptEngine == 0 ? new FLReportEngine(this) : rptEngine);

  autoClose_ = FLUtil::readSettingEntry("rptViewer/autoClose", "false").toBool();

  smtpClient_ = new FLSmtpClient(this);

  guacaInit();

  hide();  // no interactive UI any more; this widget only drives rendering
}

FLReportViewer::~FLReportViewer()
{
  if (!embedInParent_)
    FLUtil::writeSettingEntry("rptViewer/autoClose", QVariant(autoClose_).toString());
}

void FLReportViewer::guacaInit()
{
  soyGuaca_ = FLUtil::readSettingEntry("ebcomportamiento/guacaMode", "false").toBool();
  if (soyGuaca_)
    guacaFolder_ = FLUtil::readSettingEntry("ebcomportamiento/guacaFolder", AQ_USRHOME).toString();
}

void FLReportViewer::setReportEngine(FLReportEngine *r)
{
  if (rptEngine_ == r)
    return;
  bool noSigDestroy = !(sender() && sender() == rptEngine_);
  if (rptEngine_) {
    disconnect(rptEngine_, SIGNAL(destroyed()), this, SLOT(setReportEngine()));
    if (noSigDestroy && rptEngine_->parent() == this) {
      rptEngine_->deleteLater();
      rptEngine_ = 0;
    }
  }
  rptEngine_ = r;
  if (rptEngine_) {
    template_ = rptEngine_->rptNameTemplate();
    qry_ = rptEngine_->rptQueryData();
    connect(rptEngine_, SIGNAL(destroyed()), this, SLOT(setReportEngine()));
  }
}

QString FLReportViewer::renderToTempPdf()
{
  if (!rptEngine_)
    return QString::null;
  QString fileTemp = AQ_DISKCACHE_DIRPATH + "/document_" +
                      QDateTime::currentDateTime().toString().replace(":", "").replace(" ", "") +
                      ".pdf";
  bool ok = rptEngine_->renderReportToPdf(fileTemp);
  reportPrinted_ = ok;
  if (!ok) {
#ifdef FL_DEBUG
    qWarning("FLReportViewer::renderToTempPdf: " + rptEngine_->lastError());
#endif
    return QString::null;
  }
  return fileTemp;
}

void FLReportViewer::openWithSystemViewer(const QString &pdfFile)
{
  if (pdfFile.isEmpty() || !QFile::exists(pdfFile))
    return;
#if defined(Q_OS_MACX)
  QProcess *proc = new QProcess();
  proc->addArgument("open");
  proc->addArgument(pdfFile);
  proc->start();
#else
  QProcess *proc = new QProcess();
  proc->addArgument("xdg-open");
  proc->addArgument(pdfFile);
  proc->start();
#endif
}

void FLReportViewer::exec()
{
  if (!soyGuaca_) {
    QString pdfFile = renderToTempPdf();
    if (!pdfFile.isEmpty())
      openWithSystemViewer(pdfFile);
  } else {
    QString fileTemp = "document_";
    fileTemp += QDateTime::currentDateTime().toString().replace(":", "").replace(" ", "");
    fileTemp += ".pdf";
    QClipboard *clipboard = QApplication::clipboard();
    reportPrinted_ = rptEngine_ ? rptEngine_->renderReportToPdf(guacaFolder_ + fileTemp) : false;
    clipboard->setText("GUACA_IMPRIME" + fileTemp);
  }
}

QString FLReportViewer::csvData()
{
  return QString::null;
}

void FLReportViewer::closeEvent(QCloseEvent *e)
{
  QWidget::closeEvent(e);
}

void FLReportViewer::showEvent(QShowEvent *e)
{
  QWidget::showEvent(e);
}

bool FLReportViewer::renderReport(const int initRow, const int initCol, const bool append, const bool displayReport)
{
  Q_UNUSED(append);
  return renderReport(initRow, initCol, (uint)0);
}

bool FLReportViewer::renderReport(const int initRow, const int initCol, const uint flags)
{
  Q_UNUSED(flags);
  if (!rptEngine_)
    return false;
  QString pdfFile = renderToTempPdf();
  return !pdfFile.isEmpty();
}

void FLReportViewer::slotFirstPage() {}
void FLReportViewer::slotLastPage() {}
void FLReportViewer::slotNextPage() {}
void FLReportViewer::slotPrevPage() {}

void FLReportViewer::slotExit()
{
  QWidget::close();
}

void FLReportViewer::slotPrintReportToPS(const QString &outPsFile)
{
  // PostScript output on its own is no longer exposed; produce the PDF
  // and leave the .ps extension request to the caller's own naming.
  Q_UNUSED(outPsFile);
#ifdef FL_DEBUG
  qWarning("FLReportViewer::slotPrintReportToPS: ya no se genera PostScript por separado, use PDF");
#endif
}

void FLReportViewer::slotPrintReportToPDF(const QString &outPdfFile)
{
  if (slotsPrintDisabled_ || !rptEngine_)
    return;
  setDisabled(true);
  reportPrinted_ = rptEngine_->renderReportToPdf(outPdfFile);
  setDisabled(false);
  if (reportPrinted_ && autoClose_)
    QTimer::singleShot(0, this, SLOT(slotExit()));
}

void FLReportViewer::slotPrintReport()
{
  if (slotsPrintDisabled_)
    return;
  QString pdfFile = renderToTempPdf();
  if (!pdfFile.isEmpty())
    openWithSystemViewer(pdfFile);
}

bool FLReportViewer::setReportData(FLSqlQuery *q)
{
  qry_ = q;
  if (rptEngine_ && rptEngine_->setReportData(q)) {
    xmlData_ = *rptEngine_->rptXmlData();
    return true;
  }
  return false;
}

bool FLReportViewer::setReportData(FLSqlCursor *t)
{
  return (rptEngine_ ? rptEngine_->setReportData(t) : false);
}

bool FLReportViewer::setReportData(QDomNode d)
{
  xmlData_ = d;
  qry_ = 0;
  return (rptEngine_ ? rptEngine_->setFLReportData(d) : false);
}

bool FLReportViewer::setReportTemplate(const QString &t, const QString &style)
{
  template_ = t;
  styleName_ = style;
  if (rptEngine_ && rptEngine_->setFLReportTemplate(t)) {
    xmlTemplate_ = *rptEngine_->rptXmlTemplate();
    return true;
  }
  return false;
}

bool FLReportViewer::setReportTemplate(QDomNode d, const QString &style)
{
  xmlTemplate_ = d;
  template_ = QString::null;
  styleName_ = style;
  return rptEngine_ ? rptEngine_->setFLReportTemplate(d) : false;
}

QSize FLReportViewer::sizeHint() const
{
  return QSize(600, 400);
}

void FLReportViewer::setNumCopies(const int numCopies)
{
  numCopies_ = numCopies;
}

void FLReportViewer::setPrintToPos(bool ptp)
{
  printToPos_ = ptp;
}

void FLReportViewer::setPrinterName(const QString &pName)
{
  printerName_ = pName;
}

bool FLReportViewer::reportPrinted()
{
  return reportPrinted_;
}

void FLReportViewer::setStyleName(const QString &style)
{
  styleName_ = style;
}

void FLReportViewer::rptViewerEmbedInParent(QWidget *parentFrame)
{
  Q_UNUSED(parentFrame);
}

void FLReportViewer::rptViewerReparent(QWidget *parentFrame)
{
  Q_UNUSED(parentFrame);
}

void FLReportViewer::setReportPages(FLReportPages *pgs)
{
  Q_UNUSED(pgs);
}

void FLReportViewer::setColorMode(uint c)
{
  colorMode_ = c;
}

uint FLReportViewer::colorMode() const
{
  return colorMode_;
}

void FLReportViewer::exportFileCSVData()
{
  if (slotsExportDisabled_)
    return;

  QString fileName = QFileDialog::getSaveFileName(QString::null, tr("Fichero CSV (*.csv *.txt)"), this,
                                                   tr("Exportar a CSV"), tr("Exportar a CSV"));
  if (fileName.isEmpty())
    return;
  if (!fileName.upper().contains(".CSV"))
    fileName += ".csv";

  QFile file(fileName);
  if (file.open(IO_WriteOnly)) {
    QTextStream stream(&file);
    stream << csvData() << "\n";
    file.close();
  } else {
    QMessageBox::critical(this, tr("Error abriendo fichero"),
                          tr("No se pudo abrir el fichero %1 para escribir").arg(fileName));
  }
}

void FLReportViewer::exportToPDF()
{
  if (slotsExportDisabled_)
    return;

  QString fileName = QFileDialog::getSaveFileName(QString::null, tr("Fichero PDF (*.pdf)"), this,
                                                   tr("Exportar a PDF"), tr("Exportar a PDF"));
  if (fileName.isEmpty())
    return;
  if (!fileName.upper().contains(".PDF"))
    fileName += ".pdf";

  slotPrintReportToPDF(fileName);
}

void FLReportViewer::sendEMailPDF()
{
  if (!rptEngine_ || !smtpClient_)
    return;

  QString name = "informe_" + QDateTime::currentDateTime().toString().replace(":", "").replace(" ", "") + ".pdf";
  QString fileName = QFileDialog::getSaveFileName(AQ_USRHOME + "/" + name,
                                                  tr("Fichero PDF a enviar (*.pdf)"), this,
                                                  tr("Exportar a PDF para enviar"), tr("Exportar a PDF para enviar"));
  if (fileName.isEmpty())
    return;
  if (!fileName.upper().contains(".PDF"))
    fileName += ".pdf";

  if (!rptEngine_->renderReportToPdf(fileName))
    return;

  FLUtil::writeSettingEntry("email/to", FLUtil::readSettingEntry("email/to").toString());

  QFileInfo fi(fileName);
  QString toAddr = FLUtil::readSettingEntry("email/to").toString();
  QString fromAddr = FLUtil::readSettingEntry("email/from").toString();
  QString mailServer = FLUtil::readSettingEntry("email/mailserver").toString();

  smtpClient_->setMailServer(mailServer);
  smtpClient_->setTo(toAddr);
  smtpClient_->setFrom(fromAddr);
  smtpClient_->setSubject(fi.fileName());
  smtpClient_->setBody(QString::null);
  smtpClient_->addAttachment(fileName);
  smtpClient_->startSend();
}

void FLReportViewer::showInitCentralWidget(bool show)
{
  Q_UNUSED(show);
}

void FLReportViewer::saveSVGStyle()
{
#ifdef FL_DEBUG
  qWarning("FLReportViewer::saveSVGStyle: ya no disponible (sin visor interactivo con estilos SVG)");
#endif
}

void FLReportViewer::saveSimpleSVGStyle()
{
}

void FLReportViewer::loadSVGStyle()
{
}

void FLReportViewer::slotZoomUp() {}
void FLReportViewer::slotZoomDown() {}

void FLReportViewer::setAutoClose(bool b)
{
  autoClose_ = b;
}

void FLReportViewer::setResolution(int dpi)
{
  Q_UNUSED(dpi);
}

void FLReportViewer::setPixel(int relDpi)
{
  Q_UNUSED(relDpi);
}

void FLReportViewer::setDefaults()
{
}

void FLReportViewer::updateReport()
{
  emit requestUpdateReport();
  updateDisplay();
}

void FLReportViewer::updateDisplay()
{
}

void FLReportViewer::disableSlotsPrintExports(bool disablePrints, bool disableExports)
{
  slotsPrintDisabled_ = disablePrints;
  slotsExportDisabled_ = disableExports;
}

void FLReportViewer::exportToOds()
{
#ifdef FL_DEBUG
  qWarning("FLReportViewer::exportToOds: no disponible (los informes ahora se generan directamente en PDF)");
#endif
}

// ---------------------------------------------------------------------------
// Page navigation - kept only for API compatibility; there is no live page
// collection any more (reports render straight to PDF), so these are inert.
// ---------------------------------------------------------------------------

FLPicture *FLReportViewer::getCurrentPage() { return 0; }
FLPicture *FLReportViewer::getFirstPage() { return 0; }
FLPicture *FLReportViewer::getPreviousPage() { return 0; }
FLPicture *FLReportViewer::getNextPage() { return 0; }
FLPicture *FLReportViewer::getLastPage() { return 0; }
FLPicture *FLReportViewer::getPageAt(uint i) { Q_UNUSED(i); return 0; }
void FLReportViewer::clearPages() {}
void FLReportViewer::appendPage() {}
int FLReportViewer::getCurrentIndex() { return -1; }
void FLReportViewer::setCurrentPage(int idx) { Q_UNUSED(idx); }
void FLReportViewer::setPageSize(int s) { Q_UNUSED(s); }
void FLReportViewer::setPageOrientation(int o) { Q_UNUSED(o); }
void FLReportViewer::setPageDimensions(QSize dim) { Q_UNUSED(dim); }
int FLReportViewer::pageSize() { return -1; }
int FLReportViewer::pageOrientation() { return -1; }
QSize FLReportViewer::pageDimensions() { return QSize(); }
int FLReportViewer::pageCount() { return 0; }
