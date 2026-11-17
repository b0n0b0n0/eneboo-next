/***************************************************************************
 FLKutTemplate.cpp
 -------------------
 See FLKutTemplate.h.
 ***************************************************************************/

#include "FLKutTemplate.h"
#include "AQConfig.h"
#include "FLQrCode.h"

#include <qregexp.h>
#include <qapplication.h>
#include <qdatetime.h>
#include <qdir.h>
#include <qfileinfo.h>
#include <math.h>

// ---------------------------------------------------------------------------
// Date formatting (mirrors the historical MUtil::formatDate table)
// ---------------------------------------------------------------------------

static QString formatKutDate(const QDate &d, int fmt)
{
  QString month, day, year2, year4;
  month.sprintf("%02d", d.month());
  day.sprintf("%02d", d.day());
  year4 = QString::number(d.year());
  year2 = year4.right(2);
  QString m = QString::number(d.month());
  QString dd = QString::number(d.day());

  switch (fmt) {
    case 0: return m + "/" + dd + "/" + year2;                  // MDY_SLASH
    case 1: return m + "-" + dd + "-" + year2;                  // MDY_DASH
    case 2: return month + "/" + day + "/" + year2;             // MMDDY_SLASH
    case 3: return month + "-" + day + "-" + year2;             // MMDDY_DASH
    case 4: return m + "/" + dd + "/" + year4;                  // MDYYYY_SLASH
    case 5: return m + "-" + dd + "-" + year4;                  // MDYYYY_DASH
    case 6: return month + "/" + day + "/" + year4;             // MMDDYYYY_SLASH
    case 7: return month + "-" + day + "-" + year4;             // MMDDYYYY_DASH
    case 8: return year4 + "/" + m + "/" + dd;                  // YYYYMD_SLASH
    case 9: return year4 + "-" + m + "-" + dd;                  // YYYYMD_DASH
    case 10: return day + "." + month + "." + year2;            // DDMMYY_PERIOD
    case 11: return day + "." + month + "." + year4;            // DDMMYYYY_PERIOD
    case 12: return dd + "/" + m + "/" + year2;                 // DMY_SLASH
    case 13: return dd + "-" + m + "-" + year2;                 // DMY_DASH
    case 14: return day + "/" + month + "/" + year2;            // DDMMY_SLASH
    case 15: return day + "-" + month + "-" + year2;            // DDMMY_DASH
    case 16: return dd + "/" + m + "/" + year4;                 // DMYYYY_SLASH
    case 17: return dd + "-" + m + "-" + year4;                 // DMYYYY_DASH
    case 18: return day + "/" + month + "/" + year4;            // DDMMYYYY_SLASH
    case 19: return day + "-" + month + "-" + year4;            // DDMMYYYY_DASH
    case 20: return day;                                        // DD
    case 21: return month;                                       // MM
    case 22: return d.longMonthName(d.month());                 // Month
    case 23: return year4;                                       // YYYY
    case 24: return year2;                                       // YY
    case 25: return year4.right(1);                             // Y
    default: return d.toString();
  }
}

// ---------------------------------------------------------------------------
// FLKutSpecial
// ---------------------------------------------------------------------------

void FLKutSpecial::setSpecialValue(const QDate &reportDate, int pageNumber)
{
  switch (specialType) {
    case SpecPageNumber:
      text = QString::number(pageNumber);
      break;
    case SpecDate:
    default:
      text = reportDate.isValid() ? formatKutDate(reportDate, dateFormat) : QString::null;
      break;
  }
}

// ---------------------------------------------------------------------------
// FLKutField
// ---------------------------------------------------------------------------

static void applyNegativeColor(FLKutField *f, double val)
{
  if (val < 0)
    f->foregroundColor = f->negValueColor;
}

static QString applyCommaSeparator(const QString &numStr)
{
  int dot = numStr.find('.');
  QString intPart = (dot >= 0) ? numStr.left(dot) : numStr;
  QString fracPart = (dot >= 0) ? numStr.mid(dot) : QString::null;
  bool negative = intPart.startsWith("-");
  if (negative)
    intPart = intPart.mid(1);
  QString grouped;
  int count = 0;
  for (int i = intPart.length() - 1; i >= 0; --i) {
    grouped.prepend(intPart[i]);
    ++count;
    if (count % 3 == 0 && i > 0)
      grouped.prepend(',');
  }
  return (negative ? "-" : "") + grouped + fracPart;
}

/** Formats val per f's dataType/precision/commaSeparator/currency/blankZero
    and sets f->text (+ negative-value color) accordingly. Shared between a
    plain Field's own value (setValueFromData, below) and a CalcField's
    aggregated result (FLKutCalcField::setCalculatedValue) - a sum/average
    etc. is still, say, a Currency-typed value and should be formatted
    exactly like any other one, not with the DataType switch's "no
    formatting at all" default. Only meaningful for Integer/Float/Currency;
    other types fall back to a plain decimal string. */
static void formatNumericValue(FLKutField *f, double val)
{
  switch (f->fieldName_dataType) {
    case FLKutField::Integer:
      if (f->blankZero && fabs(val) < 0.5) {
        f->text = QString::null;
        return;
      }
      f->text = QString::number(qRound(val));
      if (f->commaSeparator)
        f->text = applyCommaSeparator(f->text);
      applyNegativeColor(f, val);
      break;

    case FLKutField::Currency:
      if (f->blankZero && fabs(val) < 0.01) {
        f->text = QString::null;
        return;
      }
      f->text = QString::number(val, 'f', 2);
      if (f->commaSeparator)
        f->text = applyCommaSeparator(f->text);
      applyNegativeColor(f, val);
      f->text += f->currency;
      break;

    case FLKutField::Float:
    default:
      if (f->blankZero && fabs(val) < 1e-7) {
        f->text = QString::null;
        return;
      }
      f->text = QString::number(val, 'f', f->precision);
      if (f->commaSeparator)
        f->text = applyCommaSeparator(f->text);
      applyNegativeColor(f, val);
      break;
  }
}

void FLKutField::setValueFromData(const QString &rawIn)
{
  QString raw = rawIn;
  foregroundColor = Qt::black;  // caller may override via a saved copy; negative-color below reapplies

  switch (fieldName_dataType) {
    case String:
    default:
      text = raw;
      break;

    case Bool: {
      QString up = raw.upper();
      bool isFalse = (up == "FALSE" || up == "F" || raw.toDouble() == 0.0);
      text = isFalse ? QObject::tr("No") : QObject::tr("S\303\255");
      break;
    }

    case Integer:
    case Float:
    case Currency:
      formatNumericValue(this, raw.toDouble());
      break;

    case Date: {
      if (raw.isEmpty()) {
        text = QString::null;
        break;
      }
      static QRegExp dmyRe("[0-9][0-9](-|/)[0-9][0-9](-|/)[0-9][0-9][0-9][0-9]");
      if (dmyRe.search(raw) != -1) {
        // Already DD-MM-YYYY / DD/MM/YYYY: pass through verbatim.
        text = raw;
        break;
      }
      // Assume YYYY-MM-DD / YYYY?MM?DD (fixed character positions).
      if (raw.length() >= 10) {
        int year = raw.left(4).toInt();
        int month = raw.mid(5, 2).toInt();
        int day = raw.right(2).toInt();
        if (year && month && day) {
          QDate d(year, month, day);
          text = d.isValid() ? formatKutDate(d, dateFormat) : QString::null;
        } else {
          text = QString::null;
        }
      } else {
        text = QString::null;
      }
      break;
    }

    case Pixmap:
      // Caller (FLKutRenderer) handles image loading separately; keep the
      // raw value (a file path, per FLReportEngine's data source) as text
      // so at least the path is retained if drawing as an image fails.
      text = raw;
      break;

    case Codbar:
      // Real barcode rendering is not implemented. Printing the raw value
      // as plain text makes it unreadable noise (these fields are usually
      // sized/positioned for a graphical barcode, not text) and in real
      // templates they often overlap neighbouring fields. Leave it blank
      // rather than show garbled text.
      text = QString::null;
      break;

    case QRCode:
      // Rendered as a real QR code by FLKutField::draw() (FLQrCode), not as
      // text - keep the raw value (the QR's URL content, e.g.
      // FLVerifactu::urlQRNoVerifactu()) verbatim in text_ so draw() has
      // something to encode.
      text = raw;
      break;
  }
}

int FLKutField::draw(QPainter &p) const
{
  if (fieldName_dataType != QRCode)
    return FLKutLabel::draw(p);

  drawBase(p);
  if (text.isEmpty() || w <= 0 || h <= 0)
    return 0;

  FLQrCode qr;
  if (!qr.generar(text))
    return 0;

  int side = qr.lado();
  if (side <= 0)
    return 0;

  // El QR ocupa el mayor cuadrado centrado que quepa en w x h, pintado
  // modulo a modulo con p.fillRect() (ningun QPixmap/QImage de por medio).
  int moduleSize = (w < h ? w : h) / side;
  if (moduleSize <= 0)
    moduleSize = 1;
  int qrPixels = moduleSize * side;
  int offsetX = (w - qrPixels) / 2;
  int offsetY = (h - qrPixels) / 2;

  for (int y = 0; y < side; ++y) {
    for (int x = 0; x < side; ++x) {
      if (qr.modulo(x, y))
        p.fillRect(offsetX + x * moduleSize, offsetY + y * moduleSize, moduleSize, moduleSize, Qt::black);
    }
  }

  return 0;
}

// ---------------------------------------------------------------------------
// FLKutCalcField
// ---------------------------------------------------------------------------

static double sumOf(const QValueList<double> &v)
{
  double s = 0;
  for (QValueList<double>::const_iterator it = v.begin(); it != v.end(); ++it)
    s += *it;
  return s;
}

static double averageOf(const QValueList<double> &v)
{
  return v.count() ? sumOf(v) / v.count() : 0.0;
}

static double varianceOf(const QValueList<double> &v)
{
  if (v.count() < 2)
    return 0.0;
  double avg = averageOf(v);
  double s = 0;
  for (QValueList<double>::const_iterator it = v.begin(); it != v.end(); ++it)
    s += (*it - avg) * (*it - avg);
  return s / (v.count() - 1);
}

static double stdDeviationOf(const QValueList<double> &v)
{
  return sqrt(varianceOf(v));
}

// ---------------------------------------------------------------------------
// Per-IVA-rate VAT breakdown. The original templates call back into QSA
// script functions for this (flfactinfo.pub_porIVA/pub_desglose*), which
// this engine doesn't run; these specific, well-known function names are
// reimplemented natively instead, since FLKutRenderer::feedAccumulators()
// already has the per-line iva/pvptotal data needed (see
// FLKutCalcField::rateBreakdown). Each line of the result corresponds to
// one distinct IVA rate present on the invoice, in the same order across
// all four functions so the columns line up.
// ---------------------------------------------------------------------------

enum RateBreakdownMode { RateOnly, RateBase, RateCuota, RateTotal };

static QString formatRateBreakdown(const QMap<double, double> &breakdown, RateBreakdownMode mode)
{
  if (breakdown.isEmpty())
    return QString::null;
  QStringList lines;
  for (QMap<double, double>::ConstIterator it = breakdown.begin(); it != breakdown.end(); ++it) {
    double rate = it.key();
    double base = it.data();
    double cuota = base * rate / 100.0;
    switch (mode) {
      case RateOnly: lines << QString::number(rate, 'f', 1) + QString::fromLatin1("%"); break;
      case RateBase: lines << QString::number(base, 'f', 2); break;
      case RateCuota: lines << QString::number(cuota, 'f', 2); break;
      case RateTotal: lines << QString::number(base + cuota, 'f', 2); break;
    }
  }
  return lines.join(QString::fromLatin1("\n"));
}

void FLKutCalcField::setCalculatedValue()
{
  switch (calculationType) {
    case Count:
      text = QString::number(runningValues.count());
      break;
    case Sum:
      formatNumericValue(this, sumOf(runningValues));
      break;
    case Average:
      formatNumericValue(this, averageOf(runningValues));
      break;
    case Variance:
      formatNumericValue(this, varianceOf(runningValues));
      break;
    case StandardDeviation:
      formatNumericValue(this, stdDeviationOf(runningValues));
      break;
    case NoOperation:
      // Unlike Sum/Average/etc., this is a straight passthrough of a
      // value the data source already formatted - but BlankZero is still
      // meant to hide a real, meaningful zero (e.g. no recargo de
      // equivalencia on this invoice), so honor it here too instead of
      // only for the computed-numeric cases.
      if (blankZero && fieldName_dataType != String &&
          fabs(lastStringValue.toDouble()) < 0.01)
        text = QString::null;
      else
        text = lastStringValue;
      break;
    case CallFunction:
      if (functionName == QString::fromLatin1("flfactinfo.pub_porIVA"))
        text = formatRateBreakdown(rateBreakdown, RateOnly);
      else if (functionName == QString::fromLatin1("flfactinfo.pub_desgloseBaseImponible"))
        text = formatRateBreakdown(rateBreakdown, RateBase);
      else if (functionName == QString::fromLatin1("flfactinfo.pub_desgloseIva"))
        text = formatRateBreakdown(rateBreakdown, RateCuota);
      else if (functionName == QString::fromLatin1("flfactinfo.pub_desgloseTotal"))
        text = formatRateBreakdown(rateBreakdown, RateTotal);
      else
        // Calling back into the QSA scripting engine for anything else
        // isn't implemented. Leaving the design-time placeholder (e.g.
        // '[lineasfacturascli.pvptotal]') makes it bleed through as
        // garbled/truncated text once laid out (it's often right-aligned
        // in a box too narrow for the raw placeholder), so show blank
        // instead.
        text = QString::null;
      break;
  }
}

// ---------------------------------------------------------------------------
// FLKutTemplate - page geometry
// ---------------------------------------------------------------------------

// Physical sizes in mm, matching QPrinter::PageSize ordering (0-based).
struct KutPageSizeMM { double w, h; };
static const KutPageSizeMM kutPageSizes[] = {
  { 210, 297 },     // A4
  { 176, 250 },     // B5
  { 215.9, 279.4 }, // Letter
  { 215.9, 355.6 }, // Legal
  { 184.1, 266.7 }, // Executive
  { 841, 1189 },    // A0
  { 594, 841 },     // A1
  { 420, 594 },     // A2
  { 297, 420 },     // A3
  { 148, 210 },     // A5
  { 105, 148 },     // A6
  { 74, 105 },      // A7
  { 52, 74 },       // A8
  { 37, 52 },       // A9
  { 1000, 1414 },   // B0
  { 707, 1000 },    // B1
  { 31, 44 },       // B10
  { 500, 707 },     // B2
  { 353, 500 },     // B3
  { 250, 353 },     // B4
  { 125, 176 },     // B6
  { 88, 125 },      // B7
  { 62, 88 },       // B8
  { 44, 62 },       // B9
  { 163, 229 },     // C5E
  { 105, 241 },     // Comm10E
  { 110, 220 },     // DLE
  { 210, 330 },     // Folio
  { 432, 279 },     // Ledger
  { 279, 432 },     // Tabloid
};
static const int kutNumPageSizes = sizeof(kutPageSizes) / sizeof(kutPageSizes[0]);

void FLKutTemplate::pagePixelSize(int &w, int &h) const
{
  const double dpi = 78.0;
  double mmW, mmH;
  if (pageSize >= 0 && pageSize < kutNumPageSizes) {
    mmW = kutPageSizes[pageSize].w;
    mmH = kutPageSizes[pageSize].h;
  } else {
    mmW = (customWidthMM > 0) ? customWidthMM : kutPageSizes[0].w;
    mmH = (customHeightMM > 0) ? customHeightMM : kutPageSizes[0].h;
  }
  int pw = (int)(mmW / 25.4 * dpi);
  int ph = (int)(mmH / 25.4 * dpi);
  if (orientation == 1) {  // Landscape
    int t = pw; pw = ph; ph = t;
  }
  w = pw;
  h = ph;
}

// ---------------------------------------------------------------------------
// FLKutTemplate - XML parsing
// ---------------------------------------------------------------------------

void FLKutTemplate::parseLabelAttributes(const QDomElement &el, FLKutLabel &obj)
{
  obj.text = el.attribute("Text").stripWhiteSpace();
  obj.x = el.attribute("X").toInt();
  obj.y = el.attribute("Y").toInt();
  obj.w = el.attribute("Width").toInt();
  obj.h = el.attribute("Height").toInt();

  QString bg = el.attribute("BackgroundColor");
  if (bg.upper() == "NOCOLOR") {
    obj.transparent = true;
    obj.backgroundColor = Qt::white;
  } else if (!bg.isEmpty()) {
    FLKutObject::setRGB(obj.backgroundColor, bg);
  }
  FLKutObject::setRGB(obj.foregroundColor, el.attribute("ForegroundColor"));
  FLKutObject::setRGB(obj.borderColor, el.attribute("BorderColor"));

  if (el.hasAttribute("BorderWidth"))
    obj.borderWidth = el.attribute("BorderWidth").toInt();
  if (el.hasAttribute("BorderStyle"))
    obj.borderStyle = el.attribute("BorderStyle").toInt();
  if (el.hasAttribute("BorderRadius"))
    obj.borderRadius = el.attribute("BorderRadius").toInt();

  if (el.hasAttribute("FontFamily"))
    obj.fontFamily = el.attribute("FontFamily");
  if (el.hasAttribute("FontSize"))
    obj.fontSize = el.attribute("FontSize").toDouble();
  if (el.hasAttribute("FontWeight"))
    obj.fontWeight = el.attribute("FontWeight").toInt();
  if (el.hasAttribute("FontItalic"))
    obj.fontItalic = el.attribute("FontItalic").toInt() != 0;

  if (el.hasAttribute("HAlignment"))
    obj.hAlignment = el.attribute("HAlignment").toInt();
  if (el.hasAttribute("VAlignment"))
    obj.vAlignment = el.attribute("VAlignment").toInt();
  if (el.hasAttribute("WordWrap"))
    obj.wordWrap = el.attribute("WordWrap").toInt() != 0;
  if (el.hasAttribute("ChangeHeight"))
    obj.changeHeight = el.attribute("ChangeHeight").toInt() != 0;
  if (el.hasAttribute("DrawAtBottom"))
    obj.drawAtBottom = el.attribute("DrawAtBottom").toInt() != 0;
  if (el.hasAttribute("AdjustFontSize"))
    obj.adjustFontSize = el.attribute("AdjustFontSize").toInt() == 1;
  if (el.hasAttribute("ObjectId"))
    obj.objectId = el.attribute("ObjectId").toInt();
}

void FLKutTemplate::parseFieldAttributes(const QDomElement &el, FLKutField &obj)
{
  parseLabelAttributes(el, obj);
  obj.fieldName = el.attribute("Field");
  if (el.hasAttribute("DataType"))
    obj.fieldName_dataType = el.attribute("DataType").toInt();
  if (el.hasAttribute("DateFormat"))
    obj.dateFormat = el.attribute("DateFormat").toInt();
  if (el.hasAttribute("Precision"))
    obj.precision = el.attribute("Precision").toInt();
  if (el.hasAttribute("Currency")) {
    uint code = el.attribute("Currency").toUInt();
    obj.currency = code ? QChar(code) : QChar(8364);
  }
  if (el.hasAttribute("CommaSeparator"))
    obj.commaSeparator = el.attribute("CommaSeparator").toInt() != 0;
  if (el.hasAttribute("BlankZero"))
    obj.blankZero = el.attribute("BlankZero").toInt() != 0;
  FLKutObject::setRGB(obj.negValueColor, el.attribute("NegValueColor"));
}

void FLKutTemplate::parseChildren(const QDomElement &el, FLKutSection &sec)
{
  QDomNode n = el.firstChild();
  for (; !n.isNull(); n = n.nextSibling()) {
    if (!n.isElement())
      continue;
    QDomElement ce = n.toElement();
    QString tag = ce.tagName();

    if (tag == "Line") {
      FLKutLine *ln = new FLKutLine();
      ln->x = ce.attribute("X1").toInt();
      ln->y = ce.attribute("Y1").toInt();
      ln->x2 = ce.attribute("X2").toInt();
      ln->y2 = ce.attribute("Y2").toInt();
      FLKutObject::setRGB(ln->color, ce.attribute("Color"));
      if (ce.hasAttribute("Width"))
        ln->width = ce.attribute("Width").toInt();
      if (ce.hasAttribute("Style"))
        ln->style = ce.attribute("Style").toInt();
      if (ce.hasAttribute("ObjectId"))
        ln->objectId = ce.attribute("ObjectId").toInt();
      sec.lines.append(ln);
    } else if (tag == "Special") {
      FLKutSpecial *sp = new FLKutSpecial();
      parseLabelAttributes(ce, *sp);
      if (ce.hasAttribute("Type"))
        sp->specialType = ce.attribute("Type").toInt();
      if (ce.hasAttribute("DateFormat"))
        sp->dateFormat = ce.attribute("DateFormat").toInt();
      sec.specials.append(sp);
    } else if (tag == "CalculatedField") {
      FLKutCalcField *cf = new FLKutCalcField();
      parseFieldAttributes(ce, *cf);
      if (ce.hasAttribute("CalculationType"))
        cf->calculationType = ce.attribute("CalculationType").toInt();
      cf->functionName = ce.attribute("FunctionName");
      cf->drawAtHeader = ce.hasAttribute("DrawAtHeader");
      cf->fromGrandTotal = ce.hasAttribute("FromGrandTotal");
      sec.calcFields.append(cf);
    } else if (tag == "Label") {
      FLKutLabel *lb = new FLKutLabel();
      parseLabelAttributes(ce, *lb);
      sec.labels.append(lb);
    } else if (tag == "Field") {
      FLKutField *fd = new FLKutField();
      parseFieldAttributes(ce, *fd);
      sec.fields.append(fd);
    } else if (tag == "Picture") {
      FLKutPicture *pic = new FLKutPicture();
      pic->x = ce.attribute("X").toInt();
      pic->y = ce.attribute("Y").toInt();
      pic->w = ce.attribute("Width").toInt();
      pic->h = ce.attribute("Height").toInt();
      if (ce.hasAttribute("BackgroundColor")) {
        QString bg = ce.attribute("BackgroundColor");
        if (bg.upper() == QString::fromLatin1("NOCOLOR"))
          pic->transparent = true;
        else
          FLKutObject::setRGB(pic->backgroundColor, bg);
      } else {
        pic->transparent = true;
      }
      if (ce.hasAttribute("BorderWidth"))
        pic->borderWidth = ce.attribute("BorderWidth").toInt();
      if (ce.hasAttribute("KeepAspectRatio"))
        pic->keepAspectRatio = ce.attribute("KeepAspectRatio").toInt() != 0;
      // A relative Source (no leading '/') resolves against AQ_DATA/images,
      // same as the rest of this engine's static assets - an absolute path
      // is used as given.
      QString src = ce.attribute("Source");
      if (!src.isEmpty() && QFileInfo(src).isRelative())
        src = AQ_DATA + QString::fromLatin1("/images/") + src;
      pic->source = src;
      sec.pictures.append(pic);
    }
  }
}

void FLKutTemplate::parseSectionAttributes(const QDomElement &el, FLKutSection &sec)
{
  if (el.hasAttribute("Height"))
    sec.height = el.attribute("Height").toInt();
  if (el.hasAttribute("PrintFrequency"))
    sec.printFrequency = el.attribute("PrintFrequency").toInt();
  parseChildren(el, sec);
}

void FLKutTemplate::parseDetailAttributes(const QDomElement &el, FLKutSection &sec)
{
  if (el.hasAttribute("DrawIf"))
    sec.drawIf = el.attribute("DrawIf");
  if (el.hasAttribute("NewPage"))
    sec.newPage = el.attribute("NewPage").upper() == "TRUE";
  if (el.hasAttribute("PlaceAtBottom"))
    sec.placeAtBottom = el.attribute("PlaceAtBottom").upper() == "TRUE";

  if (el.hasAttribute("Height"))
    sec.height = el.attribute("Height").toInt();
  if (el.hasAttribute("Level"))
    sec.level = el.attribute("Level").toInt();
  else
    sec.level = 0;
  // DrawIf is (re)read unconditionally here too, matching the original
  // engine, so plain <Detail> (no setDetMiscAttributes call) still honors it.
  if (el.hasAttribute("DrawIf"))
    sec.drawIf = el.attribute("DrawIf");

  QString colsStr = el.attribute("Cols");
  sec.cols = colsStr.isEmpty() ? 1 : colsStr.toInt();
  if (sec.cols < 1)
    sec.cols = 1;

  parseChildren(el, sec);
}

bool FLKutTemplate::parse(const QDomDocument &doc)
{
  QDomElement root;
  QDomNode n = doc.firstChild();
  for (; !n.isNull(); n = n.nextSibling()) {
    if (n.isElement() && n.toElement().tagName() == "KugarTemplate") {
      root = n.toElement();
      break;
    }
  }
  if (root.isNull())
    return false;

  if (root.hasAttribute("PageSize"))
    pageSize = root.attribute("PageSize").toInt();
  if (root.hasAttribute("PageOrientation"))
    orientation = root.attribute("PageOrientation").toInt();
  if (root.hasAttribute("TopMargin"))
    topMargin = root.attribute("TopMargin").toInt();
  if (root.hasAttribute("BottomMargin"))
    bottomMargin = root.attribute("BottomMargin").toInt();
  if (root.hasAttribute("LeftMargin"))
    leftMargin = root.attribute("LeftMargin").toInt();
  if (root.hasAttribute("RightMargin"))
    rightMargin = root.attribute("RightMargin").toInt();
  if (root.hasAttribute("CustomWidthMM"))
    customWidthMM = root.attribute("CustomWidthMM").toInt();
  if (root.hasAttribute("CustomHeightMM"))
    customHeightMM = root.attribute("CustomHeightMM").toInt();
  if (root.hasAttribute("SinCopia"))
    singleCopy = root.attribute("SinCopia").toInt() != 0;

  int pw, ph;
  pagePixelSize(pw, ph);

  n = root.firstChild();
  for (; !n.isNull(); n = n.nextSibling()) {
    if (!n.isElement())
      continue;
    QDomElement ce = n.toElement();
    QString tag = ce.tagName();

    if (tag == "ReportHeader") {
      reportHeader.printFrequency = FLKutSection::FirstPage;
      parseSectionAttributes(ce, reportHeader);
      reportHeader.width = pw - leftMargin - rightMargin;
    } else if (tag == "PageHeader") {
      pageHeader.printFrequency = FLKutSection::EveryPage;
      parseSectionAttributes(ce, pageHeader);
      pageHeader.width = pw - leftMargin - rightMargin;
    } else if (tag == "PageFooter") {
      pageFooter.printFrequency = FLKutSection::EveryPage;
      parseSectionAttributes(ce, pageFooter);
      pageFooter.width = pw - leftMargin - rightMargin;
    } else if (tag == "ReportFooter") {
      reportFooter.printFrequency = FLKutSection::LastPage;
      parseSectionAttributes(ce, reportFooter);
      reportFooter.width = pw - leftMargin - rightMargin;
    } else if (tag == "DetailHeader") {
      FLKutSection *s = new FLKutSection();
      parseDetailAttributes(ce, *s);
      s->width = pw - leftMargin - rightMargin;
      detailHeaders.append(s);
    } else if (tag == "DetailFooter") {
      FLKutSection *s = new FLKutSection();
      parseDetailAttributes(ce, *s);
      s->width = pw - leftMargin - rightMargin;
      detailFooters.append(s);
    } else if (tag == "Detail") {
      FLKutSection *s = new FLKutSection();
      parseDetailAttributes(ce, *s);
      float cols = (float)s->cols;
      s->width = (int)ceil((pw - leftMargin - rightMargin) / cols);
      details.append(s);
    } else if (tag == "AddOnHeader") {
      FLKutSection *s = new FLKutSection();
      parseDetailAttributes(ce, *s);
      s->width = pw - leftMargin - rightMargin;
      addOnHeaders.append(s);
    } else if (tag == "AddOnFooter") {
      FLKutSection *s = new FLKutSection();
      parseDetailAttributes(ce, *s);
      s->width = pw - leftMargin - rightMargin;
      addOnFooters.append(s);
    }
  }

  return true;
}
