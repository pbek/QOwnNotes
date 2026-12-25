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
#endif

#include <utils/misc.h>

#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QDir>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMessageBox>
#include <QPointer>
#include <QRegularExpression>
#include <QSslError>
#include <QSysInfo>
#include <QWebSocket>
#include <QtWebSockets>
#include <memory>

#include "services/cryptoservice.h"
#include "services/settingsservice.h"

using namespace std;

QT_USE_NAMESPACE

namespace {
const auto tokenSettingKey = QStringLiteral("webAppClientService/token");
const auto clipboardTokenSettingKey = QStringLiteral("webAppClientService/clipboardToken");
constexpr auto maxMessageSize = 20 * 1024 * 1024;
const QRegularExpression clipboardTokenPattern(QStringLiteral("\\A[0-9a-zA-Z]{32}\\z"));

struct TokenCache {
    QString storedValue;
    QString token;
};

TokenCache &tokenCache() {
    static TokenCache cache;
    return cache;
}

TokenCache &clipboardTokenCache() {
    static TokenCache cache;
    return cache;
}

QUrl relayUrl(const QString &endpoint) {
    QUrl url(WebAppClientService::getServerUrl(), QUrl::StrictMode);
    const QString host = url.host();
    const bool loopback = host == "localhost" || host == "127.0.0.1" || host == "::1";
    if (!url.isValid() || host.isEmpty() || !url.userInfo().isEmpty() || url.hasQuery() ||
        url.hasFragment() || (url.scheme() != "wss" && !(loopback && url.scheme() == "ws"))) {
        return {};
    }

    QString path = url.path();
    while (path.endsWith('/')) {
        path.chop(1);
    }
    url.setPath(path + endpoint);
    return url;
}

#ifndef INTEGRATION_TESTS
bool validImageSize(QImageReader &reader) {
    constexpr auto maxImagePixels = 40'000'000;
    const QSize size = reader.size();
    return !size.isEmpty() && qint64(size.width()) * size.height() <= maxImagePixels;
}

bool validNoteImage(const QString &dataUrl) {
    static const QRegularExpression header(
        QStringLiteral("\\Adata:image/(jpeg|jpg|png|gif|webp);base64,"));
    const auto match = header.match(dataUrl);
    if (!match.hasMatch()) {
        return false;
    }
    const auto decoded = QByteArray::fromBase64Encoding(dataUrl.mid(match.capturedEnd()).toLatin1(),
                                                        QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded) {
        return false;
    }
    QByteArray imageData = decoded.decoded;
    QBuffer buffer(&imageData);
    buffer.open(QIODevice::ReadOnly);
    const QByteArray format = match.captured(1).toLatin1();
    QImageReader reader(&buffer, format == "jpg" ? QByteArray("jpeg") : format);
    reader.setAutoDetectImageFormat(false);
    return validImageSize(reader);
}
#endif
}    // namespace

WebAppClientService *WebAppClientService::_instance = nullptr;

WebAppClientService *WebAppClientService::instance() { return _instance; }

WebAppClientService::WebAppClientService(QObject *parent) : QObject(parent) {
    _instance = this;

    if (!Utils::Misc::isWebAppSupportEnabled()) {
        return;
    }

    _webSocket = new QWebSocket();
    _webSocket->setMaxAllowedIncomingFrameSize(maxMessageSize);
    _webSocket->setMaxAllowedIncomingMessageSize(maxMessageSize);
    _heartbeatText = "qon-ping";
    generateSessionId();

    connect(_webSocket, &QWebSocket::connected, this, &WebAppClientService::onConnected);
    connect(_webSocket, &QWebSocket::disconnected, this, &WebAppClientService::onDisconnected);
    connect(_webSocket, &QWebSocket::sslErrors, this, &WebAppClientService::onSslErrors);
    connect(_webSocket, &QWebSocket::textMessageReceived, this,
            &WebAppClientService::onTextMessageReceived);
    connect(&_timerHeartbeat, SIGNAL(timeout()), this, SLOT(onSendHeartbeatText()));
    connect(&_timerReconnect, SIGNAL(timeout()), this, SLOT(onReconnect()));

    _clipboardSocket = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    _clipboardSocket->setMaxAllowedIncomingFrameSize(maxMessageSize);
    _clipboardSocket->setMaxAllowedIncomingMessageSize(maxMessageSize);
    _clipboardReconnect.setSingleShot(true);
    connect(&_clipboardReconnect, &QTimer::timeout, this,
            &WebAppClientService::openClipboardSocket);
    connect(_clipboardSocket, &QWebSocket::sslErrors, this, &WebAppClientService::onSslErrors);
    connect(_clipboardSocket, &QWebSocket::connected, this, [this]() {
        const QJsonObject auth{{"token", _clipboardToken}};
        _clipboardSocket->sendTextMessage(QJsonDocument(auth).toJson(QJsonDocument::Compact));
        _clipboardToken.clear();
    });
    connect(_clipboardSocket, &QWebSocket::stateChanged, this,
            [this](QAbstractSocket::SocketState state) {
                if (state == QAbstractSocket::UnconnectedState) {
                    _clipboardToken.clear();
                    _clipboardPeerReady = false;
                    ++_clipboardPairGeneration;
                    _clipboardReconnect.start(_reconnectTime);
                }
            });
    connect(_clipboardSocket, &QWebSocket::textMessageReceived, this,
            &WebAppClientService::onClipboardMessageReceived);

    open();
    openClipboardSocket();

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

    static const QRegularExpression tokenPattern(QStringLiteral("\\A[0-9a-zA-Z]{1,128}\\z"));
    const QUrl url = relayUrl(QStringLiteral("/ws/") + token);
    if (url.isEmpty() || !tokenPattern.match(token).hasMatch()) {
        qWarning() << "Invalid Web Application URL or pairing token; use WSS for remote relays";
        return;
    }

    _webSocket->open(url);
}

void WebAppClientService::close() { _webSocket->close(); }

void WebAppClientService::openClipboardSocket() {
    if (_clipboardSocket == nullptr ||
        _clipboardSocket->state() != QAbstractSocket::UnconnectedState) {
        return;
    }
    const QUrl url = relayUrl(QStringLiteral("/ws/clipboard-pair"));
    if (url.isEmpty() || SettingsService().value(clipboardTokenSettingKey).toString().isEmpty()) {
        return;
    }
    _clipboardToken = getClipboardToken();
    if (!_clipboardToken.isEmpty()) {
        if (_clipboardToken == getOrGenerateToken()) {
            qWarning() << "Clipboard pairing requires a different token from photo pairing";
            _clipboardToken.clear();
        } else {
            _clipboardSocket->open(url);
        }
    } else {
        // The configured keychain entry may not be readable at startup yet.
        _clipboardReconnect.start(_reconnectTime);
    }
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

    return sendInsertIntoClipboard(_clipboardMimeType, _clipboardContent);
}

bool WebAppClientService::sendClipboardAsText() const {
    if (_clipboardTextContent == "") {
        return false;
    }

    return sendInsertIntoClipboard(QStringLiteral("text/plain"), _clipboardTextContent);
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

bool WebAppClientService::sendInsertIntoClipboard(const QString &mimeType,
                                                  const QString &content) const {
    if (!checkClipboardPaired()) {
        return false;
    }

    QJsonObject jsonObject;
    jsonObject["command"] = "insertIntoClipboard";
    jsonObject["mimeType"] = mimeType;
    jsonObject["sessionId"] = _sessionId;
    jsonObject["content"] = content;

    QJsonDocument jsonDoc(jsonObject);
    const QByteArray data = jsonDoc.toJson(QJsonDocument::Compact);
    return data.size() <= maxMessageSize && _clipboardSocket->sendTextMessage(data) > 0;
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

bool WebAppClientService::checkClipboardPaired() const {
    return _clipboardSocket != nullptr && _clipboardSocket->isValid() && _clipboardPeerReady;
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

QString WebAppClientService::getClipboardToken() {
    const QString stored = SettingsService().value(clipboardTokenSettingKey).toString();
    if (stored.isEmpty()) {
        return {};
    }
    auto &cache = clipboardTokenCache();
    if (stored != cache.storedValue) {
        const QString token = CryptoService::instance()->decryptToString(stored);
        if (!clipboardTokenPattern.match(token).hasMatch()) {
            return {};
        }
        cache = {stored, token};
    }
    return cache.token;
}

bool WebAppClientService::setClipboardToken(const QString &token) {
    SettingsService settings;
    auto *crypto = CryptoService::instance();
    if (token.isEmpty()) {
        const QString stored = settings.value(clipboardTokenSettingKey).toString();
        settings.remove(clipboardTokenSettingKey);
        clipboardTokenCache() = {};
        if (!stored.isEmpty() && CryptoService::isKeychainReference(stored)) {
            crypto->deleteSecret(stored);
        }
    } else {
        if (!clipboardTokenPattern.match(token).hasMatch() || token == getOrGenerateToken()) {
            return false;
        }
        const QString stored = crypto->encryptToString(
            token, CryptoService::webAppTokenKeychainKey() + QStringLiteral("/clipboard"));
        if (stored.isEmpty()) {
            return false;
        }
        settings.setValue(clipboardTokenSettingKey, stored);
        clipboardTokenCache() = {stored, token};
    }

    if (auto *service = instance(); service != nullptr && service->_clipboardSocket != nullptr) {
        service->_clipboardPeerReady = false;
        ++service->_clipboardPairGeneration;
        service->_clipboardToken.clear();
        service->_clipboardSocket->abort();
        service->_clipboardReconnect.stop();
        service->openClipboardSocket();
    }
    return true;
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
    _clipboardReconnect.stop();
    if (_clipboardSocket != nullptr) {
        _clipboardSocket->disconnect(this);
        delete _clipboardSocket;
    }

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

    Utils::Misc::printInfo(tr("QOwnNotes is now connected to the web application relay"));

    // Send registration with connection name to the server
    sendRegister();
    sendRequestConnectedDevices();

    emit connectionStateChanged(true);
}

void WebAppClientService::onDisconnected() {
    // try to connect again after a time
    _timerHeartbeat.stop();
    _timerReconnect.start(_reconnectTime);

    Utils::Misc::printInfo(tr("QOwnNotes is now disconnected from the web application relay"));

    emit connectionStateChanged(false);
    emit connectedDevicesUpdated(QStringList());
}

bool WebAppClientService::confirmTransfer(const QString &title, const QString &text) {
#ifndef INTEGRATION_TESTS
    MainWindow *mainWindow = MainWindow::instance();
    if (mainWindow == nullptr || _transferPromptOpen) {
        return false;
    }
    const QPointer<WebAppClientService> service(this);
    _transferPromptOpen = true;
    const auto answer = QMessageBox::question(mainWindow, title, text,
                                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (service != nullptr) {
        service->_transferPromptOpen = false;
        return answer == QMessageBox::Yes;
    }
#else
    Q_UNUSED(title);
    Q_UNUSED(text);
#endif
    return false;
}

void WebAppClientService::onTextMessageReceived(const QString &message) {
    if (message == _heartbeatText) {
        return;
    }
    QJsonDocument jsonResponse = QJsonDocument::fromJson(message.toUtf8());
    QJsonObject jsonObject = jsonResponse.object();
    const QString command = jsonObject.value(QStringLiteral("command")).toString();
    if (command == "connectedDevices") {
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
        if (mainWindow == nullptr || _transferPromptOpen) {
            return;
        }

        const QString fileDataUrl = jsonObject.value(QStringLiteral("file")).toString();
        const QPointer<WebAppClientService> service(this);
        const bool accepted = confirmTransfer(
            tr("Image received"),
            tr("Insert an image from a device connected to the web application relay?"));
        if (service == nullptr || !checkIsConnected()) {
            return;
        }
        const bool inserted = accepted && validNoteImage(fileDataUrl) &&
                              mainWindow->insertDataUrlAsFileIntoCurrentNote(fileDataUrl);
        QJsonObject response{{"command", "confirmInsert"}, {"inserted", inserted}};
        const auto transferId = jsonObject.value(QStringLiteral("transferId")).toString();
        if (!transferId.isEmpty() && transferId.size() <= 64) {
            response["transferId"] = transferId;
        }
        _webSocket->sendTextMessage(QJsonDocument(response).toJson(QJsonDocument::Compact));
#endif
    }
}

void WebAppClientService::onClipboardMessageReceived(const QString &message) {
    const QJsonObject jsonObject = QJsonDocument::fromJson(message.toUtf8()).object();
    const QString command = jsonObject.value(QStringLiteral("command")).toString();
    if (command == "clipboardPairReady") {
        const bool ready = jsonObject.value(QStringLiteral("ready")).toBool();
        if (ready != _clipboardPeerReady) {
            ++_clipboardPairGeneration;
            _clipboardPeerReady = ready;
        }
        return;
    }
    if (command == "insertIntoClipboard" && checkClipboardPaired()) {
#ifndef INTEGRATION_TESTS
        const QString sessionId = jsonObject.value(QStringLiteral("sessionId")).toString();

        // Skip messages from our own session to prevent clipboard loops
        if (sessionId == _sessionId) {
            qDebug() << "Skipping insertIntoClipboard from own session";
            return;
        }

        const QString mimeType = jsonObject.value(QStringLiteral("mimeType")).toString();
        const QString content = jsonObject.value(QStringLiteral("content")).toString();

        MainWindow *mainWindow = MainWindow::instance();
        if (mainWindow == nullptr ||
            (mimeType != "text/plain" && mimeType != "text/html" && mimeType != "image/png")) {
            return;
        }
        const QPointer<WebAppClientService> service(this);
        const auto generation = _clipboardPairGeneration;
        if (!confirmTransfer(tr("Clipboard content received"),
                             tr("Replace your clipboard with content from the paired desktop?")) ||
            service == nullptr || !checkClipboardPaired() ||
            generation != _clipboardPairGeneration) {
            return;
        }

        QClipboard *clipboard = QApplication::clipboard();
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
            auto decoded = QByteArray::fromBase64Encoding(content.toLatin1(),
                                                          QByteArray::AbortOnBase64DecodingErrors);
            if (!decoded) {
                return;
            }
            QByteArray imageData = std::move(decoded.decoded);
            QBuffer buffer(&imageData);
            buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer, "png");
            reader.setAutoDetectImageFormat(false);
            if (!validImageSize(reader)) {
                return;
            }
            const QImage image = reader.read();
            if (image.isNull()) {
                return;
            }
            clipboard->setImage(image, QClipboard::Clipboard);
            mainWindow->showStatusBarMessage(
                tr("Image received from web app and copied to clipboard"), QStringLiteral("📋"),
                5000);
        }
#endif
    }
}

void WebAppClientService::onSslErrors(const QList<QSslError> &errors) {
    for (const auto &error : errors) {
        qWarning() << "Web Application TLS certificate error:" << error.error();
    }
}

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
