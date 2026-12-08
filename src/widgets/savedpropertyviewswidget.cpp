#include "savedpropertyviewswidget.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QIcon>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTableWidget>
#include <QUuid>
#include <algorithm>

#include "entities/note.h"
#include "entities/notefolder.h"
#include "services/databaseservice.h"
#include "utils/misc.h"
#include "widgets/notepropertieswidget.h"

namespace {
using View = Utils::SavedPropertyView;
using Record = SavedPropertyViewStore::Record;
using FrontMatter = Utils::NoteFrontMatter;
constexpr int PropertyTypeRole = Qt::UserRole + 1;

bool readDefinition(const Record &record, View &view) {
    return View::fromJson(QJsonDocument::fromJson(record.definition).object(), view);
}

template <typename Operation>
bool withFolderDatabase(const QString &folder, Operation operation) {
    if (folder.isEmpty() || folder != NoteFolder::currentLocalPath()) return false;
    auto db = DatabaseService::getNoteFolderDatabase();
    const bool success = operation(db);
    QSqlQuery query(db);
    DatabaseService::closeDatabaseConnection(db, query);
    return success;
}

class SavedPropertyViewDialog : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(SavedPropertyViewDialog)

   public:
    SavedPropertyViewDialog(QWidget *parent, const QString &name, const View &definition,
                            QStringList keys)
        : QDialog(parent), _keys(std::move(keys)) {
        setWindowTitle(name.isEmpty() ? tr("New property view") : tr("Edit property view"));
        resize(620, 480);
        auto *layout = new QVBoxLayout(this);
        auto *form = new QFormLayout;
        layout->addLayout(form);
        _name = new QLineEdit(name, this);
        form->addRow(tr("Name:"), _name);
        _columns = new QListWidget(this);
        _columns->setDragDropMode(QAbstractItemView::InternalMove);
        _columns->setAccessibleName(tr("Property columns"));
        for (const auto &key : definition.columns) {
            addColumn(key, true);
            _keys.removeAll(key);
        }
        for (const auto &key : _keys) addColumn(key, false);
        _keys.append(definition.columns);
        _keys.sort(Qt::CaseInsensitive);
        form->addRow(tr("Columns (drag to reorder):"), _columns);

        _sort = new QComboBox(this);
        _sort->addItem(tr("Note name"), QStringLiteral(""));
        for (const auto &key : _keys) _sort->addItem(key, key);
        _sort->setCurrentIndex(qMax(0, _sort->findData(definition.sortKey)));
        _descending = new QCheckBox(tr("Descending"), this);
        _descending->setChecked(definition.descending);
        auto *sortLayout = new QHBoxLayout;
        sortLayout->addWidget(_sort);
        sortLayout->addWidget(_descending);
        form->addRow(tr("Sort by:"), sortLayout);

        layout->addWidget(new QLabel(tr("Filters (all must match):"), this));
        auto *scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        auto *container = new QWidget(scroll);
        _filterLayout = new QVBoxLayout(container);
        _filterLayout->setAlignment(Qt::AlignTop);
        scroll->setWidget(container);
        layout->addWidget(scroll);
        for (const auto &filter : definition.filters) addFilter(filter);
        auto *add = new QPushButton(
            QIcon::fromTheme(QStringLiteral("list-add"),
                             QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/list-add.svg"))),
            tr("Add filter"), this);
        add->setEnabled(!_keys.isEmpty());
        connect(add, &QPushButton::clicked, this, [this] {
            addFilter({_keys.value(0), View::Operator::Exists, View::Type::Text, QString()});
        });
        layout->addWidget(add);
        auto *buttons =
            new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
        connect(buttons, &QDialogButtonBox::accepted, this, &SavedPropertyViewDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &SavedPropertyViewDialog::reject);
        layout->addWidget(buttons);
    }

    QString name() const { return _name->text().trimmed(); }
    View view;

   private:
    struct FilterWidgets {
        QWidget *row;
        QComboBox *key;
        QComboBox *op;
        QComboBox *type;
        QLineEdit *value;
    };

    QLineEdit *_name;
    QListWidget *_columns;
    QComboBox *_sort;
    QCheckBox *_descending;
    QVBoxLayout *_filterLayout;
    QStringList _keys;
    QVector<FilterWidgets> _filters;

    void addColumn(const QString &key, bool checked) {
        auto *item = new QListWidgetItem(key, _columns);
        item->setFlags((item->flags() | Qt::ItemIsUserCheckable) & ~Qt::ItemIsDropEnabled);
        item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
    }

    void addFilter(const View::Filter &filter) {
        auto *row = new QWidget;
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 0, 0, 0);
        auto *key = new QComboBox(row);
        key->setAccessibleName(tr("Property"));
        key->addItems(_keys);
        key->setCurrentText(filter.key);
        auto *op = new QComboBox(row);
        op->setAccessibleName(tr("Operator"));
        op->addItems({tr("Exists"), tr("Equals"), tr("Contains"), tr("Less than / before"),
                      tr("Greater than / after")});
        auto *type = new QComboBox(row);
        type->setAccessibleName(tr("Value type"));
        type->addItems({tr("Text"), tr("Number"), tr("Boolean"), tr("Date")});
        type->setCurrentIndex(qBound(0, int(filter.type), int(View::Type::Date)));
        auto *value = new QLineEdit(filter.value, row);
        value->setAccessibleName(tr("Filter value"));
        auto *remove = new QPushButton(
            QIcon::fromTheme(
                QStringLiteral("list-remove"),
                QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/list-remove.svg"))),
            tr("Remove"), row);
        for (auto *widget :
             {static_cast<QWidget *>(key), static_cast<QWidget *>(op), static_cast<QWidget *>(type),
              static_cast<QWidget *>(value), static_cast<QWidget *>(remove)})
            layout->addWidget(widget);
        _filterLayout->addWidget(row);
        _filters.append({row, key, op, type, value});
        const auto updateInputs = [type, value](int index) {
            const auto operation = View::Operator(index);
            type->setEnabled(operation == View::Operator::Equals ||
                             operation == View::Operator::Less ||
                             operation == View::Operator::Greater);
            value->setEnabled(operation != View::Operator::Exists);
            value->setPlaceholderText(type->isEnabled() &&
                                              type->currentIndex() == int(View::Type::Date)
                                          ? QStringLiteral("YYYY-MM-DD")
                                          : QString());
        };
        connect(op, QOverload<int>::of(&QComboBox::currentIndexChanged), row, updateInputs);
        connect(type, QOverload<int>::of(&QComboBox::currentIndexChanged), row,
                [op, updateInputs] { updateInputs(op->currentIndex()); });
        op->setCurrentIndex(int(filter.op));
        updateInputs(op->currentIndex());
        connect(remove, &QPushButton::clicked, row, [this, row] {
            for (int i = 0; i < _filters.size(); ++i) {
                if (_filters.at(i).row == row) {
                    _filters.removeAt(i);
                    break;
                }
            }
            _filterLayout->removeWidget(row);
            row->hide();
            row->deleteLater();
        });
    }

    void accept() override {
        if (name().isEmpty()) {
            QMessageBox::information(this, windowTitle(), tr("Enter a name for the view."));
            return;
        }
        View result;
        for (int i = 0; i < _columns->count(); ++i) {
            const auto *item = _columns->item(i);
            if (item->checkState() == Qt::Checked) result.columns.append(item->text());
        }
        result.sortKey = _sort->currentData().toString();
        result.descending = _descending->isChecked();
        for (const auto &filter : _filters) {
            View::Filter condition{filter.key->currentText(),
                                   View::Operator(filter.op->currentIndex()),
                                   View::Type(filter.type->currentIndex()), filter.value->text()};
            if (condition.op == View::Operator::Contains) condition.type = View::Type::Text;
            if (condition.type != View::Type::Text) condition.value = condition.value.trimmed();
            if (!condition.isValid()) {
                QMessageBox::information(
                    this, windowTitle(),
                    tr("Check the filter for “%1”. Use numbers or ISO dates (YYYY-MM-DD) for "
                       "comparisons, and true or false for booleans.")
                        .arg(condition.key));
                return;
            }
            result.filters.append(condition);
        }
        view = std::move(result);
        QDialog::accept();
    }
};
}    // namespace

SavedPropertyViewsWidget::SavedPropertyViewsWidget(EditorBlocker editorBlocker, QWidget *parent)
    : QWidget(parent), _editorBlocker(std::move(editorBlocker)) {
    auto *layout = new QVBoxLayout(this);
    _picker = new QComboBox(this);
    _picker->setAccessibleName(tr("Saved view"));
    _picker->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    layout->addWidget(_picker);
    auto *tools = new QHBoxLayout;
    layout->addLayout(tools);
    _add = new QPushButton(
        QIcon::fromTheme(QStringLiteral("document-new"),
                         QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/document-new.svg"))),
        tr("New"), this);
    _edit = new QPushButton(
        QIcon::fromTheme(QStringLiteral("document-edit"),
                         QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/document-edit.svg"))),
        tr("Edit"), this);
    _remove = new QPushButton(
        QIcon::fromTheme(QStringLiteral("edit-delete"),
                         QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/edit-delete.svg"))),
        tr("Delete"), this);
    _add->setToolTip(tr("Create a saved property view"));
    _edit->setToolTip(tr("Edit the selected view"));
    _remove->setToolTip(tr("Delete the selected view"));
    tools->addWidget(_add);
    tools->addWidget(_edit);
    tools->addWidget(_remove);
    tools->addStretch();
    _table = new QTableWidget(this);
    _table->setAccessibleName(tr("Matching notes"));
    _table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    _table->setSelectionBehavior(QAbstractItemView::SelectItems);
    _table->setSelectionMode(QAbstractItemView::SingleSelection);
    _table->setAlternatingRowColors(true);
    _table->verticalHeader()->hide();
    auto *header = _table->horizontalHeader();
    header->setDefaultSectionSize(
        header->fontMetrics().horizontalAdvance(QStringLiteral("0000-00-00")) + 16);
    header->setStretchLastSection(true);
    layout->addWidget(_table, 1);
    _status = new QLabel(this);
    _status->setWordWrap(true);
    auto *footer = new QHBoxLayout;
    footer->addWidget(_status, 1);
    _editPropertyButton = new QPushButton(tr("Edit property"), this);
    footer->addWidget(_editPropertyButton);
    layout->addLayout(footer);
    _propertyFeedback = new QLabel(this);
    _propertyFeedback->setTextFormat(Qt::PlainText);
    _propertyFeedback->setWordWrap(true);
    _propertyFeedback->hide();
    layout->addWidget(_propertyFeedback);
    _feedbackTimer.setSingleShot(true);
    _feedbackTimer.setInterval(7000);
    connect(&_feedbackTimer, &QTimer::timeout, _propertyFeedback, &QWidget::hide);

    _editProperty = new QAction(tr("Edit property"), _table);
    _editProperty->setShortcut(QKeySequence(Qt::Key_F2));
    _editProperty->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    _table->addAction(_editProperty);
    _editProperty->setEnabled(false);
    _editPropertyButton->setEnabled(false);
    _editPropertyButton->setToolTip(tr("Edit the selected property value (F2)"));
    connect(_editProperty, &QAction::triggered, this, &SavedPropertyViewsWidget::editProperty);
    connect(_editPropertyButton, &QPushButton::clicked, _editProperty, &QAction::trigger);
    connect(_table, &QTableWidget::currentItemChanged, this, [this](const QTableWidgetItem *item) {
        const bool hasProperty = item && item->data(PropertyTypeRole).isValid();
        _editProperty->setEnabled(hasProperty);
        _editPropertyButton->setEnabled(hasProperty);
    });

    _refreshTimer.setSingleShot(true);
    _refreshTimer.setInterval(100);
    connect(&_refreshTimer, &QTimer::timeout, this, &SavedPropertyViewsWidget::refresh);
    connect(_picker, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &SavedPropertyViewsWidget::render);
    connect(_add, &QPushButton::clicked, this, [this] { edit(true); });
    connect(_edit, &QPushButton::clicked, this, [this] { edit(false); });
    connect(_remove, &QPushButton::clicked, this, &SavedPropertyViewsWidget::remove);
    connect(_table, &QTableWidget::cellDoubleClicked, this,
            &SavedPropertyViewsWidget::activateNote);
    _table->installEventFilter(this);
    _table->viewport()->installEventFilter(this);
    for (const auto key : {Qt::Key_Return, Qt::Key_Enter}) {
        auto *shortcut = new QShortcut(QKeySequence(key), _table);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, this,
                [this] { activateNote(_table->currentRow()); });
    }
}

bool SavedPropertyViewsWidget::eventFilter(QObject *watched, QEvent *event) {
    if ((watched == _table || watched == _table->viewport()) &&
        event->type() == QEvent::ContextMenu) {
        const auto *context = static_cast<QContextMenuEvent *>(event);
        const bool keyboard = context->reason() == QContextMenuEvent::Keyboard;
        auto *item = keyboard
                         ? _table->currentItem()
                         : _table->itemAt(_table->viewport()->mapFromGlobal(context->globalPos()));
        if (!item) return true;
        _table->setCurrentItem(item);
        QMenu menu(this);
        menu.addAction(_editProperty);
        menu.addAction(tr("Open note"), this, [this] { activateNote(_table->currentRow()); });
        menu.exec(keyboard ? _table->viewport()->mapToGlobal(_table->visualItemRect(item).center())
                           : context->globalPos());
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void SavedPropertyViewsWidget::activateNote(int row) {
    const auto *item = _table->item(row, 0);
    if (item && _folder == NoteFolder::currentLocalPath()) {
        emit noteActivated(item->data(Qt::UserRole).toString());
    }
}

void SavedPropertyViewsWidget::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    scheduleRefresh();
}

void SavedPropertyViewsWidget::scheduleRefresh() {
    if (isVisible() && !_refreshTimer.isActive()) _refreshTimer.start();
}

void SavedPropertyViewsWidget::refresh() {
    if (!isVisible()) return;
    _refreshTimer.stop();

    const QString folder = NoteFolder::currentLocalPath();
    const QString previous = _folder == folder ? _picker->currentData().toString() : QString();
    if (_folder != folder) {
        _table->setCurrentItem(nullptr);
        _propertyFeedback->hide();
    }
    _folder = folder;
    _rows.clear();
    _views.clear();
    _loadFailed = !withFolderDatabase(folder, [this](const QSqlDatabase &db) {
        return SavedPropertyViewStore::load(db, _views);
    });
    _views.erase(std::remove_if(_views.begin(), _views.end(),
                                [](const Record &record) { return record.deleted; }),
                 _views.end());

    if (!_loadFailed && !_views.isEmpty()) {
        const auto notes = Note::fetchAll();
        for (const auto &note : notes) {
            if (note.hasEncryptedNoteText()) continue;
            const Utils::NoteFrontMatter frontMatter(note.getNoteText());
            Row row{note.getName(),
                    note.relativeNoteFilePath(QStringLiteral("/")),
                    {},
                    frontMatter.status() != Utils::NoteFrontMatter::Status::Unsupported};
            for (const auto &property : frontMatter.properties()) {
                row.properties.insert(property.key, property);
            }
            _rows.append(std::move(row));
        }
    }
    {
        const QSignalBlocker blocker(_picker);
        _picker->clear();
        for (const auto &view : _views) _picker->addItem(view.name, view.id);
        const int index = _picker->findData(previous);
        if (index >= 0) _picker->setCurrentIndex(index);
    }
    render();
}

void SavedPropertyViewsWidget::render() {
    const int index = _picker->currentIndex();
    View view;
    const bool valid = index >= 0 && readDefinition(_views.at(index), view);
    _picker->setVisible(_picker->count() > 0);
    _add->setEnabled(!_folder.isEmpty() && !_loadFailed);
    _edit->setEnabled(valid);
    _remove->setEnabled(valid);
    const auto *selected = _table->item(_table->currentRow(), 0);
    const QString selectedPath = selected ? selected->data(Qt::UserRole).toString() : QString();
    const auto *column = _table->horizontalHeaderItem(_table->currentColumn());
    const QString selectedKey = _table->currentColumn() > 0 && column ? column->text() : QString();
    _table->setRowCount(0);
    _table->setColumnCount(valid ? view.columns.size() + 1 : 0);
    _table->setVisible(valid);
    _editPropertyButton->setVisible(valid && !view.columns.isEmpty());
    _status->setAlignment(valid ? Qt::AlignLeading | Qt::AlignVCenter : Qt::AlignCenter);
    _status->setSizePolicy(QSizePolicy::Preferred,
                           valid ? QSizePolicy::Preferred : QSizePolicy::Expanding);
    if (!valid) {
        _status->setText(_loadFailed ? tr("Could not load saved views for this note folder.")
                         : index < 0 ? tr("Create a view to organize notes by their properties.")
                                     : tr("This saved view uses an unsupported definition."));
        return;
    }

    _table->setHorizontalHeaderLabels(QStringList{tr("Note")} + view.columns);
    QVector<const Row *> matches;
    for (const auto &row : _rows) {
        if (view.matches(row.properties, row.available)) matches.append(&row);
    }
    std::sort(matches.begin(), matches.end(), [&view](const Row *left, const Row *right) {
        int order = 0;
        if (view.sortKey.isEmpty()) {
            order = QString::localeAwareCompare(left->name, right->name);
        } else {
            const auto a = left->properties.constFind(view.sortKey);
            const auto b = right->properties.constFind(view.sortKey);
            const bool missingA = a == left->properties.cend();
            const bool missingB = b == right->properties.cend();
            // Missing and unavailable values always sort last.
            if (missingA != missingB) return !missingA;
            if (!missingA) order = View::compare(*a, *b);
        }
        if (order != 0) return view.descending ? order > 0 : order < 0;
        return left->path < right->path;
    });

    _table->setRowCount(matches.size());
    int rowIndex = 0;
    for (const auto *row : matches) {
        auto *note = new QTableWidgetItem(row->name);
        note->setData(Qt::UserRole, row->path);
        note->setToolTip(row->available ? row->path
                                        : tr("%1 — Unsupported front matter").arg(row->path));
        _table->setItem(rowIndex, 0, note);
        for (int i = 0; i < view.columns.size(); ++i) {
            const auto property = row->properties.constFind(view.columns.at(i));
            const QString text = property != row->properties.cend()
                                     ? property->value
                                     : (row->available ? QString() : tr("Unavailable"));
            auto *item = new QTableWidgetItem(text);
            if (property != row->properties.cend()) {
                item->setData(PropertyTypeRole, int(property->type));
            }
            if (!text.isEmpty()) {
                item->setToolTip(QStringLiteral("<p>%1</p>").arg(text.toHtmlEscaped()));
            }
            _table->setItem(rowIndex, i + 1, item);
        }
        if (selectedPath == row->path) {
            _table->setCurrentCell(rowIndex, view.columns.indexOf(selectedKey) + 1);
        }
        ++rowIndex;
    }
    _status->setText(tr("%n matching note(s)", "", rowIndex));
}

void SavedPropertyViewsWidget::showPropertyFeedback(const QString &message) {
    _propertyFeedback->setText(message);
    _propertyFeedback->show();
    _feedbackTimer.start();
}

void SavedPropertyViewsWidget::editProperty() {
    const auto *cell = _table->currentItem();
    const auto *row = _table->item(_table->currentRow(), 0);
    if (!cell || !row || !cell->data(PropertyTypeRole).isValid()) return;

    const QString folder = _folder;
    if (folder != NoteFolder::currentLocalPath()) return;
    const QString viewId = _picker->currentData().toString();
    const QString path = row->data(Qt::UserRole).toString();
    const QString key = _table->horizontalHeaderItem(cell->column())->text();
    const QString shownValue = cell->text();
    const auto shownType = FrontMatter::Type(cell->data(PropertyTypeRole).toInt());
    const int previousRow = cell->row();

    _table->setFocus(Qt::OtherFocusReason);
    _propertyFeedback->hide();
    const auto checkNote = [this](const Note &note) -> QString {
        if (!note.isFetched() || !Utils::Misc::isSafeRelativePath(note.relativeNoteFilePath()) ||
            !NoteFolder::isCurrentNotePathAllowed(note.fullNoteFilePath()) || !note.fileExists() ||
            note.hasEncryptedNoteText()) {
            return tr("This note is no longer available for property editing.");
        }
        if (!Utils::Misc::isNoteEditingAllowed() || !note.fileWriteable()) {
            return tr("This note is read-only.");
        }
        if (note.getHasDirtyData()) {
            return tr("This note has unsaved changes. Save it before editing its property here.");
        }
        return _editorBlocker ? _editorBlocker(note) : QString();
    };

    Note note = Note::fetchByRelativeFilePath(path);
    if (const QString error = checkNote(note); !error.isEmpty()) {
        showPropertyFeedback(error);
        return;
    }
    const QString source = note.readPropertyEditSource();
    const FrontMatter frontMatter(source);
    const auto &properties = frontMatter.properties();
    const auto property = std::find_if(properties.cbegin(), properties.cend(),
                                       [&key](const auto &item) { return item.key == key; });
    if (property == properties.cend() || property->type != shownType ||
        property->value != shownValue) {
        showPropertyFeedback(tr("The property changed on disk or can no longer be edited here."));
        return;
    }
    const QString target = QFileInfo(note.fullNoteFilePath()).canonicalFilePath();
    const int noteId = note.getId();
    const auto updated =
        NotePropertiesWidget::promptForProperty(this, frontMatter, *property, false, path);
    _table->setFocus(Qt::OtherFocusReason);
    if (!updated) return;

    if (folder != NoteFolder::currentLocalPath()) {
        showPropertyFeedback(tr("The note folder changed. No property was saved."));
        return;
    }
    note = Note::fetchByRelativeFilePath(path);
    if (const QString error = checkNote(note); !error.isEmpty()) {
        showPropertyFeedback(error);
        return;
    }
    using Result = Note::PropertySaveResult;
    const auto result =
        note.getId() == noteId && QFileInfo(note.fullNoteFilePath()).canonicalFilePath() == target
            ? note.savePropertyValue(source, *updated)
            : Result::Conflict;
    switch (result) {
        case Result::Conflict:
            refresh();
            showPropertyFeedback(
                tr("The note changed while you were editing. No property was saved."));
            return;
        case Result::Unavailable:
        case Result::WriteFailed:
            showPropertyFeedback(tr("Could not save this property. The note was not changed."));
            return;
        case Result::IndexFailed:
            emit notePropertySaved(note);
            showPropertyFeedback(
                tr("The property was saved to the note, but the view could not be updated."));
            return;
        case Result::Unchanged:
            return;
        case Result::Saved:
            break;
    }
    emit notePropertySaved(note);
    refresh();
    if (_picker->currentData().toString() != viewId || _folder != folder) return;
    bool stillMatches = false;
    for (int i = 0; i < _table->rowCount(); ++i) {
        if (_table->item(i, 0)->data(Qt::UserRole).toString() == path) {
            stillMatches = true;
            break;
        }
    }
    if (!stillMatches && _table->rowCount() > 0) {
        int column = 1;
        while (column < _table->columnCount() &&
               _table->horizontalHeaderItem(column)->text() != key) {
            ++column;
        }
        _table->setCurrentCell(qMin(previousRow, _table->rowCount() - 1),
                               column < _table->columnCount() ? column : 0);
    }
    showPropertyFeedback(stillMatches
                             ? tr("Property saved.")
                             : tr("Property saved. The note no longer matches this view."));
}

void SavedPropertyViewsWidget::edit(bool create) {
    const QString folder = _folder;
    Record previous;
    View view;
    if (!create) {
        if (_picker->currentIndex() < 0) return;
        previous = _views.at(_picker->currentIndex());
        if (!readDefinition(previous, view)) return;
    }
    QSet<QString> keys;
    for (const auto &row : _rows) {
        for (auto it = row.properties.cbegin(); it != row.properties.cend(); ++it) {
            keys.insert(it.key());
        }
    }
    // Keep saved keys editable even if no current notes have them anymore.
    for (const auto &filter : view.filters) keys.insert(filter.key);
    if (!view.sortKey.isEmpty()) keys.insert(view.sortKey);
    if (_views.isEmpty()) {
        const auto notes = Note::fetchAll();
        for (const auto &note : notes) {
            if (note.hasEncryptedNoteText()) continue;
            const Utils::NoteFrontMatter frontMatter(note.getNoteText());
            for (const auto &property : frontMatter.properties()) keys.insert(property.key);
        }
    }
    QStringList columns = keys.values();
    columns.sort(Qt::CaseInsensitive);
    SavedPropertyViewDialog dialog(this, previous.name, view, columns);
    if (dialog.exec() != QDialog::Accepted) return;
    const Record record{create ? QUuid::createUuid().toString(QUuid::WithoutBraces) : previous.id,
                        dialog.name(),
                        QJsonDocument(dialog.view.toJson()).toJson(QJsonDocument::Compact)};
    if (!withFolderDatabase(folder, [&](const QSqlDatabase &db) {
            return create ? SavedPropertyViewStore::insert(db, record)
                          : SavedPropertyViewStore::update(db, previous, record);
        })) {
        QMessageBox::warning(this, tr("Saved property views"),
                             tr("Could not save the view. The folder or view may have changed."));
    }
    refresh();
    const int index = _picker->findData(record.id);
    if (index >= 0 && folder == _folder) _picker->setCurrentIndex(index);
}

void SavedPropertyViewsWidget::remove() {
    if (_picker->currentIndex() < 0) return;
    const auto previous = _views.at(_picker->currentIndex());
    const QString folder = _folder;
    if (QMessageBox::question(
            this, tr("Delete property view"),
            tr("Delete the view “%1”? No notes will be deleted.").arg(previous.name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    // Retain the identity so a stale synced copy cannot silently resurrect the view.
    auto deleted = previous;
    deleted.deleted = true;
    deleted.name = QStringLiteral("");
    deleted.definition = QByteArray("");
    if (!withFolderDatabase(folder, [&](const QSqlDatabase &db) {
            return SavedPropertyViewStore::update(db, previous, deleted);
        })) {
        QMessageBox::warning(this, tr("Saved property views"),
                             tr("Could not delete the view. The folder or view may have changed."));
    }
    refresh();
}
