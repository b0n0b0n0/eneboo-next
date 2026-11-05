/***************************************************************************
                              FLVerifactu.h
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

#ifndef FLVERIFACTU_H
#define FLVERIFACTU_H

#include <qstring.h>

#include "AQGlobal.h"

/**
  Calculo de la huella ("hash") de los registros de facturacion VeriFactu
  (modo "no VERI*FACTU": huella + conservacion, sin remision a la AEAT).

  Implementa al pie de la letra el algoritmo descrito en el documento oficial
  de la Agencia Tributaria "Detalle de las especificaciones tecnicas para
  generacion de la huella o hash de los registros de facturacion" (v0.1.2,
  27/08/2024), publicado en
  https://www.agenciatributaria.es/static_files/AEAT_Desarrolladores/EEDD/IVA/VERI-FACTU/Veri-Factu_especificaciones_huella_hash_registros.pdf

  Verificado frente a los 3 casos de ejemplo oficiales de ese documento
  (apartado 6).
*/
class AQ_EXPORT FLVerifactu
{
public:

  /**
    Huella de un registro de facturacion de alta (RegistroAlta).

    @param idEmisorFactura NIF del obligado a expedir la factura.
    @param numSerieFactura Serie+numero de la factura, tal como figura en el
      campo NumSerieFactura del XML (p.ej. "12345678/G33").
    @param fechaExpedicionFactura Fecha de expedicion en formato dd-mm-aaaa,
      tal como figura en el XML (p.ej. "01-01-2024").
    @param tipoFactura Clave del tipo de factura (p.ej. "F1").
    @param cuotaTotal Cuota total, con el mismo formato que en el XML.
    @param importeTotal Importe total, con el mismo formato que en el XML.
    @param huellaAnterior Huella del registro de facturacion (o de evento)
      inmediatamente anterior en la cadena de este mismo sistema informatico
      y NIF emisor; cadena vacia si este es el primer registro de la cadena.
    @param fechaHoraHusoGenRegistro Fecha/hora con huso horario de generacion
      del registro, formato ISO-8601 (p.ej. "2024-01-01T19:20:30+01:00").
    @return Huella en hexadecimal, mayusculas, 64 caracteres.
  */
  static QString huellaRegistroAlta(const QString &idEmisorFactura,
                                     const QString &numSerieFactura,
                                     const QString &fechaExpedicionFactura,
                                     const QString &tipoFactura,
                                     const QString &cuotaTotal,
                                     const QString &importeTotal,
                                     const QString &huellaAnterior,
                                     const QString &fechaHoraHusoGenRegistro);

  /**
    Huella de un registro de facturacion de anulacion (RegistroAnulacion).
    Mismos parametros que huellaRegistroAlta() salvo que aqui no hay
    TipoFactura/CuotaTotal/ImporteTotal (no forman parte del subconjunto de
    campos de un registro de anulacion).
  */
  static QString huellaRegistroAnulacion(const QString &idEmisorFacturaAnulada,
                                          const QString &numSerieFacturaAnulada,
                                          const QString &fechaExpedicionFacturaAnulada,
                                          const QString &huellaAnterior,
                                          const QString &fechaHoraHusoGenRegistro);

  /** SHA-256 de una cadena (codificada a UTF-8 antes de aplicar el algoritmo),
      en hexadecimal mayusculas. Primitiva usada por las dos funciones
      anteriores; publica por si hace falta en otros contextos. */
  static QString sha256Hex(const QString &data);

  /** Formatea una fecha como "dd-MM-aaaa", el formato que exigen tanto el
      documento de la huella (FechaExpedicionFactura) como el del QR
      (parametro "fecha"). Se expone como funcion en vez de dejar que cada
      script QS formatee fechas a mano. */
  static QString formatoFechaDDMMAAAA(int anyo, int mes, int dia);

  /** Fecha/hora actual (reloj del sistema, hora local) en ISO-8601 con
      milisegundos y huso horario, p.ej. "2026-11-05T17:20:30.123+01:00" -
      el formato que exige FechaHoraHusoGenRegistro (huella) y SigningTime
      (firma XAdES). Calcula el offset de huso horario real del sistema en
      C++ (QDateTime/tm_gmtoff) en vez de haciendolo a mano en QS. */
  static QString fechaHoraHusoActual();

  /** URL completa del codigo QR tributario para un sistema "no VERI*FACTU",
      segun el documento oficial "Detalle de las especificaciones tecnicas
      del codigo QR de la factura" (entorno de produccion,
      ValidarQRNoVerifactu). Los 4 parametros se URL-encodean (UTF-8) antes
      de concatenarlos, igual que en el ejemplo Java oficial. */
  static QString urlQRNoVerifactu(const QString &nif, const QString &numSerie,
                                   const QString &fechaDDMMAAAA, const QString &importe);

private:

  /** "nombre=valor" (con el valor recortado de espacios, como exige el
      documento oficial), con un "&" final si separador es true. */
  static QString campo(const QString &nombre, const QString &valor, bool separador);

};

#endif
