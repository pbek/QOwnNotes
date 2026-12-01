#include <services/cryptoservice.h>
#include <services/databaseservice.h>
#include <services/metricsservice.h>
#include <services/settingsservice.h>
#include <services/windowactivationservice.h>
#include <utils/cli.h>
#include <utils/gui.h>
#include <utils/misc.h>
#include <utils/schema.h>
#include <utils/startuptiming.h>

#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>
#include <QStyleFactory>
#include <QTranslator>
#include <QtCore/QTimer>
#include <QtGui/QStyleHints>
#include <QtGui>
#include <cstdio>
#include <iostream>

#ifdef QON_KDE_INTEGRATION
#include <KAboutData>
#include <KCrash>
#endif

#include "dialogs/welcomedialog.h"
#include "entities/note.h"
#include "entities/notefolder.h"
#include "helpers/nomenuiconstyle.h"
#include "libraries/singleapplication/singleapplication.h"
#include "mainwindow.h"
#include "release.h"
#include "version.h"

#ifdef Q_OS_WIN
#include <conio.h>
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

// define the base class for SingleApplication
#define QAPPLICATION_CLASS QApplication

/**
 * Function for loading a translation with debug output
 */
void loadTranslation(QTranslator &translator, const QString &fileName,
                     const QString &directory = QString()) {
    bool isLoaded = translator.load(fileName, directory);
    bool isInstalled = QCoreApplication::installTranslator(&translator);

    qDebug() << "Translation " << fileName << "in" << directory << "isLoaded:" << isLoaded
             << ", isInstalled:" << isInstalled;
}

/**
 * Function for loading the translations
 */
void loadTranslations(QTranslator *translator, const QString &locale) {
    //    loadTranslation(translator[0], "qt_" + QLocale::system().name(),
    //                       QLibraryInfo::location(QLibraryInfo::TranslationsPath));
    loadTranslation(translator[1], "qt_" + locale,
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
                    QLibraryInfo::path(QLibraryInfo::TranslationsPath));
#else
                    QLibraryInfo::location(QLibraryInfo::TranslationsPath));
#endif
    QString appPath = QCoreApplication::applicationDirPath();
    loadTranslation(translator[2], "qt_" + locale, appPath + "/translations");
    loadTranslation(translator[3], appPath + "/../src/languages/QOwnNotes_" + locale);
    loadTranslation(translator[4], appPath + "/../languages/QOwnNotes_" + locale);
    loadTranslation(translator[5], appPath + "/languages/QOwnNotes_" + locale);
    loadTranslation(translator[6], appPath + "/QOwnNotes_" + locale);
    loadTranslation(translator[7], "../src/languages/QOwnNotes_" + locale);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    loadTranslation(translator[8], "../share/qt6/translations/QOwnNotes_" + locale);
    loadTranslation(translator[9], appPath + "/../share/qt6/translations/QOwnNotes_" + locale);
#else
    loadTranslation(translator[8], "../share/qt5/translations/QOwnNotes_" + locale);
    loadTranslation(translator[9], appPath + "/../share/qt5/translations/QOwnNotes_" + locale);
#endif
    loadTranslation(translator[10], "QOwnNotes_" + locale);
    loadTranslation(translator[11], "../share/QOwnNotes/translations/QOwnNotes_" + locale);
    loadTranslation(translator[12],
                    appPath + "/../share/QOwnNotes/translations/QOwnNotes_" + locale);
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
void setupSystemDarkModeChangeCheck(QObject *context) {
    QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, context,
                     [context](Qt::ColorScheme colorScheme) {
                         if (colorScheme == Qt::ColorScheme::Unknown) {
                             return;
                         }

                         QTimer::singleShot(0, context,
                                            [] { Utils::Gui::doSystemDarkModeCheck(true); });
                     });
}
#endif

/**
 * Function for loading the release translations
 */
inline void loadReleaseTranslations(QTranslator *translatorsRelease, const QString &locale) {
    // The qt5/qt6 paths qre needed by the Fedora and openSUSE builds on OBS
    loadTranslation(translatorsRelease[0],
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
                    "/usr/share/qt6/translations/"
#else
                    "/usr/share/qt5/translations/"
#endif
                    "QOwnNotes_" +
                        locale);
    // Debian and Ubuntu don't work with qt5/qt6 paths with cmake and Qt6
    loadTranslation(translatorsRelease[1], "/usr/share/QOwnNotes/translations/QOwnNotes_" + locale);
}

static int printDecryptedNoteFile(const QString &fileName, QString password) {
    if (fileName.isEmpty()) {
        std::cerr << "Missing note file path for --decrypt-note." << std::endl;
        return 1;
    }

    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        std::cerr << "Could not open note file: " << fileName.toLocal8Bit().constData()
                  << std::endl;
        return 1;
    }

    Note note;
    note.setNoteText(QString::fromUtf8(file.readAll()));

    if (!note.hasEncryptedNoteText()) {
        std::cerr << "Note file is not encrypted: " << fileName.toLocal8Bit().constData()
                  << std::endl;
        return 1;
    }

    if (password.isEmpty()) {
        std::cerr << "Password: " << std::flush;
        std::string passwordInput;
#ifdef Q_OS_WIN
        // On Windows read character-by-character using _getch() so we can print
        // an asterisk for each key press without echoing the actual character
        while (true) {
            int ch = _getch();
            if (ch == '\r' || ch == '\n') {
                std::cerr << std::endl;
                break;
            } else if (ch == '\b') {
                // Handle backspace
                if (!passwordInput.empty()) {
                    passwordInput.pop_back();
                    std::cerr << "\b \b" << std::flush;
                }
            } else {
                passwordInput.push_back(static_cast<char>(ch));
                std::cerr << '*' << std::flush;
            }
        }
#else
        // On POSIX disable echo, read character-by-character to print asterisks
        termios oldt{};
        tcgetattr(STDIN_FILENO, &oldt);
        termios newt = oldt;
        newt.c_lflag &= ~(tcflag_t)(ECHO | ICANON);
        newt.c_cc[VMIN] = 1;
        newt.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &newt);

        while (true) {
            char ch = '\0';
            if (read(STDIN_FILENO, &ch, 1) != 1) break;
            if (ch == '\n' || ch == '\r') {
                std::cerr << std::endl;
                break;
            } else if (ch == 127 || ch == '\b') {
                // Handle backspace / delete
                if (!passwordInput.empty()) {
                    passwordInput.pop_back();
                    std::cerr << "\b \b" << std::flush;
                }
            } else {
                passwordInput.push_back(ch);
                std::cerr << '*' << std::flush;
            }
        }

        tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
#endif
        password = QString::fromLocal8Bit(passwordInput.c_str());
    }

    if (password.isEmpty()) {
        std::cerr << "No password provided." << std::endl;
        return 1;
    }

    note.setCryptoPassword(password);
    if (!note.canDecryptNoteText()) {
        std::cerr << "Note file could not be decrypted. The password may be wrong." << std::endl;
        return 1;
    }

    const QByteArray decryptedNoteText = note.fetchDecryptedNoteText().toUtf8();
    fwrite(decryptedNoteText.constData(), 1, static_cast<size_t>(decryptedNoteText.size()), stdout);
    fflush(stdout);

    return 0;
}

/**
 * Function for loading the translations on macOS
 */
inline void loadMacTranslations(QTranslator &translatorOSX, QTranslator &translatorOSX2,
                                QTranslator &translatorOSX3, QTranslator &translatorOSX4,
                                const QString &appPath, const QString &locale) {
    loadTranslation(translatorOSX, appPath + "/../Resources/QOwnNotes_" + locale);
    loadTranslation(translatorOSX2, "../Resources/QOwnNotes_" + locale);
    loadTranslation(translatorOSX3, appPath + "/../Resources/qtbase_" + locale);
    loadTranslation(translatorOSX4, "../Resources/qtbase_" + locale);
}

/**
 * Does the miscellaneous startup
 * If false is returned the app is supposed to quit
 */
int mainStartupMisc(const QStringList &arguments, bool &reportStartupTiming) {
    QCommandLineParser parser;
    QList<QCommandLineOption> allOptions;

    parser.setApplicationDescription("QOwnNotes " + QString(VERSION));

    // We don't use parser.addHelpOption(), because it added a --help-all option that didn't work
    const QCommandLineOption helpOption(
        QStringList() << "h" << "help",
        QCoreApplication::translate("main", "Displays help on commandline options."));
    parser.addOption(helpOption);

    const QCommandLineOption portableOption(
        QStringLiteral("portable"), QCoreApplication::translate("main",
                                                                "Runs the "
                                                                "application in portable mode."));
    parser.addOption(portableOption);
    const QCommandLineOption dumpSettingsOption(
        QStringLiteral("dump-settings"),
        QCoreApplication::translate("main",
                                    "Prints out "
                                    "a dump of the settings and other information about the "
                                    "application and environment in GitHub Markdown and exits "
                                    "the application."));
    parser.addOption(dumpSettingsOption);
    const QCommandLineOption versionOption(
        QStringLiteral("version"),
        QCoreApplication::translate("main", "Prints out the version number."));
    parser.addOption(versionOption);
    const QCommandLineOption allowMultipleInstancesOption(
        QStringLiteral("allow-multiple-instances"),
        QCoreApplication::translate("main",
                                    "Allows multiple instances of QOwnNotes to be started "
                                    "even if disallowed in the settings."));
    parser.addOption(allowMultipleInstancesOption);
    const QCommandLineOption startupTimingOption(
        QStringLiteral("startup-timing"),
        QCoreApplication::translate("main", "Prints startup phase timings to standard error."));
    parser.addOption(startupTimingOption);
    const QCommandLineOption clearSettingsOption(
        QStringLiteral("clear-settings"),
        QCoreApplication::translate("main",
                                    "Clears the "
                                    "settings and runs the application."));
    parser.addOption(clearSettingsOption);
    const QCommandLineOption sessionOption(
        QStringLiteral("session"),
        QCoreApplication::translate("main",
                                    "Runs the "
                                    "application in a different context for settings and "
                                    "internal files."),
        "name");
    parser.addOption(sessionOption);
    const QCommandLineOption actionOption(
        QStringLiteral("action"),
        QCoreApplication::translate("main",
                                    "Triggers a menu action after the application was started."),
        "name");
    parser.addOption(actionOption);

    const QCommandLineOption completionOption(
        QStringList() << "completion",
        QCoreApplication::translate("main",
                                    "Generate shell completion code. Supports `fish`, `bash`."),
        "shell");
    parser.addOption(completionOption);

    const QCommandLineOption decryptNoteOption(
        QStringLiteral("decrypt-note"),
        QCoreApplication::translate("main", "Prints the decrypted text of an encrypted note file."),
        "file");
    parser.addOption(decryptNoteOption);

    const QCommandLineOption decryptNotePasswordOption(
        QStringLiteral("decrypt-note-password"),
        QCoreApplication::translate("main", "Password for --decrypt-note."), "password");
    parser.addOption(decryptNotePasswordOption);

    allOptions << helpOption << portableOption << dumpSettingsOption << versionOption
               << allowMultipleInstancesOption << startupTimingOption << clearSettingsOption
               << sessionOption << actionOption << completionOption << decryptNoteOption
               << decryptNotePasswordOption;

    // just parse the arguments, we want no error handling
    parser.parse(arguments);
    reportStartupTiming = parser.isSet(startupTimingOption);

    // show the help page if the help parameter was provided
    if (parser.isSet(helpOption)) {
        parser.showHelp();
    }

    // Check for completion option and generate script
    if (parser.isSet(completionOption)) {
        QString shell = parser.value(completionOption);
        if (shell == "fish") {
            Utils::Cli::generateFishCompletionScript(allOptions, QStringLiteral("QOwnNotes"));
        } else if (shell == "bash") {
            Utils::Cli::generateBashCompletionScript(allOptions, QStringLiteral("QOwnNotes"));
            //        } else if (shell == "zsh") {
            //            Utils::Cli::generateZshCompletionScript(allOptions,
            //            QStringLiteral("QOwnNotes"));
        } else {
            std::cerr << "Unsupported shell type specified." << std::endl;
            return 1;
        }

        return 0;    // Exit after generating the completion script
    }

    if (parser.isSet(decryptNoteOption)) {
        return printDecryptedNoteFile(parser.value(decryptNoteOption),
                                      parser.value(decryptNotePasswordOption));
    }

    Utils::Gui::applyInterfaceStyle();
    Utils::Gui::doSystemDarkModeCheck();
    Utils::Gui::applyKdeColorScheme();

    qApp->setProperty("systemIconThemeName", QIcon::themeName());

    SettingsService settings;
    bool systemIconTheme = settings.value(QStringLiteral("systemIconTheme")).toBool();

    if (!systemIconTheme) {
        bool internalIconTheme = settings.value(QStringLiteral("internalIconTheme")).toBool();

#if (QT_VERSION >= QT_VERSION_CHECK(5, 12, 0))
        if (!internalIconTheme && QIcon::themeName().isEmpty()) {
            QIcon::setThemeName(QIcon::fallbackThemeName());
        }
#endif

        if (QIcon::themeName().isEmpty() || internalIconTheme) {
            QIcon::setThemeName(QStringLiteral("breeze-qownnotes"));
        }

        if (Utils::Misc::isDarkModeIconTheme()) {
            QIcon::setThemeName(QStringLiteral("breeze-dark-qownnotes"));
        }
    }

    MetricsService *metricsService = MetricsService::createInstance();
    metricsService->sendVisitIfEnabled(QStringLiteral("app/start"), QStringLiteral("App Start"));
    metricsService->sendEventIfEnabled(QStringLiteral("app/qt-version-build"),
                                       QStringLiteral("app"), QStringLiteral("qt version build"),
                                       QStringLiteral(QT_VERSION_STR));
    metricsService->sendEventIfEnabled(QStringLiteral("app/qt-version-runtime"),
                                       QStringLiteral("app"), QStringLiteral("qt version runtime"),
                                       qVersion());
    metricsService->sendEventIfEnabled(QStringLiteral("app/theme"), QStringLiteral("app"),
                                       QStringLiteral("theme"), QIcon::themeName());
    metricsService->sendEventIfEnabled(QStringLiteral("app/release"), QStringLiteral("app"),
                                       QStringLiteral("release"),
                                       qApp->property("release").toString());
    metricsService->sendEventIfEnabled(
        QStringLiteral("app/portable"), QStringLiteral("app"), QStringLiteral("portable"),
        Utils::Misc::isInPortableMode() ? QStringLiteral("yes") : QStringLiteral("no"));

    if (qApp->property("snap").toBool()) {
        metricsService->sendEventIfEnabled(QStringLiteral("app/styles"), QStringLiteral("app"),
                                           QStringLiteral("styles"),
                                           QStyleFactory::keys().join(QChar(' ')));
    }

    QString productType;

#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
    productType = QSysInfo::productType();
#else
    productType += " Qt " + QString(QT_VERSION_STR);
#endif

    metricsService->sendEventIfEnabled(QStringLiteral("app/product-type"), QStringLiteral("app"),
                                       QStringLiteral("product-type"), productType);

    QString platform = QStringLiteral("other");
#ifdef Q_OS_LINUX
    platform = QStringLiteral("linux");
#endif
#ifdef Q_OS_MAC
    platform = QStringLiteral("mac");
#endif
#ifdef Q_OS_WIN
    platform = QStringLiteral("windows");
#endif

    // disable the automatic update dialog per default for repositories and
    // self-builds if nothing is already set
    Utils::Misc::presetDisableAutomaticUpdateDialog();

    metricsService->sendEventIfEnabled(QStringLiteral("app/platform"), QStringLiteral("app"),
                                       QStringLiteral("platform"), platform);

    // sends locale information
    metricsService->sendLocaleEvent();

    // check legacy setting
    QString notesPath = settings.value(QStringLiteral("General/notesPath")).toString();

    // migration: remove old setting if we found one and store new one
    if (!notesPath.isEmpty()) {
        settings.setValue(QStringLiteral("notesPath"), notesPath);
        settings.remove(QStringLiteral("General/notesPath"));
    } else {
        // load the notes path
        notesPath = settings.value(QStringLiteral("notesPath")).toString();
    }

    if (!notesPath.isEmpty()) {
        // prepend the portable data path if we are in portable mode
        notesPath = Utils::Misc::prependPortableDataPathIfNeeded(notesPath);
    }

    DatabaseService::createConnection();

    // Announce migration only once, and only if there is a keychain to migrate to.
    // Failed writes leave legacy secrets in place, but must not repeat the notice.
    if (qobject_cast<QApplication *>(QCoreApplication::instance()) != nullptr &&
        CryptoService::shouldShowKeychainMigrationNotice() &&
        CryptoService::isKeychainAvailable()) {
        QMessageBox::information(
            nullptr, QObject::tr("Secure password storage"),
            QObject::tr(
                "QOwnNotes needs to move your stored passwords and API keys to your "
                "operating system's secure credential store.\n\nYour system may now ask you to "
                "unlock the keychain, possibly more than once. This is expected. QOwnNotes does "
                "not receive your keychain password."));
        CryptoService::acknowledgeKeychainMigrationNotice();
    }

    DatabaseService::setupTables();
    QDir dir(notesPath);
    bool existingNotesPathNotFound = !notesPath.isEmpty() && !dir.exists();

    // If this isn't the first run and the note folder doesn't exist anymore look for another one
    if (existingNotesPathNotFound) {
        notesPath = QString();

        // Loop through all note folders and select the first existing one
        auto noteFolders = NoteFolder::fetchAll();
        for (const auto &noteFolder : noteFolders) {
            dir = QDir(noteFolder.getLocalPath());
            if (dir.exists()) {
                notesPath = noteFolder.getLocalPath();
                noteFolder.setAsCurrent();
                existingNotesPathNotFound = false;
                break;
            }
        }
    }

    // If there still was no existing note folder found let the user select another one
    if (existingNotesPathNotFound) {
        if (QMessageBox::question(nullptr, QObject::tr("Note folder not found!"),
                                  QObject::tr("Your note folder <b>%1</b> was not found any more! "
                                              "Do you want to select a new one?")
                                      .arg(notesPath)) != QMessageBox::Yes) {
            return 1;
        }

        notesPath = QFileDialog::getExistingDirectory(
            nullptr, QObject::tr("Please select the folder where your notes will get stored to"),
            notesPath, QFileDialog::ShowDirsOnly);

        dir = QDir(notesPath);

        if (notesPath.isEmpty() || !dir.exists()) {
            return 1;
        }

        settings.setValue(QStringLiteral("notesPath"), notesPath);

        // prepend the portable data path if we are in portable mode
        notesPath = Utils::Misc::prependPortableDataPathIfNeeded(notesPath);
        dir = QDir(notesPath);
    }

    // if the notes path is empty or doesn't exist open the welcome dialog
    if (notesPath.isEmpty() || !dir.exists()) {
        WelcomeDialog welcomeDialog;
        // exit QOwnNotes if the welcome dialog was canceled
        if (welcomeDialog.exec() != QDialog::Accepted) {
            settings.clear();
            DatabaseService::removeDiskDatabase();

            return 0;
        }
    }

    // try to create note folders if they are missing
    NoteFolder::migrateToNoteFolders();

    if (parser.isSet(dumpSettingsOption)) {
        const auto dump = Utils::Misc::generateDebugInformation();

        // Copy dump to the clipboard (doesn't seem to work yet when the app is quit)
        QClipboard *clipboard = QApplication::clipboard();
        clipboard->setText(dump);
        QCoreApplication::processEvents();

        // Print the dump to stdout and copy it to the clipboard
        fprintf(stdout, "%s\n", dump.toLocal8Bit().constData());

        return 0;
    }

    return -1;
}

/**
 * Shows the command line help
 */
// void showHelp() {
//    qWarning() << "\nQOwnNotes " << VERSION << "\n";
//    qWarning() << QObject::tr("Application Options") << ":";
//    qWarning() << "  --portable          " <<
//                  QObject::tr("Runs the application in portable mode");
//    qWarning("  --clear-settings    " +
//                     QObject::tr("Clears the settings and runs "
//                                         "the application").toUtf8());
//    qWarning()  <<  QCoreApplication::translate("main", "Copy all source "
//            "files into <directory>.");
//}

/**
 * Temporary log output until LogWidget::logMessageOutput takes over
 */
void tempLogMessageOutput(QtMsgType type, const QMessageLogContext &context, const QString &msg) {
    // Suppress harmless portal registration warning on Qt 6.10+ in AppImage/non-Flatpak
    // environments where no matching .desktop file is installed system-wide
    if (type == QtWarningMsg &&
        msg.contains(QStringLiteral("Failed to register with host portal"))) {
        return;
    }

    const bool appSettingsInitialized = !QCoreApplication::organizationName().isEmpty() &&
                                        !QCoreApplication::applicationName().isEmpty();

    QByteArray localMsg = msg.toLocal8Bit();
    auto typeText = Utils::Misc::logMsgTypeText(type);
    auto message = QStringLiteral("%1 (%2:%3, %4)")
                       .arg(msg, context.file, QString::number(context.line), context.function);
    auto messageWithType = QStringLiteral("%1: %2\n").arg(typeText, message);

    switch (type) {
        case QtDebugMsg:
            if (appSettingsInitialized &&
                SettingsService().value(QStringLiteral("Debug/fileLogging")).toBool()) {
                fprintf(stderr, "Debug: %s\n", localMsg.constData());
            }
            if (appSettingsInitialized) {
                Utils::Misc::logToFileIfAllowed(type, msg);
            }
            break;
        case QtInfoMsg:
            fprintf(stderr, "%s", messageWithType.toLocal8Bit().constData());
            if (appSettingsInitialized) {
                Utils::Misc::logToFileIfAllowed(type, message);
            }
            break;
        case QtWarningMsg:
        case QtCriticalMsg:
        case QtFatalMsg:
            fprintf(stderr, "%s", messageWithType.toLocal8Bit().constData());
            if (appSettingsInitialized) {
                Utils::Misc::logToFileIfAllowed(type, message);
            }
    }
}

inline void setAppProperties(QCoreApplication &app, const QString &release,
                             const QStringList &arguments, bool singleApp, bool snap, bool portable,
                             const QString &action, const QString &session) {
    app.setProperty("release", release);
    app.setProperty("portable", portable);
    if (singleApp) app.setProperty("singleApplication", true);
    app.setProperty("snap", snap);
    app.setProperty("arguments", arguments);
    app.setProperty("startupAction", action);
    app.setProperty("session", session);

#ifdef QON_KDE_INTEGRATION
    // KAboutData also sets Qt metadata. Preserve settings, session names, the
    // detailed version string, and the desktop file selected for Flatpak/Snap.
    KAboutData aboutData(app.applicationName(), QStringLiteral("QOwnNotes"),
                         app.applicationVersion());
    aboutData.setShortDescription(
        QStringLiteral("Markdown note taking with Nextcloud/ownCloud integration"));
    aboutData.setLicense(KAboutLicense::GPL_V2);
    aboutData.setHomepage(QStringLiteral("https://www.qownnotes.org"));
    aboutData.setBugAddress(QByteArrayLiteral("https://github.com/pbek/QOwnNotes/issues"));
    aboutData.setOrganizationDomain(app.organizationDomain().toUtf8());
    aboutData.setDesktopFileName(QGuiApplication::desktopFileName());
    aboutData.setCopyrightStatement(QStringLiteral("Copyright 2014-%1 the QOwnNotes contributors")
                                        .arg(QDate::currentDate().year()));
    KAboutData::setApplicationData(aboutData);
#endif
}

#ifdef Q_OS_WIN
/**
 * Stores the active Windows font engine and turns off font antialiasing if needed
 */
static void setWindowsFontProperties(QCoreApplication &app, const QString &activeFontEngine,
                                     bool disableFontAntialiasing) {
    app.setProperty("windowsFontEngine", activeFontEngine);
    app.setProperty("windowsDisableFontAntialiasing", disableFontAntialiasing);

    // Qt still renders fonts that need a simulated style (like italic text in fonts
    // without a real italic face) with DirectWrite, even with the GDI font engine.
    // DirectWrite ignores the Windows font smoothing setting, so we request aliased
    // rendering for the application font, which is inherited by widgets and the preview.
    if (disableFontAntialiasing && qobject_cast<QGuiApplication *>(&app) != nullptr) {
        QFont font = QGuiApplication::font();
        Utils::Gui::applyFontAntialiasingStrategy(font);
        QGuiApplication::setFont(font);
    }
}
#endif

int main(int argc, char *argv[]) {
    QElapsedTimer startupTimer;
    startupTimer.start();

    // Qt removes the startup notification ID from the environment when the application
    // object is created, but another instance passes it to the primary instance
    WindowActivationService::captureStartupEnvironment();

    // register NoteHistoryItem, so we can store it to the settings
    // we need to do that before we are accessing QSettings or the
    // NoteHistoryItem instances in the settings will get destroyed
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    qRegisterMetaTypeStreamOperators<NoteHistoryItem>("NoteHistoryItem");
#endif
    qRegisterMetaType<NoteHistoryItem>("NoteHistoryItem");

    // temporary log output until LogWidget::logMessageOutput takes over
    qInstallMessageHandler(tempLogMessageOutput);

    // enabled by default on Qt6
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
    // Match the desktop file exported by Flatpak or Snap so Wayland can associate the taskbar icon.
    // Snapd exports the desktop file as "<snap instance name>_<app name>.desktop".
    const QString snapInstanceName = QString::fromLocal8Bit(qgetenv("SNAP_INSTANCE_NAME"));
    if (qgetenv("FLATPAK_ID") == "org.qownnotes.QOwnNotes") {
        QGuiApplication::setDesktopFileName(QStringLiteral("org.qownnotes.QOwnNotes"));
    } else if (!snapInstanceName.isEmpty()) {
        QGuiApplication::setDesktopFileName(snapInstanceName + QStringLiteral("_qownnotes"));
    } else {
        QGuiApplication::setDesktopFileName(QStringLiteral("PBE.QOwnNotes"));
    }

    QString release = RELEASE;
    bool portable = false;
    bool clearSettings = false;
    bool snap = false;
    bool allowOnlyOneAppInstance = true;
    bool cliMode = false;
    QStringList arguments;
    QString appNameAdd = QString();
    QString session = QString();
    QString action = QString();
    QStringList clearSettingsKeychainReferences;

#ifdef QT_DEBUG
    appNameAdd = QStringLiteral("Debug");
#endif

    for (int i = 0; i < argc; ++i) {
        QString arg(argv[i]);
        arguments << arg;

        if (arg == QStringLiteral("--snap")) {
            // override the release string for snaps
            release = QStringLiteral("Snapcraft");
            snap = true;
        } else if (arg == QStringLiteral("--portable")) {
            portable = true;
        } else if (arg == QStringLiteral("--clear-settings")) {
            clearSettings = true;
        } else if (arg == QStringLiteral("--allow-multiple-instances")) {
            allowOnlyOneAppInstance = false;
        } else if (arg == QStringLiteral("--help") || arg == QStringLiteral("--dump-settings") ||
                   arg == QStringLiteral("--completion") || arg == QStringLiteral("-h") ||
                   arg == QStringLiteral("--decrypt-note") ||
                   arg.startsWith(QStringLiteral("--decrypt-note="))) {
            allowOnlyOneAppInstance = false;
            cliMode = true;
        } else if (arg == QStringLiteral("--after-update")) {
            qWarning() << __func__ << " - 'arg': " << arg;
#if not defined(Q_OS_WIN)
            // check if there is a 2nd parameter with the script path
            if (argc > (i + 1)) {
                QString scriptPath(argv[i + 1]);

                // remove the updater script file
                QFile file(scriptPath);
                file.remove();
            }
#endif
        } else if (arg == QStringLiteral("--session")) {
            // check if there is a 2nd parameter with the session name
            if (argc > (i + 1)) {
                session = QString(argv[i + 1]).trimmed();
                appNameAdd += QStringLiteral("-") + session;
            }
        } else if (arg == QStringLiteral("--action")) {
            // check if there is a 2nd parameter with the action name
            if (argc > (i + 1)) {
                action = QString(argv[i + 1]).trimmed();
            }
        } else if (arg == QStringLiteral("--version")) {
            fprintf(stdout, "QOwnNotes %s\n", VERSION);
            exit(0);
        }
    }

    qDebug() << __func__ << " - 'arguments': " << arguments;

    // TODO(pbek): remove
    //    portable = true;

    // disable QML caching in portable mode because the QML cache path cannot be
    // configured see: https://github.com/pbek/QOwnNotes/issues/1284
    if (portable) {
        qputenv("QML_DISABLE_DISK_CACHE", "true");
    }

    // don't log SSL warnings in releases on macOS
#if defined(QT_NO_DEBUG) && defined(Q_OS_MAC)
    qputenv("QT_LOGGING_RULES", "qt.network.ssl.warning=false");
#endif

    // fixing some troubles in Windows 8.1
#ifdef Q_OS_WIN32
    QCoreApplication::addLibraryPath(QStringLiteral("./"));
#endif

    QCoreApplication::setOrganizationDomain(QStringLiteral("PBE"));
    QCoreApplication::setOrganizationName(QStringLiteral("PBE"));
    QCoreApplication::setApplicationName(QStringLiteral("QOwnNotes") + appNameAdd);

    QString appVersion = QStringLiteral(VERSION);

#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
    appVersion += QStringLiteral(" ") + QSysInfo::prettyProductName();

    if (!appVersion.contains(QSysInfo::currentCpuArchitecture())) {
        appVersion += QStringLiteral(" ") + QSysInfo::currentCpuArchitecture();
    }
#else
    appVersion += QStringLiteral(" Qt ") + QStringLiteral(QT_VERSION_STR);
#endif

    appVersion += QStringLiteral(" ") + QString(release);

#ifdef QT_DEBUG
    appVersion += QStringLiteral(" Debug");
#endif

    QCoreApplication::setApplicationVersion(appVersion);

    // set the settings format to ini format and the settings path inside the
    // path of the application in portable mode
    // Note: QApplication is not yet constructed here, so portableDataPath() needs
    // argv[0] as a fallback for non-AppImage portables (see issue #3542)
    if (portable) {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                           Utils::Misc::portableDataPath(arguments.value(0)));
        QSettings settings;
        qDebug() << "settings fileName: " << settings.fileName();
    }

    // clear the settings if a --clear-settings parameter was provided
    if (clearSettings) {
        QSettings settings;
        clearSettingsKeychainReferences = CryptoService::keychainReferencesFromSettings(settings);
        settings.clear();

        qWarning("Your settings are now cleared!");
    }

    SettingsService::loadOverrideSettings();

    auto clearDiskSettings = [&clearSettingsKeychainReferences, clearSettings, portable]() {
        if (!clearSettings || portable) {
            return;
        }

        clearSettingsKeychainReferences.append(CryptoService::keychainReferencesFromDiskDatabase());
        clearSettingsKeychainReferences.removeDuplicates();
        DatabaseService::removeDiskDatabase();
    };

    SettingsService settings;
    int qtArgc = argc;
    char **qtArgv = argv;

#ifdef Q_OS_WIN
    // Qt must select the font engine before constructing QApplication.
    BOOL fontSmoothingEnabled = TRUE;
    const bool fontSmoothingKnown =
        SystemParametersInfoW(SPI_GETFONTSMOOTHING, 0, &fontSmoothingEnabled, 0) != 0;
    const QString fontEngineSetting =
        settings.value(QStringLiteral("interfaceFontEngine"), QStringLiteral("auto")).toString();
    const bool useGdiFontEngine = fontEngineSetting == QStringLiteral("gdi") ||
                                  (fontEngineSetting == QStringLiteral("auto") &&
                                   fontSmoothingKnown && !fontSmoothingEnabled);
    bool platformOverridden = qEnvironmentVariableIsSet("QT_QPA_PLATFORM");
    for (int i = 1; i < argc; ++i) {
        const QByteArray arg(argv[i]);
        if (arg == "-platform" || arg.startsWith("-platform=")) {
            platformOverridden = true;
            break;
        }
    }

    QString activeFontEngine = platformOverridden ? QStringLiteral("Qt platform override")
                                                  : QStringLiteral("DirectWrite (default)");
    QVector<char *> platformArgv;
    QByteArray platformOption("-platform");
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QByteArray platformValue("windows:fontengine=gdi");
#else
    QByteArray platformValue("windows:nodirectwrite");
#endif
    if (useGdiFontEngine && !platformOverridden) {
        platformArgv.reserve(argc + 3);
        for (int i = 0; i < argc; ++i) {
            platformArgv.append(argv[i]);
        }
        platformArgv.append(platformOption.data());
        platformArgv.append(platformValue.data());
        platformArgv.append(nullptr);
        qtArgc += 2;
        qtArgv = platformArgv.data();
        activeFontEngine = QStringLiteral("GDI");
    }

    // Also turn off antialiasing for fonts Qt still renders with DirectWrite
    const bool disableFontAntialiasing =
        useGdiFontEngine && !platformOverridden && fontSmoothingKnown && !fontSmoothingEnabled;
#endif

    // Override the interface scale factor if the setting is enabled
    if (settings.value(QStringLiteral("overrideInterfaceScalingFactor")).toBool()) {
        qputenv("QT_SCALE_FACTOR",
                QString::number(
                    settings.value(QStringLiteral("interfaceScalingFactor"), 100).toDouble() / 100,
                    'f', 1)
                    .toUtf8());
    }

    QString locale = settings.value(QStringLiteral("interfaceLanguage")).toString();

    if (locale.isEmpty()) {
        locale = QLocale::system().name().section('_', 0, 0);
    }
    qDebug() << __func__ << " - 'locale': " << locale;

    // setup default schema settings
    Utils::Schema::schemaSettings = new Utils::Schema::Settings();

#ifndef QT_DEBUG
    QTranslator translatorsRelease[2];
#endif
    QTranslator translators[13];
#ifdef Q_OS_MAC
    QTranslator translatorOSX;
    QTranslator translatorOSX2;
    QTranslator translatorOSX3;
    QTranslator translatorOSX4;
    // we don't need this on macOS
    allowOnlyOneAppInstance = false;
#else
    // if allowOnlyOneAppInstance still has the default true let's ask the
    // settings
    if (allowOnlyOneAppInstance) {
        allowOnlyOneAppInstance =
            settings.value(QStringLiteral("allowOnlyOneAppInstance"), true).toBool();
    }
#endif

    if (allowOnlyOneAppInstance && !SingleApplication::isSupported()) {
        allowOnlyOneAppInstance = false;
        settings.setValue(QStringLiteral("allowOnlyOneAppInstance"), false);

        qWarning() << QCoreApplication::translate(
            "main",
            "Single application mode is not supported on your "
            "system!");
    }

    int appResult = 0;
    bool restartRequested = false;
    QString restartExecutablePath;
    QStringList restartArguments;
    QString restartWorkingDirectory;
    bool reportStartupTiming = false;
    StartupTiming startupTiming;

    const auto showMainWindow = [&](MainWindow &window, qint64 earlyStartup) {
        window.show();
        if (reportStartupTiming) {
            const qint64 windowShown = startupTimer.elapsed();
            const qint64 uiSetup = StartupTiming::toMilliseconds(startupTiming.uiSetup);
            const qint64 settings = StartupTiming::toMilliseconds(startupTiming.settings);
            const qint64 scripts = StartupTiming::toMilliseconds(startupTiming.scripts);
            const qint64 noteIndex = StartupTiming::toMilliseconds(startupTiming.noteIndex);
            const qint64 indexScan = StartupTiming::toMilliseconds(startupTiming.indexScan);
            const qint64 indexFileRead = StartupTiming::toMilliseconds(startupTiming.indexFileRead);
            const qint64 indexDatabase = StartupTiming::toMilliseconds(startupTiming.indexDatabase);
            const qint64 indexOther = noteIndex - indexScan - indexFileRead - indexDatabase;
            const qint64 noteList = StartupTiming::toMilliseconds(startupTiming.noteList);
            const qint64 other =
                windowShown - earlyStartup - uiSetup - settings - scripts - noteIndex - noteList;
            // Bypass the application log handler and print only fixed labels and durations.
            fprintf(stderr,
                    "QOwnNotes startup timing (ms): early-startup=%lld ui-setup=%lld "
                    "settings=%lld scripts=%lld note-index=%lld index-scan=%lld "
                    "index-file-read=%lld index-db=%lld index-other=%lld "
                    "note-list=%lld other=%lld window-shown=%lld\n",
                    earlyStartup, uiSetup, settings, scripts, noteIndex, indexScan, indexFileRead,
                    indexDatabase, indexOther, noteList, other, windowShown);
            fflush(stderr);
        }
    };

    const auto captureRestartRequest = [&](const QCoreApplication &app) {
        restartRequested = app.property("restartRequested").toBool();
        restartExecutablePath = app.property("restartExecutablePath").toString();
        restartArguments = app.property("restartArguments").toStringList();
        restartWorkingDirectory = app.property("restartWorkingDirectory").toString();
    };

    // if only one app instance is allowed use SingleApplication
    if (allowOnlyOneAppInstance) {
        SingleApplication app(
            qtArgc, qtArgv, true,
            SingleApplication::Mode::User | SingleApplication::Mode::SecondaryNotification);
        setAppProperties(app, release, arguments, true, snap, portable, action, session);
#ifdef Q_OS_WIN
        setWindowsFontProperties(app, activeFontEngine, disableFontAntialiasing);
#endif
        clearDiskSettings();

        if (!clearSettingsKeychainReferences.isEmpty()) {
            CryptoService::instance()->deleteSecrets(clearSettingsKeychainReferences);
        }

        // quit app if it was already started
        if (app.isSecondary()) {
            qWarning() << QCoreApplication::translate(
                "main",
                "Another instance of QOwnNotes was already started! "
                "You can turn off the single instance mode in the settings"
                " or use the parameter --allow-multiple-instances.");

            // Let the primary instance activate its window with the activation information
            // of this launch and trigger the action if one was set
            app.sendMessage(WindowActivationService::secondaryInstanceMessage(action));

            app.exit(0);

            return 0;
        }

#ifdef QON_KDE_INTEGRATION
        // The primary GUI instance is known now; cover startup dialogs as well as the window.
        KCrash::initialize();
#endif
#ifndef QT_DEBUG
        loadReleaseTranslations(translatorsRelease, locale);
#endif

        loadTranslations(translators, locale);

#ifdef Q_OS_MAC
        loadMacTranslations(translatorOSX, translatorOSX2, translatorOSX3, translatorOSX4,
                            QCoreApplication::applicationDirPath(), locale);
#endif
        const int result = mainStartupMisc(arguments, reportStartupTiming);
        if (result != -1) {
            return result;
        }

        const qint64 earlyStartup = reportStartupTiming ? startupTimer.elapsed() : 0;
        MainWindow w(nullptr, reportStartupTiming ? &startupTiming : nullptr);
        showMainWindow(w, earlyStartup);

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        setupSystemDarkModeChangeCheck(&app);
#endif

        // Older versions of a second instance only send a message if an action was set, so
        // the window is activated without activation information if no message follows
        QTimer activationFallbackTimer;
        activationFallbackTimer.setSingleShot(true);
        activationFallbackTimer.setInterval(500);
        QObject::connect(&activationFallbackTimer, &QTimer::timeout, &w,
                         [&w] { WindowActivationService::activateWindow(&w); });

        // receive messages from the secondary app
        QObject::connect(
            &app, &SingleApplication::receivedMessage, [&](quint32 instanceId, QByteArray message) {
                Q_UNUSED(instanceId)
                activationFallbackTimer.stop();

                const WindowActivationService::Request request =
                    WindowActivationService::parseSecondaryInstanceMessage(message);
                qDebug() << __func__ << " - 'startupAction': " << request.startupAction;

                // Raise the main window with the activation information of the launch
                WindowActivationService::activateWindow(&w, request.xdgActivationToken,
                                                        request.startupId);

                // trigger the startup menu action
                if (!request.startupAction.isEmpty()) {
                    app.setProperty("startupAction", request.startupAction);
                    w.triggerStartupMenuAction();
                }
            });

        // raise the main window if app was started a 2nd time in single
        // application mode
        QObject::connect(&app, &SingleApplication::instanceStarted, [&] {
            qWarning() << QCoreApplication::translate(
                "main",
                "A second instance of QOwnNotes was attempted to be "
                "started!");

            activationFallbackTimer.start();
        });

        appResult = app.exec();
        captureRestartRequest(app);
    } else {
        // Use QCoreApplication for CLI-only modes (no graphical environment needed),
        // otherwise use QApplication for the full GUI
        QScopedPointer<QCoreApplication> app(cliMode ? new QCoreApplication(qtArgc, qtArgv)
                                                     : new QApplication(qtArgc, qtArgv));
        setAppProperties(*app, release, arguments, false, snap, portable, action, session);
#ifdef QON_KDE_INTEGRATION
        if (!cliMode) {
            KCrash::initialize();
        }
#endif
#ifdef Q_OS_WIN
        setWindowsFontProperties(*app, activeFontEngine, disableFontAntialiasing);
#endif
        clearDiskSettings();

        if (!clearSettingsKeychainReferences.isEmpty()) {
            CryptoService::instance()->deleteSecrets(clearSettingsKeychainReferences);
        }

#ifndef QT_DEBUG
        loadReleaseTranslations(translatorsRelease, locale);
#endif

        loadTranslations(translators, locale);

#ifdef Q_OS_MAC
        loadMacTranslations(translatorOSX, translatorOSX2, translatorOSX3, translatorOSX4,
                            QCoreApplication::applicationDirPath(), locale);
#endif

        const int result = mainStartupMisc(arguments, reportStartupTiming);
        if (result != -1) {
            return result;
        }

        const qint64 earlyStartup = reportStartupTiming ? startupTimer.elapsed() : 0;
        MainWindow w(nullptr, reportStartupTiming ? &startupTiming : nullptr);
        showMainWindow(w, earlyStartup);

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        setupSystemDarkModeChangeCheck(app.get());
#endif

        appResult = app->exec();
        captureRestartRequest(*app);
    }

    // Both application branches have left scope here. In particular, the
    // SingleApplication destructor has released its inter-process lock.
    if (restartRequested) {
        Utils::Misc::startDetachedProcess(restartExecutablePath, restartArguments,
                                          restartWorkingDirectory);
    }

    return appResult;
}
