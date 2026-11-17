/***************************************************************************
 FLReportEngine.cpp
 -------------------
 See FLReportEngine.h.
 ***************************************************************************/

#include "FLSqlCursor.h"
#include "FLSqlQuery.h"
#include "FLGroupByQuery.h"
#include "FLManagerModules.h"
#include "FLTableMetaData.h"
#include "FLFieldMetaData.h"
#include "FLManager.h"
#include "FLSqlDatabase.h"
#include "FLSqlConnections.h"
#include "FLReportPages.h"
#include "FLObjectFactory.h"
#include "FLReportEngine.h"
#include "FLKutTemplate.h"
#include "FLKutRenderer.h"

#include <qfile.h>

class FLReportEnginePrivate
{
public:

  FLReportEnginePrivate(FLReportEngine *q) :
    qry_(0), qFieldMtdList_(0), qGroupDict_(0), q_(q)
  {}

  inline void addRowToReportData(int l);
  inline void groupBy(int levelMax, QStringList &vA);
  inline void setQuery(FLSqlQuery *qry);

  QDomDocumentFragment rows_;
  QString template_;

  FLSqlQuery *qry_;
  QStringList qFieldList_;
  QStringList qDoubleFieldList_;
  QValueStack<int> qImgFields_;
  FLTableMetaData::FLFieldMetaDataList *qFieldMtdList_;
  FLSqlQuery::FLGroupByQueryDict *qGroupDict_;

  FLReportEngine *q_;
};

inline void FLReportEnginePrivate::addRowToReportData(int l)
{
  if (!qry_->isValid())
    return;

  QDomElement row(q_->rptXmlData()->createElement("Row"));
  row.setAttribute("level", l);

  QValueStack<int> imgFieldsBack;
  int i = 0;

  for (QStringList::const_iterator it = qFieldList_.begin();
       it != qFieldList_.end(); ++it, ++i) {
    QVariant rawVal(qry_->value(i, true));
    if (!qImgFields_.isEmpty() && qImgFields_.top() == i) {
      QString strVal(rawVal.toString());
      imgFieldsBack.push_front(qImgFields_.pop());
      if (strVal.isEmpty()) {
        row.setAttribute(*it, strVal);
        continue;
      }
      QString imgFile(AQ_DISKCACHE_DIRPATH + '/' + strVal + ".png");
      if (!QFile::exists(imgFile)) {
        QPixmap pix;
        pix.loadFromData(qry_->value(i).toCString());
        pix.save(imgFile, "PNG");
      }
      row.setAttribute(*it, imgFile);
    } else {
      row.setAttribute(*it, rawVal.toString());
    }
  }
  rows_.appendChild(row);
  qImgFields_ = imgFieldsBack;
}

inline void FLReportEnginePrivate::groupBy(int levelMax, QStringList &vA)
{
  if (!qry_->isValid())
    return;

  int l, i;
  FLSqlQuery::FLGroupByQueryDict *g = qGroupDict_;

  for (l = 0;
       l < levelMax &&
       (*vA.at(l)) == qry_->value((*g)[QString::number(l)]->field()).toString();
       ++l);

  for (i = l; i < levelMax; ++i) {
    addRowToReportData(i);
    (*vA.at(i)) = qry_->value((*g)[QString::number(i)]->field()).toString();
  }
  addRowToReportData(levelMax);
}

inline void FLReportEnginePrivate::setQuery(FLSqlQuery *qry)
{
  qry_ = qry;
  if (qry_) {
    qFieldList_ = qry_->fieldList();
    qFieldMtdList_ = qry_->fieldMetaDataList();
    qGroupDict_ = qry_->groupDict();
    qDoubleFieldList_.clear();
    qImgFields_.clear();

    if (!qFieldMtdList_)
      return;

    int i = qFieldList_.size() - 1;
    QStringList::const_iterator it(qFieldList_.end());
    while (i >= 0) {
      --it;
      FLFieldMetaData *fmtd = qFieldMtdList_->find((*it).section('.', 1, 1).lower());
      if (fmtd) {
        switch (fmtd->type()) {
          case QVariant::Pixmap:
            qImgFields_.push(i);
            break;
          case QVariant::Double:
            qDoubleFieldList_ << *it;
            break;
        }
      }
      --i;
    }
  } else {
    qFieldList_.clear();
    qDoubleFieldList_.clear();
    qImgFields_.clear();
    qFieldMtdList_ = 0;
    qGroupDict_ = 0;
  }
}

FLReportEngine::FLReportEngine(QObject *parent) :
  QObject(parent)
{
  d = new FLReportEnginePrivate(this);
  rd = 0;
  rt = 0;
}

FLReportEngine::~FLReportEngine()
{
  delete d;
  delete rd;
  delete rt;
}

bool FLReportEngine::setReportData(FLSqlQuery *q)
{
  if (!q)
    return false;
  if (!rd)
    rd = new QDomDocument("KUGAR_DATA");

  QDomDocument tmpDoc("KUGAR_DATA");

  d->rows_ = tmpDoc.createDocumentFragment();
  d->setQuery(q);
  q->setForwardOnly(true);

  if (!q->exec()) {
#ifdef FL_DEBUG
    qWarning("FLReportEngine : " +  tr(" No se ha podido ejecutar la consulta del informe"));
#endif
    return false;
  }
  if (!q->next()) {
#ifdef FL_DEBUG
    qWarning("FLReportEngine : " +  tr(" Consulta del informe vacia"));
#endif
    return false;
  }

  FLSqlQuery::FLGroupByQueryDict *g = d->qGroupDict_;
  if (!g) {
    do {
      d->addRowToReportData(0);
    } while (q->next());
  } else {
    QStringList vA;
    for (int i = 0; i < 10; ++i)
      vA.append(QString::null);
    do {
      d->groupBy(g->count(), vA);
    } while (q->next());
  }

  QDomElement data(tmpDoc.createElement("KugarData"));
  data.appendChild(d->rows_);
  tmpDoc.appendChild(data);
  *rd = tmpDoc;
  d->rows_.clear();

  return true;
}

bool FLReportEngine::setReportData(FLSqlCursor *t)
{
  t = 0;
#ifdef FL_DEBUG
  qWarning("No implementado todavia");
#endif
  return false;
}

bool FLReportEngine::setFLReportData(QDomNode n)
{
  d->setQuery(0);
  if (!rd)
    rd = new QDomDocument("KUGAR_DATA");
  *rd = n.toDocument();
  if (rd->isNull() && n.isElement()) {
    QDomDocument tmp("KUGAR_DATA");
    tmp.appendChild(tmp.importNode(n, true));
    *rd = tmp;
  }
  return !rd->isNull();
}

bool FLReportEngine::setFLReportTemplate(QDomNode n)
{
  d->template_ = QString::null;
  if (!rt)
    rt = new QDomDocument("KUGAR_TEMPLATE");
  QDomDocument tmp("KUGAR_TEMPLATE");
  if (n.isDocument()) {
    *rt = n.toDocument();
    return true;
  }
  tmp.appendChild(tmp.importNode(n, true));
  *rt = tmp;
  return true;
}

bool FLReportEngine::setFLReportTemplate(const QString &t)
{
  d->template_ = t;
  QString content;
  if (!d->qry_)
    content = FLSqlConnections::database()->managerModules()->contentCached(t + ".kut");
  else
    content = d->qry_->db()->managerModules()->contentCached(t + ".kut");

  if (!rt)
    rt = new QDomDocument("KUGAR_TEMPLATE");
  QDomDocument tmp("KUGAR_TEMPLATE");
  QString errMsg;
  int errLine, errCol;
  if (!tmp.setContent(content, false, &errMsg, &errLine, &errCol)) {
    lastError_ = QString("Error de an\xC3\xA1lisis XML en la plantilla '%1' (l%2,c%3): %4")
                 .arg(t).arg(errLine).arg(errCol).arg(errMsg);
    return false;
  }
  *rt = tmp;
  return true;
}

FLSqlQuery *FLReportEngine::rptQueryData() const
{
  return d->qry_;
}

QString FLReportEngine::rptNameTemplate() const
{
  return d->template_;
}

bool FLReportEngine::renderReportToPdf(const QString &outPdfFile, int initRow, int initCol)
{
  if (!rt || rt->isNull() || !rd || rd->isNull()) {
    lastError_ = QObject::tr("Falta la plantilla o los datos del informe.");
    return false;
  }

  FLKutTemplate tpl;
  if (!tpl.parse(*rt)) {
    lastError_ = QObject::tr("La plantilla del informe no es un KugarTemplate valido.");
    return false;
  }

  FLKutRenderer renderer(&tpl, rd);
  bool ok = renderer.renderToPdf(outPdfFile, initRow, initCol, !tpl.singleCopy);
  if (!ok)
    lastError_ = renderer.errorString();
  return ok;
}

bool FLReportEngine::setReportData(FLSqlQueryInterface *q)
{
  return setReportData(q->obj());
}

bool FLReportEngine::setReportData(FLDomNodeInterface *n)
{
  return setFLReportData(n->obj());
}

bool FLReportEngine::setReportTemplate(const QString &t)
{
  return setFLReportTemplate(t);
}

bool FLReportEngine::setReportTemplate(FLDomNodeInterface *n)
{
  return setFLReportTemplate(n->obj());
}

FLDomNodeInterface *FLReportEngine::reportData() const
{
  return FLDomNodeInterface::nodeInterface(rd ? *rd : QDomDocument());
}

FLDomNodeInterface *FLReportEngine::reportTemplate() const
{
  return FLDomNodeInterface::nodeInterface(rt ? *rt : QDomDocument());
}

void FLReportEngine::exportToOds(FLReportPages *pages)
{
  Q_UNUSED(pages);
  qWarning("FLReportEngine::exportToOds: no disponible (los informes ahora se generan directamente en PDF)");
}

FLReportPages *FLReportEngine::renderReport(int initRow, int initCol,
                                            bool fillRecords, FLReportPages *pages)
{
  Q_UNUSED(fillRecords);
  QString tmpFile = AQ_DISKCACHE_DIRPATH + QString("/report_%1.pdf").arg((ulong)this, 0, 16);
  renderReportToPdf(tmpFile, initRow, initCol);

  FLReportPages *pgs = pages ? pages : new FLReportPages();
  return pgs;
}
