/***************************************************************************
 FLKutRenderer.h
 -------------------
 Renders a parsed FLKutTemplate against a KugarData XML document straight
 to a PDF file, independently of Kugar (no MReportEngine/MReportViewer
 involved). Qt3 has no native PDF writer, so - like the rest of the Unix
 printing stack of this era - this renders PostScript via QPrinter and
 then shells out to Ghostscript (gs) to convert that to PDF.
 ***************************************************************************/

#ifndef FLKUTRENDERER_H
#define FLKUTRENDERER_H

#include <qstring.h>
#include <qdom.h>
#include <qdatetime.h>

class QPainter;
class QPrinter;
class FLKutTemplate;
class FLKutSection;

class FLKutRenderer
{
public:
  FLKutRenderer(FLKutTemplate *tpl, QDomDocument *data);
  ~FLKutRenderer();

  /** Renders the whole report straight to a PDF file. Returns true on
      success. On failure, errorString() explains why (e.g. Ghostscript
      missing). When withCopy is true (the default), the PDF gets a
      second run of the same pages appended after the original, with a
      diagonal "COPIA" watermark on every one of those - the usual
      original-plus-copy a business keeps/hands over for one printed
      invoice or albaran. */
  bool renderToPdf(const QString &pdfFilePath, int initRow = 0, int initCol = 0,
                    bool withCopy = true);

  QString errorString() const {
    return error_;
  }

  /** Checks that Ghostscript (needed to turn the intermediate PostScript
      output into the final PDF) is available on PATH. */
  static bool ghostscriptAvailable(QString *gsPath = 0);

private:
  FLKutTemplate *tpl_;
  QDomDocument *data_;
  QPrinter *printer_;
  QPainter *painter_;
  QString error_;

  int pageWidth_, pageHeight_, currHeight_;
  int currX_, currY_;
  int pageNumber_;
  QDate reportDate_;
  bool anyPageStarted_;
  bool watermark_;

  QDomNodeList rows_;
  uint totalRows_;

  QDomElement rowAt(uint i) const;

  /** levelAddOn >= 0 (only possible when !isFirstPage) means this page
      opened mid-group: redraws the AddOnHeader, if any, for every level
      from 0 up to levelAddOn, bound to bindRecord - matches Kugar's
      MReportEngine::startPage() redrawing "still open" group headers on
      a continuation page. */
  void startPage(bool isFirstPage, int levelAddOn = -1,
                 const QDomElement &bindRecord = QDomElement());
  void endPage();
  void newPage(int levelAddOn = -1, const QDomElement &bindRecord = QDomElement());

  /** Draws a large, light diagonal "COPIA" across the current page, when
      watermark_ is set - called once per page from startPage(). */
  void drawWatermark();

  void drawSectionAt(FLKutSection &sec, int xoffset, int yoffset);

  /** Draws a fixed (non-repeating) section if its PrintFrequency matches
      this page's position (first/last/every). */
  void drawFixedSection(FLKutSection &sec, bool isFirstPage, bool isLastPage);

  bool canDrawDetailHeader(int level, FLKutSection *dHeader, FLKutSection *detail);
  bool canDrawDetail(int level, uint currRecord);

  void resetLevelAccumulators(int level);
  void feedAccumulators(int level, const QDomElement &record);
  void setDetailFieldValues(FLKutSection &detail, const QDomElement &record);
  void drawDetailFooterNow(int level, FLKutSection *dFooter, const QDomElement &boundRecord);

  /** Redraws this level's AddOnHeader (continuation of DetailHeader),
      bound to the group's first record - a no-op if none is defined. */
  void drawAddOnHeaderNow(int level, const QDomElement &record);
  /** Redraws this level's AddOnFooter (a running "continues on next
      page" subtotal) - a no-op if none is defined. Its CalcFields mirror
      the matching (by field name) DetailFooter calc field's current
      running total without resetting it, since the group isn't done. */
  void drawAddOnFooterNow(int level);

  void drawDetail(int level, uint &currRecord, int initRow, int initCol);
};

#endif
