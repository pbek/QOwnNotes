#include "test_cryptoservice.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QUuid>
#include <QWebSocket>
#include <QWebSocketServer>
#include <QtTest>
#include <memory>

#include "services/cryptoservice.h"
#include "services/settingsservice.h"
#include "services/webappclientservice.h"
#include "widgets/settings/webapplicationsettingswidget.h"

void TestCryptoService::testKeychainMigrationNoticeAcknowledgment() {
    SettingsService settings;
    settings.clear();
    QVERIFY(!CryptoService::shouldShowKeychainMigrationNotice());

    // An undecryptable legacy secret remains pending, just like a failed keychain write.
    const QString secret = QStringLiteral("AwI=");
    const QString secretKey = QStringLiteral("ai/openai/apiKey");
    settings.setValue(secretKey, secret);
    QVERIFY(CryptoService::shouldShowKeychainMigrationNotice());

    CryptoService::acknowledgeKeychainMigrationNotice();
    QVERIFY(!CryptoService::shouldShowKeychainMigrationNotice());
    QVERIFY(CryptoService::hasLegacySecretsToMigrate());
    QCOMPARE(settings.value(secretKey).toString(), secret);

    // Recreating the service must not reset the persisted acknowledgment.
    CryptoService service;
    QVERIFY(!CryptoService::shouldShowKeychainMigrationNotice());
    QVERIFY(CryptoService::hasLegacySecretsToMigrate());
    QCOMPARE(settings.value(secretKey).toString(), secret);
    QSettings persistedSettings;
    QVERIFY(persistedSettings.value(QStringLiteral("security/keychainMigrationNoticeAcknowledged"))
                .toBool());
    settings.clear();
}

void TestCryptoService::testAcknowledgmentDoesNotPreventMigration() {
    SettingsService settings;
    settings.clear();
    const quint64 key = 1234567;
    settings.setValue(QStringLiteral("cryptoKey"), key);
    SimpleCrypt crypt(key);
    const QString secretKey = QStringLiteral("ai/openai/apiKey");
    settings.setValue(secretKey, crypt.encryptToString(QString()));
    QVERIFY(CryptoService::hasLegacySecretsToMigrate());

    CryptoService::acknowledgeKeychainMigrationNotice();
    CryptoService service;
    QCOMPARE(settings.value(secretKey).toString(), QString());
    QVERIFY(!CryptoService::hasLegacySecretsToMigrate());
    QVERIFY(!CryptoService::shouldShowKeychainMigrationNotice());
    settings.clear();
}

void TestCryptoService::testMigrateEncryptedEmptySecrets() {
    SettingsService settings;
    settings.clear();
    const quint64 key = 1234567;
    settings.setValue(QStringLiteral("cryptoKey"), key);

    SimpleCrypt crypt(key);
    const QString encryptedEmpty = crypt.encryptToString(QString());
    QVERIFY(!encryptedEmpty.isEmpty());
    settings.setValue(QStringLiteral("ownCloud/todoCalendarCalDAVPassword"), encryptedEmpty);
    settings.setValue(QStringLiteral("ai/groq/apiKey"), encryptedEmpty);
    settings.setValue(QStringLiteral("ai/openrouter/apiKey"), encryptedEmpty);
    settings.setValue(QStringLiteral("ai/openai/apiKey"), encryptedEmpty);
    settings.setValue(QStringLiteral("webSocketServerService/token"), encryptedEmpty);

    QSqlDatabase db = QSqlDatabase::database(QStringLiteral("disk"));
    QVERIFY(db.isOpen());

    // Remove the inserted rows even if a QVERIFY/QCOMPARE returns early, because
    // the test database is persistent and leftover script rows break later runs
    struct RowCleanup {
        explicit RowCleanup(const QSqlDatabase &database) : db(database) {}
        QSqlDatabase db;
        int cloudId = -1;
        int scriptId = -1;
        ~RowCleanup() {
            QSqlQuery query(db);
            if (cloudId != -1) {
                query.exec(
                    QStringLiteral("DELETE FROM cloudConnection WHERE id = %1").arg(cloudId));
            }
            if (scriptId != -1) {
                query.exec(QStringLiteral("DELETE FROM script WHERE id = %1").arg(scriptId));
            }
        }
    } rowCleanup(db);

    QSqlQuery cloudQuery(db);
    cloudQuery.prepare(QStringLiteral("INSERT INTO cloudConnection (password) VALUES (:password)"));
    cloudQuery.bindValue(QStringLiteral(":password"), encryptedEmpty);
    QVERIFY(cloudQuery.exec());
    const int cloudId = cloudQuery.lastInsertId().toInt();
    rowCleanup.cloudId = cloudId;

    QJsonObject scriptSettings;
    scriptSettings.insert(QStringLiteral("!password"), encryptedEmpty);
    QSqlQuery scriptQuery(db);
    scriptQuery.prepare(
        QStringLiteral("INSERT INTO script (settings_variables_json) VALUES (:settings)"));
    scriptQuery.bindValue(QStringLiteral(":settings"),
                          QString::fromUtf8(QJsonDocument(scriptSettings).toJson()));
    QVERIFY(scriptQuery.exec());
    const int scriptId = scriptQuery.lastInsertId().toInt();
    rowCleanup.scriptId = scriptId;

    QVERIFY(CryptoService::hasLegacySecretsToMigrate());
    CryptoService service;

    QCOMPARE(settings.value(QStringLiteral("ownCloud/todoCalendarCalDAVPassword")).toString(),
             QString());
    QCOMPARE(settings.value(QStringLiteral("ai/groq/apiKey")).toString(), QString());
    QCOMPARE(settings.value(QStringLiteral("ai/openrouter/apiKey")).toString(), QString());
    QCOMPARE(settings.value(QStringLiteral("ai/openai/apiKey")).toString(), QString());
    QCOMPARE(settings.value(QStringLiteral("webSocketServerService/token")).toString(), QString());
    QSqlQuery verifyQuery(db);
    verifyQuery.prepare(QStringLiteral("SELECT password FROM cloudConnection WHERE id = :id"));
    verifyQuery.bindValue(QStringLiteral(":id"), cloudId);
    QVERIFY(verifyQuery.exec());
    QVERIFY(verifyQuery.next());
    QCOMPARE(verifyQuery.value(0).toString(), QString());

    verifyQuery.prepare(
        QStringLiteral("SELECT settings_variables_json FROM script WHERE id = :id"));
    verifyQuery.bindValue(QStringLiteral(":id"), scriptId);
    QVERIFY(verifyQuery.exec());
    QVERIFY(verifyQuery.next());
    const QJsonObject migratedScriptSettings =
        QJsonDocument::fromJson(verifyQuery.value(0).toString().toUtf8()).object();
    QCOMPARE(migratedScriptSettings.value(QStringLiteral("!password")).toString(), QString());
    QVERIFY(!CryptoService::hasLegacySecretsToMigrate());

    settings.clear();
}

void TestCryptoService::testPreserveUndecryptableSecrets() {
    SettingsService settings;
    settings.clear();
    const quint64 key = 1234567;
    settings.setValue(QStringLiteral("cryptoKey"), key);

    SimpleCrypt crypt(key);
    QByteArray damaged =
        QByteArray::fromBase64(crypt.encryptToString(QStringLiteral("password")).toLatin1());
    damaged[damaged.size() - 1] = damaged.at(damaged.size() - 1) ^ 1;
    const QString corrupted = QString::fromLatin1(damaged.toBase64());
    const QString truncated = QStringLiteral("AwI=");
    const QString unchecked = QStringLiteral("AwAA");
    settings.setValue(QStringLiteral("ownCloud/password"), corrupted);
    settings.setValue(QStringLiteral("ai/groq/apiKey"), truncated);
    settings.setValue(QStringLiteral("ai/openai/apiKey"), unchecked);

    CryptoService service;

    QCOMPARE(settings.value(QStringLiteral("ownCloud/password")).toString(), corrupted);
    QCOMPARE(settings.value(QStringLiteral("ai/groq/apiKey")).toString(), truncated);
    QCOMPARE(settings.value(QStringLiteral("ai/openai/apiKey")).toString(), unchecked);
    QVERIFY(CryptoService::hasLegacySecretsToMigrate());
    settings.clear();
}

void TestCryptoService::testWebAppTokenChange() {
    SettingsService settings;
    const QString key = QStringLiteral("webAppClientService/token");
    const QString enabledKey = QStringLiteral("enableWebAppSupport");
    const QString urlKey = QStringLiteral("webAppClientService/serverUrl");
    struct Cleanup {
        QStringList keys;
        ~Cleanup() {
            SettingsService settings;
            for (const auto &key : keys) {
                settings.remove(key);
            }
        }
    } cleanup{{key, enabledKey, urlKey, QStringLiteral("webAppClientService/connectionName")}};

    QWebSocketServer server(QStringLiteral("Token change test"), QWebSocketServer::NonSecureMode);
    QVERIFY(server.listen(QHostAddress::LocalHost));
    settings.setValue(enabledKey, true);
    settings.setValue(urlKey, server.serverUrl().toString(QUrl::StripTrailingSlash));

    const QString firstToken = QString(32, QLatin1Char('a'));
    const QString newToken = QString(32, QLatin1Char('b'));
    WebAppClientService::setToken(firstToken);
    const QString stored = settings.value(key).toString();
    {
        WebAppClientService service;
        QTRY_VERIFY(server.hasPendingConnections());
        std::unique_ptr<QWebSocket> connection(server.nextPendingConnection());
        QCOMPARE(connection->requestUrl().path(), QStringLiteral("/ws/") + firstToken);
    }

    WebApplicationSettingsWidget settingsPage;
    WebApplicationSettingsWidget unchangedPage;
    settingsPage.readSettings();
    unchangedPage.readSettings();
    auto *tokenInput = settingsPage.findChild<QLineEdit *>(QStringLiteral("webAppTokenLineEdit"));
    QVERIFY(tokenInput != nullptr);
    QCOMPARE(tokenInput->text(), firstToken);
    tokenInput->selectAll();
    QTest::keyClicks(tokenInput, newToken);
    QCOMPARE(tokenInput->text(), newToken);
    settingsPage.storeSettings();
    unchangedPage.storeSettings();
    if (CryptoService::isKeychainReference(stored)) {
        // Updating a keychain secret doesn't change its reference.
        QCOMPARE(settings.value(key).toString(), stored);
    }
    QCOMPARE(WebAppClientService::getOrGenerateToken(), newToken);
    QCOMPARE(CryptoService::instance()->decryptToString(settings.value(key).toString()), newToken);
    settingsPage.readSettings();
    QCOMPARE(tokenInput->text(), newToken);
    {
        WebAppClientService service;
        QTRY_VERIFY(server.hasPendingConnections());
        std::unique_ptr<QWebSocket> connection(server.nextPendingConnection());
        QCOMPARE(connection->requestUrl().path(), QStringLiteral("/ws/") + newToken);
    }
}

void TestCryptoService::testPreserveUnreadableWebAppToken() {
    SettingsService settings;
    const QString key = QStringLiteral("webAppClientService/token");
    const QString missingKey = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString reference = QStringLiteral("qtkeychain:") +
                              QString::fromLatin1(missingKey.toUtf8().toBase64(
                                  QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    settings.setValue(key, reference);
    const QString token = WebAppClientService::getOrGenerateToken();
    const QString stored = settings.value(key).toString();
    settings.remove(key);
    QVERIFY(token.isEmpty());
    QCOMPARE(stored, reference);
}
