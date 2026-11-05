/***************************************************************************
 AQSVerifactu_p.h
 -------------------
 begin                : 05/11/2026
 copyright            : (C) 2026 by InfoSiAL S.L.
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

#ifndef AQSVERIFACTU_P_H_
#define AQSVERIFACTU_P_H_

#include "AQSByteArray_p.h"
#include "AQObjects.h"

// Expone FLVerifactu/FLVerifactuSigner a los scripts QS como la clase
// instanciable "Verifactu":
//
//   var v = new Verifactu();
//   var huella = v.huellaRegistroAlta(nif, numSerieFactura, fechaExpedicion,
//                                      tipoFactura, cuotaTotal, importeTotal,
//                                      huellaAnterior, fechaHoraHusoGenRegistro);
//   if (!v.cargarCertificado(pfxPath, pfxPassword)) {
//     // v.ultimoError() describe el fallo
//   }
//   var xmlFirmado = v.firmarRegistro(xmlRegistro, fechaHoraFirma);
//   if (!xmlFirmado) {
//     // v.ultimoError() describe el fallo
//   }
//
// El certificado cargado con cargarCertificado() es compartido por todo el
// proceso (FLVerifactuSigner lo guarda en un miembro estatico), no por
// instancia de Verifactu: basta con cargarlo una vez por sesion de la
// aplicacion.
class AQSVerifactu : public AQSVoidPtr
{
  Q_OBJECT

  AQ_DECLARE_AQS_VOID_AQOBJECT(Verifactu, VoidPtr);

protected:
  void specializedInternalFinish() {
    if (!wrap_)
      delete o_;
  }

  //@AQ_BEGIN_DEF_PUB_SLOTS@
public slots:
  QString huellaRegistroAlta(const QString &, const QString &, const QString &, const QString &,
                              const QString &, const QString &, const QString &, const QString &);
  QString huellaRegistroAnulacion(const QString &, const QString &, const QString &, const QString &,
                                   const QString &);
  bool cargarCertificado(const QString &, const QString &);
  QString firmarRegistro(const QString &, const QString &);
  QString ultimoError() const;
  QString formatoFechaDDMMAAAA(int, int, int);
  QString fechaHoraHusoActual();
  QString urlQRNoVerifactu(const QString &, const QString &, const QString &, const QString &);

protected:
  static void *construct(const QSArgumentList &args) {
    return new AQVerifactu;
  }

public:
  static QMap<int, QStringList> candidateConstructors() {
    QMap<int, QStringList> candidates;
    candidates[0].append(QString::null);
    return candidates;
  }
  //@AQ_END_DEF_PUB_SLOTS@
};

//@AQ_BEGIN_IMP_PUB_SLOTS@
inline QString AQSVerifactu::huellaRegistroAlta(const QString &arg0, const QString &arg1,
                                                 const QString &arg2, const QString &arg3,
                                                 const QString &arg4, const QString &arg5,
                                                 const QString &arg6, const QString &arg7)
{
  AQ_CALL_RET_V(huellaRegistroAlta(arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7), QString);
}
inline QString AQSVerifactu::huellaRegistroAnulacion(const QString &arg0, const QString &arg1,
                                                      const QString &arg2, const QString &arg3,
                                                      const QString &arg4)
{
  AQ_CALL_RET_V(huellaRegistroAnulacion(arg0, arg1, arg2, arg3, arg4), QString);
}
inline bool AQSVerifactu::cargarCertificado(const QString &arg0, const QString &arg1)
{
  AQ_CALL_RET_V(cargarCertificado(arg0, arg1), bool);
}
inline QString AQSVerifactu::firmarRegistro(const QString &arg0, const QString &arg1)
{
  AQ_CALL_RET_V(firmarRegistro(arg0, arg1), QString);
}
inline QString AQSVerifactu::ultimoError() const
{
  AQ_CALL_RET_V(ultimoError(), QString);
}
inline QString AQSVerifactu::formatoFechaDDMMAAAA(int arg0, int arg1, int arg2)
{
  AQ_CALL_RET_V(formatoFechaDDMMAAAA(arg0, arg1, arg2), QString);
}
inline QString AQSVerifactu::fechaHoraHusoActual()
{
  AQ_CALL_RET_V(fechaHoraHusoActual(), QString);
}
inline QString AQSVerifactu::urlQRNoVerifactu(const QString &arg0, const QString &arg1,
                                               const QString &arg2, const QString &arg3)
{
  AQ_CALL_RET_V(urlQRNoVerifactu(arg0, arg1, arg2, arg3), QString);
}
//@AQ_END_IMP_PUB_SLOTS@

#endif /* AQSVERIFACTU_P_H_ */
// @AQOBJECT_VOID@
