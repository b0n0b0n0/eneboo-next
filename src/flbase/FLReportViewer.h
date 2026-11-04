/***************************************************************************
 FLReportViewer.h
 -------------------
 Report "viewer" for Eneboo's ".kut" reports.

 This is no longer an interactive Kugar viewer widget (no MReportViewer,
 no page-by-page browsing, no zoom/SVG styling). Rendering a report now
 means producing a PDF file directly and handing it to the system's own
 PDF viewer to display/print - see FLReportEngine::renderReportToPdf().

 The public method names are kept as close as possible to the original
 so existing QS scripts keep working; methods that only made sense for
 the old interactive widget (zoom, SVG style save/load, page navigation,
 embedding the Kugar widget) are now harmless no-ops.
 ***************************************************************************/

#ifndef FLREPORTVIEWER_H
#define FLREPORTVIEWER_H

#include <qwidget.h>
#include <qdom.h>
#include <qevent.h>

#include "AQGlobal.h"
#include "AQConfig.h"

class FLSqlQuery;
class FLSqlCursor;
class FLReportEngine;
class FLSmtpClient;
class FLReportPages;
class FLPicture;

class AQ_EXPORT FLReportViewer : public QWidget
{
  Q_OBJECT

public:

  FLReportViewer(QWidget *parent = 0, const char *name = 0,
                 bool embedInParent = false, FLReportEngine *rptEngine = 0);
  ~FLReportViewer();

  /** Renders the report to a temporary PDF file and opens it with the
      system's PDF viewer. */
  void exec();

  bool renderReport(const int initRow = 0, const int initCol = 0,
                    const bool append = false, const bool displayReport = false);
  bool renderReport(const int initRow = 0, const int initCol = 0, const uint flags = 0);

  bool setReportData(FLSqlQuery *q);
  bool setReportData(FLSqlCursor *t);
  bool setReportData(QDomNode n);

  bool setReportTemplate(const QString &t, const QString &style = QString::null);
  bool setReportTemplate(QDomNode d, const QString &style = QString::null);

  QSize sizeHint() const;

  void setNumCopies(const int numCopies);
  void setPrintToPos(bool ptp);
  void setPrinterName(const QString &pName);
  bool reportPrinted();
  void setStyleName(const QString &style);

  FLReportEngine *rptEngine() const {
    return rptEngine_;
  }

  /** Kept for API compatibility; there is no separate embeddable Kugar
      widget any more, so these are no-ops. */
  void rptViewerEmbedInParent(QWidget *parentFrame);
  void rptViewerReparent(QWidget *parentFrame);

  /** No longer tracked once rendering goes straight to PDF; always
      returns QString::null. */
  QString csvData();

  void setReportPages(FLReportPages *pgs);

  void setColorMode(uint c);
  uint colorMode() const;

public slots:

  void setReportEngine(FLReportEngine *r = 0);

  void slotPrintReport();
  void slotPrintReportToPS(const QString &outPsFile);
  void slotPrintReportToPDF(const QString &outPdfFile);

  void slotFirstPage();
  void slotLastPage();
  void slotNextPage();
  void slotPrevPage();
  void slotExit();
  void slotZoomUp();
  void slotZoomDown();

  void exportFileCSVData();
  void exportToPDF();
  void sendEMailPDF();

  void showInitCentralWidget(bool show);

  void saveSVGStyle();
  void saveSimpleSVGStyle();
  void loadSVGStyle();

  void setAutoClose(bool b);
  void setResolution(int dpi);
  void setPixel(int relDpi);
  void setDefaults();

  void updateReport();
  void updateDisplay();

  void disableSlotsPrintExports(bool disablePrints = true, bool disableExports = true);

  void exportToOds();

  void guacaInit();

signals:

  void requestUpdateReport();

protected:

  void closeEvent(QCloseEvent *e);
  void showEvent(QShowEvent *e);

private:

  /** Renders the current report to a fresh temp PDF file and returns its
      path, or QString::null on failure. */
  QString renderToTempPdf();

  /** Opens a PDF file with the OS's default viewer. */
  static void openWithSystemViewer(const QString &pdfFile);

  bool soyGuaca_;
  QString guacaFolder_;

  bool reportPrinted_;
  FLReportEngine *rptEngine_;
  FLSmtpClient *smtpClient_;
  bool autoClose_;

  bool embedInParent_;
  QString template_;
  QDomNode xmlTemplate_;
  QDomNode xmlData_;
  FLSqlQuery *qry_;
  QString styleName_;

  bool slotsPrintDisabled_;
  bool slotsExportDisabled_;
  uint colorMode_;
  int numCopies_;
  QString printerName_;
  bool printToPos_;

public:

  FLPicture *getCurrentPage();
  FLPicture *getFirstPage();
  FLPicture *getPreviousPage();
  FLPicture *getNextPage();
  FLPicture *getLastPage();
  FLPicture *getPageAt(uint i);
  void  clearPages();
  void  appendPage();
  int   getCurrentIndex();
  void  setCurrentPage(int idx);
  void  setPageSize(int s);
  void  setPageOrientation(int o);
  void  setPageDimensions(QSize dim);
  int   pageSize();
  int   pageOrientation();
  QSize pageDimensions();
  int   pageCount();
};

#endif
