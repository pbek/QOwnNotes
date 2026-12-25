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

#pragma once

#include <QObject>
#include <QSslError>
#include <QStringList>
#include <QTimer>

class QClipboard;
class QWebSocket;
class QSslError;
class QString;

class WebAppClientService : public QObject {
    Q_OBJECT
   public:
    void initClipboardService();
    explicit WebAppClientService(QObject *parent = nullptr);
    ~WebAppClientService() override;

    static WebAppClientService *instance();

    static QString getServerUrl();
    static QString getDefaultServerUrl();
    static QString getOrGenerateToken();
    static void setToken(const QString &token);
    static QString getClipboardToken();
    static bool setClipboardToken(const QString &token);
    static QString getOrGenerateConnectionName();
    static QString generateDefaultConnectionName();
    bool checkIsConnected() const;
    bool checkClipboardPaired() const;
    void sendRequestConnectedDevices() const;
    void sendRegister() const;
    void open();
    void close();
    bool sendClipboard() const;
    bool sendClipboardAsText() const;

   signals:
    void connectionStateChanged(bool connected);
    void connectedDevicesUpdated(const QStringList &deviceNames);

   private slots:
    void onConnected();
    void onDisconnected();
    void onTextMessageReceived(const QString &message);
    static void onSslErrors(const QList<QSslError> &errors);
    void onSendHeartbeatText();
    void onReconnect();

   private:
    static WebAppClientService *_instance;

    QWebSocket *_webSocket{};
    QWebSocket *_clipboardSocket{};
    QTimer _clipboardReconnect;
    QString _clipboardToken;
    bool _clipboardPeerReady = false;
    quint64 _clipboardPairGeneration = 0;
    QString _clipboardMimeType;
    QString _clipboardContent;
    QString _clipboardTextContent;
    bool _transferPromptOpen = false;
    const int _heartbeatTime = 600000;    // heartbeat data transmission time interval in ms
    const int _reconnectHeartbeatTimerCount =
        10;                              // needs heartbeat reconnection transmission failures
    const int _reconnectTime = 20000;    // reconnection time interval in ms
    int _heartbeatFailedCount = 0;       // send heartbeat failures
    int _reconnectFailedCount = 0;       // reconnection failures
    QTimer _timerHeartbeat;              // send heartbeat timer
    QTimer _timerReconnect;              // reconnection timer
    QString _heartbeatText;
    QString _sessionId;

    void generateSessionId();
    bool confirmTransfer(const QString &title, const QString &text);
    void openClipboardSocket();
    void onClipboardMessageReceived(const QString &message);
    bool sendInsertIntoClipboard(const QString &mimeType, const QString &content) const;
    bool keepClipboard();
};
