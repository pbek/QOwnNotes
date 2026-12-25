/*
 * Copyright (c) 2014-2026 Patrizio Bekerle -- <patrizio@bekerle.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; version 2 of the License.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License
 * for more details.
 *
 */

#include "webapplicationsettingswidget.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QMessageBox>
#include <QSysInfo>

#include "services/settingsservice.h"
#include "services/webappclientservice.h"
#include "ui_webapplicationsettingswidget.h"
#include "utils/misc.h"

WebApplicationSettingsWidget::WebApplicationSettingsWidget(QWidget *parent)
    : QWidget(parent), ui(new Ui::WebApplicationSettingsWidget) {
    ui->setupUi(this);

    // Hide QR code widget by default
    ui->qrCodeWidget->hide();

    // Web app settings (server URL, token, connection name, enable toggle) are all
    // applied live via MainWindow::reinitWebAppClientService() when settingsChanged fires —
    // no application restart is needed
}

WebApplicationSettingsWidget::~WebApplicationSettingsWidget() { delete ui; }

void WebApplicationSettingsWidget::initialize() {
    ui->webAppLabel->setText(
        ui->webAppLabel->text().arg(QStringLiteral("https://app.qownnotes.org/")));
}

void WebApplicationSettingsWidget::readSettings() {
    ui->enableWebApplicationCheckBox->setChecked(Utils::Misc::isWebAppSupportEnabled());
    on_enableWebApplicationCheckBox_toggled();

    ui->webAppServerUrlLineEdit->setText(WebAppClientService::getServerUrl());
    ui->webAppTokenLineEdit->setText(WebAppClientService::getOrGenerateToken());
    ui->clipboardTokenLineEdit->setText(WebAppClientService::getClipboardToken());
    ui->webAppConnectionNameLineEdit->setText(WebAppClientService::getOrGenerateConnectionName());
}

void WebApplicationSettingsWidget::storeSettings() {
    SettingsService settings;
    settings.setValue(QStringLiteral("enableWebAppSupport"),
                      ui->enableWebApplicationCheckBox->isChecked());
    settings.setValue(QStringLiteral("webAppClientService/serverUrl"),
                      ui->webAppServerUrlLineEdit->text());

    // Only save edits, not a stale or unreadable token loaded when the dialog opened.
    if (ui->webAppTokenLineEdit->isModified()) {
        WebAppClientService::setToken(ui->webAppTokenLineEdit->text());
        ui->webAppTokenLineEdit->setModified(false);
    }
    if (ui->clipboardTokenLineEdit->isModified()) {
        if (WebAppClientService::setClipboardToken(ui->clipboardTokenLineEdit->text().trimmed())) {
            ui->clipboardTokenLineEdit->setModified(false);
        } else {
            QMessageBox::warning(this, tr("Clipboard pairing"),
                                 tr("Could not save the clipboard pairing token. Generate a token "
                                    "or paste the complete 32-character token from the other "
                                    "desktop. Use a different token from the photo token."));
        }
    }

    settings.setValue(QStringLiteral("webAppClientService/connectionName"),
                      ui->webAppConnectionNameLineEdit->text());
}

void WebApplicationSettingsWidget::on_webAppServerUrlResetButton_clicked() {
    ui->webAppServerUrlLineEdit->setText(WebAppClientService::getDefaultServerUrl());
}

void WebApplicationSettingsWidget::on_webAppShowTokenButton_clicked() {
    ui->webAppTokenLineEdit->setEchoMode(ui->webAppTokenLineEdit->echoMode() ==
                                                 QLineEdit::EchoMode::Password
                                             ? QLineEdit::EchoMode::Normal
                                             : QLineEdit::EchoMode::Password);
}

void WebApplicationSettingsWidget::on_webAppCopyTokenButton_clicked() {
    QApplication::clipboard()->setText(ui->webAppTokenLineEdit->text());
}

void WebApplicationSettingsWidget::on_webAppGenerateTokenButton_clicked() {
    ui->webAppTokenLineEdit->setText(Utils::Misc::generateRandomString(32));
    ui->webAppTokenLineEdit->setModified(true);
    ui->webAppTokenLineEdit->setEchoMode(QLineEdit::EchoMode::Normal);
}

void WebApplicationSettingsWidget::on_clipboardGenerateTokenButton_clicked() {
    ui->clipboardTokenLineEdit->setText(Utils::Misc::generateRandomString(32));
    ui->clipboardTokenLineEdit->setModified(true);
    ui->clipboardShowTokenButton->setChecked(true);
    on_clipboardShowTokenButton_clicked(true);
}

void WebApplicationSettingsWidget::on_clipboardShowTokenButton_clicked(bool checked) {
    ui->clipboardTokenLineEdit->setEchoMode(checked ? QLineEdit::Normal : QLineEdit::Password);
}

void WebApplicationSettingsWidget::on_enableWebApplicationCheckBox_toggled() {
    bool checked = ui->enableWebApplicationCheckBox->isChecked();
    ui->webAppFrame->setEnabled(checked);
}

void WebApplicationSettingsWidget::on_webAppTokenLineEdit_textChanged(const QString &arg1) {
    ui->qrCodeWidget->setText(QStringLiteral("qontoken://") + arg1);
}

void WebApplicationSettingsWidget::on_showQRCodeButton_clicked() {
    ui->showQRCodeButton->hide();
    ui->qrCodeWidget->show();
}

void WebApplicationSettingsWidget::on_webAppConnectionNameResetButton_clicked() {
    ui->webAppConnectionNameLineEdit->setText(WebAppClientService::generateDefaultConnectionName());
}

void WebApplicationSettingsWidget::on_webAppConnectionNameLineEdit_textChanged(
    const QString &arg1) {
    // Store the new connection name immediately and re-send the register message
    // so other connected devices see the updated name without a restart
    SettingsService().setValue(QStringLiteral("webAppClientService/connectionName"), arg1);
    auto *service = WebAppClientService::instance();
    if (service != nullptr) {
        service->sendRegister();
    }
}

void WebApplicationSettingsWidget::on_webAppTestConnectionButton_clicked() {
    auto *service = WebAppClientService::instance();
    const bool connected = service != nullptr && service->checkIsConnected();
    if (connected) {
        QMessageBox::information(this, tr("Connection test"),
                                 tr("Successfully connected to the web application server."));
    } else {
        QMessageBox::warning(this, tr("Connection test"),
                             tr("Not connected to the web application server. "
                                "Please check the server URL and your network connection."));
    }
}

void WebApplicationSettingsWidget::on_refreshConnectedDevicesButton_clicked() {
    // Request the list of connected devices from the service
    auto *service = WebAppClientService::instance();
    if (service != nullptr) {
        service->sendRequestConnectedDevices();
    }
}

void WebApplicationSettingsWidget::updateConnectedDevices(const QStringList &deviceNames) {
    ui->connectedDevicesListWidget->clear();
    for (const QString &name : deviceNames) {
        ui->connectedDevicesListWidget->addItem(name);
    }
}
