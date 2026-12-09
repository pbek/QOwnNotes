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

#include "webappclientservice.h"

#ifndef INTEGRATION_TESTS
#include <mainwindow.h>
#include <utils/gui.h>
#endif

#include <utils/misc.h>

#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSslError>
#include <QSysInfo>
#include <QWebSocket>
#include <QtWebSockets>
#include <memory>

#include "metricsservice.h"
#include "services/cryptoservice.h"
#include "services/settingsservice.h"

using namespace std;

QT_USE_NAMESPACE

namespace {
const auto tokenSettingKey = QStringLiteral("webAppClientService/token");

struct TokenCache {
    QString storedValue;
    QString token;
};

TokenCache &tokenCache() {
    static TokenCache cache;
    return cache;
}
}    // namespace

WebAppClientService *WebAppClientService::_instance = nullptr;

WebAppClientService *WebAppClientService::instance() { return _instance; }

WebAppClientService::WebAppClientService(QObject *parent) : QObject(parent) {
    _instance = this;

    if (!Utils::Misc::isWebAppSupportEnabled()) {
        return;
    }

    _webSocket = new QWebSocket();
    _heartbeatText = "qon-ping";
    generateSessionId();

    connect(_webSocket, &QWebSocket::connected, this, &WebAppClientService::onConnected);
    connect(_webSocket, &QWebSocket::disconnected, this, &WebAppClientService::onDisconnected);
    connect(_webSocket, &QWebSocket::sslErrors, this, &WebAppClientService::onSslErrors);
    connect(_webSocket, &QWebSocket::textMessageReceived, this,
            &WebAppClientService::onTextMessageReceived);
    connect(&_timerHeartbeat, SIGNAL(timeout()), this, SLOT(onSendHeartbeatText()));
    connect(&_timerReconnect, SIGNAL(timeout()), this, SLOT(onReconnect()));

    open();

    initClipboardService();
}

void WebAppClientService::open() {
    const QString token = getOrGenerateToken();

    // Try again later if the token couldn't be read yet, e.g. because the keychain isn't
    // unlocked yet at application start
    if (token.isEmpty()) {
        qWarning() << "No web app token available, trying to connect later";
        _timerReconnect.start(_reconnectTime);
        return;
    }

    _url = getServerUrl() + "/ws/" + token;
    // we don't want to show the token in the log
    qDebug() << "Opening socket connection to " << getServerUrl();
    _webSocket->open(_url);
}

void WebAppClientService::close() {
    _webSocket->close();
    _url = "";
}

/**
 * Keeps the current clipboard content
 *
 * @return true if something was kept
 */
bool WebAppClientService::keepClipboard() {
    QClipboard *clipboard = QApplication::clipboard();
    _clipboardTextContent = clipboard->text();
    const QMimeData *mimeData = clipboard->mimeData();
    const QPixmap pixmap = clipboard->pixmap();
    if (!pixmap.isNull()) {
        QByteArray byteArray;
        QBuffer buffer(&byteArray);
        buffer.open(QIODevice::WriteOnly);
        pixmap.save(&buffer, "PNG");

        _clipboardMimeType = "image/png";
        _clipboardContent = byteArray.toBase64();
    } else if (mimeData->hasHtml()) {
        _clipboardMimeType = "text/html";
        _clipboardContent = mimeData->html();
    } else if (mimeData->hasText()) {
        _clipboardMimeType = "text/plain";
        _clipboardContent = clipboard->text();
        // qDebug() << __func__ << "_clipboardContent: " << _clipboardContent;
    } else {
        return false;
    }

    return true;
}

bool WebAppClientService::sendClipboard() const {
    if (_clipboardContent == "" || _clipboardMimeType == "") {
        return false;
    }

    qDebug() << __func__ << "_clipboardMimeType: " << _clipboardMimeType;
    qDebug() << __func__ << "_clipboardContent: " << _clipboardContent;

    sendInsertIntoClipboard(_clipboardMimeType, _clipboardContent);
    return true;
}

bool WebAppClientService::sendClipboardAsText() const {
    if (_clipboardTextContent == "") {
        return false;
    }

    qDebug() << __func__ << "_clipboardTextContent: " << _clipboardTextContent;

    sendInsertIntoClipboard(QStringLiteral("text/plain"), _clipboardTextContent);
    return true;
}

void WebAppClientService::initClipboardService() {
    QClipboard *clipboard = QApplication::clipboard();

    // React to clipboard changes
    connect(clipboard, &QClipboard::dataChanged, this, [this]() {
        // We need to store the clipboard ourselves to preserve external clipboard changes we would
        // not catch otherwise
        keepClipboard();
    });
}

void WebAppClientService::sendInsertIntoClipboard(const QString &mimeType,
                                                  const QString &content) const {
    if (!_webSocket->isValid()) {
        return;
    }

    QJsonObject jsonObject;
    jsonObject["command"] = "insertIntoClipboard";
    jsonObject["mimeType"] = mimeType;
    jsonObject["sessionId"] = _sessionId;
    jsonObject["content"] = content;

    QJsonDocument jsonDoc(jsonObject);
    _webSocket->sendTextMessage(jsonDoc.toJson(QJsonDocument::Compact));
}

/**
 * Sends a register message with the connection name to the server
 */
void WebAppClientService::sendRegister() const {
    if (_webSocket == nullptr || !_webSocket->isValid()) {
        return;
    }

    QJsonObject jsonObject;
    jsonObject["command"] = "register";
    jsonObject["connectionName"] = getOrGenerateConnectionName();
    jsonObject["sessionId"] = _sessionId;

    QJsonDocument jsonDoc(jsonObject);
    _webSocket->sendTextMessage(jsonDoc.toJson(QJsonDocument::Compact));
}

/**
 * Sends a request to the server to get the list of connected devices
 */
void WebAppClientService::sendRequestConnectedDevices() const {
    if (_webSocket == nullptr || !_webSocket->isValid()) {
        return;
    }

    QJsonObject jsonObject;
    jsonObject["command"] = "getConnectedDevices";

    QJsonDocument jsonDoc(jsonObject);
    _webSocket->sendTextMessage(jsonDoc.toJson(QJsonDocument::Compact));
}

/**
 * Returns true if the WebSocket is currently connected
 */
bool WebAppClientService::checkIsConnected() const {
    return _webSocket != nullptr && _webSocket->state() == QAbstractSocket::ConnectedState;
}

QString WebAppClientService::getServerUrl() {
    return SettingsService()
        .value(QStringLiteral("webAppClientService/serverUrl"), getDefaultServerUrl())
        .toString();
}

QString WebAppClientService::getOrGenerateToken() {
    // Remember the last successfully read token, so we don't need to query the keychain
    // again (which could time out) as long as the stored value didn't change
    auto &cache = tokenCache();
    auto *cryptoService = CryptoService::instance();
    const QString stored = SettingsService().value(tokenSettingKey).toString();

    if (!stored.isEmpty() && stored == cache.storedValue && !cache.token.isEmpty()) {
        return cache.token;
    }

    if (stored.isEmpty()) {
        const QString token = Utils::Misc::generateRandomString(32);
        setToken(token);
        return token;
    }

    const QString token = cryptoService->decryptToStringWithPlaintextFallback(stored);
    if (token.isEmpty()) {
        // An unreadable keychain entry is not a missing token. Retry without rotating it.
        qWarning() << "The web app token could not be read from the keychain, "
                      "not generating a new one";
    } else if (token == stored) {
        setToken(token);
    } else {
        cache = {stored, token};
    }

    return token;
}

void WebAppClientService::setToken(const QString &token) {
    if (token.isEmpty()) {
        return;
    }

    const QString stored =
        CryptoService::instance()->encryptToString(token, CryptoService::webAppTokenKeychainKey());
    SettingsService().setValue(tokenSettingKey, stored);

    // The keychain reference can stay the same even when the secret changes.
    tokenCache() = {stored, token};
}

/**
 * Generates the default connection name using the QOwnNotes session name,
 * the current user/home dir name, and the hostname
 */
QString WebAppClientService::generateDefaultConnectionName() {
    const QString session = qApp->property("session").toString();
    const QString userName = QDir::home().dirName();
    const QString hostName = QSysInfo::machineHostName();

    // Build: qownnotes[-session]-username-hostname
    QString name = QStringLiteral("qownnotes");
    if (!session.isEmpty()) {
        name += QStringLiteral("-") + session;
    }
    name += QStringLiteral("-") + userName + QStringLiteral("-") + hostName;
    return name;
}

/**
 * Gets the stored connection name or generates and stores the default one
 */
QString WebAppClientService::getOrGenerateConnectionName() {
    QString name =
        SettingsService().value(QStringLiteral("webAppClientService/connectionName")).toString();

    if (name.isEmpty()) {
        name = generateDefaultConnectionName();
        SettingsService().setValue(QStringLiteral("webAppClientService/connectionName"), name);
    }

    return name;
}

void WebAppClientService::generateSessionId() {
    _sessionId = Utils::Misc::generateRandomString(20);
}

QString WebAppClientService::getDefaultServerUrl() {
#ifdef QT_NO_DEBUG
    return "wss://app.qownnotes.org";
#else
    return "ws://localhost:8080";
#endif
}

WebAppClientService::~WebAppClientService() {
    _timerHeartbeat.stop();
    _timerReconnect.stop();

    if (_webSocket != nullptr) {
        _webSocket->disconnect(this);
        _webSocket->close();
        delete _webSocket;
        _webSocket = nullptr;
    }

    if (_instance == this) {
        _instance = nullptr;
    }
}

void WebAppClientService::onConnected() {
    _timerHeartbeat.start(_heartbeatTime);
    _timerReconnect.stop();
    _reconnectFailedCount = 0;
    _heartbeatFailedCount = 0;

    Utils::Misc::printInfo(
        tr("QOwnNotes is now connected via websocket to %1").arg(getServerUrl()));

    // Send registration with connection name to the server
    sendRegister();
    sendRequestConnectedDevices();

    emit connectionStateChanged(true);
}

void WebAppClientService::onDisconnected() {
    // try to connect again after a time
    _timerHeartbeat.stop();
    _timerReconnect.start(_reconnectTime);

    Utils::Misc::printInfo(
        tr("QOwnNotes is now disconnected from websocket to %1").arg(getServerUrl()));

    emit connectionStateChanged(false);
    emit connectedDevicesUpdated(QStringList());
}

void WebAppClientService::onTextMessageReceived(const QString &message) {
    QJsonDocument jsonResponse = QJsonDocument::fromJson(message.toUtf8());
    QJsonObject jsonObject = jsonResponse.object();
    const QString command = jsonObject.value(QStringLiteral("command")).toString();
    MetricsService::instance()->sendVisitIfEnabled("webapp/command/" + command);
    qDebug() << __func__ << "message: " << message;
    qDebug() << __func__ << "command: " << command;

    if (message == _heartbeatText) {
        // Ignore heartbeat messages
        return;
    }

    if (command == "showWarning") {
        // Ignore the multiple-devices warning; it is no longer shown to the user
        // since connected devices are now shown in the settings dialog instead
        const QString msg = jsonObject.value(QStringLiteral("msg")).toString();
        qDebug() << "Web app server message (suppressed warning): " << msg;
    } else if (command == "connectedDevices") {
        // Receive the list of connected devices from the server
        const QJsonArray devicesArray = jsonObject.value(QStringLiteral("devices")).toArray();
        QStringList deviceNames;
        for (const QJsonValue &val : devicesArray) {
            deviceNames << val.toString();
        }
        emit connectedDevicesUpdated(deviceNames);
    } else if (command == "insertFile") {
#ifndef INTEGRATION_TESTS
        MainWindow *mainWindow = MainWindow::instance();
        if (mainWindow == nullptr) {
            return;
        }

        const QString fileDataUrl = jsonObject.value(QStringLiteral("file")).toString();

        if (Utils::Gui::question(mainWindow, tr("Image received"),
                                 tr("Insert image received from QOwnNotes web application?"),
                                 QStringLiteral("webapp-insert-image")) == QMessageBox::Yes) {
            // insert image into current note
            mainWindow->insertDataUrlAsFileIntoCurrentNote(fileDataUrl);
        }

        _webSocket->sendTextMessage(R"({"command": "confirmInsert"})");
#endif
    } else if (command == "insertIntoClipboard") {
        const QString sessionId = jsonObject.value(QStringLiteral("sessionId")).toString();

        // Skip messages from our own session to prevent clipboard loops
        if (sessionId == _sessionId) {
            qDebug() << "Skipping insertIntoClipboard from own session";
            return;
        }

        QClipboard *clipboard = QApplication::clipboard();
        const QString mimeType = jsonObject.value(QStringLiteral("mimeType")).toString();
        const QString content = jsonObject.value(QStringLiteral("content")).toString();
        qDebug() << __func__ << "mimeType: " << mimeType;
        qDebug() << __func__ << "content: " << content.left(200);

#ifndef INTEGRATION_TESTS
        MainWindow *mainWindow = MainWindow::instance();

        if (mimeType == "text/plain") {
            clipboard->setText(content, QClipboard::Clipboard);
            mainWindow->showStatusBarMessage(
                tr("Text received from web app and copied to clipboard"), QStringLiteral("📋"),
                5000);
        } else if (mimeType == "text/html") {
            std::unique_ptr<QMimeData> mimeData(new QMimeData());
            mimeData->setHtml(content);
            // clipboard->setText(content, QClipboard::Clipboard);
            // clipboard->setText(mimeData->text(), QClipboard::Clipboard);
            // TODO: This doesn't seem to get into the global clipboard yet
            clipboard->setMimeData(mimeData.release(), QClipboard::Clipboard);
            mainWindow->showStatusBarMessage(
                tr("HTML received from web app and copied to clipboard"), QStringLiteral("📋"),
                5000);
        } else if (mimeType == "image/png") {
            const QByteArray imageData = QByteArray::fromBase64(content.toUtf8());
            QImage image;
            image.loadFromData(imageData);
            clipboard->setImage(image, QClipboard::Clipboard);
            mainWindow->showStatusBarMessage(
                tr("Image received from web app and copied to clipboard"), QStringLiteral("📋"),
                5000);
        } else {
            qWarning() << "Unknown mime data type from web app: " << mimeType;
        }
#endif
    } else {
        qWarning() << "Unknown message from web app: " << message;
    }
}

void WebAppClientService::onSslErrors(const QList<QSslError> &errors) { qCritical() << errors; }

void WebAppClientService::onSendHeartbeatText() {
    auto sendByte = _webSocket->sendTextMessage(_heartbeatText);

    if (sendByte != _heartbeatText.toLocal8Bit().length()) {
        _heartbeatFailedCount++;
        qDebug() << "WebAppClientService heartbeat failed";

        if (_heartbeatFailedCount >= _reconnectHeartbeatTimerCount) {
            _timerHeartbeat.stop();
            _timerReconnect.start(_reconnectTime);
        }
    }
}

void WebAppClientService::onReconnect() {
    // close websocket
    _webSocket->close();

    if (_reconnectFailedCount >= _reconnectHeartbeatTimerCount) {
        _timerReconnect.stop();
    } else {
        qDebug() << "WebAppClientService attempts a reconnect";

        open();
        _reconnectFailedCount++;
    }
}
