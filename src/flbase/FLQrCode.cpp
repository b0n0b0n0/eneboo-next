/***************************************************************************
                              FLQrCode.cpp
                         -------------------
begin                : mie nov 05 2026
copyright            : (C) 2026 by InfoSiAL, S.L.
email                : mail@infosial.com
***************************************************************************/
/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; version 2 of the License.               *
 ***************************************************************************/
/***************************************************************************
   Este  programa es software libre. Puede redistribuirlo y/o modificarlo
   bajo  los  terminos  de  la  Licencia  Publica General de GNU   en  su
   version 2, publicada  por  la  Free  Software Foundation.
 ***************************************************************************/

#include "FLQrCode.h"

#include "3rdparty/qrcodegen/qrcodegen.h"

FLQrCode::FLQrCode() : buffer_(0), generado_(false)
{
  buffer_ = new unsigned char[qrcodegen_BUFFER_LEN_MAX];
}

FLQrCode::~FLQrCode()
{
  delete[] buffer_;
}

bool FLQrCode::generar(const QString &texto)
{
  generado_ = false;

  QCString utf8(texto.utf8());
  unsigned char tempBuffer[qrcodegen_BUFFER_LEN_MAX];

  bool ok = qrcodegen_encodeText(utf8.data(), tempBuffer, buffer_, qrcodegen_Ecc_MEDIUM,
                                  qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                                  qrcodegen_Mask_AUTO, true);
  generado_ = ok;
  return ok;
}

int FLQrCode::lado() const
{
  if (!generado_)
    return 0;
  return qrcodegen_getSize(buffer_);
}

bool FLQrCode::modulo(int x, int y) const
{
  if (!generado_)
    return false;
  return qrcodegen_getModule(buffer_, x, y);
}
