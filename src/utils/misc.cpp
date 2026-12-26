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

#include "misc.h"

#include <entities/calendaritem.h>
#include <entities/cloudconnection.h>
#include <entities/colormode.h>
#include <entities/note.h>
#include <entities/notefolder.h>
#include <entities/notesubfolder.h>
#include <entities/script.h>
#include <services/cloudservice.h>
#include <services/databaseservice.h>
#include <services/updateservice.h>
#include <threads/scriptthread.h>

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QCoreApplication>
#include <QDataStream>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QHash>
#include <QHttpMultiPart>
#include <QJSValue>
#include <QJsonDocument>
#include <QMimeDatabase>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPrinter>
#include <QProcess>
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#include <QStringBuilder>
#include <QTemporaryFile>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextLayout>
#include <QTime>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QXmlStreamReader>
#include <QtGui/QIcon>
#include <algorithm>
#include <random>
#include <utility>

#include "gui.h"
#include "helpers/codetohtmlconverter.h"
#include "services/settingsservice.h"
#if (QT_VERSION < QT_VERSION_CHECK(5, 6, 0))
#include <QHostInfo>
#endif

#include "build_number.h"
#include "libraries/sonnet/src/core/speller.h"
#include "release.h"
#include "version.h"

#ifndef INTEGRATION_TESTS
#include <QScreen>
#if (QT_VERSION < QT_VERSION_CHECK(5, 6, 0))
#include <QGuiApplication>
#endif
#endif

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
#include <QRandomGenerator>
#include <QStandardPaths>
#endif

enum SearchEngines {
    Google = 0,
    Bing = 1,
    DuckDuckGo = 2,
    Yahoo = 3,
    GoogleScholar = 4,
    Yandex = 5,
    AskDotCom = 6,
    Qwant = 7,
    Startpage = 8
};

namespace {
QString environmentVariableValue(const char *name) {
#if (QT_VERSION >= QT_VERSION_CHECK(5, 10, 0))
    return qEnvironmentVariable(name);
#else
    return QString::fromLocal8Bit(qgetenv(name));
#endif
}

class DebugInformationAnonymizer {
   public:
    void addReplacement(const QString &text, const QString &placeholder) {
        if (text.isEmpty() || (text == placeholder)) {
            return;
        }

        _replacements.append(qMakePair(text, placeholder));
    }

    void addPath(const QString &path, const QString &placeholder) {
        if (path.isEmpty()) {
            return;
        }

        const QString normalizedPath = QDir::cleanPath(QDir::fromNativeSeparators(path));
        const QString normalizedPlaceholder = QDir::fromNativeSeparators(placeholder);
        const QString nativePlaceholder = QDir::toNativeSeparators(placeholder);

        addReplacement(normalizedPath, normalizedPlaceholder);
        addReplacement(QDir::toNativeSeparators(normalizedPath), nativePlaceholder);
        addReplacement(QDir::fromNativeSeparators(path), normalizedPlaceholder);
        addReplacement(QDir::toNativeSeparators(path), nativePlaceholder);
    }

    QString anonymize(QString text) const {
        auto replacements = _replacements;
        std::sort(replacements.begin(), replacements.end(),
                  [](const QPair<QString, QString> &first, const QPair<QString, QString> &second) {
                      return first.first.size() > second.first.size();
                  });

        for (const auto &replacement : replacements) {
            text.replace(replacement.first, replacement.second);
        }

        return text;
    }

   private:
    QList<QPair<QString, QString>> _replacements;
};

QString anonymizedUserPath(QString path) {
    path = QDir::cleanPath(QDir::fromNativeSeparators(path));
    const int separatorPosition = path.lastIndexOf(QLatin1Char('/'));

    if (separatorPosition < 0) {
        return QStringLiteral("<user>");
    }

    return path.left(separatorPosition + 1) + QStringLiteral("<user>");
}

QString anonymizedDebugInformationValue(const QVariant &value) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    switch (value.typeId()) {
#else
    switch (value.type()) {
#endif
        case QMetaType::QStringList:
            return QStringLiteral("<anonymized string list with %1 item(s)>")
                .arg(value.toStringList().count());
        case QMetaType::QVariantList:
            return QStringLiteral("<anonymized variant list with %1 item(s)>")
                .arg(value.toList().count());
        case QMetaType::QByteArray:
        case QMetaType::User:
            return QStringLiteral("<binary data>");
        default:
            return QStringLiteral("<anonymized>");
    }
}

bool isAnonymizedDebugInformationKey(const QString &key) {
    static const QStringList anonymizedKeys = {
        QStringLiteral("recentNoteFolders"),
        QStringLiteral("webAppClientService/connectionName"),
        QStringLiteral("ownCloud/serverUrl"),
        QStringLiteral("ownCloud/userName"),
        QStringLiteral("ownCloud/todoCalendarCalDAVServerUrl"),
        QStringLiteral("ownCloud/todoCalendarCalDAVUsername"),
        QStringLiteral("ownCloud/todoCalendarUrlList"),
        QStringLiteral("ownCloud/todoCalendarDisplayNameList"),
        QStringLiteral("ownCloud/todoCalendarEnabledList"),
        QStringLiteral("ownCloud/todoCalendarEnabledUrlList"),
        QStringLiteral("TodoDialog/todoListSelectorSelectedItem"),
        QStringLiteral("ownCloudInfo/connectionErrorMessage"),
    };
    return anonymizedKeys.contains(key) || key.startsWith(QStringLiteral("savedSearches/"));
}

bool isHiddenDebugEnvironmentKey(const QString &key) {
    static const QRegularExpression secretKeyRegex(
        QStringLiteral(
            R"((^|_)(TOKEN|SECRET|PASSWORD|PASS|API_KEY|AUTH|COOKIE|CREDENTIALS?)(_|$))"),
        QRegularExpression::CaseInsensitiveOption);

    return secretKeyRegex.match(key).hasMatch();
}

QString anonymizedDebugEnvironmentValue(const QString &key, const QString &value,
                                        const DebugInformationAnonymizer &anonymizer) {
    const QString upperKey = key.toUpper();

    if (isHiddenDebugEnvironmentKey(key)) {
        return QStringLiteral("<hidden>");
    }

    if ((upperKey == QStringLiteral("USER")) || (upperKey == QStringLiteral("USERNAME")) ||
        (upperKey == QStringLiteral("LOGNAME")) || (upperKey == QStringLiteral("HOSTNAME")) ||
        (upperKey == QStringLiteral("COMPUTERNAME")) || (upperKey == QStringLiteral("MAIL"))) {
        return QStringLiteral("<anonymized>");
    }

    if ((upperKey == QStringLiteral("HOME")) || (upperKey == QStringLiteral("USERPROFILE")) ||
        (upperKey == QStringLiteral("HOMEPATH"))) {
        return anonymizer.anonymize(value);
    }

    if ((upperKey == QStringLiteral("TMP")) || (upperKey == QStringLiteral("TEMP")) ||
        (upperKey == QStringLiteral("TMPDIR"))) {
        return anonymizer.anonymize(value);
    }

    return anonymizer.anonymize(value);
}
}    // namespace

/**
 * Open the given path with an appropriate application
 * (thank you to qBittorrent for the inspiration)
 */
void Utils::Misc::openPath(const QString &absolutePath) {
    const QString path = QDir::fromNativeSeparators(absolutePath);
    // Hack to access samba shares with QDesktopServices::openUrl
    if (path.startsWith(QStringLiteral("//")))
        QDesktopServices::openUrl(QDir::toNativeSeparators(QStringLiteral("file:") % path));
    else
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

/**
 * Opens the parent directory of the given path with a file manager and select
 * (if possible) the item at the given path
 * (thank you to qBittorrent for the inspiration)
 */
void Utils::Misc::openFolderSelect(const QString &absolutePath,
                                   const QString &questionDialogIdentifier) {
    if (!questionDialogIdentifier.isEmpty() &&
        Utils::Gui::questionNoSkipOverride(
            QApplication::activeWindow(),
            QCoreApplication::translate("Utils::Misc", "Open folder in file manager"),
            QCoreApplication::translate("Utils::Misc",
                                        "Do you want to show this item in your file manager?"),
            questionDialogIdentifier, QMessageBox::Yes | QMessageBox::No,
            QMessageBox::Yes) != QMessageBox::Yes) {
        return;
    }

    const QString path = QDir::fromNativeSeparators(absolutePath);
#ifdef Q_OS_WIN
    if (QFileInfo(path).exists()) {
        // Syntax is: explorer /select, "C:\Folder1\Folder2\file_to_select"
        // Dir separators MUST be win-style slashes

        // QProcess::startDetached() has an obscure bug. If the path has
        // no spaces and a comma(and maybe other special characters) it doesn't
        // get wrapped in quotes. So explorer.exe can't find the correct path
        // anddisplays the default one. If we wrap the path in quotes and pass
        // it to QProcess::startDetached() explorer.exe still shows the default
        // path. In this case QProcess::startDetached() probably puts its
        // own quotes around ours.

        STARTUPINFO startupInfo;
        ::ZeroMemory(&startupInfo, sizeof(startupInfo));
        startupInfo.cb = sizeof(startupInfo);

        PROCESS_INFORMATION processInfo;
        ::ZeroMemory(&processInfo, sizeof(processInfo));

        QString cmd = QStringLiteral("explorer.exe /select,\"%1\"")
                          .arg(QDir::toNativeSeparators(absolutePath));
        LPWSTR lpCmd = new WCHAR[cmd.size() + 1];
        cmd.toWCharArray(lpCmd);
        lpCmd[cmd.size()] = 0;

        bool ret = ::CreateProcessW(NULL, lpCmd, NULL, NULL, FALSE, 0, NULL, NULL, &startupInfo,
                                    &processInfo);
        delete[] lpCmd;

        if (ret) {
            ::CloseHandle(processInfo.hProcess);
            ::CloseHandle(processInfo.hThread);
        }
    } else {
        // If the item to select doesn't exist, try to open its parent
        openPath(path.left(path.lastIndexOf("/")));
    }
#elif defined(Q_OS_UNIX) && !defined(Q_OS_MAC)
    static const auto fullXdgMimePath = QStandardPaths::findExecutable(QStringLiteral("xdg-mime"));
    if (!fullXdgMimePath.isEmpty() && QFileInfo(path).exists()) {
        QProcess proc;
        QString output;
        proc.start(fullXdgMimePath, QStringList{"query", "default", "inode/directory"});
        proc.waitForFinished();
        output = proc.readLine().simplified();
        if (output == QStringLiteral("dolphin.desktop") ||
            output == QStringLiteral("org.kde.dolphin.desktop")) {
            proc.startDetached(QStringLiteral("dolphin"),
                               QStringList{"--select", QDir::toNativeSeparators(path)});
        } else if (output == QStringLiteral("nautilus.desktop") ||
                   output == QStringLiteral("org.gnome.Nautilus.desktop") ||
                   output == QStringLiteral("nautilus-folder-handler.desktop")) {
            proc.startDetached(QStringLiteral("nautilus"),
                               QStringList{"--no-desktop", QDir::toNativeSeparators(path)});
        } else if (output == QStringLiteral("caja-folder-handler.desktop")) {
            const QDir dir = QFileInfo(path).absoluteDir();
            const QString absDir = dir.absolutePath();
            proc.startDetached(QStringLiteral("caja"),
                               QStringList{"--no-desktop", QDir::toNativeSeparators(absDir)});
        } else if (output == QStringLiteral("nemo.desktop")) {
            proc.startDetached(QStringLiteral("nemo"),
                               QStringList{"--no-desktop", QDir::toNativeSeparators(path)});
        } else if (output == QStringLiteral("konqueror.desktop") ||
                   output == QStringLiteral("kfmclient_dir.desktop")) {
            proc.startDetached(QStringLiteral("konqueror"),
                               QStringList{"--select", QDir::toNativeSeparators(path)});
        } else {
            openPath(path.left(path.lastIndexOf(QLatin1Char('/'))));
        }
    } else {
        // if the item to select doesn't exist, try to open its parent
        openPath(path.left(path.lastIndexOf(QLatin1Char('/'))));
    }
#else
    openPath(path.left(path.lastIndexOf(QLatin1Char('/'))));
#endif
}

/**
 * Removes a string from the start if it starts with it
 */
QString Utils::Misc::removeIfStartsWith(QString text, const QString &removeString) {
    if (text.startsWith(removeString)) {
        text.remove(
            QRegularExpression(QStringLiteral("^") + QRegularExpression::escape(removeString)));
    }

    return text;
}

/**
 * Removes a string from the end if it ends with it
 */
QString Utils::Misc::removeIfEndsWith(QString text, const QString &removeString) {
    if (text.endsWith(removeString)) {
        text.remove(
            QRegularExpression(QRegularExpression::escape(removeString) + QStringLiteral("$")));
    }

    return text;
}

/**
 * Adds a string to the beginning of a string if it doesn't start with it
 */
QString Utils::Misc::prependIfDoesNotStartWith(QString text, const QString &startString) {
    if (!text.startsWith(startString)) {
        text.prepend(startString);
    }

    return text;
}

/**
 * Adds a string to the end of a string if it doesn't end with it
 */
QString Utils::Misc::appendIfDoesNotEndWith(QString text, const QString &endString) {
    if (!text.endsWith(endString)) {
        text.append(endString);
    }

    return text;
}

/**
 * Shortens text and adds a sequence string if text is too long
 */
QString Utils::Misc::shorten(QString text, int length, const QString &sequence) {
    if (text.length() > length) {
        int newLength = length - sequence.length();

        if (newLength < 0) {
            newLength = 0;
        }

        return (text.left(newLength) + sequence).left(length);
    }

    return text;
}

/**
 * Cycles text through lowercase, uppercase, start case, and sentence case
 */
QString Utils::Misc::cycleTextCase(const QString &text) {
    if (text.isEmpty()) return text;

    const QString asLower = text.toLower();
    const QString asUpper = text.toUpper();

    // OK no matter what
    if (text == asLower) {
        return asUpper;
    }

    const QString asStart = toStartCase(text);
    const QString asSentence = toSentenceCase(text);

    if (text == asUpper) {
        if (asUpper == asStart) {
            // text == asUpper == asStart == asSentence && text != asLower
            if (asUpper == asSentence) {
                return asLower;
            }
            // text == asUpper == asStart && text != asSentence
            else {
                return asSentence;
            }
        }
        // text == asUpper && text != asStart
        else {
            return asStart;
        }
    }

    if (text == asStart) {
        // text == asStart == asSentence && asSentence != asLower
        if (asStart == asSentence) {
            return asLower;
        }
        // text == asStart && text != asSentence
        else {
            return asSentence;
        }
    }

    return asLower;
}

/**
 * Converts text to sentence case
 */
QString Utils::Misc::toSentenceCase(const QString &text) {
    // A sentence is a string of characters immediately preceded by:
    // (beginning of string followed by any amount of horizontal or vertical
    //     whitespace) or
    // (any of [.?!] followed by at least one horizontal or vertical
    //     whitespace)
    static const QRegularExpression sentenceSplitter(
        QStringLiteral(R"((^[\s\v]*|[.?!][\s\v]+)\K)"));

    QStringList sentences = text.toLower().split(sentenceSplitter);

    for (QString &sentence : sentences) {
        if (sentence.length() > 0) {
            sentence = sentence.left(1).toUpper() + sentence.right(sentence.length() - 1);
        }
    }

    return sentences.join(QString());
}

/**
 * Converts text to start case
 */
QString Utils::Misc::toStartCase(const QString &text) {
    // A word is a string of characters immediately preceded by horizontal or
    // vertical whitespace
    static const QRegularExpression wordSplitter(QStringLiteral("(?<=[\\s\\v])"));

    QStringList words = text.toLower().split(wordSplitter);

    for (QString &word : words) {
        if (word.length() > 0) {
            word = word.at(0).toUpper() % word.right(word.length() - 1);
        }
    }

    return words.join(QString());
}

/**
 * Starts an executable detached with parameters
 *
 * @param executablePath the path of the executable
 * @param parameters a list of parameter strings
 * @param workingDirectory the directory to run the executable from (optional)
 * @return true on success, false otherwise
 */
bool Utils::Misc::startDetachedProcess(const QString &executablePath, const QStringList &parameters,
                                       QString workingDirectory) {
    QProcess process;

    if (workingDirectory.isEmpty()) {
        // set the directory to run the executable from
        // process.setWorkingDirectory() doesn't seem
        // to do anything under Windows
        workingDirectory = QCoreApplication::applicationDirPath();
    }

    // start executablePath detached with parameters
#ifdef Q_OS_MAC
    return process.startDetached(QStringLiteral("open"),
                                 QStringList() << executablePath << "--args" << parameters,
                                 workingDirectory);
#else
    return process.startDetached(executablePath, parameters, workingDirectory);
#endif
}

/**
 * Opens files via an executable
 *
 * @param executablePath the path of the executable
 * @param files a list of file strings
 * @param workingDirectory the directory to run the executable from
 * @return true on success, false otherwise
 */
bool Utils::Misc::openFilesWithApplication(const QString &executablePath, const QStringList &files,
                                           QString workingDirectory) {
#ifdef Q_OS_MAC
    QProcess process;

    if (workingDirectory.isEmpty()) {
        workingDirectory = QCoreApplication::applicationDirPath();
    }

    // start executablePath detached with parameters
    return process.startDetached(
        QStringLiteral("open"), QStringList() << "-a" << executablePath << files, workingDirectory);
#else
    return startDetachedProcess(executablePath, files, workingDirectory);
#endif
}

/**
 * Starts an executable synchronous with parameters
 *
 * @param executablePath the path of the executable
 * @param parameters a list of parameter strings
 * @param data the data that will be written to the process (optional)
 * @param workingDirectory the working directory to execute the process in (optional)
 * @return the text that was returned by the process
 */
QByteArray Utils::Misc::startSynchronousProcess(const QString &executablePath,
                                                const QStringList &parameters,
                                                const QByteArray &data,
                                                const QString &workingDirectory) {
    QProcess process;

    if (!workingDirectory.isEmpty()) {
        process.setWorkingDirectory(workingDirectory);
    }

    // start executablePath synchronous with parameters
#ifdef Q_OS_MAC
    process.start("open", QStringList() << executablePath << "--args" << parameters);
#else
    process.start(executablePath, parameters);
#endif

    if (!process.waitForStarted()) {
        qWarning() << __func__ << " - 'process.waitForStarted' returned false";
        return QByteArray();
    }

    process.write(data);
    process.closeWriteChannel();

    if (!process.waitForFinished()) {
        qWarning() << __func__ << " - 'process.waitForFinished' returned false";
        return QByteArray();
    }

    const QByteArray result = process.readAll();
    return result;
}

/**
 * Starts a synchronous process and waits for its result
 *
 * @param cmd the terminal command containing all input and output information
 * @return true on success, false otherwise
 */
bool Utils::Misc::startSynchronousResultProcess(TerminalCmd &cmd) {
    QProcess process;

    // start executablePath synchronous with parameters
#ifdef Q_OS_MAC
    process.start("open", QStringList() << cmd.executablePath << "--args" << cmd.parameters);
#else
    process.start(cmd.executablePath, cmd.parameters);
#endif

    if (!process.waitForStarted()) {
        qWarning() << __func__ << " - 'process.waitForStarted' returned false";
        return false;
    }

    process.write(cmd.data);
    process.closeWriteChannel();

    if (!process.waitForFinished()) {
        qWarning() << __func__ << " - 'process.waitForFinished' returned false";
        return false;
    }

    cmd.resultSet = process.readAll();
    cmd.exitCode = process.exitCode();
    return process.exitStatus() == QProcess::NormalExit;
}

/**
 * Returns the default notes path we are suggesting
 *
 * @return
 */
QString Utils::Misc::defaultNotesPath() {
    // it seems QDir::separator() is not needed,
    // because Windows also uses "/" in QDir::homePath()
    QString path = isInPortableMode() ? portableDataPath()
                                      : QDir::homePath() % Utils::Misc::dirSeparator() %
                                            QStringLiteral("ownCloud");

    // check if the ownCloud path already exists (because the user is using
    // ownCloud), if not use Nextcloud
    if (!isInPortableMode()) {
        // we don't want to use the regular sync path for debugging
#ifdef QT_DEBUG
        path.append(".test");
#endif

        // check if ownCloud path is found
        QDir dir(path);
        if (!dir.exists()) {
            // set Nextcloud path if ownCloud wasn't found
            path = QDir::homePath() % Utils::Misc::dirSeparator() % QStringLiteral("Nextcloud");
        }

        // check if Nextcloud path is found
        dir = QDir(path);
        if (!dir.exists()) {
            // set home directory path if Nextcloud wasn't found
            path = QDir::homePath();
        }
    }

    // add "Notes" to the base path
    path += Utils::Misc::dirSeparator() % QStringLiteral("Notes");

    // remove the snap path for Snapcraft builds
    static const QRegularExpression re(QStringLiteral(R"(snap\/qownnotes\/\w\d+\/)"));
    path.remove(re);

    return path;
}

/**
 * Returns the directory separator
 * Replaces QDir::separator() because it seems methods like
 * QDir::homePath() are using "/" under Windows too
 *
 * @return
 */
char Utils::Misc::dirSeparator() { return '/'; }

void Utils::Misc::waitMsecs(int msecs) {
    QTime dieTime = QTime::currentTime().addMSecs(msecs);
    while (QTime::currentTime() < dieTime)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
}

/**
 * Returns (and creates) the portable data path
 *
 * @param earlyArgv0Path Optional: path of argv[0] to use as fallback when
 *        QApplication has not been instantiated yet (for non-AppImage portables)
 * @return the path
 */
QString Utils::Misc::portableDataPath(const QString &earlyArgv0Path) {
    QString path = QString();

    if (qApp != nullptr) {
        // for AppImages we best take out the path directly from the first
        // argument of the executable arguments, because the applicationDirPath
        // will be some temporary path
        if (Utils::Misc::isAppImage()) {
            const QFileInfo fileInfo(Utils::Misc::applicationPath());
            path = fileInfo.absolutePath();
        } else {
            path = QCoreApplication::applicationDirPath();
        }
    } else {
        // QApplication has not been instantiated yet (called early in main())
        // For AppImages, the $APPIMAGE env var always points to the actual AppImage
        // file path, so we can use it directly without needing qApp
        // (see https://github.com/pbek/QOwnNotes/issues/3542)
        const QString appImagePath = environmentVariableValue("APPIMAGE");
        if (!appImagePath.isEmpty()) {
            const QFileInfo fileInfo(appImagePath);
            path = fileInfo.absolutePath();
        } else if (!earlyArgv0Path.isEmpty()) {
            // For non-AppImage portables launched before QApplication is created,
            // use the directory of argv[0] as the base path
            const QFileInfo fileInfo(earlyArgv0Path);
            path = fileInfo.absolutePath();
        }
    }

    // Use a fallback if the QApplication object wasn't instantiated yet and
    // we are not running as an AppImage
    if (path.isEmpty()) {
        path = QStringLiteral(".");
    }

    // it seems QDir::separator() is not needed, because Windows also
    // uses "/" in QCoreApplication::applicationDirPath()
    path += dirSeparator() % QStringLiteral("Data");

    QDir dir;
    // create path if it doesn't exist yet
    dir.mkpath(path);

    return path;
}

/**
 * Returns true if the app is in portable mode
 *
 * @return
 */
bool Utils::Misc::isInPortableMode() {
    return qApp != nullptr ? qApp->property("portable").toBool() : false;
}

/**
 * Returns true if the app is an AppImage
 *
 * @return
 */
bool Utils::Misc::isAppImage() {
    return qApp->property("release").toString().contains(QStringLiteral("AppImage"));
}

/**
 * Prepends the portable data path if we are in portable mode
 *
 * @param path
 * @return
 */
QString Utils::Misc::prependPortableDataPathIfNeeded(QString path, bool ifNotEmptyOnly) {
    if (ifNotEmptyOnly && path.isEmpty()) {
        return QString();
    }

    if (isInPortableMode()) {
        QString portableDataPath(Utils::Misc::portableDataPath());

        // check if the path already starts with the portable data path
        if (!path.startsWith(portableDataPath)) {
            path = portableDataPath % QStringLiteral("/") % path;
        }
    }

    return path;
}

/**
 * Makes the path relative to the portable data path if we are in portable mode
 *
 * @param path
 * @return
 */
QString Utils::Misc::makePathRelativeToPortableDataPathIfNeeded(QString path) {
    if (isInPortableMode()) {
        //        path.remove(QRegularExpression(
        //                "^" + QRegularExpression::escape(portableDataPath()) +
        //                        "[\\//]"));

        // make the path relative to the portable data path
        QDir dir(portableDataPath());
        path = dir.relativeFilePath(path);
    }

    return path;
}

/**
 * Decodes all HTML entities in a single pass, without touching line breaks and spaces
 *
 * @param text
 * @return
 */
static QString decodeHtmlEntities(const QString &text) {
    static const QRegularExpression re(
        QStringLiteral("&(?:#(\\d+)|#[xX]([0-9A-Fa-f]+)|[A-Za-z][A-Za-z0-9]*);"));

    QString result;
    int lastPosition = 0;
    QRegularExpressionMatchIterator i = re.globalMatch(text);

    while (i.hasNext()) {
        const QRegularExpressionMatch match = i.next();
        const QString entity = match.captured(0);
        QString replacement;

        if (entity.startsWith(QLatin1String("&#"))) {
            bool ok;
            const char32_t code = match.capturedLength(1) > 0 ? match.captured(1).toUInt(&ok)
                                                              : match.captured(2).toUInt(&ok, 16);
            replacement = ok && code > 0 && code <= QChar::LastValidCodePoint
                              ? QString::fromUcs4(&code, 1)
                              : entity;
        } else {
            replacement = Utils::Misc::unescapeHtml(entity);
        }

        result += text.mid(lastPosition, match.capturedStart() - lastPosition) + replacement;
        lastPosition = match.capturedEnd();
    }

    result += text.mid(lastPosition);

    return result.replace(QChar(QChar::Nbsp), QLatin1Char(' '));
}

/**
 * Finds the Markdown code blocks in a text that can also contain HTML
 *
 * A fence that is never closed is normal text. Fences in an HTML pre block belong to its code and
 * are skipped.
 *
 * @param text
 * @param preRe regular expression for HTML pre blocks
 * @return start and end positions of the code blocks
 */
static QVector<QPair<int, int>> findMarkdownCodeBlocks(const QString &text,
                                                       const QRegularExpression &preRe) {
    QVector<QPair<int, int>> codeBlocks;
    QStringList unclosedMarkers;
    QString marker;
    QRegularExpressionMatch pre = preRe.match(text);
    int blockStart = 0;
    int bodyStart = 0;
    int lineStart = 0;

    while (lineStart < text.size() || !marker.isEmpty()) {
        if (lineStart >= text.size()) {
            // The code block isn't closed, go on after its first line
            unclosedMarkers.append(marker);
            marker.clear();
            lineStart = bodyStart;
            continue;
        }

        if (marker.isEmpty() && pre.hasMatch() && pre.capturedStart() < lineStart) {
            const int preEnd = pre.capturedEnd();
            pre = preRe.match(text, preEnd);

            if (preEnd > lineStart) {
                const int newline = text.indexOf(QLatin1Char('\n'), preEnd);
                lineStart = newline < 0 ? text.size() : newline + 1;
            }
            continue;
        }

        const int newline = text.indexOf(QLatin1Char('\n'), lineStart);
        const int lineEnd = newline < 0 ? text.size() : newline;
        const QString line = text.mid(lineStart, lineEnd - lineStart);

        if (marker.isEmpty()) {
            const QString opening = CodeToHtmlConverter::fenceMarker(line);
            // If a marker isn't closed anymore, then a longer one isn't closed too
            const bool isUnclosed =
                std::any_of(unclosedMarkers.cbegin(), unclosedMarkers.cend(),
                            [&opening](const QString &m) { return opening.startsWith(m); });
            // "```" with more backticks after it is inline code
            const bool isInlineCode =
                opening.startsWith(QLatin1Char('`')) &&
                line.indexOf(QLatin1Char('`'), line.indexOf(opening) + opening.size()) >= 0;

            if (!opening.isEmpty() && !isUnclosed && !isInlineCode) {
                marker = opening;
                blockStart = lineStart;
                bodyStart = lineEnd + 1;
            }
        } else if (CodeToHtmlConverter::closesFence(line, marker)) {
            codeBlocks.append(qMakePair(blockStart, lineEnd));
            marker.clear();

            // A pre tag in the code block doesn't start an HTML pre block
            if (pre.hasMatch() && pre.capturedStart() < lineEnd) {
                pre = preRe.match(text, lineEnd);
            }
        }

        lineStart = lineEnd + 1;
    }

    return codeBlocks;
}

/**
 * Converts html tags to Markdown
 *
 * @param text
 * @return Markdown text
 */
QString Utils::Misc::htmlToMarkdown(QString text) {
    // replace Windows line breaks
    static const QRegularExpression re(QStringLiteral("\r\n"));
    text.replace(re, QStringLiteral("\n"));

    // remove all null characters
    // we can get those from Google Chrome via the clipboard
    text.remove(QChar(0));

    static const QRegularExpression preRe(
        QStringLiteral("<pre(?:\\s[^>]*)?>(.*?)<\\/pre>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    QStringList codeBlocks;

    // Stores a code block and returns its placeholder. All null characters were removed from the
    // text above, so nothing else in it can look like a placeholder.
    const auto protectCodeBlock = [&codeBlocks](const QString &codeBlock) -> QString {
        codeBlocks.append(codeBlock);
        return QChar(0) + QString::number(codeBlocks.size() - 1) + QLatin1Char(';');
    };

    const auto restoreCodeBlocks = [&codeBlocks](QString &string) {
        for (int i = 0; i < codeBlocks.size(); ++i) {
            string.replace(QChar(0) + QString::number(i) + QLatin1Char(';'), codeBlocks.at(i));
        }
    };

    // Protect existing Markdown code blocks from being processed
    QString protectedText;
    int lastPosition = 0;
    const auto existingCodeBlocks = findMarkdownCodeBlocks(text, preRe);

    for (const auto &block : existingCodeBlocks) {
        protectedText += text.mid(lastPosition, block.first - lastPosition) +
                         protectCodeBlock(text.mid(block.first, block.second - block.first));
        lastPosition = block.second;
    }

    text = protectedText + text.mid(lastPosition);

    // remove some blocks
    text.remove(QRegularExpression(QStringLiteral("<head.*?>(.+?)<\\/head>"),
                                   QRegularExpression::CaseInsensitiveOption |
                                       QRegularExpression::DotMatchesEverythingOption));

    text.remove(QRegularExpression(QStringLiteral("<script.*?>(.+?)<\\/script>"),
                                   QRegularExpression::CaseInsensitiveOption |
                                       QRegularExpression::DotMatchesEverythingOption));

    text.remove(QRegularExpression(QStringLiteral("<style.*?>(.+?)<\\/style>"),
                                   QRegularExpression::CaseInsensitiveOption |
                                       QRegularExpression::DotMatchesEverythingOption));

    // Handle tables - must be done before other replacements
    // Convert HTML tables to Markdown tables
    QRegularExpression tableRe(
        QStringLiteral("<table[^>]*?>(.*?)<\\/table>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator tableIt = tableRe.globalMatch(text);

    while (tableIt.hasNext()) {
        QRegularExpressionMatch tableMatch = tableIt.next();
        QString tableHtml = tableMatch.captured(1);
        QString markdownTable;

        // Extract rows (handle both thead/tbody and plain tr)
        QRegularExpression rowRe(QStringLiteral("<tr[^>]*?>(.*?)<\\/tr>"),
                                 QRegularExpression::CaseInsensitiveOption |
                                     QRegularExpression::DotMatchesEverythingOption);
        QRegularExpressionMatchIterator rowIt = rowRe.globalMatch(tableHtml);

        QStringList rows;
        bool isFirstRow = true;
        int columnCount = 0;

        while (rowIt.hasNext()) {
            QRegularExpressionMatch rowMatch = rowIt.next();
            QString rowHtml = rowMatch.captured(1);

            // Extract cells (th or td)
            QRegularExpression cellRe(QStringLiteral("<(th|td)[^>]*?>(.*?)<\\/\\1>"),
                                      QRegularExpression::CaseInsensitiveOption |
                                          QRegularExpression::DotMatchesEverythingOption);
            QRegularExpressionMatchIterator cellIt = cellRe.globalMatch(rowHtml);

            QStringList cells;
            while (cellIt.hasNext()) {
                QRegularExpressionMatch cellMatch = cellIt.next();
                QString cellContent = cellMatch.captured(2);

                // Remove inner HTML tags from cell content
                cellContent.remove(QRegularExpression(QStringLiteral("<[^>]+>"),
                                                      QRegularExpression::CaseInsensitiveOption));
                cellContent = cellContent.trimmed();

                // Escape pipe characters in cell content
                cellContent.replace(QStringLiteral("|"), QStringLiteral("\\|"));

                cells.append(cellContent);
            }

            if (!cells.isEmpty()) {
                columnCount = qMax(columnCount, cells.count());
                rows.append(QStringLiteral("| ") + cells.join(QStringLiteral(" | ")) +
                            QStringLiteral(" |"));

                // Add separator row after first row (header)
                if (isFirstRow) {
                    QStringList separators;
                    for (int i = 0; i < cells.count(); ++i) {
                        separators.append(QStringLiteral("---"));
                    }
                    rows.append(QStringLiteral("| ") + separators.join(QStringLiteral(" | ")) +
                                QStringLiteral(" |"));
                    isFirstRow = false;
                }
            }
        }

        if (!rows.isEmpty()) {
            markdownTable =
                QStringLiteral("\n\n") + rows.join(QStringLiteral("\n")) + QStringLiteral("\n\n");
            text.replace(tableMatch.captured(0), markdownTable);
        }
    }

    // Convert pre blocks to Markdown code blocks and protect them too, so that their indentation,
    // blank lines and special characters aren't changed
    static const QRegularExpression codeLanguageRe(
        QStringLiteral("^\\s*<code[^>]+class=\"[^\"]*language-([^\"\\s`]+)"),
        QRegularExpression::CaseInsensitiveOption);
    // Some highlighters use "<div>code<br></div>" for a line, which is just one line break
    static const QRegularExpression codeLineBreakRe(
        QStringLiteral("(?:<br[^>]*>(?:<\\/span>)*)?<\\/div>|<br[^>]*>"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression htmlTagRe(QStringLiteral("<[^>]+>"));
    QRegularExpressionMatchIterator preIt = preRe.globalMatch(text);
    protectedText.clear();
    lastPosition = 0;

    while (preIt.hasNext()) {
        const QRegularExpressionMatch match = preIt.next();
        QString code = match.captured(1);
        const QString language = codeLanguageRe.match(code).captured(1);

        // The pre block could contain an already protected Markdown code block
        if (code.contains(QChar(0))) {
            restoreCodeBlocks(code);
        }

        code.replace(codeLineBreakRe, QStringLiteral("\n"));
        code.remove(htmlTagRe);
        code = decodeHtmlEntities(code);

        // Remove line breaks at the start and whitespace at the end, but keep the indentation of
        // the first line
        while (code.startsWith(QLatin1Char('\n'))) {
            code.remove(0, 1);
        }
        while (!code.isEmpty() && code.at(code.size() - 1).isSpace()) {
            code.chop(1);
        }

        // The fence has to be longer than every fence in the code, or the code would close it
        QString fence = QStringLiteral("```");
        const QStringList codeLines = code.split(QLatin1Char('\n'));

        for (const QString &line : codeLines) {
            const QString marker = CodeToHtmlConverter::fenceMarker(line);

            if (marker.startsWith(fence)) {
                fence = marker + QLatin1Char('`');
            }
        }

        protectedText += text.mid(lastPosition, match.capturedStart() - lastPosition) +
                         QStringLiteral("\n\n") +
                         protectCodeBlock(fence + language + QLatin1Char('\n') + code +
                                          QLatin1Char('\n') + fence) +
                         QStringLiteral("\n\n");
        lastPosition = match.capturedEnd();
    }

    text = protectedText + text.mid(lastPosition);

    // Tag names have to be matched completely from here on, so that for example "<br>" or "<body>"
    // isn't taken for "<b>" and "<ul>" isn't taken for "<u>"

    // Handle strikethrough
    text.replace(QRegularExpression(QStringLiteral("<(s|strike|del)(?:\\s[^>]*)?>(.+?)<\\/\\1>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("~~\\2~~"));

    // Handle underline (convert to emphasis since Markdown doesn't have native underline)
    text.replace(QRegularExpression(QStringLiteral("<u(?:\\s[^>]*)?>(.+?)<\\/u>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("_\\1_"));

    // Handle mark/highlight
    text.replace(QRegularExpression(QStringLiteral("<mark.*?>(.+?)<\\/mark>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("==\\1=="));

    // Handle subscript and superscript
    text.replace(QRegularExpression(QStringLiteral("<sub.*?>(.+?)<\\/sub>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("~\\1~"));
    text.replace(QRegularExpression(QStringLiteral("<sup.*?>(.+?)<\\/sup>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("^\\1^"));

    // Handle blockquote
    text.replace(QRegularExpression(QStringLiteral("<blockquote.*?>(.+?)<\\/blockquote>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("\n\n> \\1\n\n"));

    // Handle horizontal rule
    text.replace(
        QRegularExpression(QStringLiteral("<hr.*?/?>"), QRegularExpression::CaseInsensitiveOption),
        QStringLiteral("\n\n---\n\n"));

    // Handle images - must be done before links
    // Attribute values may be enclosed in double or single quotes
    text.replace(
        QRegularExpression(
            QStringLiteral("<img[^>]*\\ssrc=([\"'])(.+?)\\1[^>]*\\salt=([\"'])(.*?)\\3[^>]*>"),
            QRegularExpression::CaseInsensitiveOption),
        QStringLiteral("![\\4](\\2)"));
    text.replace(
        QRegularExpression(
            QStringLiteral("<img[^>]*\\salt=([\"'])(.*?)\\1[^>]*\\ssrc=([\"'])(.+?)\\3[^>]*>"),
            QRegularExpression::CaseInsensitiveOption),
        QStringLiteral("![\\2](\\4)"));
    text.replace(QRegularExpression(QStringLiteral("<img[^>]*\\ssrc=([\"'])(.+?)\\1[^>]*>"),
                                    QRegularExpression::CaseInsensitiveOption),
                 QStringLiteral("![](\\2)"));

    // Handle standalone code blocks
    text.replace(QRegularExpression(QStringLiteral("<code.*?>(.+?)<\\/code>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("`\\1`"));

    // replace some html tags with Markdown
    text.replace(QRegularExpression(QStringLiteral("<strong.*?>(.+?)<\\/strong>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("**\\1**"));
    text.replace(QRegularExpression(QStringLiteral("<b(?:\\s[^>]*)?>(.+?)<\\/b>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("**\\1**"));
    text.replace(QRegularExpression(QStringLiteral("<em(?:\\s[^>]*)?>(.+?)<\\/em>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("*\\1*"));
    text.replace(QRegularExpression(QStringLiteral("<i(?:\\s[^>]*)?>(.+?)<\\/i>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("*\\1*"));
    text.replace(QRegularExpression(QStringLiteral("<h1.*?>(.+?)<\\/h1>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("\n\n# \\1\n\n"));
    text.replace(QRegularExpression(QStringLiteral("<h2.*?>(.+?)<\\/h2>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("\n\n## \\1\n\n"));
    text.replace(QRegularExpression(QStringLiteral("<h3.*?>(.+?)<\\/h3>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("\n\n### \\1\n\n"));
    text.replace(QRegularExpression(QStringLiteral("<h4.*?>(.+?)<\\/h4>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("\n\n#### \\1\n\n"));
    text.replace(QRegularExpression(QStringLiteral("<h5.*?>(.+?)<\\/h5>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("\n\n##### \\1\n\n"));
    text.replace(QRegularExpression(QStringLiteral("<h6.*?>(.+?)<\\/h6>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("\n\n###### \\1\n\n"));

    // Handle ordered lists
    text.replace(QRegularExpression(QStringLiteral("<ol[^>]*?>(.*?)<\\/ol>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("\\1"));

    // Handle unordered lists
    text.replace(QRegularExpression(QStringLiteral("<ul[^>]*?>(.*?)<\\/ul>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("\\1"));

    text.replace(QRegularExpression(QStringLiteral("<li(?:\\s[^>]*)?>(.+?)<\\/li>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("- \\1\n"));

    text.replace(
        QRegularExpression(QStringLiteral("<br.*?>"), QRegularExpression::CaseInsensitiveOption),
        QStringLiteral("\n"));

    // Handle links after images. Match href only on an anchor and outside quoted attributes.
    text.replace(
        QRegularExpression(
            QStringLiteral(R"re(<a(?=\s)(?:"[^"]*"|'[^']*'|[^"'<>])*?)re"
                           R"re(\shref="([^"]+)"(?:"[^"]*"|'[^']*'|[^"'<>])*>(.+?)</a>)re"),
            QRegularExpression::CaseInsensitiveOption |
                QRegularExpression::DotMatchesEverythingOption),
        QStringLiteral("[\\2](\\1)"));

    // Handle div and span (just extract content)
    text.replace(
        QRegularExpression(QStringLiteral("<div.*?>"), QRegularExpression::CaseInsensitiveOption),
        QStringLiteral("\n"));
    text.replace(
        QRegularExpression(QStringLiteral("<\\/div>"), QRegularExpression::CaseInsensitiveOption),
        QStringLiteral("\n"));
    text.replace(
        QRegularExpression(QStringLiteral("<span.*?>"), QRegularExpression::CaseInsensitiveOption),
        QStringLiteral(""));
    text.replace(
        QRegularExpression(QStringLiteral("<\\/span>"), QRegularExpression::CaseInsensitiveOption),
        QStringLiteral(""));

    // Handle paragraphs
    text.replace(QRegularExpression(QStringLiteral("<p(?:\\s[^>]*)?>(.+?)</p>"),
                                    QRegularExpression::CaseInsensitiveOption |
                                        QRegularExpression::DotMatchesEverythingOption),
                 QStringLiteral("\n\n\\1\n\n"));

    // Remove any remaining HTML tags
    text.remove(
        QRegularExpression(QStringLiteral("<[^>]+>"), QRegularExpression::CaseInsensitiveOption));

    text = decodeHtmlEntities(text);

    // Clean up excessive whitespace
    text.replace(QRegularExpression(QStringLiteral("[ \\t]+\n")), QStringLiteral("\n"));
    text.replace(QRegularExpression(QStringLiteral("\n[ \\t]+")), QStringLiteral("\n"));

    // replace multiple line breaks
    text.replace(QRegularExpression(QStringLiteral("\n\n\n+")), QStringLiteral("\n\n"));

    // Trim leading/trailing whitespace
    text = text.trimmed();

    // Restore protected code blocks, a fence at the start of the text keeps its indentation
    restoreCodeBlocks(text);

    return text;
}

/**
 * Calls the replacer for every Markdown image with a remote (http/https) or
 * inline (data:image/) url and replaces the image with the returned Markdown
 * code. If the replacer returns an empty string, the image is left unchanged.
 *
 * @param markdown
 * @param replacer
 * @return
 */
QString Utils::Misc::replaceRemoteMarkdownImages(
    const QString &markdown,
    const std::function<QString(const QString &altText, const QString &url)> &replacer) {
    static const QRegularExpression re(
        QStringLiteral(R"(!\[([^\]]*)\]\(((?:https?://|data:image/)[^)\s]+)\))"),
        QRegularExpression::CaseInsensitiveOption);

    QString result;
    int lastPosition = 0;
    QRegularExpressionMatchIterator i = re.globalMatch(markdown);

    while (i.hasNext()) {
        const QRegularExpressionMatch match = i.next();
        const QString replacement = replacer(match.captured(1), match.captured(2));

        result += markdown.mid(lastPosition, match.capturedStart() - lastPosition);
        result += replacement.isEmpty() ? match.captured(0) : replacement;
        lastPosition = match.capturedEnd();
    }

    result += markdown.mid(lastPosition);

    return result;
}

/**
 * Returns new html with task lists by checkboxes
 *
 * @param html
 * @param clickable
 * @return
 */
QString Utils::Misc::parseTaskList(const QString &html, bool clickable) {
    auto text = html;

    // set a list item style for todo items
    // using a css class didn't work because the styling seems to affects the sub-items too
    const auto listTag = QStringLiteral("<li style=\"list-style-type:square\">");

    static const QRegularExpression re1(QStringLiteral(R"(<li>(\s*(<p>)*\s*)\[ ?\])"),
                                        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression re2(QStringLiteral(R"(<li>(\s*(<p>)*\s*)\[[xX]\])"),
                                        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression re3(QStringLiteral(R"(<li>(\s*(<p>)*\s*)\[-\])"),
                                        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reInputChecked(
        QStringLiteral(R"(<input[^>]*\btype\s*=\s*["']?checkbox["']?[^>]*\bchecked\b[^>]*>)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reInputUnchecked(
        QStringLiteral(R"(<input[^>]*\btype\s*=\s*["']?checkbox["']?[^>]*>)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reTaskListItem(
        QStringLiteral(R"(<li([^>]*)\bclass="task-list-item"([^>]*)>(.*?)<\/li>)"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    if (!clickable) {
        text.replace(reInputChecked, QStringLiteral("&#9745;"));
        text.replace(reInputUnchecked, QStringLiteral("&#9744;"));
        text.replace(re1, listTag % QStringLiteral("\\1&#9744;"));
        text.replace(re2, listTag % QStringLiteral("\\1&#9745;"));
        text.replace(re3, listTag % QStringLiteral("\\1&#10005;"));
    }

    const auto stripTaskListParagraphs = [](QString &input) {
        int pos = 0;
        while (true) {
            QRegularExpressionMatch match = reTaskListItem.match(input, pos);
            if (!match.hasMatch()) {
                break;
            }
            QString content = match.captured(3);
            content.replace(QRegularExpression(QStringLiteral(R"(<\s*/?\s*p[^>]*>)"),
                                               QRegularExpression::CaseInsensitiveOption),
                            QString());
            content = content.trimmed();
            const QString replacement = QStringLiteral("<li%1class=\"task-list-item\"%2>%3</li>")
                                            .arg(match.captured(1), match.captured(2), content);
            input.replace(match.capturedStart(), match.capturedLength(), replacement);
            pos = match.capturedStart() + replacement.length();
        }
    };

    if (!clickable) {
        stripTaskListParagraphs(text);
        return text;
    }

    // TODO
    // to ensure the clicking behavior of checkboxes,
    // line numbers of checkboxes in the original Markdown text
    // should be provided by the Markdown parser

    const QString checkboxStart =
        QStringLiteral(R"(<a class="task-list-item-checkbox" href="checkbox://_)");
    text.replace(reInputChecked, checkboxStart % QStringLiteral("\">&#9745;</a>"));
    text.replace(reInputUnchecked, checkboxStart % QStringLiteral("\">&#9744;</a>"));
    text.replace(re3, listTag % QStringLiteral("\\1&#10005;"));
    text.replace(
        re1, listTag % QStringLiteral("\\1") % checkboxStart % QStringLiteral("\">&#9744;</a>"));
    text.replace(
        re2, listTag % QStringLiteral("\\1") % checkboxStart % QStringLiteral("\">&#9745;</a>"));

    int count = 0;
    int pos = 0;
    while (true) {
        pos = text.indexOf(checkboxStart % QStringLiteral("\""), pos);
        if (pos == -1) break;

        pos += checkboxStart.length();
        text.insert(pos, QString::number(count++));
    }

    stripTaskListParagraphs(text);

    return text;
}

/**
 * Returns a list of all parents until the top
 *
 * @param object
 * @return
 */
QList<QObject *> Utils::Misc::getParents(QObject *object) {
    QList<QObject *> list;
    QObject *parent = object->parent();

    if (parent != nullptr) {
        list = getParents(parent);
        list << parent;
    }

    return list;
}

/**
 * Returns the application data path
 *
 * @return
 */
QString Utils::Misc::appDataPath() {
    QString path = QString();

    if (isInPortableMode()) {
        path = portableDataPath();
    } else {
        QStandardPaths::StandardLocation location;

#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
        location = QStandardPaths::AppDataLocation;
#else
        location = QStandardPaths::GenericDataLocation;
#endif

        // get the path to store the database
        path = QStandardPaths::writableLocation(location);

        QDir dir;

        // create path if it doesn't exist yet
        dir.mkpath(path);
    }

    return path;
}

/**
 * Returns the log file path
 *
 * @return
 */
QString Utils::Misc::logFilePath() { return appDataPath() % QStringLiteral("/QOwnNotes.log"); }

/**
 * Transforms all line feeds to \n
 *
 * @param text
 * @return
 */
QString Utils::Misc::transformLineFeeds(QString text) {
    static const QRegularExpression re(QStringLiteral(R"((\r\n)|(\n\r)|\r|\n)"));
    return text.replace(re, QStringLiteral("\n"));
}

/**
 * Declares that we need a restart
 */
void Utils::Misc::needRestart() { qApp->setProperty("needsRestart", true); }

/**
 * Restarts the application
 */
void Utils::Misc::restartApplication() {
    // QApplication::arguments() didn't contain any parameters!
    const QStringList parameters =
        prepareRestartApplicationArguments(qApp->property("arguments").toStringList());

    // main() starts the replacement after the application object has been
    // destroyed so SingleApplication has released its lock.
    qApp->setProperty("restartRequested", true);
    qApp->setProperty("restartExecutablePath", Utils::Misc::applicationPath());
    qApp->setProperty("restartArguments", parameters);
    qApp->setProperty("restartWorkingDirectory", QCoreApplication::applicationDirPath());
    QApplication::quit();
}

QStringList Utils::Misc::prepareRestartApplicationArguments(QStringList arguments) {
    // QProcess expects only arguments, while QCoreApplication::arguments()
    // includes the executable as its first item.
    if (!arguments.isEmpty()) {
        arguments.removeFirst();
    }

    // We don't want to have our settings cleared again after a restart.
    arguments.removeAll(QStringLiteral("--clear-settings"));
    return arguments;
}

QString Utils::Misc::applicationPath() {
    QString appPath;

    if (isAppImage()) {
        // qApp->property("arguments").toStringList() doesn't report the correct path for the
        // AppImages of the deployment process for Ubuntu 20.04!
        // (see https://github.com/pbek/QOwnNotes/issues/2728#issuecomment-1466522381)
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        appPath = env.value("APPIMAGE");
    } else {
        QStringList parameters = qApp->property("arguments").toStringList();
        appPath = parameters.takeFirst();
    }

    return appPath;
}

QByteArray Utils::Misc::friendlyUserAgentString() {
    const auto pattern = QStringLiteral("%1 (QOwnNotes - %2)");

#if (QT_VERSION >= QT_VERSION_CHECK(5, 6, 0))
    const auto userAgent = pattern.arg(QSysInfo::machineHostName(), platform());
#else
    const auto userAgent = pattern.arg(QHostInfo::localHostName(), platform());
#endif

    return userAgent.toUtf8();
}

QLatin1String Utils::Misc::platform() {
#if defined(Q_OS_WIN)
    return QLatin1String("Windows");
#elif defined(Q_OS_MAC)
    return QLatin1String("macOS");
#elif defined(Q_OS_LINUX)
    return QLatin1String("Linux");
#elif defined(Q_OS_FREEBSD) || defined(Q_OS_FREEBSD_KERNEL)
    return QLatin1String("FreeBSD");
#elif defined(Q_OS_NETBSD)
    return QLatin1String("NetBSD");
#elif defined(Q_OS_OPENBSD)
    return QLatin1String("OpenBSD");
#elif defined(Q_OS_SOLARIS)
    return QLatin1String("Solaris");
#else
#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
    return QSysInfo::productType();
#else
    return " Qt " + QString(QT_VERSION_STR);
#endif
#endif
}

/**
 * Downloads an url and returns the data
 *
 * @param url
 * @return {QByteArray} the content of the downloaded url
 */
QByteArray Utils::Misc::downloadUrl(const QUrl &url, bool usePost, QByteArray postData) {
    int statusCode;

    return downloadUrlWithStatusCode(url, statusCode, usePost, std::move(postData));
}

QByteArray Utils::Misc::downloadUrlWithStatusCode(const QUrl &url, int &returnStatusCode,
                                                  bool usePost, QByteArray postData) {
    auto *manager = new QNetworkAccessManager();
    QEventLoop loop;
    QTimer timer;

    timer.setSingleShot(true);

    QObject::connect(&timer, SIGNAL(timeout()), &loop, SLOT(quit()));
    QObject::connect(manager, SIGNAL(finished(QNetworkReply *)), &loop, SLOT(quit()));

    // 10 sec timeout for the request
    timer.start(10000);

    QNetworkRequest networkRequest = QNetworkRequest(url);
    networkRequest.setHeader(QNetworkRequest::UserAgentHeader,
                             Utils::Misc::friendlyUserAgentString());

#if QT_VERSION < QT_VERSION_CHECK(5, 9, 0)
    networkRequest.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
#else
    networkRequest.setAttribute(QNetworkRequest::RedirectPolicyAttribute, true);
#endif

    QByteArray data;
    QNetworkReply *reply;

    if (usePost) {
        if (postData == nullptr) {
            postData = QByteArray();
        }

        networkRequest.setHeader(QNetworkRequest::ContentTypeHeader,
                                 "application/x-www-form-urlencoded");
        reply = manager->post(networkRequest, postData);
    } else {
        reply = manager->get(networkRequest);
    }

    loop.exec();

    // if we didn't get a timeout let us return the content
    if (timer.isActive()) {
        returnStatusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        // only get the data if the status code was "success"
        // see: https://en.wikipedia.org/wiki/List_of_HTTP_status_codes
        if (returnStatusCode >= 200 && returnStatusCode < 300) {
            // get the data from the network reply
            data = reply->readAll();
        }
    }

    reply->deleteLater();
    delete (manager);

    return data;
}

/**
 * Downloads an url and stores it to a file
 */
bool Utils::Misc::downloadUrlToFile(const QUrl &url, QFile *file) {
    if (!file->open(QIODevice::WriteOnly)) {
        return false;
    }

    if (!file->isWritable()) {
        return false;
    }

    QByteArray data = downloadUrl(url);
    if (data.size() > 0) {
        file->write(data);
        return true;
    }

    return false;
}

/**
 * Returns generic CSS styles for displaying HTML in QTextBrowser, QLabel or
 * similar
 *
 * @return
 */
QString Utils::Misc::genericCSS() {
    SettingsService settings;
    const bool darkModeColors = settings.value(QStringLiteral("darkModeColors")).toBool();
    QString color = darkModeColors ? QStringLiteral("#ffd694") : QStringLiteral("#fc7600");
    QString cssStyles = QStringLiteral("a {color: ") % color % QStringLiteral("}");

    color = darkModeColors ? QStringLiteral("#5b5b5b") : QStringLiteral("#e8e8e8");
    cssStyles += QStringLiteral("kbd {background-color: ") % color % QStringLiteral("}");

    color = darkModeColors ? QStringLiteral("#336924") : QStringLiteral("#d6ffc7");
    cssStyles += QStringLiteral("ins {background-color: ") % color % QStringLiteral("}");

    color = darkModeColors ? QStringLiteral("#802c2c") : QStringLiteral("#ffd7d7");
    cssStyles += QStringLiteral("del {background-color: ") % color % QStringLiteral("}");
    return cssStyles;
}

/**
 * A vector of pairs, the first item in the pair is the search
 * engine name and the second item is the search url of the engine.
 */
QHash<int, Utils::Misc::SearchEngine> Utils::Misc::getSearchEnginesHashMap() {
    QHash<int, Utils::Misc::SearchEngine> searchEngines;
    searchEngines.insert(SearchEngines::Google, {QStringLiteral("Google"),
                                                 QStringLiteral("https://www.google.com/search?q="),
                                                 SearchEngines::Google});
    searchEngines.insert(SearchEngines::Bing,
                         {QStringLiteral("Bing"), QStringLiteral("https://www.bing.com/search?q="),
                          SearchEngines::Bing});
    searchEngines.insert(
        SearchEngines::DuckDuckGo,
        {QStringLiteral("DuckDuckGo"), QStringLiteral("https://duckduckgo.com/?t=qownnotes&q="),
         SearchEngines::DuckDuckGo});
    searchEngines.insert(
        SearchEngines::Yahoo,
        {QStringLiteral("Yahoo"), QStringLiteral("https://search.yahoo.com/search?p="),
         SearchEngines::Yahoo});
    searchEngines.insert(
        SearchEngines::GoogleScholar,
        {QStringLiteral("Google Scholar"),
         QStringLiteral("https://scholar.google.co.il/scholar?q="), SearchEngines::GoogleScholar});
    searchEngines.insert(
        SearchEngines::Yandex,
        {QStringLiteral("Yandex"), QStringLiteral("https://www.yandex.com/search/?text="),
         SearchEngines::Yandex});
    searchEngines.insert(SearchEngines::AskDotCom,
                         {QStringLiteral("Ask.com"), QStringLiteral("https://www.ask.com/web?q="),
                          SearchEngines::AskDotCom});
    searchEngines.insert(SearchEngines::Qwant,
                         {QStringLiteral("Qwant"), QStringLiteral("https://www.qwant.com/?q="),
                          SearchEngines::Qwant});
    searchEngines.insert(
        SearchEngines::Startpage,
        {QStringLiteral("Startpage"), QStringLiteral("https://www.startpage.com/do/dsearch?query="),
         SearchEngines::Startpage});
    return searchEngines;
}

/**
 * Returns the default search engine id
 *
 * @return
 */
int Utils::Misc::getDefaultSearchEngineId() { return SearchEngines::DuckDuckGo; }

/**
 * Returns a list of search engines in the order it should be displayed
 *
 * @return
 */
QList<int> Utils::Misc::getSearchEnginesIds() {
    return QList<int>{
        SearchEngines::DuckDuckGo, SearchEngines::Google,        SearchEngines::Bing,
        SearchEngines::Yahoo,      SearchEngines::GoogleScholar, SearchEngines::Yandex,
        SearchEngines::AskDotCom,  SearchEngines::Qwant,         SearchEngines::Startpage};
}

/**
 * Disables the automatic update dialog per default for repositories and
 * self-builds if nothing is already set
 */
void Utils::Misc::presetDisableAutomaticUpdateDialog() {
    SettingsService settings;

    // disable the automatic update dialog per default for repositories and
    // self-builds
    if (settings.value(QStringLiteral("disableAutomaticUpdateDialog")).toString().isEmpty()) {
        QString release = qApp->property("release").toString();
        bool enabled = release.contains(QStringLiteral("Travis")) ||
                       release.contains(QStringLiteral("AppImage"));
        settings.setValue(QStringLiteral("disableAutomaticUpdateDialog"), !enabled);
    }
}

///////////////////////////////////////////////////////////////////////////////
// Write all available Attributes from QPrinter into stream
///////////////////////////////////////////////////////////////////////////////

template <typename T>
void writeStreamElement(QDataStream &os, const T param) {
    const int i = static_cast<int>(param);
    os << i;
}

template <>
void writeStreamElement<QString>(QDataStream &os, const QString s) {
    os << s;
}

/**
 * Save printer settings to a stream
 */
QDataStream &Utils::Misc::dataStreamWrite(QDataStream &os, const QPrinter &printer) {
    writeStreamElement(os, printer.printerName());
    writeStreamElement(os, printer.pageLayout().pageSize().id());
    writeStreamElement(os, printer.collateCopies());
    writeStreamElement(os, printer.colorMode());
    writeStreamElement(os, printer.copyCount());
    writeStreamElement(os, printer.creator());
    writeStreamElement(os, printer.docName());
    writeStreamElement(os, printer.duplex());
    writeStreamElement(os, printer.fontEmbeddingEnabled());
    writeStreamElement(os, printer.fullPage());
    writeStreamElement(os, printer.pageLayout().orientation());
    writeStreamElement(os, printer.outputFileName());
    writeStreamElement(os, printer.outputFormat());
    writeStreamElement(os, printer.pageOrder());
    writeStreamElement(os, printer.paperSource());
    writeStreamElement(os, printer.printProgram());
    writeStreamElement(os, printer.printRange());
    writeStreamElement(os, printer.printerName());
    writeStreamElement(os, printer.resolution());

    auto margins = printer.pageLayout().margins(QPageLayout::Unit::Millimeter);
    os << margins.left() << margins.top() << margins.right() << margins.bottom();

    Q_ASSERT_X(os.status() == QDataStream::Ok, __FUNCTION__,
               QStringLiteral("Stream status = %1").arg(os.status()).toStdString().c_str());
    return os;
}

///////////////////////////////////////////////////////////////////////////////
// Read all available Attributes from stream into QPrinter
///////////////////////////////////////////////////////////////////////////////

template <typename T>
T readStreamElement(QDataStream &is) {
    int i;
    is >> i;
    return static_cast<T>(i);
}

template <>
QString readStreamElement<QString>(QDataStream &is) {
    QString s;
    is >> s;
    return s;
}

/**
 * Load printer settings from a stream
 */
QDataStream &Utils::Misc::dataStreamRead(QDataStream &is, QPrinter &printer) {
    printer.setPrinterName(readStreamElement<QString>(is));

    QPageSize pageSize(readStreamElement<QPageSize::PageSizeId>(is));
    auto pageLayout = printer.pageLayout();
    pageLayout.setPageSize(pageSize);
    printer.setPageLayout(pageLayout);

    printer.setCollateCopies(readStreamElement<bool>(is));
    printer.setColorMode(readStreamElement<QPrinter::ColorMode>(is));
    printer.setCopyCount(readStreamElement<int>(is));
    printer.setCreator(readStreamElement<QString>(is));
    printer.setDocName(readStreamElement<QString>(is));
    printer.setDuplex(readStreamElement<QPrinter::DuplexMode>(is));
    printer.setFontEmbeddingEnabled(readStreamElement<bool>(is));
    printer.setFullPage(readStreamElement<bool>(is));
    printer.setPageOrientation(readStreamElement<QPageLayout::Orientation>(is));
    printer.setOutputFileName(readStreamElement<QString>(is));
    printer.setOutputFormat(readStreamElement<QPrinter::OutputFormat>(is));
    printer.setPageOrder(readStreamElement<QPrinter::PageOrder>(is));
    printer.setPaperSource(readStreamElement<QPrinter::PaperSource>(is));
    printer.setPrintProgram(readStreamElement<QString>(is));
    printer.setPrintRange(readStreamElement<QPrinter::PrintRange>(is));
    printer.setPrinterName(readStreamElement<QString>(is));
    printer.setResolution(readStreamElement<int>(is));

    qreal left, top, right, bottom;
    is >> left >> top >> right >> bottom;

    QMarginsF margins(left, top, right, bottom);
    printer.setPageMargins(margins, QPageLayout::Unit::Millimeter);

    Q_ASSERT_X(is.status() == QDataStream::Ok, __FUNCTION__,
               QStringLiteral("Stream status = %1").arg(is.status()).toStdString().c_str());

    return is;
}

/**
 * Stores the properties of a QPrinter to the settings
 *
 * @param printer
 * @param settingsKey
 */
void Utils::Misc::storePrinterSettings(QPrinter *printer, const QString &settingsKey) {
    QByteArray byteArr;
    QDataStream os(&byteArr, QIODevice::WriteOnly);
    dataStreamWrite(os, *printer);
    SettingsService().setValue(settingsKey, byteArr.toHex());
}

/**
 * Loads the properties of a QPrinter from the settings
 *
 * @param printer
 * @param settingsKey
 */
void Utils::Misc::loadPrinterSettings(QPrinter *printer, const QString &settingsKey) {
    SettingsService settings;

    if (!settings.value(settingsKey).isValid()) {
        return;
    }

    QByteArray printSetup = settings.value(settingsKey).toByteArray();
    printSetup = QByteArray::fromHex(printSetup);
    QDataStream is(&printSetup, QIODevice::ReadOnly);
    dataStreamRead(is, *printer);
}

QTextDocument *Utils::Misc::createDocumentForPDFExport(const QTextDocument *document,
                                                       QPrinter *printer) {
    auto *printDocument = document->clone();

    // Cloning does not retain syntax highlighter formats stored in block layouts.
    for (QTextBlock source = document->firstBlock(), target = printDocument->firstBlock();
         source.isValid() && target.isValid(); source = source.next(), target = target.next()) {
#if QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)
        target.layout()->setFormats(source.layout()->formats());
#else
        target.layout()->setAdditionalFormats(source.layout()->additionalFormats());
#endif
    }

    // Paginate at printer resolution to prevent QTextDocument::print() from adding
    // its own 20 mm margins. The printer already supplies the selected page margins.
    printDocument->documentLayout()->setPaintDevice(printer);
    printDocument->setDocumentMargin(0);
    printDocument->setPageSize(printer->pageRect(QPrinter::DevicePixel).size());
    return printDocument;
}

/**
 * Returns if "allowNoteEditing" is turned on
 *
 * @return
 */
bool Utils::Misc::isNoteEditingAllowed() {
    return SettingsService().value(QStringLiteral("allowNoteEditing"), true).toBool();
}

/**
 * Returns if the read-only mode feature is enabled
 *
 * @return
 */
bool Utils::Misc::isReadOnlyModeEnabled() {
    return SettingsService().value(QStringLiteral("enableReadOnlyMode"), true).toBool();
}

/**
 * Returns if "hideIconsInMenus" is turned on
 *
 * @return
 */
bool Utils::Misc::areMenuIconsHidden() {
#ifdef Q_OS_MAC
    // hide icons in menus by default on macOS
    const bool defaultValue = true;
#else
    const bool defaultValue = false;
#endif

    return SettingsService().value(QStringLiteral("hideIconsInMenus"), defaultValue).toBool();
}

/**
 * Returns if "useInternalExportStyling" is turned on
 *
 * @return
 */
bool Utils::Misc::useInternalExportStylingForPreview() {
    return SettingsService()
        .value(QStringLiteral("MainWindow/noteTextView.useInternalExportStyling"), true)
        .toBool();
}

/**
 * Returns the preview font string
 *
 * @return
 */
QString Utils::Misc::previewFontString() {
    return SettingsService()
        .value(isPreviewUseEditorStyles() ? QStringLiteral("MainWindow/noteTextEdit.font")
                                          : QStringLiteral("MainWindow/noteTextView.font"))
        .toString();
}

/**
 * Returns the export font string
 *
 * @return
 */
QString Utils::Misc::exportFontString() {
    return SettingsService()
        .value(QStringLiteral("MainWindow/noteTextView.export.font"), previewFontString())
        .toString();
}

/**
 * Returns the preview code font string
 *
 * @return
 */
QString Utils::Misc::previewCodeFontString() {
    return SettingsService()
        .value(isPreviewUseEditorStyles() ? QStringLiteral("MainWindow/noteTextEdit.code.font")
                                          : QStringLiteral("MainWindow/noteTextView.code.font"))
        .toString();
}

/**
 * Returns if "MainWindow/noteTextView.useEditorStyles" is turned on
 *
 * @return
 */
bool Utils::Misc::isPreviewUseEditorStyles() {
    return SettingsService()
        .value(QStringLiteral("MainWindow/noteTextView.useEditorStyles"), true)
        .toBool();
}

/**
 * Returns if "enableSocketServer" is turned on
 *
 * @return
 */
bool Utils::Misc::isSocketServerEnabled() {
    return SettingsService().value(QStringLiteral("enableSocketServer"), true).toBool();
}

/**
 * Returns if "enableWebAppSupport" is turned on
 *
 * @return
 */
bool Utils::Misc::isWebAppSupportEnabled() {
    return SettingsService().value(QStringLiteral("enableWebAppSupport"), false).toBool();
}

/**
 * Returns if "restoreCursorPosition" is turned on
 *
 * @return
 */
bool Utils::Misc::isRestoreCursorPosition() {
#ifdef Q_OS_MAC
    const bool defaultValue = false;
#else
    const bool defaultValue = true;
#endif

    return SettingsService().value(QStringLiteral("restoreCursorPosition"), defaultValue).toBool();
}

/**
 * Returns if "darkModeIconTheme" is turned on
 *
 * @return
 */
bool Utils::Misc::isDarkModeIconTheme() {
    const SettingsService settings;
    const bool darkMode = settings.value(QStringLiteral("darkMode")).toBool();
    return settings.value(QStringLiteral("darkModeIconTheme"), darkMode).toBool();
}

/**
 * Returns if "automaticNoteFolderDatabaseClosing" is turned on
 *
 * @return
 */
bool Utils::Misc::doAutomaticNoteFolderDatabaseClosing() {
    return SettingsService().value(QStringLiteral("automaticNoteFolderDatabaseClosing")).toBool();
}

/**
 * Returns if "noteListPreview" is turned on
 *
 * @return
 */
bool Utils::Misc::isNoteListPreview() {
    return SettingsService().value(QStringLiteral("noteListPreview")).toBool();
}

/**
 * Returns if "enableNoteTree" is turned on
 *
 * @return
 */
bool Utils::Misc::isEnableNoteTree() {
    return SettingsService().value(QStringLiteral("enableNoteTree")).toBool();
}

/**
 * Returns if "searchIgnoreAccents" is turned on
 *
 * If enabled, searches without accented Latin characters also find text with
 * accented Latin characters (e.g. "avion" finds "Avión")
 */
bool Utils::Misc::isSearchIgnoreAccentsEnabled() {
    return SettingsService().value(QStringLiteral("searchIgnoreAccents"), false).toBool();
}

namespace {
/**
 * Returns true if the character is in the "Combining Diacritical Marks" block,
 * which contains the accents that can be attached to Latin letters
 */
inline bool isLatinCombiningMark(const QChar ch) {
    const ushort code = ch.unicode();
    return code >= 0x0300 && code <= 0x036F;
}

/**
 * Returns the folding for Latin characters that have no Unicode decomposition
 * (e.g. "ß" or "ø"), or an empty string if there is none
 */
QString specialLatinFolding(const QChar ch) {
    switch (ch.unicode()) {
        case 0x00DF:    // ß
            return QStringLiteral("ss");
        case 0x1E9E:    // ẞ
            return QStringLiteral("SS");
        case 0x00E6:    // æ
            return QStringLiteral("ae");
        case 0x00C6:    // Æ
            return QStringLiteral("AE");
        case 0x0153:    // œ
            return QStringLiteral("oe");
        case 0x0152:    // Œ
            return QStringLiteral("OE");
        case 0x00F8:    // ø
            return QStringLiteral("o");
        case 0x00D8:    // Ø
            return QStringLiteral("O");
        case 0x0142:    // ł
            return QStringLiteral("l");
        case 0x0141:    // Ł
            return QStringLiteral("L");
        case 0x0111:    // đ
            return QStringLiteral("d");
        case 0x0110:    // Đ
            return QStringLiteral("D");
        case 0x00FE:    // þ
            return QStringLiteral("th");
        case 0x00DE:    // Þ
            return QStringLiteral("TH");
        default:
            return {};
    }
}
}    // namespace

/**
 * Removes accents from Latin characters, e.g. "Avión" becomes "Avion" and
 * "Straße" becomes "Strasse"
 *
 * Only Latin characters are folded, characters of other scripts (e.g. Arabic,
 * Hebrew, Devanagari, Japanese or Korean) are kept untouched, because there
 * the "accents" are an essential part of the character.
 * Both precomposed characters and Latin base characters followed by combining
 * diacritical marks (decomposed text) are handled.
 * The case of the characters is not changed.
 */
QString Utils::Misc::foldLatinAccents(const QString &text) {
    QString result;
    result.reserve(text.size());
    bool previousIsLatinLetter = false;

    for (const QChar ch : text) {
        const ushort code = ch.unicode();

        // Drop accents that are attached to a Latin letter in decomposed text
        if (isLatinCombiningMark(ch)) {
            if (!previousIsLatinLetter) {
                result.append(ch);
            }

            continue;
        }

        // Fast path for ASCII characters
        if (code < 0x80) {
            result.append(ch);
            previousIsLatinLetter = ch.isLetter();
            continue;
        }

        if (ch.script() != QChar::Script_Latin) {
            result.append(ch);
            previousIsLatinLetter = false;
            continue;
        }

        previousIsLatinLetter = ch.isLetter();
        const QString special = specialLatinFolding(ch);
        if (!special.isEmpty()) {
            result.append(special);
            continue;
        }

        // Decompose the precomposed Latin character and drop its accents
        const QString decomposed = QString(ch).normalized(QString::NormalizationForm_D);
        for (const QChar decomposedChar : decomposed) {
            if (!isLatinCombiningMark(decomposedChar)) {
                result.append(decomposedChar);
            }
        }
    }

    return result;
}

/**
 * Returns true if an accent-insensitive search should be done for the search
 * text
 *
 * This is only the case if the search text contains Latin letters, but no
 * accented Latin letters. So "avion" will also find "Avión", but "schön"
 * will not find "schon".
 */
bool Utils::Misc::isAccentInsensitiveSearchText(const QString &text) {
    static const QRegularExpression latinLetterExpression(QStringLiteral("[A-Za-z]"));
    return text.contains(latinLetterExpression) && foldLatinAccents(text) == text;
}

/**
 * Checks if "text" contains "searchText" while ignoring accents of Latin
 * characters and the case of all characters
 */
bool Utils::Misc::containsIgnoringAccents(const QString &text, const QString &searchText) {
    return foldLatinAccents(text).contains(foldLatinAccents(searchText), Qt::CaseInsensitive);
}

/**
 * Builds a regular expression pattern that finds "text" in unmodified text
 * while ignoring accents of Latin characters
 *
 * Every Latin letter will be replaced by a character class of all its accented
 * variants, optionally followed by combining diacritical marks, e.g. "a"
 * becomes "[aAàáâãäåāăą...][\x{0300}-\x{036F}]*". All other characters are
 * escaped. The pattern is meant to be used with a case-insensitive regular
 * expression. It works with QRegularExpression and QRegExp.
 *
 * The letter pairs "ss", "ae", "oe" and "th" also match "ß", "æ", "œ" and
 * "þ", if they don't overlap with another pair.
 */
QString Utils::Misc::accentInsensitiveRegularExpressionPattern(const QString &text) {
    // Map of ASCII letters (lowercase) to all Latin characters that fold to them
    static const QHash<QChar, QString> letterVariants = [] {
        QHash<QChar, QString> hash;
        const auto addRange = [&hash](ushort from, ushort to) {
            for (ushort code = from; code <= to; ++code) {
                const QChar ch(code);
                if (ch.script() != QChar::Script_Latin || !ch.isLetter()) {
                    continue;
                }

                const QString folded = foldLatinAccents(QString(ch)).toLower();
                if (folded.size() == 1 && folded.at(0).unicode() < 0x80 &&
                    folded.at(0).isLetter()) {
                    hash[folded.at(0)].append(ch);
                }
            }
        };

        // Latin-1 Supplement, Latin Extended-A and -B, IPA Extensions
        addRange(0x00C0, 0x024F);
        // Latin Extended Additional
        addRange(0x1E00, 0x1EFF);
        // Latin Extended-C
        addRange(0x2C60, 0x2C7F);
        // Latin Extended-D
        addRange(0xA720, 0xA7FF);

        return hash;
    }();

    static const QHash<QString, QString> pairVariants = {
        {QStringLiteral("ss"), QStringLiteral("\u00DF\u1E9E")},
        {QStringLiteral("ae"), QStringLiteral("\u00E6\u00C6")},
        {QStringLiteral("oe"), QStringLiteral("\u0153\u0152")},
        {QStringLiteral("th"), QStringLiteral("\u00FE\u00DE")},
    };

    // Combining diacritical marks as literal characters, so the pattern also
    // works with QRegExp, which doesn't support "\x{...}"
    const QString combiningMarks = QStringLiteral("[") + QChar(0x0300) + QStringLiteral("-") +
                                   QChar(0x036F) + QStringLiteral("]*");

    const auto letterClass = [&combiningMarks](const QChar letter) {
        const QChar lowerLetter = letter.toLower();
        return QStringLiteral("[") + lowerLetter + lowerLetter.toUpper() +
               letterVariants.value(lowerLetter) + QStringLiteral("]") + combiningMarks;
    };

    QString pattern;
    QString plainText;
    const auto flushPlainText = [&pattern, &plainText] {
        if (!plainText.isEmpty()) {
            // Escape whole runs, so surrogate pairs are not split up
            pattern += QRegularExpression::escape(plainText);
            plainText.clear();
        }
    };

    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        const bool isAsciiLetter = ch.unicode() < 0x80 && ch.isLetter();

        if (!isAsciiLetter) {
            plainText.append(ch);
            continue;
        }

        flushPlainText();

        // Letter pairs that can also be written as a single character
        if (i + 1 < text.size()) {
            const QString pair = text.mid(i, 2).toLower();
            const auto pairIt = pairVariants.constFind(pair);
            if (pairIt != pairVariants.constEnd()) {
                pattern += QStringLiteral("(?:") + letterClass(pair.at(0)) +
                           letterClass(pair.at(1)) + QStringLiteral("|[") + pairIt.value() +
                           QStringLiteral("])");
                ++i;
                continue;
            }
        }

        pattern += letterClass(ch);
    }

    flushPlainText();

    return pattern;
}

/**
 * Returns if "detectLeadingEmojiInNoteTitle" is turned on
 *
 * @return
 */
bool Utils::Misc::isDetectLeadingEmojiInNoteTitle() {
    return SettingsService().value(QStringLiteral("detectLeadingEmojiInNoteTitle"), true).toBool();
}

/**
 * Returns if "stripLeadingEmojiFromNoteFilename" is turned on
 *
 * @return
 */
bool Utils::Misc::isStripLeadingEmojiFromNoteFilename() {
    return SettingsService()
        .value(QStringLiteral("stripLeadingEmojiFromNoteFilename"), true)
        .toBool();
}

/**
 * Returns the characters to use to indent
 *
 * @return
 */
QString Utils::Misc::indentCharacters() {
    return SettingsService().value("Editor/useTabIndent").toBool()
               ? QStringLiteral("\t")
               : QStringLiteral(" ").repeated(indentSize());
}

/**
 * Returns the indent size
 *
 * @return
 */
int Utils::Misc::indentSize() { return SettingsService().value("Editor/indentSize", 4).toInt(); }

/**
 * Unescapes html special characters
 *
 * @param html
 * @return
 */
QString Utils::Misc::unescapeHtml(QString html, bool soft) {
    // It looks like "text.toPlainText();" also destroys "<a" tags, so we
    // also want a "soft" un-escaping method
    if (soft) {
        html.replace("&lt;", "<");
        html.replace("&gt;", ">");
        html.replace("&amp;", "&");
        html.replace("&quot;", "\"");
        html.replace("&apos;", "'");

        return html;
    }

    // text.toPlainText() will remove all line breaks, we don't want that
    html.replace(QStringLiteral("\n"), QStringLiteral("<br>"));

    QTextDocument text;
    text.setHtml(html);

    return text.toPlainText();
}

/**
 * Escapes some html special characters
 *
 * @param text
 * @return
 */
QString Utils::Misc::htmlspecialchars(QString text) {
    text.replace(QStringLiteral("&"), QStringLiteral("&amp;"));
    text.replace(QStringLiteral("\""), QStringLiteral("&quot;"));
    text.replace(QStringLiteral("'"), QStringLiteral("&apos;"));
    text.replace(QStringLiteral("<"), QStringLiteral("&lt;"));
    text.replace(QStringLiteral(">"), QStringLiteral("&gt;"));
    return text;
}

/**
 * Outputs an info text
 *
 * @param text
 */
void Utils::Misc::printInfo(const QString &text) { qInfo() << text; }

/**
 * Converts a byte size to a human readable size
 *
 * @param size
 * @return
 */
QString Utils::Misc::toHumanReadableByteSize(qint64 size) {
    static const QStringList units = {"bytes", "KB", "MB", "GB", "TB"};
    constexpr double threshold = 1024.0;

    double num = qAbs(static_cast<double>(size));
    int unitIndex = 0;

    while (num >= threshold && unitIndex < units.size() - 1) {
        num /= threshold;
        ++unitIndex;
    }

    // Handle special case for bytes
    if (unitIndex == 0) {
        return QStringLiteral("%1 %2").arg(size).arg(units[unitIndex]);
    }

    // Use QString::number for better performance and more control
    return QStringLiteral("%1 %2").arg(QString::number(num, 'f', 2), units[unitIndex]);
}

/**
 * @brief Prepares the debug information to output it as Markdown
 * @param headline
 * @param data
 */
QString Utils::Misc::prepareDebugInformationLine(const QString &headline, QString data,
                                                 bool withGitHubLineBreaks,
                                                 const QString &typeText) {
    // add two spaces if we don't want GitHub line breaks
    const QString spaces = withGitHubLineBreaks ? QString() : QStringLiteral("  ");

    if (data.contains(QStringLiteral("\n"))) {
        data = QStringLiteral("\n```\n") % data.trimmed() % QStringLiteral("\n```");
    } else {
        data = (data.isEmpty()) ? QStringLiteral("*empty*") : "`" % data % "`";
    }

    QString resultText = QStringLiteral("**") % headline % QStringLiteral("**");

    if (!typeText.isEmpty()) {
        resultText += QStringLiteral(" (") % typeText % QStringLiteral(")");
    }

    resultText += QStringLiteral(": ") % data % spaces % QStringLiteral("\n");
    return resultText;
}

QString Utils::Misc::generateDebugInformation(bool withGitHubLineBreaks, bool anonymize) {
    const SettingsService settings;
    const QList<NoteFolder> noteFolders = NoteFolder::fetchAll();
    QList<CloudConnection> cloudConnections = CloudConnection::fetchAll();
    const QList<Script> scripts = Script::fetchAll(true);
    DebugInformationAnonymizer anonymizer;
    QString output;

    if (anonymize) {
        const QStringList homePaths = {QDir::homePath(), environmentVariableValue("HOME"),
                                       environmentVariableValue("USERPROFILE"),
                                       environmentVariableValue("HOMEPATH")};
        for (const QString &homePath : homePaths) {
            if (!homePath.isEmpty()) {
                anonymizer.addPath(homePath, anonymizedUserPath(homePath));
            }
        }

        for (CloudConnection cloudConnection : cloudConnections) {
            const QString cloudConnectionId = QString::number(cloudConnection.getId());
            anonymizer.addReplacement(
                cloudConnection.getUsername(),
                QStringLiteral("<cloud-connection-%1-user>").arg(cloudConnectionId));
            anonymizer.addReplacement(
                cloudConnection.getAccountId(),
                QStringLiteral("<cloud-connection-%1-account>").arg(cloudConnectionId));
        }
    }

    output += QStringLiteral("QOwnNotes Debug Information\n");
    output += QStringLiteral("===========================\n");

    QDateTime dateTime = QDateTime::currentDateTime();

    // add information about QOwnNotes
    output += QStringLiteral("\n## General Info\n\n");
    output += prepareDebugInformationLine(QStringLiteral("Current Date"), dateTime.toString(),
                                          withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Version"), QString(VERSION),
                                          withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Build date"), QString(__DATE__),
                                          withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Build number"), QString::number(BUILD),
                                          withGitHubLineBreaks);
    output += prepareDebugInformationLine(
        QStringLiteral("Platform"),
        QStringLiteral("%1 (%2)").arg(PLATFORM, QGuiApplication::platformName()),
        withGitHubLineBreaks);

#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
    output += prepareDebugInformationLine(QStringLiteral("Operating System"),
                                          QSysInfo::prettyProductName(), withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Build architecture"),
                                          QSysInfo::buildCpuArchitecture(), withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Current architecture"),
                                          QSysInfo::currentCpuArchitecture(), withGitHubLineBreaks);
#endif
    output += prepareDebugInformationLine(
        QStringLiteral("Release"), qApp->property("release").toString(), withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Qt Version (build)"),
                                          QStringLiteral(QT_VERSION_STR), withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Qt Version (runtime)"), qVersion(),
                                          withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("KDE integration"),
#ifdef QON_KDE_INTEGRATION
                                          QStringLiteral("enabled"),
#else
                                          QStringLiteral("disabled"),
#endif
                                          withGitHubLineBreaks);
#ifdef Q_OS_WIN
    BOOL fontSmoothingEnabled = FALSE;
    const bool fontSmoothingKnown =
        SystemParametersInfoW(SPI_GETFONTSMOOTHING, 0, &fontSmoothingEnabled, 0) != 0;
    QString fontSmoothingStatus = QStringLiteral("unknown");
    if (fontSmoothingKnown) {
        fontSmoothingStatus =
            fontSmoothingEnabled ? QStringLiteral("enabled") : QStringLiteral("disabled");
    }
    output += prepareDebugInformationLine(QStringLiteral("Windows font smoothing"),
                                          fontSmoothingStatus, withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Windows font engine"),
                                          qApp->property("windowsFontEngine").toString(),
                                          withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Windows font antialiasing"),
                                          qApp->property("windowsDisableFontAntialiasing").toBool()
                                              ? QStringLiteral("disabled")
                                              : QStringLiteral("default"),
                                          withGitHubLineBreaks);
#endif
    output += prepareDebugInformationLine(
        QStringLiteral("Portable mode"),
        Utils::Misc::isInPortableMode() ? QStringLiteral("yes") : QStringLiteral("no"),
        withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Settings path / key"),
                                          settings.fileName(), withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Settings override path"),
                                          SettingsService::overrideSettingsFileName(),
                                          withGitHubLineBreaks);
    const int overrideSettingsKeysCount = SettingsService::overrideSettingsKeys().count();
    output += prepareDebugInformationLine(QStringLiteral("Settings loaded from override"),
                                          QString::number(overrideSettingsKeysCount),
                                          withGitHubLineBreaks);
    if (overrideSettingsKeysCount > 0) {
        output += prepareDebugInformationLine(
            QStringLiteral("Existing settings overwritten by override"),
            QString::number(SettingsService::overrideSettingsOverwrittenKeys().count()),
            withGitHubLineBreaks);
    }
    output += prepareDebugInformationLine(
        QStringLiteral("Application database path"),
        QDir::toNativeSeparators(DatabaseService::getDiskDatabasePath()), withGitHubLineBreaks);
    output += prepareDebugInformationLine(
        QStringLiteral("Application arguments"),
        qApp->property("arguments").toStringList().join(QStringLiteral("`, `")),
        withGitHubLineBreaks);

    QString debug = QStringLiteral("no");
#ifdef QT_DEBUG
    debug = QStringLiteral("yes");
#endif

    output += prepareDebugInformationLine(QStringLiteral("Qt Debug"), debug, withGitHubLineBreaks);

    QString systemBotan = QStringLiteral("no");
#ifdef USE_SYSTEM_BOTAN
    systemBotan = QStringLiteral("yes");
#endif

    output += prepareDebugInformationLine(QStringLiteral("System Botan"), systemBotan,
                                          withGitHubLineBreaks);

    QString useLibGit2 = QStringLiteral("no");
#ifdef USE_LIBGIT2
    useLibGit2 = QStringLiteral("yes");
#endif

    output +=
        prepareDebugInformationLine(QStringLiteral("Libgit2"), useLibGit2, withGitHubLineBreaks);

    QString useQLiteHtml = QStringLiteral("no");
#ifdef USE_QLITEHTML
    useQLiteHtml = QStringLiteral("yes");
#endif

    output += prepareDebugInformationLine(QStringLiteral("QLiteHtml"), useQLiteHtml,
                                          withGitHubLineBreaks);

    output += prepareDebugInformationLine(QStringLiteral("Locale (system)"),
                                          QLocale::system().name(), withGitHubLineBreaks);
    output += prepareDebugInformationLine(
        QStringLiteral("Locale (interface)"),
        settings.value(QStringLiteral("interfaceLanguage")).toString(), withGitHubLineBreaks);
#ifndef INTEGRATION_TESTS

#if (QT_VERSION >= QT_VERSION_CHECK(5, 6, 0))
    QScreen *primaryScreen = qApp->primaryScreen();
#else
    QScreen *primaryScreen = QGuiApplication::primaryScreen();
#endif
    if (primaryScreen != nullptr) {
        QString screenResolution = QString::number(primaryScreen->geometry().width()) + "x" +
                                   QString::number(primaryScreen->geometry().height());
        output += prepareDebugInformationLine(QStringLiteral("Primary screen resolution"),
                                              screenResolution, withGitHubLineBreaks);
    }

    QList<QScreen *> screens = qApp->screens();

    if (screens.count() > 1) {
        QStringList screenResolutions;

        Q_FOREACH (QScreen *screen, screens) {
            screenResolutions.append(QString::number(screen->geometry().width()) + "x" +
                                     QString::number(screen->geometry().height()));
        }

        output += prepareDebugInformationLine(QStringLiteral("Screen resolution(s)"),
                                              screenResolutions.join(QStringLiteral(", ")),
                                              withGitHubLineBreaks);
    }
#endif

    output += prepareDebugInformationLine(QStringLiteral("Icon theme"), QIcon::themeName(),
                                          withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Notes in current note folder"),
                                          QString::number(Note::countAll()), withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Calendar items"),
                                          QString::number(CalendarItem::countAll()),
                                          withGitHubLineBreaks);
    output +=
        prepareDebugInformationLine(QStringLiteral("Enabled scripts"),
                                    QString::number(Script::countEnabled()), withGitHubLineBreaks);
    output += prepareDebugInformationLine(QStringLiteral("Database drivers"),
                                          QSqlDatabase::drivers().join(QStringLiteral(", ")),
                                          withGitHubLineBreaks);

    // add information about the server
    output += QStringLiteral("\n## Server Info\n\n");
    const auto redactCloudValue = [anonymize](const QString &value) {
        return anonymize && !value.isEmpty() ? QStringLiteral("<anonymized>") : value;
    };
    output += prepareDebugInformationLine(
        QStringLiteral("serverUrl"),
        redactCloudValue(CloudConnection::currentCloudConnection().getServerUrl()),
        withGitHubLineBreaks);
    const bool appIsValid = settings.value(QStringLiteral("ownCloudInfo/appIsValid")).toBool();
    output += prepareDebugInformationLine(
        QStringLiteral("appIsValid"),
        QString(appIsValid ? QStringLiteral("yes") : QStringLiteral("no")), withGitHubLineBreaks);
    output += prepareDebugInformationLine(
        QStringLiteral("notesPathExists"),
        settings.value(QStringLiteral("ownCloudInfo/notesPathExistsText")).toString(),
        withGitHubLineBreaks);
    if (appIsValid) {
        output += prepareDebugInformationLine(
            QStringLiteral("serverVersion"),
            settings.value(QStringLiteral("ownCloudInfo/serverVersion")).toString(),
            withGitHubLineBreaks);
        output += prepareDebugInformationLine(
            QStringLiteral("appVersion"),
            settings.value(QStringLiteral("ownCloudInfo/appVersion")).toString(),
            withGitHubLineBreaks);
    } else {
        output += prepareDebugInformationLine(
            QStringLiteral("connectionErrorMessage"),
            redactCloudValue(
                settings.value(QStringLiteral("ownCloudInfo/connectionErrorMessage")).toString()),
            withGitHubLineBreaks);
    }

    // add spellchecker information

    output += QStringLiteral("\n## Spellchecking\n\n");
    output += prepareDebugInformationLine(
        QStringLiteral("Enabled"), settings.value(QStringLiteral("checkSpelling")).toString(),
        withGitHubLineBreaks);
    output += prepareDebugInformationLine(
        QStringLiteral("Selected language"),
        settings.value(QStringLiteral("spellCheckLanguage")).toString(), withGitHubLineBreaks);

#ifndef INTEGRATION_TESTS
    // auto *speller = new Sonnet::Speller();
    output += prepareDebugInformationLine(
        QStringLiteral("Language codes"),
        Sonnet::Speller::availableLanguages().join(QStringLiteral(", ")), withGitHubLineBreaks);
    output += prepareDebugInformationLine(
        QStringLiteral("Language names"),
        Sonnet::Speller::availableLanguageNames().join(QStringLiteral(", ")), withGitHubLineBreaks);
    // delete speller;
#endif
    output += prepareDebugInformationLine(
        QStringLiteral("Application dictionaries path"),
        QDir::toNativeSeparators(Utils::Misc::localDictionariesPath()), withGitHubLineBreaks);

    // add note folder information
    output += QStringLiteral("\n## Note folders\n\n");
    output += prepareDebugInformationLine(QStringLiteral("currentNoteFolderId"),
                                          QString::number(NoteFolder::currentNoteFolderId()),
                                          withGitHubLineBreaks);

    if (noteFolders.count() > 0) {
        Q_FOREACH (const NoteFolder &noteFolder, noteFolders) {
            const QString noteFolderId = QString::number(noteFolder.getId());
            const NoteSubFolder activeNoteSubFolder = noteFolder.getActiveNoteSubFolder();

            const QString noteFolderName = anonymize
                                               ? QStringLiteral("note-folder-%1").arg(noteFolderId)
                                               : noteFolder.getName();

            output +=
                QStringLiteral("\n### Note folder `") % noteFolderName + QStringLiteral("`\n\n");
            output += prepareDebugInformationLine(
                QStringLiteral("id"), QString::number(noteFolder.getId()), withGitHubLineBreaks);
            output += prepareDebugInformationLine(
                QStringLiteral("isCurrent"),
                noteFolder.isCurrent() ? QStringLiteral("yes") : QStringLiteral("no"),
                withGitHubLineBreaks);
            output += prepareDebugInformationLine(QStringLiteral("activeTagId"),
                                                  QString::number(noteFolder.getActiveTagId()),
                                                  withGitHubLineBreaks);
            output += prepareDebugInformationLine(
                QStringLiteral("localPath"), QDir::toNativeSeparators(noteFolder.getLocalPath()),
                withGitHubLineBreaks);
            output += prepareDebugInformationLine(
                QStringLiteral("remotePath"),
                noteFolder.getRemotePath().isEmpty()
                    ? QString()
                    : (anonymize ? QStringLiteral("/note-folder-%1").arg(noteFolderId)
                                 : noteFolder.getRemotePath()),
                withGitHubLineBreaks);
            output += prepareDebugInformationLine(
                QStringLiteral("cloudConnectionId"),
                QString::number(noteFolder.getCloudConnectionId()), withGitHubLineBreaks);
            output += prepareDebugInformationLine(
                QStringLiteral("isShowSubfolders"),
                noteFolder.isShowSubfolders() ? QStringLiteral("yes") : QStringLiteral("no"),
                withGitHubLineBreaks);
            output += prepareDebugInformationLine(
                QStringLiteral("isUseGit"),
                noteFolder.isUseGit() ? QStringLiteral("yes") : QStringLiteral("no"),
                withGitHubLineBreaks);
            output += prepareDebugInformationLine(
                QStringLiteral("allowDifferentNoteFileName"),
                noteFolder.settingsValue(QStringLiteral("allowDifferentNoteFileName")).toBool()
                    ? QStringLiteral("yes")
                    : QStringLiteral("no"),
                withGitHubLineBreaks);
            output +=
                prepareDebugInformationLine(QStringLiteral("activeNoteSubFolder name"),
                                            activeNoteSubFolder.getName().isEmpty()
                                                ? QString()
                                                : (anonymize ? QStringLiteral("note-subfolder")
                                                             : activeNoteSubFolder.getName()),
                                            withGitHubLineBreaks);
            output += prepareDebugInformationLine(
                QStringLiteral("database file"),
                QDir::toNativeSeparators(noteFolder.getLocalPath() +
                                         QStringLiteral("/notes.sqlite")),
                withGitHubLineBreaks);
        }
    }

    // add cloud connection information
    output += QStringLiteral("\n## Cloud connections\n");

    Q_FOREACH (CloudConnection cloudConnection, cloudConnections) {
        const QString cloudConnectionId = QString::number(cloudConnection.getId());
        const QString cloudConnectionName =
            anonymize ? QStringLiteral("cloud-connection-%1").arg(cloudConnectionId)
                      : cloudConnection.getName();

        output += QStringLiteral("\n### Cloud connection `") % cloudConnectionName +
                  QStringLiteral("`\n\n");
        output += prepareDebugInformationLine(
            QStringLiteral("id"), QString::number(cloudConnection.getId()), withGitHubLineBreaks);
        output += prepareDebugInformationLine(
            QStringLiteral("isCurrent"),
            cloudConnection.isCurrent() ? QStringLiteral("yes") : QStringLiteral("no"),
            withGitHubLineBreaks);
        output += prepareDebugInformationLine(QStringLiteral("serverUrl"),
                                              redactCloudValue(cloudConnection.getServerUrl()),
                                              withGitHubLineBreaks);
        output += prepareDebugInformationLine(
            QStringLiteral("username"),
            anonymize ? QStringLiteral("<cloud-connection-%1-user>").arg(cloudConnectionId)
                      : cloudConnection.getUsername(),
            withGitHubLineBreaks);
        output += prepareDebugInformationLine(
            QStringLiteral("accountId"),
            anonymize ? QStringLiteral("<cloud-connection-%1-account>").arg(cloudConnectionId)
                      : cloudConnection.getAccountId(),
            withGitHubLineBreaks);

        if (cloudConnection.getNextcloudDeckEnabled()) {
            output += prepareDebugInformationLine(
                QStringLiteral("Nextcloud Deck boardId"),
                QString::number(cloudConnection.getNextcloudDeckBoardId()), withGitHubLineBreaks);
            output += prepareDebugInformationLine(
                QStringLiteral("Nextcloud Deck stackId"),
                QString::number(cloudConnection.getNextcloudDeckStackId()), withGitHubLineBreaks);
        }
    }

    // add script information
    output += QStringLiteral("\n## Enabled scripts\n");

    if (noteFolders.count() > 0) {
        Q_FOREACH (const Script &script, scripts) {
            const QString scriptId = QString::number(script.getId());
            const QString scriptName =
                anonymize ? QStringLiteral("script-%1").arg(scriptId) : script.getName();

            output += QStringLiteral("\n### Script `") % scriptName + QStringLiteral("`\n\n");
            output += prepareDebugInformationLine(
                QStringLiteral("id"), QString::number(script.getId()), withGitHubLineBreaks);
            output += prepareDebugInformationLine(QStringLiteral("path"),
                                                  QDir::toNativeSeparators(script.getScriptPath()),
                                                  withGitHubLineBreaks);
            output += prepareDebugInformationLine(QStringLiteral("variablesJson"),
                                                  script.getSettingsVariablesJson(true),
                                                  withGitHubLineBreaks);
            if (script.isScriptFromRepository()) {
                ScriptInfoJson infoJson = script.getScriptInfoJson();

                output += prepareDebugInformationLine(QStringLiteral("identifier"),
                                                      script.getIdentifier(), withGitHubLineBreaks);
                output += prepareDebugInformationLine(QStringLiteral("version"), infoJson.version,
                                                      withGitHubLineBreaks);
                output += prepareDebugInformationLine(QStringLiteral("minAppVersion"),
                                                      infoJson.minAppVersion, withGitHubLineBreaks);
            }
        }
    } else {
        output += QStringLiteral("\nThere are no enabled scripts.\n");
    }

    // add information about the settings
    output += QStringLiteral("\n## Settings\n\n");

    // hide values of these keys
    QStringList keyHiddenList = {"cryptoKey",
                                 "ownCloud/todoCalendarCalDAVPassword",
                                 "PiwikClientId",
                                 "networking/proxyPassword",
                                 "ai/openrouter/apiKey",
                                 "ai/groq/apiKey",
                                 "ai/openai/apiKey",
                                 "ai/mcpServerToken",
                                 "languageToolApiKey",
                                 "webSocketServerService/token",
                                 "webSocketServerService/bookmarkSuggestionApiToken",
                                 "webAppClientService/token",
                                 "webAppClientService/clipboardToken"};

    // under macOS we have to ignore some keys
#ifdef Q_OS_MAC
    QStringList keyIgnoreList;
    keyIgnoreList << "AKDeviceUnlockState"
                  << "Apple"
                  << "NS"
                  << "NavPanel"
                  << "com/apple";
#endif

    QListIterator<QString> itr(settings.allKeys());
    while (itr.hasNext()) {
        QString key = itr.next();
        QVariant value = settings.value(key);

        // under macOS we have to ignore some keys
#ifdef Q_OS_MAC
        bool ignoreKey = false;

        // ignore values of certain keys
        QListIterator<QString> itr2(keyIgnoreList);
        while (itr2.hasNext()) {
            QString pattern = itr2.next();
            if (key.startsWith(pattern)) {
                ignoreKey = true;
                break;
            }
        }

        // check if key has to be ignored
        if (ignoreKey) {
            continue;
        }
#endif

        // hide values of certain keys
        if (keyHiddenList.contains(key)) {
            output += prepareDebugInformationLine(key, QStringLiteral("<hidden>"),
                                                  withGitHubLineBreaks, value.typeName());
        } else if (anonymize && isAnonymizedDebugInformationKey(key)) {
            output += prepareDebugInformationLine(key, anonymizedDebugInformationValue(value),
                                                  withGitHubLineBreaks, value.typeName());
        } else {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            switch (value.typeId()) {
#else
            switch (value.type()) {
#endif
                case QMetaType::QStringList:
                    output += prepareDebugInformationLine(
                        key, value.toStringList().join(QStringLiteral(", ")), withGitHubLineBreaks,
                        value.typeName());
                    break;
                case QMetaType::QVariantList:
                    output +=
                        prepareDebugInformationLine(key,
                                                    QStringLiteral("<variant list with %1 item(s)>")
                                                        .arg(value.toList().count()),
                                                    withGitHubLineBreaks, value.typeName());
                    break;
                case QMetaType::QByteArray:
                case QMetaType::User:
                    output += prepareDebugInformationLine(key, QStringLiteral("<binary data>"),
                                                          withGitHubLineBreaks, value.typeName());
                    break;
                default:
                    output += prepareDebugInformationLine(key, value.toString(),
                                                          withGitHubLineBreaks, value.typeName());
            }
        }
    }

    // add information about the system environment
    output += QStringLiteral("\n## System environment\n\n");

    itr = QProcess::systemEnvironment();
    while (itr.hasNext()) {
        QStringList textList = itr.next().split(QStringLiteral("="));
        QString key = textList.first();
        textList.removeFirst();
        QString value = textList.join(QStringLiteral("="));
        output += prepareDebugInformationLine(
            key, anonymize ? anonymizedDebugEnvironmentValue(key, value, anonymizer) : value,
            withGitHubLineBreaks);
    }

    return anonymize ? anonymizer.anonymize(output) : output;
}

/**
 * Checks if text matches a regular expression in regExpList
 *
 * @param text
 * @param regExpList
 * @return
 */
bool Utils::Misc::regExpInListMatches(const QString &text, const QStringList &regExpList) {
    for (const QString &regExp : regExpList) {
        const QString trimmed = regExp.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }

        if (QRegularExpression(trimmed).match(text).hasMatch()) {
            return true;
        }
    }

    return false;
}

/**
 * Transforms Nextcloud preview image tags
 *
 * @param html
 */
void Utils::Misc::transformNextcloudPreviewImages(QString &html, int maxImageWidth,
                                                  ExternalImageHash *externalImageHash) {
    // Note: `CloudService::instance()` re-reads (and re-decrypts from the OS
    // keychain / libsecret) the cloud connection password every time it is
    // called on an already existing instance. This function used to fetch
    // the instance unconditionally at the very beginning, even when the note
    // preview didn't contain any Nextcloud preview image tag at all, causing
    // a keychain read on every note preview update (triggered on almost every
    // keystroke via the debounced note preview refresh). We now only fetch
    // the instance lazily, the first time it is actually needed to resolve an
    // image tag that isn't already cached.
    CloudService *cloud = nullptr;

    static const QRegularExpression re(
        QStringLiteral(
            R"(<img src=\"(\/core\/preview\?fileId=.+#mimetype=[\w\d%]+&.+)\" alt=\".+\"\/?>)"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
    QRegularExpressionMatchIterator i = re.globalMatch(html);

    while (i.hasNext()) {
        QRegularExpressionMatch match = i.next();
        const QString imageTag = match.captured(0);
        QString inlineImageTag;
        int imageWidth = maxImageWidth;
        ExternalImageHashItem hashItem;

        if (externalImageHash->contains(imageTag)) {
            hashItem = externalImageHash->value(imageTag);
            inlineImageTag = hashItem.imageTag;
            imageWidth = hashItem.imageWidth;
        } else {
            if (cloud == nullptr) {
                cloud = CloudService::instance();
            }

            inlineImageTag = cloud->nextcloudPreviewImageTagToInlineImageTag(imageTag, imageWidth);
            hashItem.imageTag = inlineImageTag;
            hashItem.imageWidth = imageWidth;
            externalImageHash->insert(imageTag, hashItem);
        }

        imageWidth = std::min(maxImageWidth, imageWidth);
        inlineImageTag.replace("/>",
                               QStringLiteral("width=\"%1\"/>").arg(QString::number(imageWidth)));

        html.replace(imageTag, inlineImageTag);
    }
}

/**
 * Transforms remote preview image tags
 *
 * @param html
 */
void Utils::Misc::transformRemotePreviewImages(QString &html, int maxImageWidth,
                                               ExternalImageHash *externalImageHash) {
    static const QRegularExpression re(QStringLiteral(R"(<img src=\"(https?:\/\/.+)\".*\/?>)"),
                                       QRegularExpression::CaseInsensitiveOption |
                                           QRegularExpression::MultilineOption |
                                           QRegularExpression::InvertedGreedinessOption);
    QRegularExpressionMatchIterator i = re.globalMatch(html);

    while (i.hasNext()) {
        QRegularExpressionMatch match = i.next();
        QString imageTag = match.captured(0);
        QString inlineImageTag;
        int imageWidth = maxImageWidth;
        ExternalImageHashItem hashItem;

        if (externalImageHash->contains(imageTag)) {
            hashItem = externalImageHash->value(imageTag);
            inlineImageTag = hashItem.imageTag;
            imageWidth = hashItem.imageWidth;
        } else {
            inlineImageTag = remotePreviewImageTagToInlineImageTag(imageTag, imageWidth);
            hashItem.imageTag = inlineImageTag;
            hashItem.imageWidth = imageWidth;
            externalImageHash->insert(imageTag, hashItem);
        }

        imageWidth = std::min(maxImageWidth, imageWidth);
        inlineImageTag.replace(">",
                               QStringLiteral("width=\"%1\">").arg(QString::number(imageWidth)));
        html.replace(imageTag, inlineImageTag);
    }
}

/**
 * Transforms a remote preview image tag to an inline image tag
 *
 * @param data
 * @param imageSuffix
 * @return
 */
QString Utils::Misc::remotePreviewImageTagToInlineImageTag(QString imageTag, int &imageWidth) {
    imageTag.replace(QStringLiteral("&amp;"), QStringLiteral("&"));

    static const QRegularExpression re(
        QStringLiteral(R"(<img src=\"(https?:\/\/.+)\")"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::InvertedGreedinessOption);

    QRegularExpressionMatch match = re.match(imageTag);
    if (!match.hasMatch()) {
        return imageTag;
    }

    const QString url = match.captured(1);
    const QByteArray data = downloadUrl(url);
    auto image = QImage::fromData(data);
    imageWidth = image.width();
    const QMimeDatabase db;
    const auto type = db.mimeTypeForData(data);

    // for now we do no caching, because we don't know when to invalidate the
    // cache
    const QString replace =
        QStringLiteral("data:") % type.name() % QStringLiteral(";base64,") % data.toBase64();
    return imageTag.replace(url, replace);
}

QString Utils::Misc::createUuidString() {
    const QUuid uuid = QUuid::createUuid();
    QString uuidString = uuid.toString();
    uuidString.replace(QStringLiteral("{"), QString()).replace(QStringLiteral("}"), QString());

    return uuidString;
}

/**
 * Returns the path where the local dictionaries will be stored
 *
 * @return
 */
QString Utils::Misc::localDictionariesPath() {
    QString path = Utils::Misc::appDataPath() % QStringLiteral("/dicts");
    QDir dir;

    // create path if it doesn't exist yet
    dir.mkpath(path);
    return path;
}

/**
 * Generates a SHA1 signature for a file
 *
 * @return
 */
QByteArray Utils::Misc::generateFileSha1Signature(const QString &path) {
    QCryptographicHash hash(QCryptographicHash::Sha1);
    QFile file(path);

    if (file.open(QIODevice::ReadOnly)) {
        hash.addData(file.readAll());
    } else {
        return QByteArray();
    }

    // retrieve the SHA1 signature of the file
    return hash.result();
}

/**
 * Checks if two files are the same
 *
 * @return
 */
bool Utils::Misc::isSameFile(const QString &path1, const QString &path2) {
    return generateFileSha1Signature(path1) == generateFileSha1Signature(path2);
}

QString Utils::Misc::generateRandomString(int length) {
    const QString possibleCharacters(
        QStringLiteral("ABCDEFGHKLMNPQRSTUVWXYZabcdefghkmnpqrstuvwxyz23456789"));

    QString randomString;
#if QT_VERSION < QT_VERSION_CHECK(5, 10, 0)
    std::random_device randomDevice;
    std::uniform_int_distribution<int> distribution(0, possibleCharacters.length() - 1);
#endif

    for (int i = 0; i < length; ++i) {
#if QT_VERSION < QT_VERSION_CHECK(5, 10, 0)
        const int index = distribution(randomDevice);
#else
        const int index = QRandomGenerator::system()->bounded(possibleCharacters.length());
#endif
        QChar nextChar = possibleCharacters.at(index);
        randomString.append(nextChar);
    }

    return randomString;
}

QString Utils::Misc::makeFileNameRandom(const QString &fileName, const QString &overrideSuffix) {
    const QFileInfo fileInfo(fileName);

    QString baseName = fileInfo.baseName()
                           .remove(QRegularExpression(QStringLiteral(R"([^\w\d\-_ ])")))
                           .replace(QChar(' '), QChar('-'));
    baseName.truncate(32);

    // find a more random name for the file
#if QT_VERSION < QT_VERSION_CHECK(5, 10, 0)
    const quint32 number = qrand();
#else
    const quint32 number = QRandomGenerator::global()->generate();
#endif

    const QString &suffix = overrideSuffix.isEmpty() ? fileInfo.suffix() : overrideSuffix;
    QString randomName = baseName + QChar('-') + QString::number(number);

    if (!suffix.isEmpty()) {
        randomName += QChar('.') + suffix;
    }

    return randomName;
}

/**
 * Returns a non-existing filename (like "my-image.jpg") in directoryPath
 * If the filename is already taken a number will be appended (like "my-image-1.jpg")
 */
QString Utils::Misc::findAvailableFileName(const QString &filePath, const QString &directoryPath,
                                           const QString &overrideSuffix) {
    const QFileInfo fileInfo(filePath);
    QString baseName = fileInfo.baseName();
    baseName.truncate(200);
    // The path can be a temporary file without a correct suffix, so the caller may pass the
    // suffix it detected from the mime type
    const QString newSuffix = overrideSuffix.isEmpty() ? fileInfo.suffix() : overrideSuffix;
    QString newBaseName = baseName;
    QString newFileName = newBaseName;

    if (!newSuffix.isEmpty()) {
        newFileName += QChar('.') + newSuffix;
    }

    QString newFilePath = directoryPath + QDir::separator() + newFileName;
    QFile file(newFilePath);
    int nameCount = 0;

    // Check if a file with this filename already exists
    while (file.exists()) {
        // Find a new filename for the file
        newBaseName = baseName + QStringLiteral("-") + QString::number(++nameCount);
        newFileName = newBaseName;

        if (!newSuffix.isEmpty()) {
            newFileName += QChar('.') + newSuffix;
        }

        newFilePath = directoryPath + QDir::separator() + newFileName;
        file.setFileName(newFilePath);

        if (nameCount > 1000) {
            newFileName = makeFileNameRandom(filePath, overrideSuffix);
            break;
        }
    }

    return newFileName;
}

/**
 * Returns filename for a file path for inserting images
 */
QString Utils::Misc::fileNameForPath(const QString &filePath) {
    const QFileInfo fileInfo(filePath);
    QString baseName = fileInfo.fileName();
    baseName.truncate(200);

    return baseName;
}

/**
 * Returns true if fileName is a single, plain file name that can't escape
 * the directory it is appended to
 *
 * Backslashes and colons are valid in file names on Linux and macOS, so they
 * are only rejected on Windows, where they are path separators or drive syntax
 */
bool Utils::Misc::isSafeFileName(const QString &fileName) {
    if (fileName == QLatin1String(".") || fileName.contains(QChar('/'))) {
        return false;
    }

#ifdef Q_OS_WIN
    if (fileName.contains(QChar('\\'))) {
        return false;
    }
#endif

    return isSafeRelativePath(fileName);
}

/**
 * Returns true if relativePath is a relative path that stays inside the
 * directory it is appended to (no absolute path and no ".." segment)
 */
bool Utils::Misc::isSafeRelativePath(const QString &relativePath) {
    QString path = relativePath;

#ifdef Q_OS_WIN
    path.replace(QChar('\\'), QChar('/'));

    // Drive-relative paths like "C:file" aren't detected by QDir::isAbsolutePath
    if (path.contains(QChar(':'))) {
        return false;
    }
#endif

    if (path.isEmpty() || path.startsWith(QChar('/')) || QDir::isAbsolutePath(path) ||
        path.contains(QChar::Null)) {
        return false;
    }

    const auto segments = path.split(QChar('/'));
    for (const QString &segment : segments) {
        if (segment == QLatin1String("..")) {
            return false;
        }

#ifdef Q_OS_WIN
        // Windows strips trailing dots and spaces, so "... " could act like ".."
        static const QRegularExpression dotsAndSpaces(QStringLiteral(R"(^[. ]{2,}$)"));
        if (dotsAndSpaces.match(segment).hasMatch()) {
            return false;
        }
#endif
    }

    return true;
}

/**
 * Checks containment after resolving symlinks, including the existing ancestor
 * of a path that has not been created yet. The root directory itself may be a symlink.
 */
bool Utils::Misc::isPathInDirectory(const QString &path, const QString &directory) {
    const QString root = QFileInfo(directory).canonicalFilePath();
    if (path.isEmpty() || root.isEmpty() || !QFileInfo(root).isDir() ||
        !isSafeRelativePath(QDir(directory).relativeFilePath(QFileInfo(path).absoluteFilePath()))) {
        return false;
    }

    QString candidate = QFileInfo(path).absoluteFilePath();
    while (true) {
        const QFileInfo info(candidate);
        if (info.exists() || info.isSymLink()) {
            const QString resolved = info.canonicalFilePath();
            if (resolved.isEmpty()) {
                return false;
            }
            return isSafeRelativePath(QDir(root).relativeFilePath(resolved));
        }
        const QString parent = info.absolutePath();
        if (parent == candidate) {
            return false;
        }
        candidate = parent;
    }
}

/**
 * Checks if a filename exists like for findAvailableFileName
 */
bool Utils::Misc::fileNameExists(const QString &fileName, const QString &directoryPath) {
    QString filePath = directoryPath + QDir::separator() + fileNameForPath(fileName);
    QFile file(filePath);

    return file.exists();
}

/**
 * Strips all trailing spaces from str and returns the stripped text
 *
 * @param str
 * @return
 */
QString Utils::Misc::rstrip(const QString &str) {
    int n = str.size() - 1;

    for (; n >= 0; --n) {
        if (!str.at(n).isSpace()) {
            return str.left(n + 1);
        }
    }

    return "";
}

/**
 * Checks if file exists in the filesystem and is readable
 *
 * @return bool
 */
bool Utils::Misc::fileExists(const QString &path) {
    const QFile file(path);
    const QFileInfo fileInfo(file);
    return file.exists() && fileInfo.isFile() && fileInfo.isReadable();
}

static QString removeReducedCJKAccMark(const QString &label, int pos) {
    if (pos > 0 && pos + 1 < label.length() && label[pos - 1] == QLatin1Char('(') &&
        label[pos + 1] == QLatin1Char(')') && label[pos].isLetterOrNumber()) {
        // Check if at start or end, ignoring non-alphanumerics.
        int len = label.length();
        int p1 = pos - 2;
        while (p1 >= 0 && !label[p1].isLetterOrNumber()) {
            --p1;
        }
        ++p1;
        int p2 = pos + 2;
        while (p2 < len && !label[p2].isLetterOrNumber()) {
            ++p2;
        }
        --p2;

        if (p1 == 0) {
            return label.left(pos - 1) + label.mid(p2 + 1);
        } else if (p2 + 1 == len) {
            return label.left(p1) + label.mid(pos + 2);
        }
    }
    return label;
}

/**
 * @brief Removes accelarator markers from a label
 *
 * Taken from KDE's Ki18n library
 */
QString Utils::Misc::removeAcceleratorMarker(const QString &label_) {
    QString label = label_;

    int p = 0;
    bool accmarkRemoved = false;
    while (true) {
        p = label.indexOf(QLatin1Char('&'), p);
        if (p < 0 || p + 1 == label.length()) {
            break;
        }

        if (label[p + 1].isLetterOrNumber()) {
            // Valid accelerator.
            label = QString(label.left(p) + label.mid(p + 1));

            // May have been an accelerator in CJK-style "(&X)"
            // at the start or end of text.
            label = removeReducedCJKAccMark(label, p);

            accmarkRemoved = true;
        } else if (label[p + 1] == QLatin1Char('&')) {
            // Escaped accelerator marker.
            label = QString(label.left(p) + label.mid(p + 1));
        }

        ++p;
    }

    // If no marker was removed, and there are CJK characters in the label,
    // also try to remove reduced CJK marker -- something may have removed
    // ampersand beforehand.
    if (!accmarkRemoved) {
        bool hasCJK = false;
        for (const QChar c : asConst(label)) {
            if (c.unicode() >= 0x2e00) {    // rough, but should be sufficient
                hasCJK = true;
                break;
            }
        }
        if (hasCJK) {
            p = 0;
            while (true) {
                p = label.indexOf(QLatin1Char('('), p);
                if (p < 0) {
                    break;
                }
                label = removeReducedCJKAccMark(label, p + 1);
                ++p;
            }
        }
    }

    return label;
}

/**
 * Tries to find a suiting file extension for a mime type
 *
 * @param mimeType
 * @return
 */
QString Utils::Misc::fileExtensionForMimeType(const QString &mimeType) {
    if (mimeType == "image/jpg" || mimeType == "image/jpeg") {
        return "jpg";
    } else if (mimeType == "image/png") {
        return "png";
    } else if (mimeType == "image/gif") {
        return "gif";
    } else if (mimeType == "image/webp") {
        return "webp";
    } else if (mimeType == "application/pdf") {
        return "pdf";
    }

    return "";
}

void Utils::Misc::switchToDarkOrLightMode(bool darkMode) {
    // Switch the active color mode to the matching built-in mode
    ColorMode::ensureBuiltInModesExist();
    const QString modeId = darkMode ? ColorMode::DarkModeId : ColorMode::LightModeId;
    ColorMode mode = ColorMode::fetch(modeId);
    mode.setAsCurrent();

    // Apply the color mode settings to the global settings
    mode.applyToGlobalSettings();
}

void Utils::Misc::switchToDarkMode() { switchToDarkOrLightMode(true); }

void Utils::Misc::switchToLightMode() { switchToDarkOrLightMode(false); }

void Utils::Misc::unescapeEvernoteImportText(QString &content) {
    content.replace(QStringLiteral("\\\""), QStringLiteral("\""));

    // decode HTML entities
    content = Utils::Misc::unescapeHtml(std::move(content));
}

void Utils::Misc::transformEvernoteImportText(QString &content, bool withCleanup) {
    // add a newline in front of lists
    //            content.replace(QRegularExpression("<ul.*?>"),
    //            "\n<ul>");
    //            content.replace(QRegularExpression("<ol.*?>"),
    //            "\n<ol>");

    // remove web-clip code
    //            content.remove("<div
    //            style=\"-evernote-webclip:true;\">");

    // replace code blocks
    content.replace(
        QRegularExpression(
            QStringLiteral(
                R"(<div style="box-sizing.+?-en-codeblock:\s*true;"><div>(.+?)<\/div><\/div>)"),
            QRegularExpression::MultilineOption),
        QStringLiteral("\n```\n\\1\n```\n"));
    content.replace(
        QRegularExpression(
            QStringLiteral(R"(<div style="-en-codeblock:\s*true;.+?"><div>(.+?)<\/div><\/div>)"),
            QRegularExpression::MultilineOption),
        QStringLiteral("\n```\n\\1\n```\n"));

    // add a linebreak instead of div-containers
    content.replace(QRegularExpression(QStringLiteral("<\\/div>")), QStringLiteral("\n"));

    // preserve hyperlinks
    content.replace("<a ", "&lt;a ");
    content.replace("</a>", "&lt;/a&gt;");

    // convert remaining special characters
    content = Utils::Misc::unescapeHtml(std::move(content));

    // convert html tags to Markdown
    content = Utils::Misc::htmlToMarkdown(std::move(content));

    if (withCleanup) {
        cleanupEvernoteImportText(content);
    }
}

void Utils::Misc::cleanupEvernoteImportText(QString &content) {
    // remove all html tags
    content.remove(QRegularExpression(QStringLiteral("<.+?>")));

    // remove multiple \n
    content.replace(QRegularExpression(QStringLiteral("\n\n+")), QLatin1String("\n\n"));
    content.replace(QRegularExpression(QStringLiteral("\n\n\\s+")), QLatin1String("\n\n"));
}

QString Utils::Misc::testEvernoteImportText(const QString &data) {
    QXmlStreamReader xml(data);

    while (!xml.atEnd() && !xml.hasError()) {
        QXmlStreamReader::TokenType token = xml.readNext();

        // If token is just StartDocument, we'll go to next.
        if (token == QXmlStreamReader::StartDocument) {
            continue;
        }

        // If token is StartElement, we'll see if we can read it.
        if (token == QXmlStreamReader::StartElement) {
            if (xml.name() == QStringLiteral("en-export")) {
                continue;
            }

            if (xml.name() == QStringLiteral("note")) {
                // Let's check that we're really getting a note.
                if (xml.tokenType() != QXmlStreamReader::StartElement &&
                    xml.name() == QStringLiteral("note")) {
                    return {};
                }

                QString content;
                xml.readNext();

                while (!(xml.tokenType() == QXmlStreamReader::EndElement &&
                         xml.name() == QStringLiteral("note"))) {
                    if (xml.tokenType() == QXmlStreamReader::StartElement) {
                        if (xml.name() == QStringLiteral("content")) {
                            xml.readNext();
                            content = xml.text().toString().trimmed();
                            Utils::Misc::transformEvernoteImportText(content, true);

                            return content.trimmed();
                        }
                    }

                    xml.readNext();
                }
            }
        }
    }

    return {};
}

/**
 * Logs to the log file if allowed
 *
 * @param msgType
 * @param msg
 */
void Utils::Misc::logToFileIfAllowed(QtMsgType msgType, const QString &msg) {
    if (QCoreApplication::organizationName().isEmpty() ||
        QCoreApplication::applicationName().isEmpty()) {
        return;
    }

    if (!SettingsService().value(QStringLiteral("Debug/fileLogging")).toBool()) {
        return;
    }

    QFile logFile(Utils::Misc::logFilePath());

    if (logFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Append)) {
        QTextStream out(&logFile);
        QDateTime dateTime = QDateTime::currentDateTime();
        QString typeStr = logMsgTypeText(msgType);
        QString text = QStringLiteral("[%1] [%2]: %3\n")
                           .arg(dateTime.toString(QStringLiteral("MMM dd hh:mm:ss"))
                                    .remove(QStringLiteral(".")),
                                typeStr, msg);
        out << text;
        logFile.close();
    }
}

/**
 * Returns the text for a LogType
 *
 * @param logType
 * @return
 */
QString Utils::Misc::logMsgTypeText(QtMsgType logType) {
    QString type;

    switch (logType) {
        case QtMsgType::QtDebugMsg:
            type = QStringLiteral("Debug");
            break;
        case QtMsgType::QtInfoMsg:
            type = QStringLiteral("Info");
            break;
        case QtMsgType::QtWarningMsg:
            type = QStringLiteral("Warning");
            break;
        case QtMsgType::QtCriticalMsg:
            type = QStringLiteral("Critical");
            break;
        case QtMsgType::QtFatalMsg:
            type = QStringLiteral("Fatal");
            break;
        default:
            type = QStringLiteral("Unknown");
            break;
    }

    return type;
}

/**
 * Borrowed from
 * https://nasauber.de/blog/2019/levenshtein-distance-and-longest-common-subsequence-in-qt/
 *
 * @param source
 * @param target
 * @return
 */
int levenshteinDistance(const QString &source, const QString &target) {
    if (source == target) {
        return 0;
    }

    const int sourceCount = source.size();
    const int targetCount = target.size();

    if (source.isEmpty()) {
        return targetCount;
    }

    if (target.isEmpty()) {
        return sourceCount;
    }

    if (sourceCount > targetCount) {
        return levenshteinDistance(target, source);
    }

    QVector<int> column;
    column.fill(0, targetCount + 1);
    QVector<int> previousColumn;
    previousColumn.reserve(targetCount + 1);
    for (int i = 0; i < targetCount + 1; i++) {
        previousColumn.append(i);
    }

    for (int i = 0; i < sourceCount; i++) {
        column[0] = i + 1;
        for (int j = 0; j < targetCount; j++) {
            column[j + 1] =
                std::min<int>({1 + column.at(j), 1 + previousColumn.at(1 + j),
                               previousColumn.at(j) + ((source.at(i) == target.at(j)) ? 0 : 1)});
        }
        column.swap(previousColumn);
    }

    return previousColumn.at(targetCount);
}

/**
 * Returns if two strings are equal or similar
 *
 * @param str1
 * @param str2
 * @param threshold
 * @return
 */
bool Utils::Misc::isSimilar(const QString &str1, const QString &str2, int threshold) {
    if (str1 == str2) {
        return true;
    }

    if (threshold == 0) {
        return false;
    }

    // Checks if one string contains the other and just a few characters are different
    if ((str1.contains(str2) || str2.contains(str1)) &&
        (abs(str1.length() - str2.length()) <= threshold)) {
        return true;
    }

    // Use levenshtein for not too large notes if the middle part of the strings is different
    // Disabled, because it takes far too long!
    //    if ((str1.length() < 5000) && (levenshteinDistance(str1, str2) <= threshold)) {
    //        return true;
    //    }

    if (str1.length() != str2.length()) {
        return false;
    }

    int diff = 0;
    for (int i = 0; i < str1.length(); i++) {
        // QChar provides a 16-bit Unicode character, so Emojis will not be detected
        if (str1[i] != str2[i]) {
            diff++;
        }
    }

    return diff <= threshold;
}

/**
 * Returns the base url from a string
 * e.g. for "https://www.domain.com/test/page.html" it returns "https://www.domain.com"
 *
 * with withBasePath == true:
 * e.g. for "https://www.domain.com/test/page.html" it returns "https://www.domain.com/test/"
 */
QString Utils::Misc::getBaseUrlFromUrlString(const QString &urlString, bool withBasePath) {
    QUrl url(urlString);
    QString result = url.scheme() + QStringLiteral("://") + url.host();

    if (url.port() != -1) {
        result += QStringLiteral(":") + QString::number(url.port());
    }

    if (withBasePath) {
        result += url.path();

        // cut everything after the last slash
        result = result.left(result.lastIndexOf(QStringLiteral("/")) + 1);
    }

    return result;
}

/**
 * Attempts to transform links to the same webpage to absolute links with url
 * So for an url: https://www.example.com/path/to/file.html
 * This: <a href="/absolute.html">Link</a> <a href="relative.html">Link</a>
 * Would get: <a href="https://www.example.com/absolute.html">Link</a> <a
 * href="https://www.example.com/path/to/relative.html">Link</a>
 *
 * @param html
 * @param url
 * @return
 */
QString Utils::Misc::createAbsolutePathsInHtml(const QString &html, const QString &url) {
    const QString baseUrl = getBaseUrlFromUrlString(url);
    const QString baseUrlWithBasePath = getBaseUrlFromUrlString(url, true);
    QString result = html;

    QRegularExpression regex("(href|src)=\"(?!http)([^\"]+)\"");
    QRegularExpressionMatchIterator i = regex.globalMatch(html);

    while (i.hasNext()) {
        QRegularExpressionMatch match = i.next();
        const QString attribute = match.captured(1);
        const QString value = match.captured(2);
        const QString replaceUrl = value.startsWith('/') ? baseUrl : baseUrlWithBasePath;
        const QString newValue = QStringLiteral("%1=\"%2\"").arg(attribute, replaceUrl + value);

        result.replace(match.captured(0), newValue);
    }

    return result;
}

int Utils::Misc::getPreviewRefreshDebounceTime() {
    return SettingsService()
        .value(QStringLiteral("MainWindow/noteTextView.refreshDebounceTime"), 600)
        .toInt();
}

int Utils::Misc::getMaximumNoteFileSize() {
    return SettingsService().value(QStringLiteral("maxNoteFileSize"), 1048576).toInt();
}

/**
 * Percent encode each individual segment of a file path
 * @param filePath
 * @return
 */
QString Utils::Misc::encodeFilePath(const QString &filePath) {
    // Split the path into segments to preserve the directory separators
    QStringList segments = filePath.split('/');

    // URL encode each segment individually
    for (int i = 0; i < segments.size(); ++i) {
        // Use QUrl::toPercentEncoding to properly encode special characters
        segments[i] = QUrl::toPercentEncoding(segments[i], "/");
    }

    // Join the segments back together with forward slashes
    return segments.join('/');
}

QString Utils::Misc::detectFileFormat(const QString &text) {
    // Static regular expressions for format detection
    static const QRegularExpression xmlRegex(
        R"(^\s*(<\?xml\s+version\s*=\s*['"][0-9.]+['"](?:\s+encoding\s*=\s*['"][^'"]+['"])?(?:\s+standalone\s*=\s*['"](?:yes|no)['"])?\s*\?>|<[a-zA-Z][a-zA-Z0-9_\:-]*(?:\s+[a-zA-Z_][a-zA-Z0-9_\:-]*(?:\s*=\s*(?:"[^"]*"|'[^']*'))?)*\s*/?>))",
        QRegularExpression::DotMatchesEverythingOption);

    static const QRegularExpression htmlRegex(
        R"(^\s*(?:<!DOCTYPE\s+html[^>]*>|<html\b[^>]*>))",
        QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);

    static const QRegularExpression cppRegex(
        R"(^\s*(?:#include\s*(?:<[^>]+>|"[^"]+")|#define\s+\w+\s|#pragma\s+\w+|#ifndef\s+\w+|using\s+namespace\s+\w+\s*;|class\s+\w+\s*[{:]\s|namespace\s+\w+\s*\{))",
        QRegularExpression::MultilineOption);

    static const QRegularExpression nixRegex(
        R"(^\s*(?:\{\s*pkgs\s*(?:\?|=)\s*import\s+<nixpkgs>\s*\{\}|with\s+pkgs\s*;|stdenv\.mkDerivation\s+\{))",
        QRegularExpression::MultilineOption);

    static const QRegularExpression sqlRegex(
        R"(^\s*(?:SELECT|INSERT|UPDATE|DELETE|CREATE|ALTER|DROP|WITH)\s+)",
        QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);

    static const QRegularExpression pythonRegex(
        R"(^\s*(?:import\s+\w+\s*(?:,\s*\w+)*\s*(?:;|$)|from\s+\w+\s+import\s+\w+|def\s+\w+\s*\([^)]*\)\s*:|class\s+\w+(?:\s*\([\w\s,]*\))?\s*:))",
        QRegularExpression::MultilineOption);

    static const QRegularExpression javascriptRegex(
        R"(^\s*(?:function\s+\w+\s*\([^)]*\)\s*\{|const\s+\w+\s*=\s*(?:[^;]+;|\{)|let\s+\w+\s*=\s*(?:[^;]+;|\{)|var\s+\w+\s*=\s*(?:[^;]+;|\{)|import\s+(?:\{[^}]*\}\s+from\s+)?['"][^'"]+['"]))",
        QRegularExpression::MultilineOption);

    static const QRegularExpression iniRegex(
        R"(^\s*(?:(?:\[[\w\s\-\.]+\]\s*$)|(?:[\w\.\-]+\s*=\s*[^\r\n]*$)|(?:;[^\r\n]*$)))",
        QRegularExpression::MultilineOption);

    static const QRegularExpression yamlRegex(
        R"(^\s*(?:---\s*$|(?:[a-zA-Z0-9_-]+\s*:\s*(?:(?:[^#\r\n]*)?$|(?:\r?\n\s+[^\s#-][^\r\n]*)+))|-\s+[^\s#][^\r\n]*(?:\r?\n\s+[^\s#-][^\r\n]*)*$))",
        QRegularExpression::MultilineOption);

    static const QRegularExpression jsonRegex(R"(^\s*(\{[\s\S]*\}|\[[\s\S]*\])\s*$)",
                                              QRegularExpression::MultilineOption);

    static const QRegularExpression csvRegex(
        R"(^(?:[^=\r\n"]*|"(?:[^"]|"")*")(?:,(?:[^=\r\n"]*|"(?:[^"]|"")*"))+(?:\r?\n|$)(?:(?:[^=\r\n"]*|"(?:[^"]|"")*")(?:,(?:[^=\r\n"]*|"(?:[^"]|"")*"))+(?:\r?\n|$))*)",
        QRegularExpression::MultilineOption);

    // XML detection (specific, check early)
    if (xmlRegex.globalMatch(text).hasNext()) {
        return "xml";
    }

    // HTML detection (specific, check early)
    if (htmlRegex.globalMatch(text).hasNext()) {
        return "html";
    }

    // Nix detection (specific Nix syntax)
    if (nixRegex.globalMatch(text).hasNext()) {
        return "nix";
    }

    // SQL detection (SQL keywords)
    if (sqlRegex.globalMatch(text).hasNext()) {
        return "sql";
    }

    // JavaScript detection (JS-specific constructs)
    if (javascriptRegex.globalMatch(text).hasNext()) {
        return "js";
    }

    // INI detection (section headers or key-value pairs)
    if (iniRegex.globalMatch(text).hasNext()) {
        return "ini";
    }

    // YAML detection (key-value pairs or list items)
    if (yamlRegex.globalMatch(text).hasNext()) {
        return "yaml";
    }

    // JSON detection (object or array structure)
    if (jsonRegex.globalMatch(text).hasNext()) {
        return "json";
    }

    // CSV detection (comma-separated values with multiple lines)
    if (csvRegex.globalMatch(text).hasNext()) {
        return "csv";
    }

    // Default to plain text if no format is detected
    return "txt";
}

QString Utils::Misc::jsValueToJsonString(const QJSValue &value) {
    QVariant variant = value.toVariant();
    QJsonDocument doc = QJsonDocument::fromVariant(variant);
    return doc.toJson(QJsonDocument::Indented);
}

/**
 * Get the correct file open flags for reading note files
 * This ensures consistent newline handling across platforms, especially on Windows
 *
 * @param baseFlags - The base open mode flags (default: QIODevice::ReadOnly)
 * @return The complete open mode flags with Text flag added if useUNIXNewline is disabled
 */
QFile::OpenMode Utils::Misc::getNoteFileOpenFlags(QFile::OpenMode baseFlags) {
    const SettingsService settings;
    const bool useUNIXNewline = settings.value(QStringLiteral("useUNIXNewline")).toBool();

    QFile::OpenMode flags = baseFlags;
    if (!useUNIXNewline) {
        flags |= QIODevice::Text;
    }

    return flags;
}
