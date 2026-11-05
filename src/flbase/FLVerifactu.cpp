/***************************************************************************
                              FLVerifactu.cpp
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

#include "FLVerifactu.h"

#include <openssl/evp.h>

#include <qdatetime.h>
#include <time.h>

// Codifica como Java's URLEncoder.encode(value, "UTF-8") (el usado en el
// ejemplo del documento oficial del QR): letras/digitos y ".-*_" tal cual,
// el espacio como "+", el resto como "%XX" (hex mayusculas) sobre los bytes
// UTF-8 del caracter.
static QString urlEncodeJavaStyle(const QString &value)
{
  QCString utf8(value.utf8());
  QString out;
  for (unsigned int i = 0; i < utf8.length(); ++i) {
    unsigned char c = static_cast<unsigned char>(utf8[i]);
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
        c == '.' || c == '-' || c == '*' || c == '_') {
      out += QChar(static_cast<char>(c));
    } else if (c == ' ') {
      out += QString::fromLatin1("+");
    } else {
      QString hex;
      hex.sprintf("%%%02X", c);
      out += hex;
    }
  }
  return out;
}

QString FLVerifactu::campo(const QString &nombre, const QString &valor, bool separador)
{
  QString c(nombre);
  c += QString::fromLatin1("=");
  c += valor.stripWhiteSpace();
  if (separador)
    c += QString::fromLatin1("&");
  return c;
}

QString FLVerifactu::sha256Hex(const QString &data)
{
  // La AEAT exige codificar la cadena canonica a UTF-8 antes de aplicar el
  // algoritmo de huella (apartado 3 del documento oficial).
  QCString utf8(data.utf8());

  unsigned char digest[EVP_MAX_MD_SIZE];
  unsigned int digestLen = 0;

  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  EVP_DigestInit_ex(ctx, EVP_sha256(), 0);
  EVP_DigestUpdate(ctx, utf8.data(), utf8.length());
  EVP_DigestFinal_ex(ctx, digest, &digestLen);
  EVP_MD_CTX_free(ctx);

  // Salida en hexadecimal, mayusculas, 64 caracteres (apartado 5 del
  // documento oficial).
  QString hex;
  for (unsigned int i = 0; i < digestLen; ++i) {
    QString byteHex;
    byteHex.sprintf("%02X", digest[i]);
    hex += byteHex;
  }
  return hex;
}

QString FLVerifactu::huellaRegistroAlta(const QString &idEmisorFactura,
                                         const QString &numSerieFactura,
                                         const QString &fechaExpedicionFactura,
                                         const QString &tipoFactura,
                                         const QString &cuotaTotal,
                                         const QString &importeTotal,
                                         const QString &huellaAnterior,
                                         const QString &fechaHoraHusoGenRegistro)
{
  // Orden y nombres de campo exactos del apartado 3.a) del documento oficial
  // de especificacion de la huella.
  QString ref;
  ref += campo(QString::fromLatin1("IDEmisorFactura"), idEmisorFactura, true);
  ref += campo(QString::fromLatin1("NumSerieFactura"), numSerieFactura, true);
  ref += campo(QString::fromLatin1("FechaExpedicionFactura"), fechaExpedicionFactura, true);
  ref += campo(QString::fromLatin1("TipoFactura"), tipoFactura, true);
  ref += campo(QString::fromLatin1("CuotaTotal"), cuotaTotal, true);
  ref += campo(QString::fromLatin1("ImporteTotal"), importeTotal, true);
  ref += campo(QString::fromLatin1("Huella"), huellaAnterior, true);
  ref += campo(QString::fromLatin1("FechaHoraHusoGenRegistro"), fechaHoraHusoGenRegistro, false);
  return sha256Hex(ref);
}

QString FLVerifactu::huellaRegistroAnulacion(const QString &idEmisorFacturaAnulada,
                                              const QString &numSerieFacturaAnulada,
                                              const QString &fechaExpedicionFacturaAnulada,
                                              const QString &huellaAnterior,
                                              const QString &fechaHoraHusoGenRegistro)
{
  // Orden y nombres de campo exactos del apartado 3.b) del documento oficial
  // de especificacion de la huella.
  QString ref;
  ref += campo(QString::fromLatin1("IDEmisorFacturaAnulada"), idEmisorFacturaAnulada, true);
  ref += campo(QString::fromLatin1("NumSerieFacturaAnulada"), numSerieFacturaAnulada, true);
  ref += campo(QString::fromLatin1("FechaExpedicionFacturaAnulada"), fechaExpedicionFacturaAnulada, true);
  ref += campo(QString::fromLatin1("Huella"), huellaAnterior, true);
  ref += campo(QString::fromLatin1("FechaHoraHusoGenRegistro"), fechaHoraHusoGenRegistro, false);
  return sha256Hex(ref);
}

QString FLVerifactu::formatoFechaDDMMAAAA(int anyo, int mes, int dia)
{
  QString s;
  s.sprintf("%02d-%02d-%04d", dia, mes, anyo);
  return s;
}

QString FLVerifactu::fechaHoraHusoActual()
{
  QDateTime now(QDateTime::currentDateTime());
  QDate d(now.date());
  QTime t(now.time());

  time_t rawtime = ::time(0);
  struct tm localTm;
  localtime_r(&rawtime, &localTm);
  long offsetSeconds = localTm.tm_gmtoff;
  int offsetMinutesTotal = static_cast<int>(offsetSeconds / 60);
  char sign = (offsetMinutesTotal < 0) ? '-' : '+';
  int absMinutes = offsetMinutesTotal < 0 ? -offsetMinutesTotal : offsetMinutesTotal;
  int offH = absMinutes / 60;
  int offM = absMinutes % 60;

  QString s;
  s.sprintf("%04d-%02d-%02dT%02d:%02d:%02d.%03d%c%02d:%02d",
            d.year(), d.month(), d.day(), t.hour(), t.minute(), t.second(), t.msec(),
            sign, offH, offM);
  return s;
}

QString FLVerifactu::urlQRNoVerifactu(const QString &nif, const QString &numSerie,
                                       const QString &fechaDDMMAAAA, const QString &importe)
{
  // Entorno de produccion, sistema "no VERI*FACTU"
  // ("Detalle de las especificaciones tecnicas del codigo QR de la
  // factura", v0.5.0, apartado 5.2).
  QString url = QString::fromLatin1(
      "https://www2.agenciatributaria.gob.es/wlpl/TIKE-CONT/ValidarQRNoVerifactu?");
  url += QString::fromLatin1("nif=") + urlEncodeJavaStyle(nif);
  url += QString::fromLatin1("&numserie=") + urlEncodeJavaStyle(numSerie);
  url += QString::fromLatin1("&fecha=") + urlEncodeJavaStyle(fechaDDMMAAAA);
  url += QString::fromLatin1("&importe=") + urlEncodeJavaStyle(importe);
  return url;
}
