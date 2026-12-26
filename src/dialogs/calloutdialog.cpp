#include "calloutdialog.h"

#include "ui_calloutdialog.h"

CalloutDialog::CalloutDialog(QWidget *parent) : MasterDialog(parent), ui(new Ui::CalloutDialog) {
    ui->setupUi(this);
    afterSetupUI();

    ui->typeComboBox->addItem(tr("Note"), QStringLiteral("NOTE"));
    ui->typeComboBox->addItem(tr("Tip"), QStringLiteral("TIP"));
    ui->typeComboBox->addItem(tr("Warning"), QStringLiteral("WARNING"));
}

CalloutDialog::~CalloutDialog() { delete ui; }

QString CalloutDialog::type() const { return ui->typeComboBox->currentData().toString(); }

QString CalloutDialog::title() const { return ui->titleLineEdit->text(); }
