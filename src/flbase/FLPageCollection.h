/***************************************************************************
 FLPageCollection.h
 -------------------
 Lightweight QPicture page container, replacing Kugar's MPageCollection.

 Reports are rendered directly to PDF now (see FLKutReportEngine), so this
 class only needs to hold the finished QPicture pages for the small amount
 of code (FLReportPages, FLJasperEngine) that still wants a navigable page
 list - it carries no report-rendering logic of its own.
 ***************************************************************************/

#ifndef FLPAGECOLLECTION_H
#define FLPAGECOLLECTION_H

#include <qobject.h>
#include <qptrlist.h>
#include <qpicture.h>
#include <qsize.h>

#include "AQGlobal.h"

class AQ_EXPORT FLPageCollection : public QObject
{
  Q_OBJECT

public:

  FLPageCollection(QObject *parent = 0, const char *name = 0) :
    QObject(parent, name), currentIndex_(-1), pageSize_(0), pageOrientation_(0)
  {
    pages_.setAutoDelete(true);
  }

  ~FLPageCollection() {}

  QPicture *getCurrentPage() {
    return pages_.at(currentIndex_);
  }
  QPicture *getFirstPage() {
    currentIndex_ = pages_.isEmpty() ? -1 : 0;
    return pages_.first();
  }
  QPicture *getPreviousPage() {
    if (currentIndex_ > 0)
      --currentIndex_;
    return pages_.at(currentIndex_);
  }
  QPicture *getNextPage() {
    if (currentIndex_ >= 0 && currentIndex_ < (int)pages_.count() - 1)
      ++currentIndex_;
    return pages_.at(currentIndex_);
  }
  QPicture *getLastPage() {
    currentIndex_ = (int)pages_.count() - 1;
    return pages_.at(currentIndex_);
  }
  QPicture *getPageAt(uint i) {
    return pages_.at((int)i);
  }

  void clear() {
    pages_.clear();
    currentIndex_ = -1;
  }

  QPicture *appendPage() {
    QPicture *pic = new QPicture();
    pages_.append(pic);
    currentIndex_ = (int)pages_.count() - 1;
    return pic;
  }

  int getCurrentIndex() const {
    return currentIndex_;
  }
  void setCurrentPage(int idx) {
    if (idx >= 0 && idx < (int)pages_.count())
      currentIndex_ = idx;
  }

  void setPageSize(int s) {
    pageSize_ = s;
  }
  void setPageOrientation(int o) {
    pageOrientation_ = o;
  }
  void setPageDimensions(QSize dim) {
    pageDimensions_ = dim;
  }
  int pageSize() const {
    return pageSize_;
  }
  int pageOrientation() const {
    return pageOrientation_;
  }
  QSize pageDimensions() const {
    return pageDimensions_;
  }
  int pageCount() const {
    return (int)pages_.count();
  }

private:

  QPtrList<QPicture> pages_;
  int currentIndex_;
  int pageSize_;
  int pageOrientation_;
  QSize pageDimensions_;
};

#endif
