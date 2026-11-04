#!/usr/bin/env python3
"""Regenerate the Androgyne title/label artwork for the albaranes/facturas
.kut report templates.

Qt3 in this build has no Xft/fontconfig support (plain X11 core fonts
only), so a custom OpenType font like Androgyne can't be set via
FontFamily='...' and actually render - it silently falls back to a core
font. Instead, each short Label (titles/captions, not data) is replaced
by a <Picture> pointing at a PNG with the label's text pre-rendered in
Androgyne, same position/size/colors as the original Label. Long text
(e.g. the data-protection disclaimer paragraph) is deliberately left as
a real, word-wrapped text Label - baking a paragraph into a single-line
image just clips it.

Run this again (from the repo root, with Pillow installed: `pip install
Pillow`) if the templates are edited and the title wording/styling
changes, to regenerate matching label images. It overwrites:
  - src/images/reports/lbl_alb_*.png / lbl_fac_*.png
  - src/kut/i_albaranescli.kut / i_facturascli.kut
  - the live production copies under PROD_DIR (edit the path below, or
    point it at wherever your flfactinfo module's reports/ folder is -
    that's what your module manager's "Cargar ficheros de un directorio
    del disco" reimports from).
"""
import xml.etree.ElementTree as ET
from PIL import Image, ImageDraw, ImageFont
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONT_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Androgyne.otf")
IMG_OUTDIR = os.path.join(ROOT, "src", "images", "reports")
REPO_DIR = os.path.join(ROOT, "src", "kut")
PROD_DIR = "/Volumes/b0n0/Docker/flfactinfo/reports"
SCALE = 6
MAX_TITLE_LEN = 25  # longer Labels (body/legal text) are left as real text

REPORTS = [
    ("i_albaranescli.kut", "iso-8859-1", "alb"),
    ("i_facturascli.kut", "utf-8", "fac"),
]

_font_cache = {}
def get_font(px):
    if px not in _font_cache:
        _font_cache[px] = ImageFont.truetype(FONT_PATH, px)
    return _font_cache[px]

def render_label_png(text, w, h, fg, bg, fsize, halign, out_path):
    iw, ih = w * SCALE, h * SCALE
    img = Image.new('RGBA', (iw, ih), bg + (255,) if bg else (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    font_px = max(6, int(fsize * SCALE * 0.95))
    font = get_font(font_px)
    bbox = draw.textbbox((0, 0), text, font=font)
    tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
    if halign == '1':
        tx = (iw - tw) / 2 - bbox[0]
    elif halign == '2':
        tx = iw - tw - bbox[0] - SCALE
    else:
        tx = SCALE * 1.0 - bbox[0]
    ty = (ih - th) / 2 - bbox[1]
    draw.text((tx, ty), text, font=font, fill=fg + (255,))
    img.save(out_path)

def main():
    for fname, enc, prefix in REPORTS:
        prod_path = os.path.join(PROD_DIR, fname)
        src_path = prod_path if os.path.exists(prod_path) else os.path.join(REPO_DIR, fname)
        with open(src_path, 'rb') as f:
            raw = f.read()
        root = ET.fromstring(raw.decode(enc))

        cache = {}
        n = 0
        for el in root.iter('Label'):
            text = el.get('Text', '')
            if not text.strip() or len(text.strip()) > MAX_TITLE_LEN:
                continue
            w, h = int(el.get('Width', '0')), int(el.get('Height', '0'))
            if w <= 0 or h <= 0:
                continue
            x, y = el.get('X', '0'), el.get('Y', '0')
            fg = tuple(int(c) for c in el.get('ForegroundColor', '0,0,0').split(','))
            bg_attr = el.get('BackgroundColor', '255,255,255')
            bg = tuple(int(c) for c in bg_attr.split(',')) if bg_attr.upper() != 'NOCOLOR' else None
            fsize = float(el.get('FontSize', '10'))
            halign = el.get('HAlignment', '0')
            txt = text.strip()

            key = (txt, w, h, fg, bg, fsize, halign)
            if key in cache:
                img_fname = cache[key]
            else:
                n += 1
                img_fname = f"lbl_{prefix}_{n:03d}.png"
                render_label_png(txt, w, h, fg, bg, fsize, halign,
                                  os.path.join(IMG_OUTDIR, img_fname))
                cache[key] = img_fname

            el.tag = 'Picture'
            el.attrib.clear()
            el.set('X', x)
            el.set('Y', y)
            el.set('Width', str(w))
            el.set('Height', str(h))
            el.set('BackgroundColor', 'NOCOLOR')
            el.set('KeepAspectRatio', '0')
            el.set('Source', img_fname)

        # ElementTree strips the XML declaration and DOCTYPE on round-trip.
        # The FL module importer appears to use that DOCTYPE line as part of
        # how it recognizes/classifies a .kut file (the first time this
        # script dropped it, the module manager silently stopped picking up
        # changes to this file even though it reported no error) - put it
        # back, matching every other untouched sibling .kut in this module.
        enc_label = {'iso-8859-1': 'ISO-8859-1', 'utf-8': 'UTF-8'}[enc]
        header = (f"<?xml version = '1.0' encoding = '{enc_label}'?>\n"
                  f"<!DOCTYPE KugarTemplate SYSTEM \"kugartemplate.dtd\">\n")
        out_bytes = (header + ET.tostring(root, encoding='unicode')).encode(enc)
        with open(os.path.join(REPO_DIR, fname), 'wb') as f:
            f.write(out_bytes)
        if os.path.exists(PROD_DIR):
            with open(prod_path, 'wb') as f:
                f.write(out_bytes)

        print(f"{fname}: {len(cache)} unique label images, {n} generated")

if __name__ == '__main__':
    main()
