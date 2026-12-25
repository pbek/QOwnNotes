#include "cryptoservice.h"

#include <qtkeychain/keychain.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTimer>
#include <QUuid>

#if defined(Q_OS_UNIX) && !defined(Q_OS_MAC) && !defined(Q_OS_ANDROID)
#define QON_KEYCHAIN_DBUS_PROBE
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#endif

#include "services/databaseservice.h"
#include "services/settingsservice.h"

#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
#include <QRandomGenerator>
#endif

namespace {
const auto KeychainMarkerPrefix = QStringLiteral("qtkeychain:");
const int DefaultKeychainTimeout = 2;

const QStringList &encryptedSettingsKeys() {
    static const QStringList keys = {
        QStringLiteral("networking/proxyPassword"),
        QStringLiteral("ownCloud/password"),
        QStringLiteral("ownCloud/todoCalendarCalDAVPassword"),
        QStringLiteral("ai/openrouter/apiKey"),
        QStringLiteral("ai/groq/apiKey"),
        QStringLiteral("ai/openai/apiKey"),
        QStringLiteral("webAppClientService/clipboardToken"),
    };
    return keys;
}

const QStringList &plaintextFallbackSettingsKeys() {
    static const QStringList keys = {
        QStringLiteral("webSocketServerService/bookmarkSuggestionApiToken"),
        QStringLiteral("webSocketServerService/token"),
        QStringLiteral("webAppClientService/token"),
        QStringLiteral("ai/mcpServerToken"),
        QStringLiteral("languageToolApiKey"),
    };
    return keys;
}

struct KeychainJobResult {
    bool ok;
    bool timedOut;
};

QString keychainServiceName() {
    QString serviceName = QStringLiteral("QOwnNotes");

#ifdef QT_DEBUG
    serviceName += QStringLiteral("Debug");
#endif

    const QString session = qApp->property("session").toString();
    if (!session.isEmpty()) {
        serviceName += QStringLiteral("-") + session;
    }

    return serviceName;
}

KeychainJobResult executeKeychainJob(QKeychain::Job *job) {
    QEventLoop loop;
    QTimer timer;
    bool timedOut = false;

    timer.setSingleShot(true);
    job->setAutoDelete(false);
    QObject::connect(job, &QKeychain::Job::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timer, &QTimer::timeout, &loop, [&loop, &timedOut]() {
        timedOut = true;
        loop.quit();
    });
    job->start();
    timer.start(CryptoService::keychainTimeout() * 1000);
    loop.exec();

    if (timedOut) {
        // Let the backend finish and clean up later; deleting active keychain jobs can leave
        // backend callbacks with dangling private data.
        job->setAutoDelete(true);
        return {false, true};
    }

    return {job->error() == QKeychain::NoError, false};
}

void appendKeychainReference(QStringList *references, const QString &value) {
    if (references == nullptr || !CryptoService::isKeychainReference(value) ||
        references->contains(value)) {
        return;
    }

    references->append(value);
}

void appendScriptKeychainReferences(QStringList *references, const QString &settingsVariablesJson) {
    const QJsonObject jsonObject = QJsonDocument::fromJson(settingsVariablesJson.toUtf8()).object();

    for (auto it = jsonObject.constBegin(); it != jsonObject.constEnd(); ++it) {
        if (it.key().startsWith(QStringLiteral("!"))) {
            appendKeychainReference(references, it.value().toString());
        }
    }
}

bool isLegacySecret(const QString &value) {
    return !value.isEmpty() && !CryptoService::isKeychainReference(value);
}

bool containsLegacyScriptSecret(const QString &settingsVariablesJson) {
    const QJsonObject jsonObject = QJsonDocument::fromJson(settingsVariablesJson.toUtf8()).object();

    for (auto it = jsonObject.constBegin(); it != jsonObject.constEnd(); ++it) {
        if (it.key().startsWith(QStringLiteral("!")) && isLegacySecret(it.value().toString())) {
            return true;
        }
    }

    return false;
}

#ifdef QON_KEYCHAIN_DBUS_PROBE
/**
 * Checks if a secret service (Secret Service API or KWallet) is running or can be
 * started via D-Bus activation. This doesn't touch any keychain items, so it never
 * triggers an unlock prompt.
 */
bool isDBusSecretServiceReachable() {
    QDBusConnection bus = QDBusConnection::sessionBus();

    if (!bus.isConnected()) {
        return false;
    }

    QDBusConnectionInterface *busInterface = bus.interface();

    if (busInterface == nullptr) {
        return false;
    }

    static const QStringList serviceNames = {
        QStringLiteral("org.freedesktop.secrets"),
        QStringLiteral("org.kde.kwalletd6"),
        QStringLiteral("org.kde.kwalletd5"),
    };

    for (const QString &serviceName : serviceNames) {
        if (busInterface->isServiceRegistered(serviceName).value()) {
            return true;
        }
    }

    // Use the raw D-Bus call, because QDBusConnectionInterface::activatableServiceNames()
    // is only available since Qt 5.14
    const QDBusReply<QStringList> activatableReply =
        busInterface->call(QStringLiteral("ListActivatableNames"));

    if (!activatableReply.isValid()) {
        return false;
    }

    const QStringList activatableNames = activatableReply.value();

    for (const QString &serviceName : serviceNames) {
        if (activatableNames.contains(serviceName)) {
            return true;
        }
    }

    return false;
}
#endif

bool detectKeychainAvailability() {
#ifdef QON_KEYCHAIN_DBUS_PROBE
    // QKeychain::isAvailable() only checks if the libsecret library could be loaded on Linux,
    // so we also need to check if there is a secret service that can actually store secrets
    if (!isDBusSecretServiceReachable()) {
        return false;
    }
#endif

    return QKeychain::isAvailable();
}
}    // namespace

CryptoService::CryptoService(QObject *parent) : QObject(parent), _migrationStarted(false) {
    SettingsService settings;
    qint64 cryptoKey = settings.value(QStringLiteral("cryptoKey")).toUInt();

    // generate a key if we don't have one
    if (cryptoKey == 0) {
#if QT_VERSION < QT_VERSION_CHECK(5, 10, 0)
        cryptoKey = qrand();
#else
        cryptoKey = QRandomGenerator::global()->generate();
#endif
        settings.setValue(QStringLiteral("cryptoKey"), cryptoKey);
    }

    _simpleCrypt = new SimpleCrypt(static_cast<quint64>(cryptoKey));
    migrateSecrets();
}

/**
 * Fetches the global instance of the class
 * The instance will be created if it doesn't exist.
 */
CryptoService *CryptoService::instance() {
    auto *cryptoService = qApp->property("cryptoService").value<CryptoService *>();

    if (cryptoService == nullptr) {
        cryptoService = createInstance(nullptr);
    }

    return cryptoService;
}

/**
 * Creates a global instance of the class
 */
CryptoService *CryptoService::createInstance(QObject *parent) {
    auto *cryptoService = new CryptoService(parent);

    qApp->setProperty("cryptoService", QVariant::fromValue<CryptoService *>(cryptoService));

    return cryptoService;
}

/**
 * Encrypts a string as string
 */
QString CryptoService::encryptToString(const QString &text) {
    if (text.isEmpty()) {
        return QString();
    }

#if QT_VERSION >= QT_VERSION_CHECK(5, 11, 0)
    const QString uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
#else
    QString uuid = QUuid::createUuid().toString();
    uuid.remove(QLatin1Char('{'));
    uuid.remove(QLatin1Char('}'));
#endif

    const QString key = QStringLiteral("secrets/") + uuid;
    return storeSecret(key, text);
}

/**
 * Stores a string in the keychain under a stable key and returns the stored reference.
 */
QString CryptoService::encryptToString(const QString &text, const QString &key) {
    if (text.isEmpty()) {
        return QString();
    }

    return storeSecret(key, text);
}

/**
 * Decrypts a string as string
 */
QString CryptoService::decryptToString(const QString &text) {
    const QString key = keyFromMarker(text);

    if (!key.isEmpty()) {
        return readSecret(key);
    }

    return legacyDecryptToString(text);
}

QString CryptoService::decryptToStringWithPlaintextFallback(const QString &text) {
    const QString plainText = decryptToString(text);

    if (plainText.isEmpty() && !text.isEmpty() && !isKeychainReference(text)) {
        return text;
    }

    return plainText;
}

bool CryptoService::isKeychainReference(const QString &text) {
    return text.startsWith(KeychainMarkerPrefix);
}

QString CryptoService::webAppTokenKeychainKey() {
    // Portable and installed profiles can have the same session name but separate settings.
    // Keep their writes separate. Existing references still resolve to their original keys.
    const auto profileId =
        QCryptographicHash::hash(QSettings().fileName().toUtf8(), QCryptographicHash::Sha256);
    return QStringLiteral("settings/webAppClientService/token/") +
           QString::fromLatin1(profileId.toHex());
}

bool CryptoService::deleteSecret(const QString &storedValueOrKey) const {
    const QString key =
        isKeychainReference(storedValueOrKey) ? keyFromMarker(storedValueOrKey) : storedValueOrKey;

    if (key.isEmpty()) {
        return false;
    }

    auto *job = new QKeychain::DeletePasswordJob(keychainServiceName());
    job->setKey(key);

    const KeychainJobResult result = executeKeychainJob(job);
    const bool ok = !result.timedOut && (job->error() == QKeychain::NoError ||
                                         job->error() == QKeychain::EntryNotFound);

    if (result.timedOut) {
        qWarning() << "Timed out deleting secret from keychain:" << key;
    } else if (!ok) {
        qWarning() << "Could not delete secret from keychain:" << key << job->errorString();
    }

    if (!result.timedOut) {
        delete job;
    }
    return ok;
}

void CryptoService::deleteSecrets(const QStringList &storedValuesOrKeys) const {
    for (const QString &storedValueOrKey : storedValuesOrKeys) {
        deleteSecret(storedValueOrKey);
    }
}

QStringList CryptoService::keychainReferencesFromSettings(const QSettings &settings) {
    QStringList references;

    for (const QString &key : settings.allKeys()) {
        appendKeychainReference(&references, settings.value(key).toString());
    }

    return references;
}

QStringList CryptoService::keychainReferencesFromDiskDatabase() {
    QStringList references;

    if (QCoreApplication::instance() == nullptr) {
        return references;
    }

    const QString path = DatabaseService::getDiskDatabasePath();

    if (!QFile::exists(path)) {
        return references;
    }

    const QString connectionName =
        QStringLiteral("keychain-reference-collector-%1").arg(QUuid::createUuid().toString());
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
    db.setDatabaseName(path);

    if (!db.open()) {
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(connectionName);
        return references;
    }

    {
        QSqlQuery cloudConnectionQuery(db);
        if (cloudConnectionQuery.exec(QStringLiteral("SELECT password FROM cloudConnection"))) {
            while (cloudConnectionQuery.next()) {
                appendKeychainReference(&references, cloudConnectionQuery.value(0).toString());
            }
        }
    }

    {
        QSqlQuery scriptQuery(db);
        if (scriptQuery.exec(QStringLiteral("SELECT settings_variables_json FROM script"))) {
            while (scriptQuery.next()) {
                appendScriptKeychainReferences(&references, scriptQuery.value(0).toString());
            }
        }
    }

    db.close();
    db = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName);

    return references;
}

int CryptoService::keychainTimeout() {
    SettingsService settings;

    return qBound(
        1, settings.value(QStringLiteral("keychainTimeout"), DefaultKeychainTimeout).toInt(), 120);
}

/**
 * Checks once per application run if a system keychain can be used to store secrets.
 * If there is none, keychain writes are skipped and secrets are kept in the legacy storage.
 */
bool CryptoService::isKeychainAvailable() {
    // Demo tokens belong only to the disposable settings, never the desktop keychain.
    const QString screenshotRoot = qEnvironmentVariable("QOWNNOTES_SCREENSHOT_ROOT");
    const QString root = QDir(screenshotRoot).canonicalPath();
    if (!screenshotRoot.isEmpty() && !root.isEmpty() &&
        QFileInfo(QSettings().fileName()).canonicalFilePath().startsWith(root + QLatin1Char('/')) &&
        QFile::exists(root + QStringLiteral("/screenshot-profile"))) {
        return false;
    }
    static int availability = -1;

    if (availability == -1) {
        availability = detectKeychainAvailability() ? 1 : 0;

        if (availability == 0) {
            qWarning() << "No system keychain is available, secrets will be stored with the "
                          "legacy encryption";
        }
    }

    return availability == 1;
}

bool CryptoService::shouldShowKeychainMigrationNotice() {
    SettingsService settings;
    return !settings.value(QStringLiteral("security/keychainMigrationNoticeAcknowledged"), false)
                .toBool() &&
           hasLegacySecretsToMigrate();
}

void CryptoService::acknowledgeKeychainMigrationNotice() {
    SettingsService settings;
    // Acknowledging the notice must not mark migration as complete or prevent future retries.
    settings.setValue(QStringLiteral("security/keychainMigrationNoticeAcknowledged"), true);
    settings.sync();
}

bool CryptoService::hasLegacySecretsToMigrate() {
    SettingsService settings;

    for (const QString &key : encryptedSettingsKeys()) {
        if (isLegacySecret(settings.value(key).toString())) {
            return true;
        }
    }

    for (const QString &key : plaintextFallbackSettingsKeys()) {
        if (isLegacySecret(settings.value(key).toString())) {
            return true;
        }
    }

    if (!QSqlDatabase::contains(QStringLiteral("disk"))) {
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database(QStringLiteral("disk"));
    if (!db.isOpen()) {
        return false;
    }

    QSqlQuery cloudConnectionQuery(db);
    if (cloudConnectionQuery.exec(QStringLiteral("SELECT password FROM cloudConnection"))) {
        while (cloudConnectionQuery.next()) {
            if (isLegacySecret(cloudConnectionQuery.value(0).toString())) {
                return true;
            }
        }
    }

    QSqlQuery scriptQuery(db);
    if (scriptQuery.exec(QStringLiteral("SELECT settings_variables_json FROM script"))) {
        while (scriptQuery.next()) {
            if (containsLegacyScriptSecret(scriptQuery.value(0).toString())) {
                return true;
            }
        }
    }

    return false;
}

QString CryptoService::legacyEncryptToString(const QString &text) {
    // Keep this compatible with the pre-qtkeychain SimpleCrypt storage format.
    return _simpleCrypt->encryptToString(text);
}

QString CryptoService::legacyDecryptToString(const QString &text) {
    // Keep this compatible with the pre-qtkeychain SimpleCrypt storage format.
    return _simpleCrypt->decryptToString(text);
}

QString CryptoService::markerForKey(const QString &key) const {
    return KeychainMarkerPrefix +
           QString::fromLatin1(key.toUtf8().toBase64(QByteArray::Base64UrlEncoding |
                                                     QByteArray::OmitTrailingEquals));
}

QString CryptoService::keyFromMarker(const QString &text) const {
    if (!isKeychainReference(text)) {
        return QString();
    }

    const QByteArray encoded = text.mid(QString(KeychainMarkerPrefix).length()).toLatin1();
    return QString::fromUtf8(QByteArray::fromBase64(
        encoded, QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

QString CryptoService::storeSecret(const QString &key, const QString &text) {
    if (writeSecret(key, text)) {
        return markerForKey(key);
    }

    // A missing keychain was already reported once in isKeychainAvailable()
    if (isKeychainAvailable()) {
        qWarning() << "Could not store secret in keychain, falling back to legacy encryption:"
                   << key;
    }

    return legacyEncryptToString(text);
}

QString CryptoService::readSecret(const QString &key) const {
    auto *job = new QKeychain::ReadPasswordJob(keychainServiceName());
    job->setKey(key);

    const KeychainJobResult result = executeKeychainJob(job);
    const QString text = result.ok ? job->textData() : QString();

    if (result.timedOut) {
        qWarning() << "Timed out reading secret from keychain:" << key;
    } else if (!result.ok && job->error() != QKeychain::EntryNotFound) {
        qWarning() << "Could not read secret from keychain:" << key << job->errorString();
    }

    if (!result.timedOut) {
        delete job;
    }
    return text;
}

bool CryptoService::writeSecret(const QString &key, const QString &text) const {
    // Don't attempt to write to a keychain that doesn't exist, the callers will fall back
    // to the legacy storage
    if (!isKeychainAvailable()) {
        return false;
    }

    auto *job = new QKeychain::WritePasswordJob(keychainServiceName());
    job->setKey(key);
    job->setTextData(text);

    const KeychainJobResult result = executeKeychainJob(job);

    if (result.timedOut) {
        qWarning() << "Timed out writing secret to keychain:" << key;
    } else if (!result.ok) {
        qWarning() << "Could not write secret to keychain:" << key << job->errorString();
    }

    if (!result.timedOut) {
        delete job;
    }
    return result.ok;
}

bool CryptoService::migrateSecret(QString *storedValue, const QString &key,
                                  bool allowPlaintextFallback) {
    if (storedValue == nullptr || storedValue->isEmpty() || isKeychainReference(*storedValue)) {
        return false;
    }

    // SimpleCrypt returns an empty string both for an empty secret and for failed decryption.
    // Only clear values with an integrity check: otherwise malformed input can appear to
    // decrypt successfully, and its short-input path does not update lastError().
    const QByteArray cipher = QByteArray::fromBase64(storedValue->toLatin1());
    const bool hasIntegrityCheck =
        cipher.size() >= 5 && cipher.at(0) == char(0x03) &&
        ((cipher.at(1) & SimpleCrypt::CryptoFlagChecksum) != 0 ||
         (cipher.size() >= 23 && (cipher.at(1) & SimpleCrypt::CryptoFlagHash) != 0));
    QString plainText = legacyDecryptToString(*storedValue);
    const bool decrypted =
        hasIntegrityCheck && _simpleCrypt->lastError() == SimpleCrypt::ErrorNoError;

    if (decrypted && plainText.isEmpty()) {
        storedValue->clear();
        return true;
    }

    if (plainText.isEmpty() && allowPlaintextFallback) {
        plainText = *storedValue;
    }

    if (plainText.isEmpty()) {
        return false;
    }

    if (!writeSecret(key, plainText)) {
        if (allowPlaintextFallback && *storedValue == plainText) {
            *storedValue = legacyEncryptToString(plainText);
            return true;
        }

        return false;
    }

    *storedValue = markerForKey(key);
    return true;
}

void CryptoService::migrateSecrets() {
    if (_migrationStarted) {
        return;
    }

    _migrationStarted = true;
    migrateSettingsSecrets();
    migrateCloudConnectionSecrets();
    migrateScriptSecrets();
}

void CryptoService::migrateSettingsSecrets() {
    SettingsService settings;

    for (const QString &settingsKey : encryptedSettingsKeys()) {
        QString value = settings.value(settingsKey).toString();

        if (migrateSecret(&value, QStringLiteral("settings/") + settingsKey, false)) {
            settings.setValue(settingsKey, value);
        }
    }

    for (const QString &settingsKey : plaintextFallbackSettingsKeys()) {
        QString value = settings.value(settingsKey).toString();

        const QString key = settingsKey == QStringLiteral("webAppClientService/token")
                                ? webAppTokenKeychainKey()
                                : QStringLiteral("settings/") + settingsKey;
        if (migrateSecret(&value, key, true)) {
            settings.setValue(settingsKey, value);
        }
    }
}

void CryptoService::migrateCloudConnectionSecrets() {
    if (!QSqlDatabase::contains(QStringLiteral("disk"))) {
        return;
    }

    QSqlDatabase db = QSqlDatabase::database(QStringLiteral("disk"));

    if (!db.isOpen()) {
        return;
    }

    QSqlQuery selectQuery(db);
    selectQuery.prepare(QStringLiteral("SELECT id, password FROM cloudConnection"));

    if (!selectQuery.exec()) {
        return;
    }

    while (selectQuery.next()) {
        const int id = selectQuery.value(QStringLiteral("id")).toInt();
        QString password = selectQuery.value(QStringLiteral("password")).toString();

        if (!migrateSecret(&password,
                           QStringLiteral("database/cloudConnection/%1/password").arg(id), false)) {
            continue;
        }

        QSqlQuery updateQuery(db);
        updateQuery.prepare(
            QStringLiteral("UPDATE cloudConnection SET password = :password WHERE id = :id"));
        updateQuery.bindValue(QStringLiteral(":password"), password);
        updateQuery.bindValue(QStringLiteral(":id"), id);

        if (!updateQuery.exec()) {
            qWarning() << "Could not migrate cloud connection password to keychain:"
                       << updateQuery.lastError();
        }
    }
}

void CryptoService::migrateScriptSecrets() {
    if (!QSqlDatabase::contains(QStringLiteral("disk"))) {
        return;
    }

    QSqlDatabase db = QSqlDatabase::database(QStringLiteral("disk"));

    if (!db.isOpen()) {
        return;
    }

    QSqlQuery selectQuery(db);
    selectQuery.prepare(QStringLiteral("SELECT id, settings_variables_json FROM script"));

    if (!selectQuery.exec()) {
        return;
    }

    while (selectQuery.next()) {
        const int id = selectQuery.value(QStringLiteral("id")).toInt();
        const QString settingsVariablesJson =
            selectQuery.value(QStringLiteral("settings_variables_json")).toString();
        QJsonObject jsonObject = QJsonDocument::fromJson(settingsVariablesJson.toUtf8()).object();
        bool changed = false;

        for (auto it = jsonObject.begin(); it != jsonObject.end(); ++it) {
            if (!it.key().startsWith(QStringLiteral("!"))) {
                continue;
            }

            QString value = it.value().toString();
            const QString secretKey =
                QStringLiteral("database/script/%1/settings/%2").arg(id).arg(it.key());

            if (migrateSecret(&value, secretKey, false)) {
                it.value() = value;
                changed = true;
            }
        }

        if (!changed) {
            continue;
        }

        QSqlQuery updateQuery(db);
        updateQuery.prepare(
            QStringLiteral("UPDATE script SET settings_variables_json = "
                           ":settings_variables_json WHERE id = :id"));
        updateQuery.bindValue(QStringLiteral(":settings_variables_json"),
                              QString::fromUtf8(QJsonDocument(jsonObject).toJson()));
        updateQuery.bindValue(QStringLiteral(":id"), id);

        if (!updateQuery.exec()) {
            qWarning() << "Could not migrate script secret to keychain:" << updateQuery.lastError();
        }
    }
}
