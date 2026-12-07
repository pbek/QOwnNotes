#include "screenshotscenario.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPrintPreviewDialog>
#include <QPrinter>
#include <QScrollBar>
#include <QSettings>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextDocument>
#include <QTimer>
#include <QTreeWidget>

#include "dialogs/passworddialog.h"
#include "dialogs/scripteditordialog.h"
#include "entities/notefolder.h"
#include "mainwindow.h"

namespace {
QDockWidget *showPanel(MainWindow *window, const QString &name) {
    auto *panel = window->findChild<QDockWidget *>(name);
    if (!panel) {
        return nullptr;
    }

    auto *list = window->findChild<QDockWidget *>(QStringLiteral("noteListDockWidget"));
    const bool subfolders = name == QLatin1String("noteSubFolderDockWidget");
    const bool withList = list && (name == QLatin1String("noteSearchDockWidget") ||
                                   name == QLatin1String("noteFolderDockWidget") || subfolders);
    for (auto *dock : window->findChildren<QDockWidget *>()) {
        if (dock != panel && (!withList || dock != list)) {
            dock->hide();
        }
    }
    // Keep the editor as context, but give the featured panel its own visible title.
    // The Note edit scene starts with the editor itself in a dock.
    panel->setTitleBarWidget(nullptr);
    const auto area = name == QLatin1String("noteTagDockWidget") ? Qt::BottomDockWidgetArea
                                                                 : window->dockWidgetArea(panel);
    window->addDockWidget(area, panel);
    panel->show();
    if (withList) {
        window->splitDockWidget(panel, list, Qt::Vertical);
        list->show();
        if (subfolders) {
            list->setTitleBarWidget(nullptr);
            window->resizeDocks({panel, list}, {1, 1}, Qt::Vertical);
        }
    }

    if (area != Qt::BottomDockWidgetArea && name != QLatin1String("noteEditDockWidget")) {
        int width = window->width() / 3;
        if (name == QLatin1String("noteGraphicsViewDockWidget") ||
            name == QLatin1String("notePreviewDockWidget") ||
            name == QLatin1String("logDockWidget")) {
            width = window->width() / 2;
        } else if (name == QLatin1String("documentOverviewDockWidget")) {
            width = qMax(100, panel->fontMetrics().horizontalAdvance(panel->windowTitle()) + 48);
        }
        window->resizeDocks({panel}, {width}, Qt::Horizontal);
    }
    return panel;
}

bool finishPanel(MainWindow *window, QDockWidget *panel) {
    if (!panel->isVisible() || !panel->widget() || !panel->widget()->isVisible()) {
        return false;
    }
    if (panel->objectName() == QLatin1String("documentOverviewDockWidget")) {
        auto *edit = window->findChild<QPlainTextEdit *>(QStringLiteral("noteTextEdit"));
        if (!edit) {
            return false;
        }
        auto *scroll = edit->verticalScrollBar();
        scroll->setValue(scroll->maximum() / 2);
    } else if (panel->objectName() == QLatin1String("noteGraphicsViewDockWidget")) {
        auto *graph = qobject_cast<QGraphicsView *>(panel->widget());
        // The demo graph is populated asynchronously: four notes and three links.
        if (!graph || !graph->scene() || graph->scene()->items().size() < 7) {
            return false;
        }
        // Frame all linked notes in the smaller documentation window.
        graph->fitInView(graph->scene()->itemsBoundingRect().adjusted(-20, -20, 20, 20),
                         Qt::KeepAspectRatio);
    } else if (panel->objectName() == QLatin1String("savedPropertyViewsDockWidget")) {
        auto *table = panel->findChild<QTableWidget *>();
        // Wait until the saved filter has matched the three draft notes.
        if (!table || table->rowCount() != 3 || table->columnCount() != 4) {
            return false;
        }
        // Keep every demo row visible even if the dock layout constrains its height.
        table->setMinimumHeight(table->horizontalHeader()->height() +
                                table->verticalHeader()->length() + 2 * table->frameWidth());
        window->resizeDocks({panel}, {window->height() / 3}, Qt::Vertical);
        table->setColumnWidth(0, table->viewport()->width() / 3);
        for (int column : {1, 2}) {
            table->setColumnWidth(column, table->viewport()->width() / 5);
        }
    } else if (panel->objectName() == QLatin1String("logDockWidget")) {
        window->log(LogWidget::InfoLogType, QStringLiteral("Demo workspace opened"));
        window->log(LogWidget::ScriptingLogType, QStringLiteral("Reading dashboard: ready"));
    }
    return true;
}
}    // namespace

void ScreenshotScenario::initialize(MainWindow *window) {
    const QString scene = qEnvironmentVariable("QOWNNOTES_SCREENSHOT_SCENE");
    const QString root = QDir(qEnvironmentVariable("QOWNNOTES_SCREENSHOT_ROOT")).canonicalPath();
    if (scene.isEmpty() || root.isEmpty()) {
        return;
    }
    // Never automate a personal profile, even if the environment was accidentally inherited.
    const QString prefix = root + QLatin1Char('/');
    if (!QFileInfo(QSettings().fileName()).canonicalFilePath().startsWith(prefix) ||
        !QDir(NoteFolder::currentLocalPath()).canonicalPath().startsWith(prefix) ||
        !QFile::exists(root + QStringLiteral("/screenshot-profile"))) {
        return;
    }

    auto ready = [root]() {
        QFile file(root + QStringLiteral("/scene-ready"));
        if (file.open(QIODevice::WriteOnly)) {
            file.write("ready\n");
        }
    };
    QTimer::singleShot(2000, window, [window, scene, root, ready]() {
        const QString panelName =
            scene.startsWith(QLatin1String("panel:")) ? scene.mid(6) : QString();
        if (scene == QStringLiteral("layout-preview") || !panelName.isEmpty()) {
            auto *timer = new QTimer(window);
            timer->setInterval(200);
            auto arrange = [window, root, timer, ready, panelName]() {
                if (!QFile::exists(root + QStringLiteral("/scene-resized")) ||
                    !window->getCurrentNote().exists()) {
                    return;
                }
                timer->stop();
                timer->deleteLater();
                QDockWidget *panel = nullptr;
                if (!panelName.isEmpty()) {
                    panel = showPanel(window, panelName);
                    if (!panel) {
                        return;
                    }
                }
                // Refill the editor/preview after the preset's dock geometry has settled.
                window->setCurrentNote(window->getCurrentNote());
                window->update();
                if (!panel) {
                    QTimer::singleShot(1000, window, ready);
                    return;
                }
                auto *finishTimer = new QTimer(panel);
                auto finish = [window, panel, finishTimer, ready]() {
                    if (finishPanel(window, panel)) {
                        finishTimer->stop();
                        finishTimer->deleteLater();
                        ready();
                    }
                };
                QObject::connect(finishTimer, &QTimer::timeout, panel, finish);
                finishTimer->start(500);
            };
            QObject::connect(timer, &QTimer::timeout, window, arrange);
            timer->start();
            return;
        }
        if (scene == QStringLiteral("document-overview")) {
            auto *edit = window->findChild<QPlainTextEdit *>(QStringLiteral("noteTextEdit"));
            if (!edit) {
                return;
            }
            // Show a viewport in the middle of the long note rather than at its beginning.
            QTimer::singleShot(500, window, [edit, ready]() {
                auto *scroll = edit->verticalScrollBar();
                scroll->setValue(scroll->maximum() / 2);
                QTimer::singleShot(500, edit, ready);
            });
            return;
        }
        if (scene == QStringLiteral("backlinks")) {
            auto *timer = new QTimer(window);
            timer->setInterval(200);
            QObject::connect(timer, &QTimer::timeout, window, [window, timer, ready]() {
                auto *tree = window->findChild<QTreeWidget *>(QStringLiteral("backlinkWidget"));
                auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("navigationTabWidget"));
                auto *tab = window->findChild<QWidget *>(QStringLiteral("backlinkTab"));
                if (!tree || !tabs || !tab || tree->topLevelItemCount() < 3 ||
                    tabs->indexOf(tab) < 0) {
                    return;
                }
                tabs->setCurrentWidget(tab);
                tree->expandAll();
                timer->stop();
                timer->deleteLater();
                ready();
            });
            timer->start();
            return;
        }
        if (scene == QStringLiteral("local-script")) {
            auto *dialog = new ScriptEditorDialog(window);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            auto *templates = dialog->findChild<QComboBox *>();
            if (!templates || templates->count() < 2) {
                dialog->deleteLater();
                return;
            }
            // Show the bundled note-properties example without creating or enabling a script.
            templates->setCurrentIndex(1);
            dialog->open();
            ready();
            return;
        }
        if (scene == QStringLiteral("export-print")) {
            // Use only the PDF paint engine. No system printers or native print dialog.
            auto *printer = new QPrinter(QPrinter::HighResolution);
            printer->setOutputFormat(QPrinter::PdfFormat);
            printer->setOutputFileName(root + QStringLiteral("/demo.pdf"));
            auto *preview = new QPrintPreviewDialog(printer, window);
            preview->setAttribute(Qt::WA_DeleteOnClose);
            preview->setWindowTitle(QStringLiteral("PDF export preview"));
            auto *document = new QTextDocument(preview);
            Note note = window->getCurrentNote();
            document->setHtml(note.toMarkdownHtml(NoteFolder::currentLocalPath(), 800, true));
            QObject::connect(preview, &QPrintPreviewDialog::paintRequested, document,
                             [document, ready](QPrinter *target) {
                                 document->print(target);
                                 ready();
                             });
            QObject::connect(preview, &QObject::destroyed, window, [printer]() { delete printer; });
            preview->show();
            return;
        }
        if (scene == QStringLiteral("encrypted") || scene == QStringLiteral("encrypted-unlocked")) {
            // Exercise the real encryption action and password dialog inside the demo profile.
            auto *passwordTimer = new QTimer(window);
            passwordTimer->setInterval(100);
            QObject::connect(passwordTimer, &QTimer::timeout, window, [window, passwordTimer]() {
                for (auto *dialog : window->findChildren<PasswordDialog *>()) {
                    if (!dialog->isVisible()) {
                        continue;
                    }
                    for (auto *edit : dialog->findChildren<QLineEdit *>()) {
                        edit->setText(QStringLiteral("screenshot-demo-password"));
                    }
                    dialog->accept();
                    passwordTimer->stop();
                    passwordTimer->deleteLater();
                    break;
                }
            });
            passwordTimer->start();
            auto *action = window->findChild<QAction *>(QStringLiteral("action_Encrypt_note"));
            if (!action) {
                return;
            }
            action->trigger();
            QTimer::singleShot(1000, window, [window, scene, ready]() {
                Note note = window->getCurrentNote();
                note.refetch();
                if (!note.hasEncryptedNoteText()) {
                    return;
                }
                if (scene == QStringLiteral("encrypted-unlocked")) {
                    auto *editAction =
                        window->findChild<QAction *>(QStringLiteral("actionEdit_encrypted_note"));
                    if (!editAction || !note.canDecryptNoteText()) {
                        return;
                    }
                    editAction->trigger();
                } else {
                    note.setCryptoPassword(QString());
                    note.store();
                    window->setCurrentNote(note);
                }
                QTimer::singleShot(500, window, ready);
            });
            return;
        }
        // Wait for real network responses rather than photographing loading overlays.
        if (scene == QStringLiteral("versioning")) {
            // The startup action can run before the initial note selection is restored.
            auto *action = window->findChild<QAction *>(QStringLiteral("actionShow_versions"));
            if (action) {
                action->trigger();
            }
        }
        auto *timer = new QTimer(window);
        timer->setInterval(200);
        QObject::connect(timer, &QTimer::timeout, window, [window, scene, timer, ready]() {
            const QString listName = scene == QStringLiteral("trash")
                                         ? QStringLiteral("trashListWidget")
                                         : QStringLiteral("versionListWidget");
            if (scene == QStringLiteral("trash") || scene == QStringLiteral("versioning")) {
                auto *list = window->findChild<QListWidget *>(listName);
                if (!list || !list->isVisible() || list->count() < 3) {
                    return;
                }
                list->setCurrentRow(0);
            } else if (scene == QStringLiteral("todo") ||
                       scene == QStringLiteral("nextcloud-deck")) {
                auto *tree = window->findChild<QTreeWidget *>(
                    scene == QStringLiteral("todo") ? QStringLiteral("todoItemTreeWidget")
                                                    : QStringLiteral("cardItemTreeWidget"));
                if (!tree || !tree->isVisible() || tree->topLevelItemCount() < 3) {
                    return;
                }
                tree->setCurrentItem(tree->topLevelItem(0));
            } else if (scene != QStringLiteral("portable")) {
                return;
            }
            timer->stop();
            timer->deleteLater();
            ready();
        });
        timer->start();
    });
}
