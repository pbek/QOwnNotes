#pragma once

#include <QObject>

class TestFakeVim : public QObject {
    Q_OBJECT

   private slots:
    void readOnlyCommands();
    void lockingCancelsPendingInput();
};
