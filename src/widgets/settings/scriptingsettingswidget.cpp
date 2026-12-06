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

#include "scriptingsettingswidget.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMenu>
#include <QPointer>
#include <QSignalBlocker>
#include <QUrl>

#include "dialogs/filedialog.h"
#include "dialogs/scripteditordialog.h"
#include "dialogs/scriptrepositorydialog.h"
#include "entities/script.h"
#include "services/scriptingservice.h"
#include "ui_scriptingsettingswidget.h"
#include "utils/gui.h"
#include "utils/misc.h"
#include "widgets/scriptsettingwidget.h"

ScriptingSettingsWidget::ScriptingSettingsWidget(QWidget *parent)
    : QWidget(parent), ui(new Ui::ScriptingSettingsWidget) {
    ui->setupUi(this);
    connect(ui->configureScriptShortcutsButton, &QPushButton::clicked, this,
            &ScriptingSettingsWidget::configureScriptShortcutsRequested);
    connect(ui->editSourceButton, &QPushButton::clicked, this,
            &ScriptingSettingsWidget::editLocalScript);
    connect(ui->emptyNewScriptButton, &QPushButton::clicked, this,
            &ScriptingSettingsWidget::createLocalScript);

    auto *addScriptMenu = new QMenu(this);
    auto *createAction =
        addScriptMenu->addAction(ui->emptyNewScriptButton->icon(), tr("New script…"));
    connect(createAction, &QAction::triggered, this, &ScriptingSettingsWidget::createLocalScript);

    auto *addAction = addScriptMenu->addAction(
        QIcon::fromTheme(QStringLiteral("document-open"),
                         QIcon(":/icons/breeze-qownnotes/16x16/document-open.svg")),
        tr("Add existing local script…"));
    connect(addAction, &QAction::triggered, this, &ScriptingSettingsWidget::addLocalScript);

    auto *folderAction = addScriptMenu->addAction(tr("Open local scripts folder"));
    connect(folderAction, &QAction::triggered, this, [this]() {
        const QString path = ScriptEditorDialog::localScriptsPath();
        if (path.isEmpty() || !QDir().mkpath(path) ||
            !QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
            QMessageBox::warning(this, tr("Local scripts"),
                                 tr("Could not open the scripts folder."));
        }
    });
    addScriptMenu->addSeparator();

    QAction *searchScriptAction = addScriptMenu->addAction(tr("Search script repository"));
    searchScriptAction->setIcon(QIcon::fromTheme(
        QStringLiteral("edit-find"), QIcon(":icons/breeze-qownnotes/16x16/edit-find.svg")));
    searchScriptAction->setToolTip(tr("Find a script in the script repository"));
    connect(searchScriptAction, &QAction::triggered, this,
            [this]() { searchScriptInRepository(); });

    QAction *updateScriptAction = addScriptMenu->addAction(tr("Check for script updates"));
    updateScriptAction->setIcon(QIcon::fromTheme(
        QStringLiteral("svn-update"), QIcon(":icons/breeze-qownnotes/16x16/svn-update.svg")));
    connect(updateScriptAction, SIGNAL(triggered()), this, SLOT(checkForScriptUpdates()));

    ui->scriptAddButton->setMenu(addScriptMenu);
}

ScriptingSettingsWidget::~ScriptingSettingsWidget() { delete ui; }

void ScriptingSettingsWidget::setScriptShortcutsAvailable(bool available) {
    auto *button = ui->configureScriptShortcutsButton;
    const QString description = available ? tr("Configure script shortcuts…")
                                          : tr("No loaded scripts have registered custom actions.");
    button->setEnabled(available);
    button->setToolTip(description);
    button->setAccessibleDescription(description);
}

void ScriptingSettingsWidget::initialize() {
    ui->scriptSearchLineEdit->clear();
    reloadScriptList();
}

/**
 * Stores enabled states and applies saved script settings
 */
void ScriptingSettingsWidget::storeSettings() {
    const bool enabledStateChanged = storeScriptListEnabledState();
    auto *scriptingService =
        enabledStateChanged ? ScriptingService::instance() : ScriptingService::instanceOrNull();
    // Avoid an expensive engine reload when neither the enabled states nor the settings changed.
    if (scriptingService != nullptr &&
        (enabledStateChanged || scriptingService->hasPendingScriptSettingsChanges())) {
        scriptingService->reloadEngine();
    }
}

/**
 * Reloads the script list
 */
void ScriptingSettingsWidget::reloadScriptList(int selectedId) const {
    QList<Script> scripts = Script::fetchAll();
    ui->scriptListWidget->clear();

    const QString searchText = ui->scriptSearchLineEdit->text();
    QListWidgetItem *selectedItem = nullptr;
    for (const Script &script : scripts) {
        if (!scriptMatchesSearchFilter(script, searchText)) {
            continue;
        }
        auto *item = new QListWidgetItem(script.getName());
        item->setData(Qt::UserRole, script.getId());
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(script.getEnabled() ? Qt::Checked : Qt::Unchecked);
        ui->scriptListWidget->addItem(item);
        if (script.getId() == selectedId) {
            selectedItem = item;
        }
    }

    const bool hasVisibleScripts = ui->scriptListWidget->count() > 0;
    if (hasVisibleScripts) {
        ui->scriptListWidget->setCurrentItem(selectedItem == nullptr ? ui->scriptListWidget->item(0)
                                                                     : selectedItem);
    }
    ui->scriptEditOuterFrame->setVisible(hasVisibleScripts);
    ui->scriptEmptyState->setVisible(!hasVisibleScripts);
    ui->emptyScriptTitle->setText(scripts.isEmpty() ? tr("No scripts yet")
                                                    : tr("No matching scripts"));
    ui->emptyScriptDescription->setText(
        scripts.isEmpty() ? tr("Create a script from an example, add a local file, or explore the "
                               "script repository from the Add script menu.")
                          : tr("Try a different search or clear the filter to see all scripts."));
    ui->emptyNewScriptButton->setVisible(scripts.isEmpty());
    ui->scriptRemoveButton->setEnabled(hasVisibleScripts);
}

bool ScriptingSettingsWidget::scriptMatchesSearchFilter(const Script &script,
                                                        const QString &searchText) {
    const QString trimmedSearchText = searchText.trimmed();

    if (trimmedSearchText.isEmpty()) {
        return true;
    }

    const QString searchTextLower = trimmedSearchText.toLower();

    if (script.getName().toLower().contains(searchTextLower)) {
        return true;
    }

    if (!script.isScriptFromRepository()) {
        return false;
    }

    const ScriptInfoJson infoJson = script.getScriptInfoJson();

    const QString plainDescription = Utils::Misc::unescapeHtml(infoJson.description);
    if (plainDescription.toLower().contains(searchTextLower)) {
        return true;
    }

    if (infoJson.richAuthorText.toLower().contains(searchTextLower)) {
        return true;
    }

    if (infoJson.version.toLower().contains(searchTextLower)) {
        return true;
    }

    if (infoJson.identifier.toLower().contains(searchTextLower)) {
        return true;
    }

    return infoJson.name.toLower().contains(searchTextLower);
}

/**
 * Resets the script metadata fields in the UI
 */
void ScriptingSettingsWidget::clearScriptInfoJsonUi() const {
    ui->scriptVersionLabel->clear();
    ui->scriptDescriptionLabel->clear();
    ui->scriptAuthorsLabel->clear();
    ui->scriptRepositoryLinkLabel->clear();
    ui->textLabel2->setVisible(false);
    ui->scriptRepositoryLinkLabel->setVisible(false);
}

/**
 * Populates the script metadata fields in the UI
 */
void ScriptingSettingsWidget::applyScriptInfoJsonToUi(const ScriptInfoJson &infoJson,
                                                      bool showRepositoryLink) const {
    ui->scriptVersionLabel->setText(infoJson.version);
    ui->scriptDescriptionLabel->setText(infoJson.description);
    ui->scriptAuthorsLabel->setText(infoJson.richAuthorText);

    const bool hasRepositoryLink = showRepositoryLink && !infoJson.identifier.isEmpty();
    ui->textLabel2->setVisible(hasRepositoryLink);
    ui->scriptRepositoryLinkLabel->setVisible(hasRepositoryLink);

    if (hasRepositoryLink) {
        ui->scriptRepositoryLinkLabel->setText(
            "<a href=\"https://github.com/qownnotes/scripts/tree/"
            "main/" +
            infoJson.identifier + "\">" + tr("Open repository") + "</a>");
    } else {
        ui->scriptRepositoryLinkLabel->clear();
    }
}

/**
 * Returns script metadata for a local script if info.json matches the file name
 */
bool ScriptingSettingsWidget::getLocalScriptInfoJson(const QString &scriptPath,
                                                     ScriptInfoJson &infoJson) {
    infoJson = ScriptInfoJson();

    if (scriptPath.isEmpty()) {
        return false;
    }

    const QFileInfo scriptFileInfo(scriptPath);
    if (!scriptFileInfo.exists()) {
        return false;
    }

    QFile infoFile(scriptFileInfo.dir().filePath(QStringLiteral("info.json")));
    if (!infoFile.exists() || !infoFile.open(QIODevice::ReadOnly)) {
        return false;
    }

    const QJsonDocument jsonDocument = QJsonDocument::fromJson(infoFile.readAll());
    if (!jsonDocument.isObject()) {
        return false;
    }

    const ScriptInfoJson localInfoJson(jsonDocument.object());
    if (QFileInfo(localInfoJson.script).fileName() != scriptFileInfo.fileName()) {
        return false;
    }

    infoJson = localInfoJson;
    return true;
}

void ScriptingSettingsWidget::on_scriptSearchLineEdit_textChanged(const QString &arg1) {
    Q_UNUSED(arg1)
    reloadScriptList();
}

/**
 * Adds a new local script
 */
void ScriptingSettingsWidget::addLocalScript() {
    const QString path = chooseLocalScriptPath();
    if (!path.isEmpty()) {
        registerLocalScript(path, true);
    }
}

void ScriptingSettingsWidget::createLocalScript() {
    ScriptingService::instance();    // Register QML types before checking template source.
    ScriptEditorDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        registerLocalScript(dialog.savedPath(), false);
    }
}

void ScriptingSettingsWidget::registerLocalScript(const QString &path, bool enabled) {
    Script script;
    script.setName(QFileInfo(path).completeBaseName());
    script.setScriptPath(path);
    script.setEnabled(enabled);
    const auto scripts = Script::fetchAll();
    if (!scripts.isEmpty()) {
        script.setPriority(scripts.constLast().getPriority() + 1);
    }
    if (!script.store()) {
        QMessageBox::warning(this, tr("Local scripts"),
                             tr("Could not add %1 to your scripts. The file was not removed.")
                                 .arg(QDir::toNativeSeparators(path)));
        return;
    }

    if (enabled) {
        ScriptingService::instance()->reloadEngine();
    }
    const QSignalBlocker blocker(ui->scriptSearchLineEdit);
    ui->scriptSearchLineEdit->clear();
    reloadScriptList(script.getId());
    if (!enabled) {
        ui->scriptValidationLabel->setStyleSheet({});
        ui->scriptValidationLabel->setText(
            tr("Script created. Check its box in the list when you are ready to enable it."));
    }
}

void ScriptingSettingsWidget::editLocalScript() {
    if (!_selectedScript.isFetched() || _selectedScript.isScriptFromRepository()) {
        return;
    }
    const QString path = _selectedScript.getScriptPath();
    if (path.isEmpty()) {
        return;
    }
    const bool enabled = _selectedScript.getEnabled();
    ScriptEditorDialog dialog(this, path, enabled);
    if (dialog.load() && dialog.exec() == QDialog::Accepted) {
        if (enabled) {
            ScriptingService::instance()->reloadEngine();
        }
        reloadCurrentScriptPage();
        ui->scriptValidationLabel->setText(enabled ? tr("Script saved and reloaded.")
                                                   : tr("Script saved. It remains disabled."));
    }
}

/**
 * Removes the current script
 */
void ScriptingSettingsWidget::on_scriptRemoveButton_clicked() {
    if (ui->scriptListWidget->count() < 1) {
        return;
    }

    if (Utils::Gui::question(this, tr("Remove script"),
                             tr("Remove the current script <strong>%1</strong>?")
                                 .arg(_selectedScript.getName().toHtmlEscaped()),
                             QStringLiteral("remove-script")) == QMessageBox::Yes) {
        // Remove the script from the database
        _selectedScript.remove();

        // Reload the scripting engine
        ScriptingService::instance()->reloadEngine();
        reloadScriptList();
    }
}

/**
 * Allows the user to choose the script path
 */
QString ScriptingSettingsWidget::chooseLocalScriptPath(const QString &path) {
    QString dirPath = ScriptEditorDialog::localScriptsPath();

    // Get the path of the script if a script was set
    if (!path.isEmpty()) {
        dirPath = QFileInfo(path).dir().path();
    }

    // In portable mode the data path will be opened if path was empty
    if (path.isEmpty() && !QFileInfo(dirPath).isDir() && Utils::Misc::isInPortableMode()) {
        dirPath = Utils::Misc::portableDataPath();
    }

    FileDialog dialog(QStringLiteral("ScriptPath"));

    if (!dirPath.isEmpty() && QFileInfo(dirPath).isDir()) {
        dialog.setDirectory(dirPath);
    }

    if (!path.isEmpty()) {
        dialog.selectFile(path);
    }

    dialog.setFileMode(QFileDialog::ExistingFile);
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setNameFilter(tr("QML files") + " (*.qml)");
    dialog.setWindowTitle(tr("Please select your QML file"));
    return dialog.exec() == QDialog::Accepted && QFileInfo(dialog.selectedFile()).isFile()
               ? dialog.selectedFile()
               : QString();
}

void ScriptingSettingsWidget::on_scriptPathButton_clicked() {
    if (!_selectedScript.isFetched() || _selectedScript.isScriptFromRepository()) {
        return;
    }
    const QString path = chooseLocalScriptPath(_selectedScript.getScriptPath());
    if (path.isEmpty()) {
        return;
    }
    _selectedScript.setScriptPath(path);
    if (_selectedScript.getName().isEmpty() || _selectedScript.getName() == tr("New script")) {
        const QString name = QFileInfo(path).completeBaseName();
        _selectedScript.setName(name);
        const QSignalBlocker blocker(ui->scriptListWidget);
        ui->scriptListWidget->currentItem()->setText(name);
    }
    _selectedScript.store();
    ScriptingService::instance()->reloadEngine();
    reloadCurrentScriptPage();
}

/**
 * Loads the current script in the UI when the current item changed
 */
void ScriptingSettingsWidget::on_scriptListWidget_currentItemChanged(QListWidgetItem *current,
                                                                     QListWidgetItem *previous) {
    Q_UNUSED(current)
    Q_UNUSED(previous)

    reloadCurrentScriptPage();
}

/**
 * Loads the current script in the UI
 */
void ScriptingSettingsWidget::reloadCurrentScriptPage() {
    QListWidgetItem *item = ui->scriptListWidget->currentItem();

    clearScriptInfoJsonUi();
    ui->scriptRepositoryItemFrame->setVisible(false);

    if (item == nullptr) {
        return;
    }

    ui->scriptValidationLabel->clear();
    ui->scriptValidationLabel->setStyleSheet({});

    int scriptId = item->data(Qt::UserRole).toInt();
    _selectedScript = Script::fetch(scriptId);
    if (_selectedScript.isFetched()) {
        ui->scriptNameLabel->setText("<b>" + _selectedScript.getName().toHtmlEscaped() + "</b>");
        ui->scriptPathLineEdit->setText(_selectedScript.getScriptPath());
        ui->scriptEditFrame->setEnabled(true);

        bool isScriptFromRepository = _selectedScript.isScriptFromRepository();
        ScriptInfoJson localInfoJson;
        const bool hasLocalInfoJson =
            !isScriptFromRepository &&
            getLocalScriptInfoJson(_selectedScript.getScriptPath(), localInfoJson);

        ui->scriptNameLineEdit->setReadOnly(isScriptFromRepository);
        ui->scriptPathButton->setDisabled(isScriptFromRepository);
        const bool hasSourceFile = QFileInfo(_selectedScript.getScriptPath()).isFile();
        ui->editSourceButton->setEnabled(hasSourceFile);
        ui->scriptRepositoryItemFrame->setVisible(isScriptFromRepository || hasLocalInfoJson);
        ui->localScriptItemFrame->setHidden(isScriptFromRepository);
        ui->repositoryScriptItemFrame->setHidden(!isScriptFromRepository);
        ui->scriptNameLineEdit->setHidden(isScriptFromRepository);
        ui->scriptNameLineEditLabel->setHidden(isScriptFromRepository);

        // Add additional information if script was from the script repository
        if (isScriptFromRepository) {
            ScriptInfoJson infoJson = _selectedScript.getScriptInfoJson();
            applyScriptInfoJsonToUi(infoJson, true);
        } else {
            ui->scriptNameLineEdit->setText(_selectedScript.getName());
            if (!hasSourceFile) {
                ui->scriptValidationLabel->setText(
                    tr("Select an existing QML file to edit this script."));
            }

            if (hasLocalInfoJson) {
                applyScriptInfoJsonToUi(localInfoJson, false);
            }
        }

        // Get the registered script settings variables
        QList<QVariant> variables =
            ScriptingService::instance()->getSettingsVariables(_selectedScript.getId());

        bool hasScriptSettings = variables.count() > 0;
        ui->scriptSettingsFrame->setVisible(hasScriptSettings);

        if (hasScriptSettings) {
            // Remove the current ScriptSettingWidget widgets in the scriptSettingsFrame
            QList<ScriptSettingWidget *> widgets =
                ui->scriptSettingsFrame->findChildren<ScriptSettingWidget *>();
            Q_FOREACH (ScriptSettingWidget *widget, widgets) {
                delete widget;
            }

            foreach (QVariant variable, variables) {
                QMap<QString, QVariant> varMap = variable.toMap();

                // Populate the variable UI
                ScriptSettingWidget *scriptSettingWidget =
                    new ScriptSettingWidget(this, _selectedScript, varMap);

                ui->scriptSettingsFrame->layout()->addWidget(scriptSettingWidget);
            }
        }

    } else {
        ui->scriptEditFrame->setEnabled(false);
        ui->scriptRepositoryItemFrame->setVisible(false);
        ui->scriptNameLineEdit->clear();
        ui->scriptPathLineEdit->clear();
    }
}

/**
 * Validates the current script
 */
void ScriptingSettingsWidget::validateCurrentScript() {
    ui->scriptValidationLabel->clear();

    if (_selectedScript.isFetched()) {
        QString path = _selectedScript.getScriptPath();

        // Check the script validity if the path is not empty
        if (!path.isEmpty()) {
            QString errorMessage;
            bool result = ScriptingService::validateScript(_selectedScript, errorMessage);
            QString validationText = result
                                         ? tr("No syntax errors found. The script was not run.")
                                         : tr("QML check failed:\n%1").arg(errorMessage.trimmed());
            ui->scriptValidationLabel->setText(validationText);
            ui->scriptValidationLabel->setStyleSheet(
                QStringLiteral("color: %1;").arg(result ? "green" : "red"));
        }
    }
}

/**
 * Stores a script name after it was edited
 */
void ScriptingSettingsWidget::on_scriptNameLineEdit_editingFinished() {
    auto *item = ui->scriptListWidget->currentItem();
    if (item == nullptr || !_selectedScript.isFetched() ||
        _selectedScript.isScriptFromRepository()) {
        return;
    }
    QString text = ui->scriptNameLineEdit->text();
    if (text == _selectedScript.getName()) {
        return;
    }
    _selectedScript.setName(text);
    _selectedScript.store();

    const QSignalBlocker blocker(ui->scriptListWidget);
    item->setText(text);
    ui->scriptNameLabel->setText("<b>" + text.toHtmlEscaped() + "</b>");
}

/**
 * Stores the enabled states of the scripts and returns whether any changed
 */
bool ScriptingSettingsWidget::storeScriptListEnabledState() {
    bool changed = false;

    for (int i = 0; i < ui->scriptListWidget->count(); i++) {
        QListWidgetItem *item = ui->scriptListWidget->item(i);
        bool enabled = item->checkState() == Qt::Checked;
        int scriptId = item->data(Qt::UserRole).toInt();

        Script script = Script::fetch(scriptId);
        if (script.isFetched() && script.getEnabled() != enabled) {
            script.setEnabled(enabled);
            if (script.store()) {
                changed = true;
            }
        }
    }

    return changed;
}

void ScriptingSettingsWidget::on_scriptValidationButton_clicked() { validateCurrentScript(); }

/**
 * Reloads the scripting engine
 */
void ScriptingSettingsWidget::on_scriptReloadEngineButton_clicked() {
    // Store the enabled states and reload the scripting engine
    storeScriptListEnabledState();
    ScriptingService::instance()->reloadEngine();

    // Trigger the item change so that the page is reloaded for script variables
    reloadCurrentScriptPage();
}

void ScriptingSettingsWidget::on_scriptReloadEngineButton2_clicked() {
    on_scriptReloadEngineButton_clicked();
}

/**
 * Saves the enabled state of all items and reload the current script page to
 * make the script settings available when a script was enabled or disabled
 */
void ScriptingSettingsWidget::on_scriptListWidget_itemChanged(QListWidgetItem *item) {
    Q_UNUSED(item)

    storeSettings();
    reloadCurrentScriptPage();
}

/**
 * Opens the script repository dialog to search for scripts
 */
void ScriptingSettingsWidget::searchScriptInRepository(bool checkForUpdates) {
    QPointer<ScriptRepositoryDialog> dialog = new ScriptRepositoryDialog(this, checkForUpdates);
    dialog->exec();

    if (!dialog) {
        return;
    }

    Script lastInstalledScript = dialog->getLastInstalledScript();
    delete dialog;

    // Reload the script list
    reloadScriptList();

    // Select the last installed script
    if (lastInstalledScript.isFetched()) {
        auto item = Utils::Gui::getListWidgetItemWithUserData(ui->scriptListWidget,
                                                              lastInstalledScript.getId());
        ui->scriptListWidget->setCurrentItem(item);
    }

    // Reload the scripting engine
    ScriptingService::instance()->reloadEngine();

    // Reload page so the script settings will be viewed
    reloadCurrentScriptPage();
}

/**
 * Opens a dialog to check for script updates
 */
void ScriptingSettingsWidget::checkForScriptUpdates() {
    ScriptRepositoryDialog::checkForScriptUpdates(this);
}
