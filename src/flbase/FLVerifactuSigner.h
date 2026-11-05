/***************************************************************************
                           FLVerifactuSigner.h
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

#ifndef FLVERIFACTUSIGNER_H
#define FLVERIFACTUSIGNER_H

#include <qstring.h>

#include "AQGlobal.h"

/**
  Firma electronica XAdES-EPES "enveloped" de los registros de facturacion
  VeriFactu (exigida a los sistemas "no VERI*FACTU" para todos los tipos de
  registro: alta, anulacion y evento).

  Implementa la estructura descrita en el documento oficial de la AEAT
  "VERI*FACTU - Especificaciones tecnicas para generacion de la firma
  electronica de los registros de facturacion" (v0.1.5, 06/03/2025):
  https://www.agenciatributaria.es/static_files/AEAT_Desarrolladores/EEDD/IVA/VERI-FACTU/Espec-Tecnicas/EspecTecGenerFirmaElectRfact.pdf

  y reproduce exactamente el ejemplo de registro firmado de su apartado 8.2
  (algoritmos, namespaces, politica de firma de la AGE, orden de nodos).

  Usa xmlsec1 (backend OpenSSL) para la parte XML-DSig (SignedInfo,
  Reference/DigestValue, SignatureValue, KeyInfo) y libxml2 directamente para
  construir el bloque XAdES (xades:QualifyingProperties/SignedProperties),
  que xmlsec1 no templa por si solo.
*/
class AQ_EXPORT FLVerifactuSigner
{
public:

  /** Inicializa el motor xmlsec1/libxml2 (idempotente: solo hace trabajo real
      la primera vez). Debe llamarse antes de firmarRegistro(). */
  static bool init(QString &error);

  /** Libera los recursos globales de xmlsec1/libxml2. Opcional: normalmente
      no hace falta llamarlo salvo al cerrar la aplicacion. */
  static void shutdown();

  /** Carga el certificado y clave privada (PKCS#12 / .pfx) que se usaran en
      las firmas siguientes. Debe incluir la cadena de certificacion completa
      (no solo el certificado hoja) para poder rellenar los multiples
      xades:Cert de SigningCertificate, tal como exige el ejemplo oficial.
      Sustituye cualquier certificado cargado previamente. */
  static bool cargarCertificado(const QString &pfxPath, const QString &pfxPassword,
                                 QString &error);

  /**
    Firma el nodo XML de un registro de facturacion o de evento.

    @param xmlRegistro XML completo y ya serializado de un unico nodo raiz
      (p.ej. "<sum1:RegistroAlta xmlns:sum1=\"...\">...</sum1:RegistroAlta>",
      SIN firmar), exactamente como ira en el registro final salvo por la
      firma. Debe venir SIN espacios/saltos de linea de formateo entre
      elementos (la firma es sensible a los espacios en blanco vía C14N): el
      llamador es responsable de serializarlo de forma compacta.
    @param fechaHoraFirma Fecha/hora de la firma en ISO-8601 con huso horario
      (p.ej. "2026-11-05T17:20:30.123+01:00"), que se usara como
      xades:SigningTime. Se pasa como parametro (en vez de generarse aqui)
      para reutilizar el mismo utilitario de fecha/hora con huso horario que
      ya use el llamador para FechaHoraHusoGenRegistro.
    @param error Si la firma falla, se rellena con un mensaje descriptivo.
    @return El mismo XML con un nodo <ds:Signature> XAdES-EPES anadido como
      ultimo hijo del elemento raiz (firma "enveloped"), o QString::null si
      ha fallado.
  */
  static QString firmarRegistro(const QString &xmlRegistro, const QString &fechaHoraFirma,
                                 QString &error);

private:

  static bool initialized_;
  static void *key_; // xmlSecKeyPtr, opaco aqui para no filtrar xmlsec.h al resto del arbol

};

#endif
