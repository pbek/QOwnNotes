#pragma once

#include <QObject>

class TestSavedPropertyView : public QObject {
    Q_OBJECT

   private slots:
    void filtersAndSort();
    void optionalStorage();
    void mergePreservesDivergence();
};
