/***************************************************************************
 FLReportEngine.h
 -------------------
 Report engine for Eneboo's ".kut" reports, rendering straight to PDF.

 This no longer wraps Kugar's MReportEngine (see FLKutTemplate/FLKutRenderer
 for the independent template-parsing and rendering implementation). The
 public interface is kept close to the original so existing callers (QS
 scripts, FLReportViewer) keep working, but renderReport() no longer
 produces an interactively-browsable page collection - it renders the
 whole report straight to a PDF file instead.
 ***************************************************************************/

#ifndef FLREPORTENGINE_H
#define FLREPORTENGINE_H

#include <qobject.h>
#include <qdom.h>

#include "AQGlobal.h"

class FLSqlCursor;
class FLSqlQuery;
class FLSqlQueryInterface;
class FLDomNodeInterface;
class FLReportPages;
class FLReportEnginePrivate;

/**
Motor de generacion de informes para Eneboo ("kut").

A partir de una consulta (FLSqlQuery) o una tabla (FLSqlCursor) genera el
origen de datos del informe, y junto con una plantilla ".kut" renderiza
el informe directamente a un fichero PDF.
*/
class AQ_EXPORT FLReportEngine : public QObject
{
  Q_OBJECT

public:

  FLReportEngine(QObject *parent = 0);
  ~FLReportEngine();

  bool setReportData(FLSqlQuery *q);
  bool setFLReportData(QDomNode n);
  bool setReportData(FLSqlCursor *t);

  bool setFLReportTemplate(const QString &t);
  bool setFLReportTemplate(QDomNode n);

  FLSqlQuery *rptQueryData() const;
  QString rptNameTemplate() const;

  QDomDocument *rptXmlData() const {
    return rd;
  }
  QDomDocument *rptXmlTemplate() const {
    return rt;
  }

  /** Renders the report straight to a PDF file at outPdfFile, returning
      true on success (see lastError() on failure). */
  bool renderReportToPdf(const QString &outPdfFile, int initRow = 0, int initCol = 0);

  QString lastError() const {
    return lastError_;
  }

  /** Obtains a textual (CSV-like) dump of the last rendered report's
      field values. Kept for API compatibility; returns QString::null
      since page-by-page field inspection is no longer tracked. */
  QString csvData() const {
    return QString::null;
  }

public slots:

  // Interfaz scripts
  bool setReportData(FLSqlQueryInterface *q);
  bool setReportData(FLDomNodeInterface *n);
  bool setReportTemplate(const QString &t);
  bool setReportTemplate(FLDomNodeInterface *n);
  FLDomNodeInterface *reportData() const;
  FLDomNodeInterface *reportTemplate() const;

  /** No longer supported (was a Kugar/ODS-specific feature); logs a
      warning and does nothing. */
  void exportToOds(FLReportPages *pages);

  /** Renders the report and returns an always-empty FLReportPages for API
      compatibility (there is no interactive page collection any more -
      use renderReportToPdf() for the real output). */
  FLReportPages *renderReport(int initRow = 0,
                              int initCol = 0,
                              bool fillRecords = false,
                              FLReportPages *pages = 0);

private:

  FLReportEnginePrivate *d;
  QDomDocument *rd;
  QDomDocument *rt;
  QString lastError_;
};

#endif
