/***************************************************************************
 FLKutRenderer.cpp
 -------------------
 See FLKutRenderer.h.
 ***************************************************************************/

#include "FLKutRenderer.h"
#include "FLKutTemplate.h"

#include <qprinter.h>
#include <qpaintdevicemetrics.h>
#include <qpainter.h>
#include <qfont.h>
#include <qfontmetrics.h>
#include <qcolor.h>
#include <qbitmap.h>
#include <qimage.h>
#include <qfile.h>
#include <qdir.h>
#include <qprocess.h>
#include <qapplication.h>

FLKutRenderer::FLKutRenderer(FLKutTemplate *tpl, QDomDocument *data) :
  tpl_(tpl), data_(data), printer_(0), painter_(0),
  pageWidth_(0), pageHeight_(0), currHeight_(0),
  currX_(0), currY_(0), pageNumber_(0),
  reportDate_(QDate::currentDate()), anyPageStarted_(false),
  watermark_(false), totalRows_(0)
{
  QDomElement root = data_->documentElement();
  rows_ = root.elementsByTagName("Row");
  totalRows_ = rows_.count();
}

FLKutRenderer::~FLKutRenderer()
{
  delete painter_;
  delete printer_;
}

bool FLKutRenderer::ghostscriptAvailable(QString *gsPath)
{
  QStringList candidates;
  candidates << QString::fromLatin1("gs");
  QStringList pathDirs = QStringList::split(':', QString::fromLocal8Bit(getenv("PATH")));
  pathDirs << QString::fromLatin1("/opt/homebrew/bin")
           << QString::fromLatin1("/usr/local/bin")
           << QString::fromLatin1("/usr/bin");
  for (QStringList::Iterator it = pathDirs.begin(); it != pathDirs.end(); ++it) {
    QString candidate = *it + QString::fromLatin1("/gs");
    if (QFile::exists(candidate)) {
      if (gsPath)
        *gsPath = candidate;
      return true;
    }
  }
  return false;
}

QDomElement FLKutRenderer::rowAt(uint i) const
{
  return rows_.item(i).toElement();
}

void FLKutRenderer::drawSectionAt(FLKutSection &sec, int xoffset, int yoffset)
{
  sec.draw(*painter_, xoffset, yoffset, reportDate_, pageNumber_);
}

void FLKutRenderer::drawFixedSection(FLKutSection &sec, bool isFirstPage, bool isLastPage)
{
  bool fire = false;
  switch (sec.printFrequency) {
    case FLKutSection::FirstPage: fire = isFirstPage; break;
    case FLKutSection::LastPage:  fire = isLastPage; break;
    default:                      fire = true; break;  // EveryPage
  }
  if (!fire || !sec.exists())
    return;

  // ReportHeader/PageHeader/PageFooter/ReportFooter are drawn outside the
  // per-record loop that feeds plain Fields (setDetailFieldValues() only
  // runs for Detail bands - matching Kugar's own engine, where these bands
  // likewise never bind a Field to a record). Their CalcFields, however,
  // accumulate real data via feedAccumulators()/resetLevelAccumulators()
  // (ReportFooter's do, across the whole report) and must be turned into
  // display text before drawing, or only the box/border ever shows.
  QPtrListIterator<FLKutCalcField> itc(sec.calcFields);
  for (FLKutCalcField *cf; (cf = itc.current()); ++itc)
    cf->setCalculatedValue();

  int h = sec.dynamicHeight(*painter_);
  drawSectionAt(sec, currX_, currY_);
  currY_ += h;
}

void FLKutRenderer::startPage(bool isFirstPage, int levelAddOn, const QDomElement &bindRecord)
{
  currX_ = tpl_->leftMargin;
  currY_ = tpl_->topMargin;
  if (anyPageStarted_)
    printer_->newPage();
  anyPageStarted_ = true;
  ++pageNumber_;

  drawFixedSection(tpl_->reportHeader, isFirstPage, false);
  drawFixedSection(tpl_->pageHeader, isFirstPage, false);

  if (!isFirstPage && levelAddOn >= 0) {
    for (int l = 0; l <= levelAddOn; ++l)
      drawAddOnHeaderNow(l, bindRecord);
  }
}

void FLKutRenderer::drawWatermark()
{
  QPainter &p = *painter_;

  QFont f(QString::fromLatin1("Helvetica"));
  f.setBold(true);
  // Point size scaled off the page width so "COPIA" reads clearly at any
  // page size/orientation without needing to be tuned per template.
  f.setPointSize((int)(pageWidth_ * 0.17));
  QFontMetrics fm(f);
  QString text = QString::fromLatin1("COPIA");
  int tw = fm.width(text);
  int asc = fm.ascent();
  int desc = fm.descent();
  int th = asc + desc;
  if (tw <= 0 || th <= 0)
    return;

  // Render the glyph shape into a 1-bit mask rather than painting the
  // text directly: Qt3's PostScript pixmap path can't reliably composite
  // a real alpha channel against whatever is already on the page (see
  // FLKutFreeType.h), so there is no way to alpha-blend solid text over
  // existing content. Instead this thins the glyph mask to a 50%
  // checkerboard before drawing it, so half of each letter's pixels are
  // simply never painted and the page content underneath shows through
  // there - a dither standing in for real transparency.
  QBitmap glyphMask(tw, th, true);
  {
    QPainter mp(&glyphMask);
    mp.setFont(f);
    mp.setPen(Qt::color1);
    mp.drawText(0, asc, text);
  }
  QImage glyphImg = glyphMask.convertToImage();
  for (int y = 0; y < th; ++y) {
    for (int x = 0; x < tw; ++x) {
      if (glyphImg.pixelIndex(x, y) == 1 && ((x + y) & 1) != 0)
        glyphImg.setPixel(x, y, 0);
    }
  }
  QBitmap ditheredMask;
  ditheredMask.convertFromImage(glyphImg);

  QPixmap stamp(tw, th);
  stamp.fill(QColor(130, 130, 130));
  stamp.setMask(ditheredMask);

  p.save();
  p.translate(pageWidth_ / 2, pageHeight_ / 2);
  p.rotate(-35);
  p.drawPixmap(-tw / 2, -th / 2, stamp);
  p.restore();
}

void FLKutRenderer::endPage()
{
  // ReportFooter only really makes sense on the final page; callers only
  // invoke this once, at the very end of rendering.
  drawFixedSection(tpl_->reportFooter, false, true);
  drawFixedSection(tpl_->pageFooter, false, true);
  // Drawn last so it sits over this (final) page's own content, including
  // any lines/rules, instead of being painted under them.
  if (watermark_)
    drawWatermark();
}

void FLKutRenderer::newPage(int levelAddOn, const QDomElement &bindRecord)
{
  // Close out the current page's footer, then stamp the watermark over
  // everything drawn on this page so far (last, so it isn't covered by
  // the footer's own lines), then start a fresh one.
  drawFixedSection(tpl_->pageFooter, false, false);
  if (watermark_)
    drawWatermark();
  startPage(false, levelAddOn, bindRecord);
}

bool FLKutRenderer::canDrawDetailHeader(int level, FLKutSection *dHeader, FLKutSection *detail)
{
  int need = dHeader ? dHeader->dynamicHeight(*painter_) : 0;
  need += detail ? detail->dynamicHeight(*painter_) : 0;
  return (currY_ + need) <= currHeight_;
}

bool FLKutRenderer::canDrawDetail(int level, uint currRecord)
{
  FLKutSection *detail = tpl_->findDetail(level);
  int detailHeight = detail ? detail->dynamicHeight(*painter_) : 0;

  int nextLevel = 0;
  if (currRecord + 1 < totalRows_)
    nextLevel = rowAt(currRecord + 1).attribute("level").toInt();

  int need = detailHeight;

  if (level == nextLevel) {
    // Staying at the same grouping depth - nothing extra needed.
  } else if (level > nextLevel) {
    // This group is ending: must also fit every closing DetailFooter
    // from the current level down to (but not including) nextLevel.
    for (int l = level; l > nextLevel; --l) {
      FLKutSection *f = tpl_->findDetailFooter(l);
      if (f)
        need += f->dynamicHeight(*painter_);
    }
  } else {
    // A deeper sub-group is about to start: must fit every opening
    // DetailHeader from level+1 up to nextLevel, plus that level's
    // first Detail row.
    for (int l = level + 1; l <= nextLevel; ++l) {
      FLKutSection *h = tpl_->findDetailHeader(l);
      if (h)
        need += h->dynamicHeight(*painter_);
    }
    FLKutSection *nd = tpl_->findDetail(nextLevel);
    if (nd)
      need += nd->dynamicHeight(*painter_);
  }

  return (currY_ + need) <= currHeight_;
}

void FLKutRenderer::resetLevelAccumulators(int level)
{
  FLKutSection *f = tpl_->findDetailFooter(level);
  if (!f)
    return;
  QPtrListIterator<FLKutCalcField> it(f->calcFields);
  for (FLKutCalcField *cf; (cf = it.current()); ++it)
    cf->resetAccumulator();
}

// Feeds FLKutCalcField::rateBreakdown for the handful of known
// flfactinfo.pub_porIVA/pub_desglose* FunctionName values (see
// FLKutCalcField::setCalculatedValue()) from this row's own
// lineasfacturascli.iva/pvptotal attributes - independent of cf->fieldName
// (these CallFunction fields are bound to a placeholder 'facturacli' field,
// not a real one, since the original app computed them via QSA instead).
// A no-op for any row that isn't a line item (no pvptotal/iva attributes)
// or any calc field that isn't one of these four.
static void feedRateBreakdown(FLKutCalcField *cf, const QDomElement &record)
{
  static const char *rateFunctions[] = {
    "flfactinfo.pub_porIVA", "flfactinfo.pub_desgloseBaseImponible",
    "flfactinfo.pub_desgloseIva", "flfactinfo.pub_desgloseTotal", 0
  };
  if (cf->calculationType != FLKutCalcField::CallFunction)
    return;
  bool known = false;
  for (int i = 0; rateFunctions[i]; ++i) {
    if (cf->functionName == QString::fromLatin1(rateFunctions[i])) {
      known = true;
      break;
    }
  }
  if (!known)
    return;
  if (!record.hasAttribute(QString::fromLatin1("lineasfacturascli.iva")) ||
      !record.hasAttribute(QString::fromLatin1("lineasfacturascli.pvptotal")))
    return;
  double rate = record.attribute(QString::fromLatin1("lineasfacturascli.iva")).toDouble();
  double base = record.attribute(QString::fromLatin1("lineasfacturascli.pvptotal")).toDouble();
  cf->accumulateRate(rate, base);
}

void FLKutRenderer::feedAccumulators(int level, const QDomElement &record)
{
  // Every DetailFooter from this level down to the report-wide total
  // (level -1, used as the "grand total" marker) that has a calculated
  // field bound to one of this record's attributes gets that value
  // appended to its running accumulator.
  for (int l = level; l >= 0; --l) {
    FLKutSection *f = tpl_->findDetailFooter(l);
    if (!f)
      continue;
    QPtrListIterator<FLKutCalcField> it(f->calcFields);
    for (FLKutCalcField *cf; (cf = it.current()); ++it) {
      feedRateBreakdown(cf, record);
      if (cf->fieldName.isEmpty() || !record.hasAttribute(cf->fieldName))
        continue;
      QString raw = record.attribute(cf->fieldName);
      if (cf->calculationType == FLKutCalcField::NoOperation ||
          cf->calculationType == FLKutCalcField::CallFunction) {
        cf->accumulateString(raw);
      } else {
        cf->accumulate(raw.toDouble());
      }
    }
  }

  QPtrListIterator<FLKutCalcField> itg(tpl_->reportFooter.calcFields);
  for (FLKutCalcField *cf; (cf = itg.current()); ++itg) {
    feedRateBreakdown(cf, record);
    if (cf->fieldName.isEmpty() || !record.hasAttribute(cf->fieldName))
      continue;
    QString raw = record.attribute(cf->fieldName);
    if (cf->calculationType == FLKutCalcField::NoOperation ||
        cf->calculationType == FLKutCalcField::CallFunction) {
      cf->accumulateString(raw);
    } else {
      cf->accumulate(raw.toDouble());
    }
  }
}

void FLKutRenderer::setDetailFieldValues(FLKutSection &detail, const QDomElement &record)
{
  QPtrListIterator<FLKutField> it(detail.fields);
  for (FLKutField *fd; (fd = it.current()); ++it) {
    QString raw = record.hasAttribute(fd->fieldName) ? record.attribute(fd->fieldName) : QString::null;
    fd->setValueFromData(raw);
  }
  // Detail-level calculated fields only make sense as NoOperation/CallFunction
  // (a straight passthrough of this one row's value) - Sum/Average/etc. need
  // a column of values, which belongs in a DetailFooter/ReportFooter instead.
  QPtrListIterator<FLKutCalcField> itc(detail.calcFields);
  for (FLKutCalcField *cf; (cf = itc.current()); ++itc) {
    if (cf->calculationType == FLKutCalcField::NoOperation) {
      cf->text = record.hasAttribute(cf->fieldName) ? record.attribute(cf->fieldName) : QString::null;
    } else if (cf->calculationType == FLKutCalcField::CallFunction) {
      // Same as FLKutCalcField::setCalculatedValue(): QSA callbacks aren't
      // implemented, so blank it instead of leaving the design-time
      // placeholder (e.g. '[empresa.logo]') visible as literal text.
      cf->text = QString::null;
    }
  }
}

void FLKutRenderer::drawAddOnHeaderNow(int level, const QDomElement &record)
{
  FLKutSection *aHeader = tpl_->findAddOnHeader(level);
  if (!aHeader || !aHeader->mustBeDrawed(record))
    return;
  setDetailFieldValues(*aHeader, record);
  drawSectionAt(*aHeader, currX_, currY_);
  currY_ += aHeader->dynamicHeight(*painter_);
}

void FLKutRenderer::drawAddOnFooterNow(int level)
{
  FLKutSection *aFooter = tpl_->findAddOnFooter(level);
  if (!aFooter)
    return;
  QPtrListIterator<FLKutCalcField> it(aFooter->calcFields);
  for (FLKutCalcField *acf; (acf = it.current()); ++it) {
    // Mirror the matching DetailFooter calc field's CURRENT running total
    // (not reset/consumed - the group isn't finished, so its own
    // accumulator still needs every value for the real DetailFooter
    // later). feedAccumulators() feeds one row into DetailFooter(level)
    // down through DetailFooter(0) (a running total kept at an outer
    // level, like this invoice's page-spanning "Suma Importes" sum kept
    // at the whole-invoice level, not per detail level); search that same
    // range here rather than only this exact level, or an AddOnFooter
    // nested inside a level with no DetailFooter of its own (as here,
    // there's none at Level=2) would never find its source and always
    // read as empty.
    FLKutCalcField *src = 0;
    for (int l = level; l >= 0 && !src; --l) {
      FLKutSection *dFooter = tpl_->findDetailFooter(l);
      if (!dFooter)
        continue;
      QPtrListIterator<FLKutCalcField> its(dFooter->calcFields);
      for (FLKutCalcField *c; (c = its.current()); ++its) {
        if (c->fieldName == acf->fieldName) {
          src = c;
          break;
        }
      }
    }
    if (src) {
      acf->runningValues = src->runningValues;
      acf->lastStringValue = src->lastStringValue;
    }
    acf->setCalculatedValue();
  }
  drawSectionAt(*aFooter, currX_, currY_);
  currY_ += aFooter->dynamicHeight(*painter_);
}

void FLKutRenderer::drawDetailFooterNow(int level, FLKutSection *dFooter, const QDomElement &boundRecord)
{
  if (!dFooter)
    return;
  QPtrListIterator<FLKutCalcField> it(dFooter->calcFields);
  for (FLKutCalcField *cf; (cf = it.current()); ++it)
    cf->setCalculatedValue();

  int need = dFooter->dynamicHeight(*painter_);
  if (currY_ + need > currHeight_) {
    newPage();
    for (int l = 0; l <= level; ++l)
      drawAddOnHeaderNow(l, boundRecord);
  }

  drawSectionAt(*dFooter, currX_, currY_);
  currY_ += dFooter->dynamicHeight(*painter_);
}

void FLKutRenderer::drawDetail(int level, uint &currRecord, int initRow, int initCol)
{
  FLKutSection *detail = tpl_->findDetail(level);
  FLKutSection *dHeader = tpl_->findDetailHeader(level);
  FLKutSection *dFooter = tpl_->findDetailFooter(level);

  // Kugar's own engine (MReportEngine::drawDetailHeader) binds this
  // band's Fields/CalcFields to the first record of the group it is
  // about to introduce - this is where header-style per-document data
  // (e.g. an albaran's client/number/date) actually lives, as opposed
  // to ReportHeader/PageHeader which are never bound to any record. It
  // then keeps using this SAME first record for every AddOnHeader
  // redraw of this group on every later page, however many page breaks
  // happen while processing it - so this is captured once, here, not
  // re-fetched per row. rowAt() on an out-of-range index safely yields a
  // null element, so mustBeDrawed()/field lookups on it just resolve to
  // "true"/empty, matching the original engine.
  QDomElement firstRecord = rowAt(currRecord);

  if (dHeader) {
    bool brokeForHeader = false;
    if (!canDrawDetailHeader(level, dHeader, detail)) {
      if (level > 0)
        drawAddOnFooterNow(level - 1);
      newPage(level, firstRecord);
      brokeForHeader = true;
    }
    // If we just broke to a new page and this level has its own
    // AddOnHeader, newPage()/startPage() already redrew it above -
    // drawing the normal DetailHeader too would show it twice.
    if (!(brokeForHeader && tpl_->findAddOnHeader(level))) {
      if (dHeader->mustBeDrawed(firstRecord)) {
        setDetailFieldValues(*dHeader, firstRecord);
        drawSectionAt(*dHeader, currX_, currY_);
        currY_ += dHeader->dynamicHeight(*painter_);
      }
    }
  }

  if (!detail) {
    drawDetailFooterNow(level, dFooter, firstRecord);
    return;
  }

  resetLevelAccumulators(level);

  if (level == 0 && (initRow > 0 || initCol > 0)) {
    currX_ = tpl_->leftMargin + detail->width * (initCol > 0 ? initCol - 1 : 0);
    currY_ = tpl_->topMargin + detail->height * (initRow > 0 ? initRow - 1 : 0);
  }

  // Counts loop iterations (same-level rows drawn or sub-levels
  // recursed into) across this whole drawDetail() call, page breaks
  // included - never reset. Tells the page-break branch below whether
  // this group has shown anything of its own yet: if not, a row that
  // doesn't fit means the group as a whole hasn't started, so it's the
  // PARENT's continuation that needs closing, not this (empty) one.
  int loops = 0;
  int currLevel = level;
  while (currRecord < totalRows_ && currLevel >= level) {
    QDomElement record = rowAt(currRecord);
    int recLevel = record.hasAttribute("level") ? record.attribute("level").toInt() : 0;

    if (recLevel == level) {
      // Checked (and, on failure, the page turned) before feeding this
      // record into the accumulators: otherwise "Suma y sigue"'s running
      // total - itself read from those same accumulators, just below -
      // would already include a record that doesn't actually appear
      // until the next page.
      if (!canDrawDetail(level, currRecord)) {
        if (loops)
          drawAddOnFooterNow(level);
        else if (level > 0)
          drawAddOnFooterNow(level - 1);
        newPage(level, firstRecord);
      }

      feedAccumulators(level, record);

      if (detail->mustBeDrawed(record)) {
        setDetailFieldValues(*detail, record);
        int h = detail->draw(*painter_, currX_, currY_, reportDate_, pageNumber_);
        if (!h)
          h = detail->height;
        currX_ += detail->width;
        if (currX_ > pageWidth_ - tpl_->rightMargin - detail->width) {
          currX_ = tpl_->leftMargin;
          currY_ += h;
        }
      }
      ++currRecord;
    } else if (recLevel > level) {
      drawDetail(level + 1, currRecord, 0, 0);
    } else {
      break;
    }
    ++loops;

    currLevel = (currRecord < totalRows_)
                  ? (rowAt(currRecord).hasAttribute("level") ? rowAt(currRecord).attribute("level").toInt() : 0)
                  : -1;
  }

  drawDetailFooterNow(level, dFooter, firstRecord);
  if (dFooter && dFooter->newPage && currRecord < totalRows_)
    newPage();
}

bool FLKutRenderer::renderToPdf(const QString &pdfFilePath, int initRow, int initCol,
                                 bool withCopy)
{
  error_ = QString::null;

  QString gsPath;
  if (!ghostscriptAvailable(&gsPath)) {
    error_ = QObject::tr("No se encuentra Ghostscript (gs). Instálalo para poder generar informes en PDF.");
    return false;
  }

  QString tmpPs = pdfFilePath + QString::fromLatin1(".tmp.ps");
  QFile::remove(tmpPs);

  printer_ = new QPrinter(QPrinter::PrinterResolution);
  printer_->setOutputToFile(true);
  printer_->setOutputFileName(tmpPs);
  printer_->setFullPage(true);
  printer_->setResolution(78);
  printer_->setColorMode(QPrinter::Color);

  if (tpl_->pageSize >= 0 && tpl_->pageSize < (int)QPrinter::Custom) {
    printer_->setPageSize((QPrinter::PageSize)tpl_->pageSize);
  } else if (tpl_->customWidthMM > 0 && tpl_->customHeightMM > 0) {
    // Custom paper/label size (e.g. a 57x60mm Zebra label). QPrinter's own
    // PageSize enum is all fixed named sizes, but AbanQ's QPrinter carries
    // an explicit Custom slot + customPaperSize_ (see qprinter_unix.cpp's
    // QPrinter::metric()) for exactly this. Without this branch, any
    // pageSize outside the named-size range (which FLKutTemplate already
    // treats as "use CustomWidthMM/CustomHeightMM", see
    // FLKutTemplate::pagePixelSize()) silently fell through to A4 below -
    // pageWidth_/pageHeight_ (and the final Ghostscript media box) then
    // never matched the template's own layout math, so content ended up
    // positioned near the top of a much taller page and cropped away by
    // -dDEVICEWIDTHPOINTS/-dDEVICEHEIGHTPOINTS instead of printing.
    printer_->setPageSize(QPrinter::Custom);
    // Same unit convention as qprinter_unix.cpp's internal paperSizes[]
    // table: 72dpi points (its MM() macro). QPrinter::metric() rescales
    // this to the printer's actual resolution (setResolution(78) below)
    // itself, same as it does for every named size.
    printer_->setCustomPaperSize(QSize((tpl_->customWidthMM * 720 + 127) / 254,
                                        (tpl_->customHeightMM * 720 + 127) / 254));
  } else {
    printer_->setPageSize(QPrinter::A4);
  }
  printer_->setOrientation(tpl_->orientation == 1 ? QPrinter::Landscape : QPrinter::Portrait);

  painter_ = new QPainter();
  if (!painter_->begin(printer_)) {
    error_ = QObject::tr("No se ha podido iniciar la impresión a PostScript.");
    return false;
  }

  {
    QPaintDeviceMetrics pdm(printer_);
    pageWidth_ = pdm.width();
    pageHeight_ = pdm.height();
  }
  currHeight_ = pageHeight_ - tpl_->bottomMargin - tpl_->pageFooter.height;

  anyPageStarted_ = false;
  pageNumber_ = 0;

  // One pass for the original, and - unless the caller asked for just the
  // one copy - a second, identical pass appended straight after it in the
  // same PostScript stream (so it ends up as more pages of the same PDF,
  // not a second file), with watermark_ on so every one of its pages gets
  // a "COPIA" stamp. Each pass resets its own accumulators and redraws
  // from the same data, rather than somehow duplicating painted pages, so
  // per-page/running fields (page numbers, "Suma y sigue", calculated
  // totals) come out identical and correct on both copies.
  int passes = withCopy ? 2 : 1;
  for (int pass = 0; pass < passes; ++pass) {
    watermark_ = withCopy && pass == 1;
    pageNumber_ = 0;

    QPtrListIterator<FLKutCalcField> itg(tpl_->reportFooter.calcFields);
    for (FLKutCalcField *cf; (cf = itg.current()); ++itg)
      cf->resetAccumulator();

    startPage(true);

    uint currRecord = 0;
    drawDetail(0, currRecord, initRow, initCol);

    endPage();
  }
  watermark_ = false;
  painter_->end();

  bool ok = true;
  // Ghostscript's pdfwrite device defaults the OUTPUT page to its own
  // built-in media (Letter) unless told otherwise. Our PostScript content
  // is generated for the template's real page size (A4 etc, via
  // printer_->setPageSize()/setOrientation() above); without pinning the
  // output media to match, gs silently writes a Letter-sized PDF, which is
  // shorter than A4 and clips the top of every page's content.
  const double ptsPerPx78 = 72.0 / 78.0;
  // pageWidth_/pageHeight_ are the drawing-canvas metrics (width > height
  // for Landscape, since that's what layout/pagination need). But Qt's PS
  // driver (qpsprinter.cpp, QPSPrinterPrivate::emitHeader) keeps the
  // physical PostScript page in its native (Portrait-shaped) size for
  // Landscape too, and just rotates the content 90 degrees onto it - its
  // own %%BoundingBox there is swapped back for exactly this reason. Match
  // that here, or gs's media would be landscape-shaped while the content
  // assumes a portrait-shaped one and gets clipped along the long edge.
  double deviceWidth = pageWidth_;
  double deviceHeight = pageHeight_;
  if (tpl_->orientation == 1) {  // Landscape
    deviceWidth = pageHeight_;
    deviceHeight = pageWidth_;
  }
  QString widthPts = QString::number(deviceWidth * ptsPerPx78, 'f', 2);
  QString heightPts = QString::number(deviceHeight * ptsPerPx78, 'f', 2);

  QStringList args;
  args << QString::fromLatin1("-q")
       << QString::fromLatin1("-dBATCH")
       << QString::fromLatin1("-dNOPAUSE")
       << QString::fromLatin1("-dSAFER")
       << QString::fromLatin1("-sDEVICE=pdfwrite")
       << QString::fromLatin1("-dCompatibilityLevel=1.4")
       // No -dFIXEDMEDIA and no -dAutoRotatePages=/None: Qt's PostScript for
       // Landscape carries %%Orientation: Landscape over a Portrait-shaped
       // BoundingBox (see qpsprinter.cpp emitHeader). Letting gs honour that
       // DSC writes /Rotate 90 into the PDF page, so the report is shown
       // landscape and upright. With FIXEDMEDIA and AutoRotate None the page
       // stayed vertical and the report's content ran sideways across it.
       // Images embedded in the PostScript (the sidebar letterhead, the
       // logo/product photo, and every Androgyne-rendered text label,
       // which we hand to Qt as a rasterized pixmap) would otherwise get
       // pdfwrite's default lossy JPEG recompression, blurring fine print
       // and glyph edges. Force lossless Flate (zip) encoding instead.
       << QString::fromLatin1("-dAutoFilterColorImages=false")
       << QString::fromLatin1("-dColorImageFilter=/FlateEncode")
       << QString::fromLatin1("-dAutoFilterGrayImages=false")
       << QString::fromLatin1("-dGrayImageFilter=/FlateEncode")
       << QString::fromLatin1("-dDownsampleColorImages=false")
       << QString::fromLatin1("-dDownsampleGrayImages=false")
       << QString::fromLatin1("-dDownsampleMonoImages=false")
       << (QString::fromLatin1("-dDEVICEWIDTHPOINTS=") + widthPts)
       << (QString::fromLatin1("-dDEVICEHEIGHTPOINTS=") + heightPts)
       << (QString::fromLatin1("-sOutputFile=") + pdfFilePath)
       << tmpPs;

  QProcess proc(gsPath);
  for (QStringList::Iterator it = args.begin(); it != args.end(); ++it)
    proc.addArgument(*it);
  if (!proc.start()) {
    error_ = QObject::tr("No se ha podido ejecutar Ghostscript.");
    ok = false;
  } else {
    while (proc.isRunning())
      qApp->processEvents();
    ok = (proc.exitStatus() == 0) && QFile::exists(pdfFilePath);
    if (!ok)
      error_ = QObject::tr("Ghostscript no ha podido convertir el informe a PDF.");
  }

  QFile::remove(tmpPs);
  return ok;
}
