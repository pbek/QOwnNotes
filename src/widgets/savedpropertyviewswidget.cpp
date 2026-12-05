#include "savedpropertyviewswidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QIcon>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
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

namespace {
using View = Utils::SavedPropertyView;
using Record = SavedPropertyViewStore::Record;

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

SavedPropertyViewsWidget::SavedPropertyViewsWidget(QWidget *parent) : QWidget(parent) {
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
    _table->setSelectionBehavior(QAbstractItemView::SelectRows);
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
    layout->addWidget(_status);

    _refreshTimer.setSingleShot(true);
    _refreshTimer.setInterval(100);
    connect(&_refreshTimer, &QTimer::timeout, this, &SavedPropertyViewsWidget::refresh);
    connect(_picker, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &SavedPropertyViewsWidget::render);
    connect(_add, &QPushButton::clicked, this, [this] { edit(true); });
    connect(_edit, &QPushButton::clicked, this, [this] { edit(false); });
    connect(_remove, &QPushButton::clicked, this, &SavedPropertyViewsWidget::remove);
    const auto activate = [this](int row) {
        const auto *item = _table->item(row, 0);
        if (item && _folder == NoteFolder::currentLocalPath()) {
            emit noteActivated(item->data(Qt::UserRole).toString());
        }
    };
    connect(_table, &QTableWidget::cellDoubleClicked, this, activate);
    for (const auto key : {Qt::Key_Return, Qt::Key_Enter}) {
        auto *shortcut = new QShortcut(QKeySequence(key), _table);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, this,
                [this, activate] { activate(_table->currentRow()); });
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

    const QString folder = NoteFolder::currentLocalPath();
    const QString previous = _folder == folder ? _picker->currentData().toString() : QString();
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
    _table->setRowCount(0);
    _table->setColumnCount(valid ? view.columns.size() + 1 : 0);
    _table->setVisible(valid);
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
            if (!text.isEmpty()) {
                item->setToolTip(QStringLiteral("<p>%1</p>").arg(text.toHtmlEscaped()));
            }
            _table->setItem(rowIndex, i + 1, item);
        }
        if (selectedPath == row->path) _table->setCurrentCell(rowIndex, 0);
        ++rowIndex;
    }
    _status->setText(tr("%n matching note(s)", "", rowIndex));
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
