/***************************************************************************
 FLKutFreeType.h
 -------------------
 Minimal single-line text rasterizer for the .kut report engine, used for
 custom display fonts (e.g. Androgyne) that Qt3's own font system in this
 build (plain X11 core fonts, no Xft/fontconfig - see qplatformdefs.h /
 the darwin-g++ mkspec) cannot load by family name.

 This renders straight from a .otf/.ttf file via FreeType into an RGBA
 QImage; it is not a text layout engine (no word-wrap, no multi-line) and
 is intentionally scoped to FLKutLabel::draw() in FLKutTemplate.h - it
 does not touch Qt's own font/painting pipeline, so nothing outside
 report rendering is affected.
 ***************************************************************************/

#ifndef FLKUTFREETYPE_H_
#define FLKUTFREETYPE_H_

#include <qstring.h>
#include <qcolor.h>
#include <qimage.h>

namespace FLKutFreeType {

/** Font family names this module knows how to rasterize itself, mapped to
    a bundled font file under AQ_DATA/fonts. Empty string if `family` isn't
    one of them - caller should fall back to normal Qt font drawing. */
QString fontFileForFamily(const QString &family);

/** Renders `text` as a single line at `pixelHeight` (the full font
    ascent+descent, in device pixels) in `color` over a solid `bgColor`
    fill, oversampled for print sharpness. The result is a fully OPAQUE
    RGB image (glyph coverage is alpha-blended against bgColor at render
    time, not carried as a destination alpha channel) - Qt3's X11/
    PostScript pixmap path here doesn't reliably composite QImage alpha,
    so this sidesteps that instead of depending on it. Caller must draw
    this over a surface already filled with bgColor (FLKutLabel::draw()
    does, via drawBase()). Returns false (out untouched) if the font or
    text can't be rendered. */
bool renderText(const QString &fontFile, const QString &text,
                 int pixelHeight, const QColor &color, const QColor &bgColor,
                 QImage &out);

/** Measures `text` at `pixelHeight` without rendering: `outWidth` is the
    ink width on the same oversampled pixel scale renderText's output
    image uses; `outAscent`/`outDescent` are the face's line metrics
    (constant for a given font file + pixelHeight, regardless of text).
    Used for word-wrap line fitting and line-height stacking. Returns
    false if the font can't be loaded or `text` has no visible glyphs. */
bool measureText(const QString &fontFile, const QString &text,
                  int pixelHeight, int &outWidth, int &outAscent,
                  int &outDescent);

}  // namespace FLKutFreeType

#endif  // FLKUTFREETYPE_H_
