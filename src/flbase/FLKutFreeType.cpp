#include "FLKutFreeType.h"
#include "AQConfig.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <qcstring.h>
#include <qfile.h>
#include <qmemarray.h>

namespace FLKutFreeType {

QString fontFileForFamily(const QString &family)
{
  if (family.lower() == QString::fromLatin1("androgyne"))
    return AQ_DATA + QString::fromLatin1("/fonts/Androgyne.otf");
  return QString::null;
}

// Renders text twice at the given pixel size: once (FT_LOAD_DEFAULT, no
// rendering) just to measure the overall ink extent, then again
// (FT_LOAD_RENDER) to actually blit each glyph's 8-bit coverage bitmap
// into the output image. Keeping this to two straightforward passes over
// the string avoids tracking a dynamic per-glyph bitmap list.
bool renderText(const QString &fontFile, const QString &text,
                 int pixelHeight, const QColor &color, const QColor &bgColor,
                 QImage &out)
{
  if (fontFile.isEmpty() || text.isEmpty() || pixelHeight <= 0)
    return false;

  static FT_Library library = 0;
  static bool libraryOk = false;
  static bool libraryTried = false;
  if (!libraryTried) {
    libraryTried = true;
    libraryOk = (FT_Init_FreeType(&library) == 0);
  }
  if (!libraryOk)
    return false;

  QCString path = QFile::encodeName(fontFile);
  FT_Face face;
  if (FT_New_Face(library, path.data(), 0, &face) != 0)
    return false;
  if (FT_Set_Pixel_Sizes(face, 0, (FT_UInt)pixelHeight) != 0) {
    FT_Done_Face(face);
    return false;
  }

  bool useKerning = FT_HAS_KERNING(face);
  FT_UInt prevIndex = 0;

  // Pass 1: measure. minX/maxX track the tightest horizontal ink bbox;
  // ascent/descent come from the face metrics (stable across the whole
  // string, so no need to track per-glyph vertical extent).
  int penX = 0, minX = 0, maxX = 0;
  bool any = false;
  for (uint i = 0; i < text.length(); ++i) {
    FT_UInt gi = FT_Get_Char_Index(face, text[i].unicode());
    if (useKerning && any && gi && prevIndex) {
      FT_Vector delta;
      FT_Get_Kerning(face, prevIndex, gi, FT_KERNING_DEFAULT, &delta);
      penX += (int)(delta.x >> 6);
    }
    if (FT_Load_Glyph(face, gi, FT_LOAD_DEFAULT) == 0) {
      FT_GlyphSlot slot = face->glyph;
      int left = penX + (int)(slot->metrics.horiBearingX >> 6);
      int right = left + (int)(slot->metrics.width >> 6);
      if (!any || left < minX) minX = left;
      if (!any || right > maxX) maxX = right;
      any = true;
      penX += (int)(slot->advance.x >> 6);
    }
    prevIndex = gi;
  }
  if (!any || maxX <= minX) {
    FT_Done_Face(face);
    return false;
  }

  int ascent = (int)(face->size->metrics.ascender >> 6);
  int descent = -(int)(face->size->metrics.descender >> 6);
  int imgW = maxX - minX;
  int imgH = ascent + descent;
  if (imgW <= 0 || imgH <= 0) {
    FT_Done_Face(face);
    return false;
  }

  // Opaque RGB image, pre-filled with bgColor - glyph coverage gets
  // alpha-blended into these pixels directly (see the "coverage" comment
  // below), so the result never depends on the destination compositing
  // an image alpha channel.
  QImage img(imgW, imgH, 32);
  img.fill(qRgb(bgColor.red(), bgColor.green(), bgColor.blue()));

  // Track per-pixel coverage separately so overlapping glyphs (kerned
  // tight enough to share anti-aliased edge pixels) blend highest-wins
  // against bgColor rather than double-blending glyph-over-glyph.
  QMemArray<unsigned char> coverage(imgW * imgH);
  coverage.fill(0);

  // Pass 2: render each glyph's 8-bit coverage bitmap, alpha-blending
  // `color` over the bgColor-filled image using that coverage.
  penX = 0;
  prevIndex = 0;
  any = false;
  int cr = color.red(), cg = color.green(), cb = color.blue();
  int br = bgColor.red(), bg_ = bgColor.green(), bb = bgColor.blue();
  for (uint i = 0; i < text.length(); ++i) {
    FT_UInt gi = FT_Get_Char_Index(face, text[i].unicode());
    if (useKerning && any && gi && prevIndex) {
      FT_Vector delta;
      FT_Get_Kerning(face, prevIndex, gi, FT_KERNING_DEFAULT, &delta);
      penX += (int)(delta.x >> 6);
    }
    if (FT_Load_Glyph(face, gi, FT_LOAD_RENDER) == 0) {
      FT_GlyphSlot slot = face->glyph;
      const FT_Bitmap &bmp = slot->bitmap;
      int originX = penX + slot->bitmap_left - minX;
      int originY = ascent - slot->bitmap_top;
      for (int row = 0; row < (int)bmp.rows; ++row) {
        int py = originY + row;
        if (py < 0 || py >= imgH)
          continue;
        const unsigned char *src = bmp.buffer + row * bmp.pitch;
        for (int col = 0; col < (int)bmp.width; ++col) {
          int px = originX + col;
          if (px < 0 || px >= imgW)
            continue;
          unsigned char cov = src[col];
          if (cov == 0)
            continue;
          int idx = py * imgW + px;
          if (cov <= coverage[idx])
            continue;
          coverage[idx] = cov;
          int rr = (cr * cov + br * (255 - cov)) / 255;
          int gg = (cg * cov + bg_ * (255 - cov)) / 255;
          int bbb = (cb * cov + bb * (255 - cov)) / 255;
          img.setPixel(px, py, qRgb(rr, gg, bbb));
        }
      }
      any = true;
      penX += (int)(slot->advance.x >> 6);
    }
    prevIndex = gi;
  }

  FT_Done_Face(face);
  out = img;
  return true;
}

}  // namespace FLKutFreeType
