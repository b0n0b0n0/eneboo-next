/***************************************************************************
 FLKutTemplate.h
 -------------------
 Independent reimplementation of the Kugar ".kut" report template object
 model and XML parser. Does not use or link against anything in
 src/kugar/ - reports render straight to PDF (see FLKutRenderer) instead
 of through Kugar's interactive MReportViewer widget.

 Schema and semantics follow the same KugarTemplate XML format the
 original Kugar-based reports already use, so existing ".kut" templates
 keep working unmodified.
 ***************************************************************************/

#ifndef FLKUTTEMPLATE_H
#define FLKUTTEMPLATE_H

#include <qstring.h>
#include <qcolor.h>
#include <qfont.h>
#include <qptrlist.h>
#include <qvaluelist.h>
#include <qdom.h>
#include <qpainter.h>
#include <qrect.h>
#include <qdatetime.h>
#include <qpixmap.h>
#include <qimage.h>
#include <qstringlist.h>
#include <qmap.h>

#include "FLKutFreeType.h"

/** Oversampling factor used for every Androgyne (FreeType) text render,
    sharp enough to survive the 78->72 dpi device scale without looking
    soft once embedded in the PDF. */
static const int ANDROGYNE_OVERSAMPLE = 3;

/** Word-wraps `text` for Androgyne rendering: greedily packs
    whitespace-separated words into lines no wider than `maxWidthPx`
    (same device-pixel scale as FLKutObject::w/h). Mirrors Qt::WordBreak's
    word-level wrapping (no mid-word breaks), which is all the report
    templates' wrapped fields (article descriptions, the legal
    disclaimer) need.

    Breaks at 92% of maxWidthPx rather than the full width: some
    templates place the next column's field a little inside this field's
    own nominal width (relying on normal word-wrap never actually
    reaching that far), so a line measured as "just barely fits" can
    still get its tail painted over by that neighboring field's opaque
    background, drawn afterwards. This margin keeps ordinary wrapped
    text comfortably clear of that edge. */
/** Word-wraps a single paragraph (no embedded newlines) - the actual
    greedy-fit logic; see androgyneWrapLines() below for the public,
    newline-aware entry point. */
static QStringList androgyneWrapParagraph(const QString &fontFile, const QString &text,
                                           int pixelHeight, int fitThreshold)
{
  QStringList lines;
  QStringList words = QStringList::split(QString::fromLatin1(" "), text);
  QString line;
  for (QStringList::ConstIterator it = words.begin(); it != words.end(); ++it) {
    QString candidate = line.isEmpty() ? *it : line + QString::fromLatin1(" ") + *it;
    int width = 0, ascent = 0, descent = 0;
    bool fits = FLKutFreeType::measureText(fontFile, candidate, pixelHeight, width, ascent, descent)
                && width <= fitThreshold;
    if (!fits && !line.isEmpty()) {
      lines.append(line);
      line = *it;
    } else {
      line = candidate;
    }
  }
  if (!line.isEmpty())
    lines.append(line);
  if (lines.isEmpty() && !text.isEmpty())
    lines.append(text);
  return lines;
}

static QStringList androgyneWrapLines(const QString &fontFile, const QString &text,
                                       int pixelHeight, int maxWidthPx)
{
  int fitThreshold = (int)(maxWidthPx * ANDROGYNE_OVERSAMPLE * 0.92);
  // Explicit newlines (e.g. a computed multi-row VAT breakdown, one rate
  // per line) are a hard break the caller asked for; word-wrap each
  // resulting paragraph independently rather than treating the whole
  // string as one, since the '\n' character itself has no glyph to wrap
  // around.
  QStringList paragraphs = QStringList::split(QString::fromLatin1("\n"), text, true);
  if (paragraphs.count() <= 1)
    return androgyneWrapParagraph(fontFile, text, pixelHeight, fitThreshold);
  QStringList lines;
  for (QStringList::ConstIterator it = paragraphs.begin(); it != paragraphs.end(); ++it)
    lines += androgyneWrapParagraph(fontFile, *it, pixelHeight, fitThreshold);
  return lines;
}

/** Base geometry/appearance shared by every drawable .kut object. */
class FLKutObject
{
public:
  FLKutObject() :
    x(0), y(0), w(0), h(0),
    backgroundColor(Qt::white), transparent(false),
    foregroundColor(Qt::black),
    borderColor(Qt::black), borderWidth(0), borderStyle(1), borderRadius(0),
    fontFamily(QString::fromLatin1("Helvetica")), fontSize(10.0),
    fontWeight(QFont::Normal), fontItalic(false), objectId(0)
  {}
  virtual ~FLKutObject() {}

  int x, y, w, h;
  QColor backgroundColor;
  bool transparent;
  QColor foregroundColor;
  QColor borderColor;
  int borderWidth;
  int borderStyle;  // Qt::PenStyle
  int borderRadius;
  QString fontFamily;
  double fontSize;
  int fontWeight;
  bool fontItalic;
  int objectId;

  QFont makeFont() const {
    QFont f(fontFamily, (int)fontSize, fontWeight, fontItalic);
    return f;
  }

  /** Fills the background (unless transparent) and strokes the border, in a
      painter already translated so (0,0) is this object's top-left. */
  void drawBase(QPainter &p) const {
    // A field with Width='0' in the .kut (several report templates use
    // this for a CallFunction field whose value is never actually
    // rendered, just reserving a data slot) should paint nothing: the
    // QPainter::fillRect(0,0,0,h,...) call below is a degenerate,
    // zero-area rectangle, but Ghostscript's PostScript rasterizer draws
    // it as a thin visible hairline instead of nothing, so guard it
    // explicitly rather than relying on that fill being a no-op.
    if (!transparent && w > 0 && h > 0)
      p.fillRect(0, 0, w, h, backgroundColor);
    if (borderWidth > 0 && borderStyle != Qt::NoPen) {
      QPen pen(borderColor, borderWidth, (Qt::PenStyle)borderStyle);
      p.setPen(pen);
      p.setBrush(Qt::NoBrush);
      if (borderRadius > 0)
        p.drawRoundRect(0, 0, w, h, borderRadius, borderRadius);
      else
        p.drawRect(0, 0, w, h);
    }
  }

  static void setRGB(QColor &c, const QString &rgb) {
    if (rgb.isEmpty())
      return;
    if (rgb.upper() == QString::fromLatin1("NOCOLOR"))
      return;
    int p1 = rgb.find(',');
    int p2 = rgb.findRev(',');
    if (p1 < 0 || p2 <= p1)
      return;
    int r = rgb.left(p1).toInt();
    int g = rgb.mid(p1 + 1, p2 - p1 - 1).toInt();
    int b = rgb.mid(p2 + 1).toInt();
    c.setRgb(r, g, b);
  }
};

class FLKutLine : public FLKutObject
{
public:
  FLKutLine() : x2(0), y2(0), color(Qt::black), width(0), style(1) {}
  int x2, y2;
  QColor color;
  int width;
  int style;

  void draw(QPainter &p) const {
    QPen pen(color, width, (Qt::PenStyle)style);
    p.setPen(pen);
    p.drawLine(0, 0, x2 - x, y2 - y);
  }
};

class FLKutLabel : public FLKutObject
{
public:
  enum HAlignment { HLeft = 0, HCenter = 1, HRight = 2 };
  enum VAlignment { VTop = 0, VMiddle = 1, VBottom = 2 };

  FLKutLabel() :
    hAlignment(HLeft), vAlignment(VTop), wordWrap(false),
    changeHeight(false), drawAtBottom(false), adjustFontSize(false)
  {}
  virtual ~FLKutLabel() {}

  QString text;
  int hAlignment;
  int vAlignment;
  bool wordWrap;
  bool changeHeight;
  bool drawAtBottom;
  bool adjustFontSize;

  int textFlags() const {
    int tf = 0;
    switch (hAlignment) {
      case HCenter: tf |= Qt::AlignHCenter; break;
      case HRight:  tf |= Qt::AlignRight;   break;
      default:      tf |= Qt::AlignLeft;    break;
    }
    switch (vAlignment) {
      case VMiddle: tf |= Qt::AlignVCenter; break;
      case VBottom: tf |= Qt::AlignBottom;  break;
      default:      tf |= Qt::AlignTop;     break;
    }
    if (wordWrap)
      tf |= Qt::WordBreak;
    return tf;
  }

  /** Extra height needed for word-wrapped/changeHeight text beyond the
      declared h, or 0 if none. */
  virtual int calcHeight(QPainter &p) const {
    if (!changeHeight)
      return 0;
    if (wordWrap && !text.stripWhiteSpace().isEmpty()) {
      QString fontFile = FLKutFreeType::fontFileForFamily(fontFamily);
      if (!fontFile.isEmpty()) {
        int pixelHeight = (int)(fontSize * (78.0 / 72.0) * ANDROGYNE_OVERSAMPLE + 0.5);
        if (pixelHeight > 0) {
          QStringList lines = androgyneWrapLines(fontFile, text.stripWhiteSpace(), pixelHeight, w);
          int width = 0, ascent = 0, descent = 0;
          if (!lines.isEmpty() &&
              FLKutFreeType::measureText(fontFile, lines.first(), pixelHeight, width, ascent, descent)) {
            int lineHeight = (ascent + descent) / ANDROGYNE_OVERSAMPLE;
            int needed = lineHeight * (int)lines.count();
            return (needed > h) ? needed : 0;
          }
        }
      }
    }
    p.setFont(makeFont());
    QRect br = p.boundingRect(0, 0, w, h, textFlags(), text);
    return (br.height() > h) ? br.height() : 0;
  }

  /** Draws this label at the current painter translation; returns the
      modified height if changeHeight grew it, else 0. */
  virtual int draw(QPainter &p) const {
    int modHeight = 0;
    int drawH = h;
    QFont f(makeFont());
    if (adjustFontSize && !wordWrap && !changeHeight) {
      p.setFont(f);
      int tw = p.fontMetrics().width(text);
      if (tw > w && tw > 0) {
        double factor = (double)w / (double)tw;
        f.setPointSizeFloat(f.pointSizeFloat() * factor);
      }
    }
    // Custom display fonts (e.g. Androgyne): Qt3's own font system here
    // can't load an arbitrary installed OTF/TTF by family name (plain X11
    // core fonts, no Xft/fontconfig), so FontFamily='Androgyne' alone
    // would silently fall back to a default font. Rasterize it ourselves
    // via FreeType instead - both the single-line case and, below,
    // wordWrap fields (article descriptions) via androgyneWrapLines();
    // only text with no Androgyne font mapping falls through to the
    // normal Qt text path.
    QString androgyneFontFile;
    int androgynePixelHeight = 0;
    QStringList androgyneLines;
    int androgyneLineHeight = 0;
    if (!text.stripWhiteSpace().isEmpty()) {
      androgyneFontFile = FLKutFreeType::fontFileForFamily(fontFamily);
      if (!androgyneFontFile.isEmpty()) {
        androgynePixelHeight = (int)(fontSize * (78.0 / 72.0) * ANDROGYNE_OVERSAMPLE + 0.5);
        if (androgynePixelHeight <= 0) {
          androgyneFontFile = QString::null;
        } else if (wordWrap) {
          androgyneLines = androgyneWrapLines(androgyneFontFile, text.stripWhiteSpace(),
                                               androgynePixelHeight, w);
          int width = 0, ascent = 0, descent = 0;
          if (!androgyneLines.isEmpty() &&
              FLKutFreeType::measureText(androgyneFontFile, androgyneLines.first(),
                                          androgynePixelHeight, width, ascent, descent)) {
            androgyneLineHeight = (ascent + descent) / ANDROGYNE_OVERSAMPLE;
          } else {
            androgyneFontFile = QString::null;
          }
        }
      }
    }

    if (changeHeight) {
      if (!androgyneFontFile.isEmpty() && wordWrap && androgyneLineHeight > 0) {
        int needed = androgyneLineHeight * (int)androgyneLines.count();
        if (needed > drawH) {
          drawH = needed;
          modHeight = drawH;
        }
      } else {
        p.setFont(f);
        QRect br = p.boundingRect(0, 0, w, drawH, textFlags(), text);
        if (br.height() > drawH) {
          drawH = br.height();
          modHeight = drawH;
        }
      }
    }
    drawBase(p);

    if (!androgyneFontFile.isEmpty() && !wordWrap) {
      QImage img;
      QColor bg = transparent ? Qt::white : backgroundColor;
      if (FLKutFreeType::renderText(androgyneFontFile, text.stripWhiteSpace(),
                                     androgynePixelHeight, foregroundColor, bg, img)) {
        double dw = (double)img.width() / ANDROGYNE_OVERSAMPLE;
        double dh = (double)img.height() / ANDROGYNE_OVERSAMPLE;
        double dx, dy;
        switch (hAlignment) {
          case HCenter: dx = (w - dw) / 2.0; break;
          case HRight:  dx = w - dw;         break;
          default:      dx = 0.0;            break;
        }
        switch (vAlignment) {
          case VMiddle: dy = (drawH - dh) / 2.0; break;
          case VBottom: dy = drawH - dh;         break;
          default:      dy = 0.0;                break;
        }
        QPixmap pm;
        pm.convertFromImage(img);
        p.drawPixmap(QRect((int)dx, (int)dy, (int)(dw + 0.5), (int)(dh + 0.5)), pm);
        return modHeight;
      }
    } else if (!androgyneFontFile.isEmpty() && wordWrap && androgyneLineHeight > 0) {
      QColor bg = transparent ? Qt::white : backgroundColor;
      int totalTextH = androgyneLineHeight * (int)androgyneLines.count();
      double y;
      switch (vAlignment) {
        case VMiddle: y = (drawH - totalTextH) / 2.0; break;
        case VBottom: y = drawH - totalTextH;         break;
        default:      y = 0.0;                        break;
      }
      for (QStringList::ConstIterator it = androgyneLines.begin(); it != androgyneLines.end(); ++it) {
        QImage img;
        if (FLKutFreeType::renderText(androgyneFontFile, *it, androgynePixelHeight,
                                       foregroundColor, bg, img)) {
          double dw = (double)img.width() / ANDROGYNE_OVERSAMPLE;
          double dh = (double)img.height() / ANDROGYNE_OVERSAMPLE;
          double dx;
          switch (hAlignment) {
            case HCenter: dx = (w - dw) / 2.0; break;
            case HRight:  dx = w - dw;         break;
            default:      dx = 0.0;            break;
          }
          QPixmap pm;
          pm.convertFromImage(img);
          p.drawPixmap(QRect((int)dx, (int)y, (int)(dw + 0.5), (int)(dh + 0.5)), pm);
        }
        y += androgyneLineHeight;
      }
      return modHeight;
    }

    p.setFont(f);
    p.setPen(foregroundColor);
    p.drawText(0, 0, w, drawH, textFlags(), text);
    return modHeight;
  }
};

class FLKutField : public FLKutLabel
{
public:
  enum DataType {
    String = 0, Integer = 1, Float = 2, Date = 3,
    Currency = 4, Pixmap = 5, Codbar = 6, Bool = 7,
    // Not part of Kugar's original DataType set (same kind of deliberate
    // small extension as Picture, see FLKutPicture above): a real QR code
    // (FLQrCode), distinct from the pre-existing, still-unimplemented
    // Codbar (a linear/other barcode symbology, not a QR) so that adding
    // this doesn't change the behaviour of any existing Codbar field in a
    // template (e.g. i_facturascli.kut already has one, bound to
    // facturascli.codigo, that was never meant to be a QR).
    QRCode = 8
  };

  FLKutField() :
    fieldName_dataType(String), dateFormat(9), precision(2),
    currency(8364), commaSeparator(false), blankZero(false),
    negValueColor(Qt::red)
  {}

  QString fieldName;
  int fieldName_dataType;  // DataType
  int dateFormat;
  int precision;
  QChar currency;
  bool commaSeparator;
  bool blankZero;
  QColor negValueColor;

  /** Formats a raw (string) data value per this field's DataType and sets
      text + foreground color (negative-value coloring) accordingly. */
  void setValueFromData(const QString &raw);

  /** QRCode fields draw their text (set by setValueFromData() to the raw
      value, e.g. a QR URL) as a QR code via FLQrCode - vectorial
      p.fillRect()-style modules, never rasterized through a QPixmap/QImage
      (see the -dColorImageFilter comment in FLKutRenderer.cpp for why).
      Every other DataType (Codbar included - still unimplemented, left as
      before) keeps FLKutLabel's own text drawing unchanged. Defined in
      FLKutTemplate.cpp (needs FLQrCode). */
  int draw(QPainter &p) const;
};

class FLKutCalcField : public FLKutField
{
public:
  enum CalculationType {
    Count = 0, Sum = 1, Average = 2, Variance = 3,
    StandardDeviation = 4, NoOperation = 5, CallFunction = 6
  };

  FLKutCalcField() : calculationType(NoOperation), drawAtHeader(false),
    fromGrandTotal(false), sectionIndex(-1) {}

  int calculationType;
  bool drawAtHeader;
  bool fromGrandTotal;
  int sectionIndex;
  QString functionName;

  /** Running accumulator for this calc field's current group/report scope.
      Reset with resetAccumulator() at the start of each level cycle (or
      once for the report-wide grand total); fed one value per matching
      data row via accumulate()/accumulateString(); consumed by
      setCalculatedValue() when the owning band is drawn. */
  QValueList<double> runningValues;
  QString lastStringValue;

  /** Per-IVA-rate running base (taxable amount) totals, keyed by the rate
      percentage - fed by FLKutRenderer::feedAccumulators() for the known
      FunctionName values below from each lineasfacturascli row's own
      iva/pvptotal attributes (never through fieldName/accumulate(), since
      these CallFunction fields aren't bound to a single field). Used to
      render the per-rate VAT breakdown ourselves (QSA callbacks aren't
      implemented) for FunctionName one of: pub_porIVA (lists the rates),
      pub_desgloseBaseImponible (lists each rate's base),
      pub_desgloseIva (lists each rate's cuota = base*rate/100),
      pub_desgloseTotal (lists each rate's base+cuota). Recargo de
      equivalencia isn't included - no per-line surcharge rate is exposed
      to the report, only the invoice-wide facturascli.totalrecargo. */
  QMap<double, double> rateBreakdown;

  void resetAccumulator() {
    runningValues.clear();
    lastStringValue = QString::null;
    rateBreakdown.clear();
  }
  void accumulate(double v) {
    runningValues.append(v);
  }
  void accumulateString(const QString &s) {
    lastStringValue = s;
  }
  void accumulateRate(double rate, double base) {
    rateBreakdown[rate] += base;
  }

  /** Formats the current runningValues/lastStringValue per
      calculationType and sets text/foreground accordingly. */
  void setCalculatedValue();
};

class FLKutSpecial : public FLKutLabel
{
public:
  enum SpecialType { SpecDate = 0, SpecPageNumber = 1 };

  FLKutSpecial() : specialType(SpecDate), dateFormat(9) {}

  int specialType;
  int dateFormat;

  /** Sets text from the report's current date/page number, per
      specialType - mirrors Kugar's MReportSection::draw() setting each
      MSpecialObject's text just before drawing it. Defined in
      FLKutTemplate.cpp (needs the date-formatting table). */
  void setSpecialValue(const QDate &reportDate, int pageNumber);
};

/** A fixed, data-independent image (e.g. a letterhead/logo graphic).
    Not part of the original Kugar ".kut" schema - genuine Kugar templates
    only ever get an image onto the page via a Field/CalculatedField of
    DataType=Pixmap bound to a record, which is always per-row/dynamic.
    <Picture Source="..."> is a deliberate small extension of this
    from-scratch engine for static artwork that repeats on every page
    (ReportHeader/PageHeader is the natural place for it), resolved and
    cached by FLKutRenderer, which is why draw() takes the already-loaded
    QPixmap rather than loading Source itself. */
class FLKutPicture : public FLKutObject
{
public:
  FLKutPicture() : keepAspectRatio(true), loaded_(false) {}

  QString source;
  bool keepAspectRatio;

  void draw(QPainter &p) const {
    drawBase(p);
    if (!loaded_) {
      // Loaded once per FLKutPicture instance (i.e. once per template
      // parse, not once per page/draw call) and kept here for the life
      // of the report, even though the same band - and so this same
      // picture - is drawn again on every page.
      pixmap_.load(source);
      loaded_ = true;
    }
    if (pixmap_.isNull() || w <= 0 || h <= 0)
      return;
    if (!keepAspectRatio) {
      p.drawPixmap(QRect(0, 0, w, h), pixmap_);
      return;
    }
    double sx = (double)w / (double)pixmap_.width();
    double sy = (double)h / (double)pixmap_.height();
    double s = sx < sy ? sx : sy;
    int dw = (int)(pixmap_.width() * s);
    int dh = (int)(pixmap_.height() * s);
    p.drawPixmap(QRect((w - dw) / 2, (h - dh) / 2, dw, dh), pixmap_);
  }

private:
  mutable QPixmap pixmap_;
  mutable bool loaded_;
};

/** One report band (ReportHeader, PageHeader, Detail, DetailHeader,
    DetailFooter, PageFooter, ReportFooter). */
class FLKutSection
{
public:
  enum PrintFrequency { FirstPage = 0, EveryPage = 1, LastPage = 2 };

  FLKutSection() :
    height(1), width(584), level(-1), printFrequency(EveryPage),
    newPage(false), placeAtBottom(false), cols(1)
  {
    lines.setAutoDelete(true);
    labels.setAutoDelete(true);
    specials.setAutoDelete(true);
    fields.setAutoDelete(true);
    calcFields.setAutoDelete(true);
    pictures.setAutoDelete(true);
  }

  int height;
  int width;
  int level;
  int printFrequency;
  QString drawIf;
  bool newPage;
  bool placeAtBottom;
  int cols;

  QPtrList<FLKutLine> lines;
  QPtrList<FLKutLabel> labels;
  QPtrList<FLKutSpecial> specials;
  QPtrList<FLKutField> fields;
  QPtrList<FLKutCalcField> calcFields;
  QPtrList<FLKutPicture> pictures;

  bool exists() const {
    return height > 0 || !lines.isEmpty() || !labels.isEmpty() ||
           !specials.isEmpty() || !fields.isEmpty() || !calcFields.isEmpty() ||
           !pictures.isEmpty();
  }

  /** Whether this band should be skipped for the given data record,
      per its DrawIf attribute. */
  bool mustBeDrawed(const QDomElement &record) const {
    if (drawIf.isEmpty())
      return true;
    QString value = record.attribute(drawIf);
    if (value.isEmpty() || value == QString::fromLatin1("false"))
      return false;
    bool ok = true;
    float f = value.toFloat(&ok);
    if (ok && f == 0)
      return false;
    return true;
  }

  /** Effective height considering any dynamic (word-wrap/changeHeight)
      growth of its labels/fields/calc fields. */
  int dynamicHeight(QPainter &p) const {
    int newH = height;
    QPtrListIterator<FLKutLabel> itl(labels);
    for (FLKutLabel *l; (l = itl.current()); ++itl) {
      int mh = l->calcHeight(p);
      if (mh && l->y + mh > newH)
        newH = l->y + mh;
    }
    QPtrListIterator<FLKutField> itf(fields);
    for (FLKutField *f; (f = itf.current()); ++itf) {
      int mh = f->calcHeight(p);
      if (mh && f->y + mh > newH)
        newH = f->y + mh;
    }
    QPtrListIterator<FLKutCalcField> itc(calcFields);
    for (FLKutCalcField *c; (c = itc.current()); ++itc) {
      if (c->drawAtHeader)
        continue;
      int mh = c->calcHeight(p);
      if (mh && c->y + mh > newH)
        newH = c->y + mh;
    }
    return newH;
  }

  /** Draws every object in this band at the given page offset. Returns
      the (possibly grown) effective height used. reportDate/pageNumber
      feed any Special (date/page-number) objects in this band, matching
      Kugar's MReportSection::draw(). */
  int draw(QPainter &p, int xoffset, int yoffset,
           const QDate &reportDate = QDate(), int pageNumber = 0) const {
    int newH = height;
    QPtrListIterator<FLKutPicture> itPic(pictures);
    for (FLKutPicture *pic; (pic = itPic.current()); ++itPic) {
      p.save();
      p.translate(xoffset + pic->x, yoffset + pic->y);
      pic->draw(p);
      p.restore();
    }
    QPtrListIterator<FLKutLine> itLine(lines);
    for (FLKutLine *ln; (ln = itLine.current()); ++itLine) {
      p.save();
      p.translate(xoffset + ln->x, yoffset + ln->y);
      ln->draw(p);
      p.restore();
    }
    QPtrListIterator<FLKutLabel> itLabel(labels);
    for (FLKutLabel *lb; (lb = itLabel.current()); ++itLabel) {
      int yPos = lb->drawAtBottom ? newH - lb->h : lb->y;
      p.save();
      p.translate(xoffset + lb->x, yoffset + yPos);
      int mh = lb->draw(p);
      p.restore();
      if (mh && lb->y + mh > newH)
        newH = lb->y + mh;
    }
    QPtrListIterator<FLKutCalcField> itCalc(calcFields);
    for (FLKutCalcField *cf; (cf = itCalc.current()); ++itCalc) {
      if (cf->drawAtHeader)
        continue;
      int yPos = cf->drawAtBottom ? newH - cf->h : cf->y;
      p.save();
      p.translate(xoffset + cf->x, yoffset + yPos);
      int mh = cf->draw(p);
      p.restore();
      if (mh && cf->y + mh > newH)
        newH = cf->y + mh;
    }
    QPtrListIterator<FLKutSpecial> itSpec(specials);
    for (FLKutSpecial *sp; (sp = itSpec.current()); ++itSpec) {
      sp->setSpecialValue(reportDate, pageNumber);
      int yPos = sp->drawAtBottom ? newH - sp->h : sp->y;
      p.save();
      p.translate(xoffset + sp->x, yoffset + yPos);
      sp->draw(p);
      p.restore();
    }
    QPtrListIterator<FLKutField> itField(fields);
    for (FLKutField *fd; (fd = itField.current()); ++itField) {
      int yPos = fd->drawAtBottom ? newH - fd->h : fd->y;
      p.save();
      p.translate(xoffset + fd->x, yoffset + yPos);
      int mh = fd->draw(p);
      p.restore();
      if (mh && fd->y + mh > newH)
        newH = fd->y + mh;
    }
    return newH;
  }

  /** Draws only the header-flagged calculated fields (used to repeat
      running subtotals at the top of a page - see FLKutRenderer). */
  void drawHeaderCalcFields(QPainter &p, int xoffset, int yoffset) const {
    QPtrListIterator<FLKutCalcField> itCalc(calcFields);
    for (FLKutCalcField *cf; (cf = itCalc.current()); ++itCalc) {
      if (!cf->drawAtHeader)
        continue;
      p.save();
      p.translate(xoffset + cf->x, yoffset + cf->y);
      cf->draw(p);
      p.restore();
    }
  }
};

/** A fully parsed .kut template: page setup plus every band. */
class FLKutTemplate
{
public:
  FLKutTemplate() :
    pageSize(0), orientation(0),
    topMargin(0), bottomMargin(0), leftMargin(0), rightMargin(0),
    customWidthMM(0), customHeightMM(0), singleCopy(false)
  {
    detailHeaders.setAutoDelete(true);
    details.setAutoDelete(true);
    detailFooters.setAutoDelete(true);
    addOnHeaders.setAutoDelete(true);
    addOnFooters.setAutoDelete(true);
  }

  int pageSize;        // QPrinter::PageSize
  int orientation;      // QPrinter::Orientation
  int topMargin, bottomMargin, leftMargin, rightMargin;
  int customWidthMM, customHeightMM;
  /** SinCopia='1' on the root element: skip the automatic second,
      "COPIA"-watermarked pass renderReportToPdf() otherwise always adds
      (see FLKutRenderer::renderToPdf's withCopy). Meant for small labels,
      where a second physical sticker just to say "COPIA" wastes stock -
      every other report keeps today's default (both copies) unless it
      opts out the same way. */
  bool singleCopy;

  FLKutSection reportHeader;
  FLKutSection pageHeader;
  FLKutSection pageFooter;
  FLKutSection reportFooter;

  QPtrList<FLKutSection> detailHeaders;
  QPtrList<FLKutSection> details;
  QPtrList<FLKutSection> detailFooters;
  /** Redraw-on-continuation-page variants of DetailHeader/DetailFooter,
      shown instead of/alongside them when a group's rows span a page
      break (see FLKutRenderer::drawAddOnHeaderNow/drawAddOnFooterNow). */
  QPtrList<FLKutSection> addOnHeaders;
  QPtrList<FLKutSection> addOnFooters;

  FLKutSection *findByLevel(QPtrList<FLKutSection> &list, int level) const {
    QPtrListIterator<FLKutSection> it(list);
    for (FLKutSection *s; (s = it.current()); ++it) {
      if (s->level == level)
        return s;
    }
    return 0;
  }
  FLKutSection *findDetail(int level) const {
    return findByLevel(const_cast<QPtrList<FLKutSection>&>(details), level);
  }
  FLKutSection *findDetailHeader(int level) const {
    return findByLevel(const_cast<QPtrList<FLKutSection>&>(detailHeaders), level);
  }
  FLKutSection *findDetailFooter(int level) const {
    return findByLevel(const_cast<QPtrList<FLKutSection>&>(detailFooters), level);
  }
  FLKutSection *findAddOnHeader(int level) const {
    return findByLevel(const_cast<QPtrList<FLKutSection>&>(addOnHeaders), level);
  }
  FLKutSection *findAddOnFooter(int level) const {
    return findByLevel(const_cast<QPtrList<FLKutSection>&>(addOnFooters), level);
  }

  /** Page width/height in .kut units (78 units-per-inch reference). */
  void pagePixelSize(int &w, int &h) const;

  /** Parses a <KugarTemplate> document. Returns false on malformed input. */
  bool parse(const QDomDocument &doc);

private:
  void parseSectionAttributes(const QDomElement &el, FLKutSection &sec);
  void parseDetailAttributes(const QDomElement &el, FLKutSection &sec);
  void parseChildren(const QDomElement &el, FLKutSection &sec);
  void parseLabelAttributes(const QDomElement &el, FLKutLabel &obj);
  void parseFieldAttributes(const QDomElement &el, FLKutField &obj);
};

#endif
