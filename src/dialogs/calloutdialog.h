#pragma once

#include "masterdialog.h"

namespace Ui {
class CalloutDialog;
}

class CalloutDialog : public MasterDialog {
    Q_OBJECT

   public:
    explicit CalloutDialog(QWidget *parent = nullptr);
    ~CalloutDialog() override;

    Q_REQUIRED_RESULT QString type() const;
    Q_REQUIRED_RESULT QString title() const;

   private:
    Ui::CalloutDialog *ui;
};
