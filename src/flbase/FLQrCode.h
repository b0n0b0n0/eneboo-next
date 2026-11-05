/***************************************************************************
                              FLQrCode.h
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

#ifndef FLQRCODE_H
#define FLQRCODE_H

#include <qstring.h>

#include "AQGlobal.h"

/**
  Matriz de modulos de un codigo QR, generada a partir de un texto (p.ej. la
  URL del QR tributario VeriFactu, ver FLVerifactu::urlQRNoVerifactu()).

  Usa la libreria vendorizada 3rdparty/qrcodegen (Project Nayuki, MIT) -- ver
  3rdparty/qrcodegen/README.md. Nivel de correccion de errores M (medio),
  tal como exige el articulo 21.1 de la Orden HAC/1177/2024 ("Detalle de
  las especificaciones tecnicas del codigo QR de la factura", apartado 2).
*/
class AQ_EXPORT FLQrCode
{
public:

  FLQrCode();
  ~FLQrCode();

  /** Genera el QR para "texto". Devuelve false si el texto no cabe ni
      siquiera en un QR version 40 con nivel de correccion M (no deberia
      ocurrir nunca con una URL de factura, que es mucho mas corta que ese
      limite). */
  bool generar(const QString &texto);

  /** Lado de la matriz en modulos (p.ej. 25 para un QR version 2). Solo
      valido tras una llamada a generar() que devuelva true. */
  int lado() const;

  /** true si el modulo (x,y) es oscuro ("negro"). (0,0) es la esquina
      superior izquierda. Fuera de rango o sin generar devuelve false. */
  bool modulo(int x, int y) const;

private:

  FLQrCode(const FLQrCode &);
  FLQrCode &operator=(const FLQrCode &);

  unsigned char *buffer_;
  bool generado_;

};

#endif
