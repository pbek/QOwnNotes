#include "notepropertieswidget.h"

#include <QComboBox>
#include <QCompleter>
#include <QCoreApplication>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFormLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QSqlDatabase>
#include <QStackedLayout>
#include <QStackedWidget>
#include <QStyle>
#include <QTableWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "entities/note.h"

namespace {
using FrontMatter = Utils::NoteFrontMatter;
using Type = FrontMatter::Type;

QString typeLabel(Type type) {
    switch (type) {
        case Type::Text:
            return NotePropertiesWidget::tr("Text");
        case Type::Number:
            return NotePropertiesWidget::tr("Number");
        case Type::Boolean:
            return NotePropertiesWidget::tr("Boolean");
        case Type::Date:
            return NotePropertiesWidget::tr("Date");
        case Type::List:
            return NotePropertiesWidget::tr("List");
    }
    return {};
}

class NotePropertyListEditor : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(NotePropertyListEditor)

   public:
    explicit NotePropertyListEditor(const QVector<FrontMatter::ListItem> &items)
        : _list(new QTreeWidget(this)), _type(new QComboBox(this)), _value(new QLineEdit(this)) {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        auto *heading = new QLabel(tr("&List items"), this);
        QFont headingFont = heading->font();
        headingFont.setBold(true);
        heading->setFont(headingFont);
        layout->addWidget(heading);
        _list->setObjectName(QStringLiteral("notePropertyList"));
        _list->setAccessibleName(tr("List items"));
        _list->setHeaderLabels({tr("Item"), tr("Type")});
        _list->header()->setStretchLastSection(false);
        _list->header()->setSectionsMovable(false);
        _list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        _list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        _list->setRootIsDecorated(false);
        _list->setUniformRowHeights(true);
        _list->setAlternatingRowColors(true);
        _list->setAllColumnsShowFocus(true);
        _list->setMinimumHeight(_list->fontMetrics().lineSpacing() * 8);
        _list->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
        heading->setBuddy(_list);
        setFocusProxy(_list);
        auto *empty = new QLabel(tr("No items yet. Choose Add item to start."), this);
        empty->setAlignment(Qt::AlignCenter);
        empty->setWordWrap(true);
        empty->setFrameStyle(int(QFrame::StyledPanel) | int(QFrame::Sunken));
        empty->setBackgroundRole(QPalette::Base);
        empty->setAutoFillBackground(true);
        empty->setMargin(12);
        auto *body = new QStackedLayout;
        body->addWidget(_list);
        body->addWidget(empty);
        layout->addLayout(body, 1);

        auto *buttons = new QHBoxLayout;
        const auto button = [this, buttons](const QIcon &icon, const QString &text,
                                            const QString &name) {
            auto *result = new QPushButton(icon, text, this);
            result->setObjectName(name);
            result->setAutoDefault(false);
            buttons->addWidget(result);
            return result;
        };
        const QString iconPath = palette().color(QPalette::Button).lightness() < 128
                                     ? QStringLiteral(":/icons/breeze-dark-qownnotes/16x16/")
                                     : QStringLiteral(":/icons/breeze-qownnotes/16x16/");
        auto *add = button(QIcon::fromTheme(QStringLiteral("list-add"),
                                            QIcon(iconPath + QStringLiteral("list-add.svg"))),
                           tr("Add item"), QStringLiteral("addListItem"));
        auto *remove = button(QIcon::fromTheme(QStringLiteral("list-remove"),
                                               QIcon(iconPath + QStringLiteral("list-remove.svg"))),
                              tr("Remove"), QStringLiteral("removeListItem"));
        remove->setToolTip(tr("Remove selected item"));
        buttons->addStretch();
        const auto moveButton = [this, buttons, &iconPath](
                                    const QString &iconName, QStyle::StandardPixmap arrow,
                                    const QString &text, const QString &name) {
            auto *result = new QToolButton(this);
            result->setObjectName(name);
            const QIcon icon(iconPath + iconName + QStringLiteral(".svg"));
            result->setIcon(
                QIcon::fromTheme(iconName, icon.isNull() ? style()->standardIcon(arrow) : icon));
            result->setToolTip(text);
            result->setAccessibleName(text);
            result->setFocusPolicy(Qt::StrongFocus);
            buttons->addWidget(result);
            return result;
        };
        auto *up = moveButton(QStringLiteral("go-up"), QStyle::SP_ArrowUp, tr("Move item up"),
                              QStringLiteral("moveListItemUp"));
        auto *down = moveButton(QStringLiteral("go-down"), QStyle::SP_ArrowDown,
                                tr("Move item down"), QStringLiteral("moveListItemDown"));
        layout->addLayout(buttons);

        auto *form = new QFormLayout;
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        _type->setObjectName(QStringLiteral("notePropertyListItemType"));
        for (const Type type : {Type::Text, Type::Number, Type::Boolean, Type::Date}) {
            _type->addItem(typeLabel(type), int(type));
        }
        _value->setObjectName(QStringLiteral("notePropertyListItemValue"));
        _value->setClearButtonEnabled(true);
        form->addRow(tr("Item type:"), _type);
        form->addRow(tr("Item value:"), _value);
        layout->addLayout(form);

        const auto selectItem = [this, add, remove, up, down, heading, body, empty]() {
            const auto *item = _list->currentItem();
            const bool selected = item != nullptr;
            const bool hasItems = _list->topLevelItemCount() > 0;
            body->setCurrentWidget(hasItems ? static_cast<QWidget *>(_list) : empty);
            heading->setBuddy(hasItems ? static_cast<QWidget *>(_list) : add);
            setFocusProxy(hasItems ? static_cast<QWidget *>(_list) : add);
            _type->setEnabled(selected);
            _value->setEnabled(selected);
            remove->setEnabled(selected);
            const int row = _list->indexOfTopLevelItem(_list->currentItem());
            up->setEnabled(selected && row > 0);
            down->setEnabled(selected && row < _list->topLevelItemCount() - 1);
            const QSignalBlocker blockType(_type), blockValue(_value);
            _type->setCurrentIndex(selected ? _type->findData(item->data(0, TypeRole)) : 0);
            const QString text = selected ? item->data(0, ValueRole).toString() : QString();
            _value->setMaxLength(qMax(_value->maxLength(), int(text.size())));
            _value->setText(text);
            _value->setPlaceholderText(selected ? example() : QString());
        };
        const auto updateItem = [this]() {
            if (auto *item = _list->currentItem()) {
                setItem(item, {Type(_type->currentData().toInt()), _value->text()});
            }
            _value->setPlaceholderText(example());
        };
        connect(_list, &QTreeWidget::currentItemChanged, this, selectItem);
        connect(_list, &QTreeWidget::itemActivated, this, [this]() {
            _value->setFocus();
            _value->selectAll();
        });
        connect(_type, QOverload<int>::of(&QComboBox::currentIndexChanged), this, updateItem);
        connect(_value, &QLineEdit::textChanged, this, updateItem);
        connect(add, &QPushButton::clicked, this, [this]() {
            auto *item = appendItem({Type::Text, QString()});
            _list->setCurrentItem(item);
            _list->scrollToItem(item);
            _value->setFocus();
        });
        connect(remove, &QPushButton::clicked, this, [this, selectItem]() {
            delete _list->takeTopLevelItem(_list->indexOfTopLevelItem(_list->currentItem()));
            selectItem();
            focusProxy()->setFocus();
        });
        const auto move = [this](int offset) {
            const int row = _list->indexOfTopLevelItem(_list->currentItem());
            auto *item = _list->takeTopLevelItem(row);
            _list->insertTopLevelItem(row + offset, item);
            _list->setCurrentItem(item);
            _list->scrollToItem(item);
        };
        connect(up, &QToolButton::clicked, this, [move]() { move(-1); });
        connect(down, &QToolButton::clicked, this, [move]() { move(1); });

        for (const auto &item : items) {
            appendItem(item);
        }
        _list->setCurrentItem(_list->topLevelItem(0));
        selectItem();
    }

    QString value() const {
        QVector<FrontMatter::ListItem> items;
        items.reserve(_list->topLevelItemCount());
        for (int i = 0; i < _list->topLevelItemCount(); ++i) {
            items.append(itemValue(_list->topLevelItem(i)));
        }
        return FrontMatter::encodeList(items);
    }

    void hideFeedbackOnEdit(QWidget *feedback) {
        const auto *model = _list->model();
        connect(model, &QAbstractItemModel::dataChanged, feedback, &QWidget::hide);
        connect(model, &QAbstractItemModel::rowsInserted, feedback, &QWidget::hide);
        connect(model, &QAbstractItemModel::rowsRemoved, feedback, &QWidget::hide);
    }

    int focusInvalidItem() {
        for (int i = 0; i < _list->topLevelItemCount(); ++i) {
            auto *item = _list->topLevelItem(i);
            if (FrontMatter::encodeList({itemValue(item)}).isEmpty()) {
                _list->setCurrentItem(item);
                _value->setFocus();
                _value->selectAll();
                return i + 1;
            }
        }
        return 0;
    }

   private:
    enum { TypeRole = Qt::UserRole, ValueRole };
    QTreeWidget *_list;
    QComboBox *_type;
    QLineEdit *_value;

    QString example() const {
        switch (Type(_type->currentData().toInt())) {
            case Type::Text:
                return tr("Enter text");
            case Type::Number:
                return tr("e.g. 3.5");
            case Type::Boolean:
                return tr("true or false");
            case Type::Date:
                return QStringLiteral("YYYY-MM-DD");
            case Type::List:
                return {};
        }
        return {};
    }

    static FrontMatter::ListItem itemValue(const QTreeWidgetItem *item) {
        return {Type(item->data(0, TypeRole).toInt()), item->data(0, ValueRole).toString()};
    }

    static void setItem(QTreeWidgetItem *item, const FrontMatter::ListItem &value) {
        item->setData(0, TypeRole, int(value.type));
        item->setData(0, ValueRole, value.value);
        item->setText(0, value.value.isEmpty() ? tr("(empty)") : value.value);
        item->setText(1, typeLabel(value.type));
        item->setToolTip(0, QStringLiteral("<p>%1</p>").arg(item->text(0).toHtmlEscaped()));
    }

    QTreeWidgetItem *appendItem(const FrontMatter::ListItem &value) {
        auto *item = new QTreeWidgetItem;
        setItem(item, value);
        item->setSizeHint(0, QSize(0, _list->fontMetrics().height() + 6));
        _list->addTopLevelItem(item);
        return item;
    }
};

QStringList availablePropertyNames(const FrontMatter &current) {
    QSet<QString> keys;
    if (QSqlDatabase::contains(QStringLiteral("memory"))) {
        // The in-memory note index contains the active folder and its indexed subfolders.
        const auto notes = Note::fetchAll();
        for (const auto &note : notes) {
            const FrontMatter frontMatter(note.getNoteText());
            if (frontMatter.properties().isEmpty() || note.hasEncryptedNoteText()) {
                continue;
            }
            for (const auto &property : frontMatter.properties()) {
                keys.insert(property.key);
            }
        }
    }
    // Omit names that would cause a duplicate in the current editor contents.
    for (const auto &property : current.properties()) {
        keys.remove(property.key);
    }
    QStringList names = keys.values();
    names.sort(Qt::CaseInsensitive);
    return names;
}
}    // namespace

NotePropertiesWidget::NotePropertiesWidget(QPlainTextEdit *editor, QWidget *parent)
    : QWidget(parent),
      _editor(editor),
      _table(new QTableWidget(this)),
      _status(new QLabel(this)),
      _add(new QPushButton(
          QIcon::fromTheme(QStringLiteral("list-add"),
                           QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/list-add.svg"))),
          tr("&Add…"), this)),
      _edit(new QPushButton(
          QIcon::fromTheme(
              QStringLiteral("document-edit"),
              QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/document-edit.svg"))),
          tr("&Edit…"), this)),
      _remove(new QPushButton(
          QIcon::fromTheme(QStringLiteral("list-remove"),
                           QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/list-remove.svg"))),
          tr("&Remove"), this)),
      _refreshTimer(new QTimer(this)) {
    _table->setColumnCount(3);
    _table->setHorizontalHeaderLabels({tr("Property"), tr("Type"), tr("Value")});
    _table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    _table->horizontalHeader()->setStretchLastSection(true);
    _table->verticalHeader()->hide();
    _table->setSelectionBehavior(QAbstractItemView::SelectRows);
    _table->setSelectionMode(QAbstractItemView::SingleSelection);
    _table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    _table->setAccessibleName(tr("Note properties"));
    _status->setWordWrap(true);
    _status->setTextFormat(Qt::PlainText);

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(_add);
    buttons->addWidget(_edit);
    buttons->addWidget(_remove);
    buttons->addStretch();
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(_status);
    layout->addWidget(_table);
    layout->addLayout(buttons);

    _refreshTimer->setSingleShot(true);
    _refreshTimer->setInterval(150);
    connect(_refreshTimer, &QTimer::timeout, this, &NotePropertiesWidget::refresh);
    // The editor's own signals can be blocked while switching notes.
    connect(_editor->document(), &QTextDocument::contentsChanged, this,
            &NotePropertiesWidget::scheduleRefresh);
    _editor->installEventFilter(this);
    connect(_table, &QTableWidget::itemSelectionChanged, this,
            &NotePropertiesWidget::updateButtons);
    connect(_table, &QTableWidget::itemActivated, this, [this]() { editProperty(false); });
    connect(_add, &QPushButton::clicked, this, [this]() { editProperty(true); });
    connect(_edit, &QPushButton::clicked, this, [this]() { editProperty(false); });
    connect(_remove, &QPushButton::clicked, this, &NotePropertiesWidget::removeProperty);
}

void NotePropertiesWidget::setNoteState(const QString &noteReference, bool encrypted) {
    if (_noteReference == noteReference && _encrypted == encrypted) {
        return;
    }
    _noteReference = noteReference;
    _encrypted = encrypted;
    if (isVisible()) {
        refresh();
    }
}

void NotePropertiesWidget::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    refresh();
}

bool NotePropertiesWidget::eventFilter(QObject *watched, QEvent *event) {
    if (watched == _editor && event->type() == QEvent::ReadOnlyChange) {
        scheduleRefresh();
    }
    return QWidget::eventFilter(watched, event);
}

void NotePropertiesWidget::scheduleRefresh() {
    if (isVisible()) {
        _refreshTimer->start();
    }
}

QString NotePropertiesWidget::frontMatterSource() const {
    if (_noteReference.isEmpty() || _encrypted) {
        return {};
    }

    // Only read the header, not the Markdown body. QTextBlock offsets use the same
    // UTF-16 positions as QTextCursor, with one character per paragraph break.
    QTextBlock block = _editor->document()->firstBlock();
    QString source = block.text();
    const bool hasOpening = source == QLatin1String("---") || source == QStringLiteral("\ufeff---");
    block = block.next();
    if (block.isValid()) {
        source += u'\n';
    }
    while (hasOpening && block.isValid()) {
        const QString line = block.text();
        source += line;
        block = block.next();
        if (block.isValid()) {
            source += u'\n';
        }
        if (line == QLatin1String("---")) {
            break;
        }
    }
    return source;
}

bool NotePropertiesWidget::canEdit() const {
    return !_noteReference.isEmpty() && !_encrypted && !_editor->isReadOnly() &&
           _frontMatter.status() != FrontMatter::Status::Unsupported;
}

void NotePropertiesWidget::updateButtons() {
    const bool canEditSelection =
        canEdit() && _table->currentRow() >= 0 && !_table->selectedItems().isEmpty();
    _add->setEnabled(canEdit());
    _edit->setEnabled(canEditSelection);
    _remove->setEnabled(canEditSelection);
}

void NotePropertiesWidget::refresh() {
    _refreshTimer->stop();
    const QString source = frontMatterSource();
    if (source != _source) {
        const auto *selected = _table->item(_table->currentRow(), 0);
        const QString selectedKey = selected == nullptr ? QString() : selected->text();
        _source = source;
        _frontMatter = FrontMatter(source);
        const auto &properties = _frontMatter.properties();
        _table->clearContents();
        _table->setCurrentCell(-1, -1);
        _table->setRowCount(int(properties.size()));
        for (int i = 0; i < properties.size(); ++i) {
            const auto &property = properties.at(i);
            _table->setItem(i, 0, new QTableWidgetItem(property.key));
            _table->setItem(i, 1, new QTableWidgetItem(typeLabel(property.type)));
            auto *value = new QTableWidgetItem(property.value);
            value->setToolTip(QStringLiteral("<p>") + property.value.toHtmlEscaped() +
                              QStringLiteral("</p>"));
            _table->setItem(i, 2, value);
            if (property.key == selectedKey) {
                _table->selectRow(i);
            }
        }
    }

    if (_noteReference.isEmpty()) {
        _status->setText(tr("No note selected."));
    } else if (_encrypted) {
        _status->setText(tr("Properties are unavailable for encrypted notes."));
    } else if (_frontMatter.status() == FrontMatter::Status::Unsupported) {
        _status->setText(
            tr("This YAML front matter cannot be edited here. Edit it in the note "
               "source instead."));
    } else if (_editor->isReadOnly()) {
        _status->setText(tr("This note is read-only."));
    } else if (_frontMatter.properties().isEmpty()) {
        _status->setText(tr("This note has no properties."));
    } else {
        _status->clear();
    }
    _status->setVisible(!_status->text().isEmpty());
    updateButtons();
}

void NotePropertiesWidget::editProperty(bool add) {
    refresh();
    if (!canEdit() || (!add && !_edit->isEnabled())) {
        return;
    }
    const FrontMatter::Property property =
        add ? FrontMatter::Property{QString(), Type::Text, QString()}
            : _frontMatter.properties().at(_table->currentRow());
    const QString noteReference = _noteReference;
    const QString source = _source;
    const FrontMatter snapshot = _frontMatter;
    const auto updated = promptForProperty(this, snapshot, property, add);
    if (!updated) return;

    // While the dialog was open, a sync or script could have changed the note.
    if (noteReference != _noteReference || !canEdit() || source != frontMatterSource()) {
        QMessageBox::information(
            this, tr("Note properties"),
            tr("The note or its editing state changed. No property was saved."));
        refresh();
        return;
    }
    applyEdit(snapshot.setProperty(property.key, *updated));
}

std::optional<FrontMatter::Property> NotePropertiesWidget::promptForProperty(
    QWidget *parent, const FrontMatter &snapshot, const FrontMatter::Property &property, bool add,
    const QString &noteName) {
    const bool valueOnly = !noteName.isEmpty();
    QDialog dialog(parent);
    dialog.setWindowTitle(add ? tr("Add note property") : tr("Edit note property"));
    dialog.setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 18, 18, 16);
    layout->setSpacing(12);
    auto *description = new QLabel(&dialog);
    description->setTextFormat(Qt::PlainText);
    description->setText(valueOnly ? tr("Editing “%1” in %2").arg(property.key, noteName)
                                   : tr("Properties are stored in the note’s Markdown."));
    description->setWordWrap(true);
    layout->addWidget(description);

    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setHorizontalSpacing(14);
    form->setVerticalSpacing(9);
    layout->addLayout(form);

    const QStringList names = valueOnly ? QStringList() : availablePropertyNames(snapshot);
    auto *name = names.isEmpty() ? nullptr : new QComboBox;
    if (name) {
        name->setObjectName(QStringLiteral("notePropertyName"));
        name->setEditable(true);
        name->setInsertPolicy(QComboBox::NoInsert);
        name->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        name->setMaxVisibleItems(8);
        name->addItems(names);
        name->setCurrentIndex(-1);
        name->setEditText(property.key);
        name->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        name->completer()->setCompletionMode(QCompleter::PopupCompletion);
        name->completer()->setMaxVisibleItems(8);
        name->setToolTip(tr("Choose a name used in this folder, or enter a new one."));
    }
    auto *key = name ? name->lineEdit() : new QLineEdit(property.key, &dialog);
    key->setPlaceholderText(tr("e.g. status"));
    key->setClearButtonEnabled(true);
    key->setObjectName(QStringLiteral("notePropertyKey"));
    auto *type = new QComboBox(&dialog);
    type->setObjectName(QStringLiteral("notePropertyType"));

    for (const Type item : {Type::Text, Type::Number, Type::Boolean, Type::Date, Type::List}) {
        type->addItem(typeLabel(item), int(item));
    }
    type->setCurrentIndex(type->findData(int(property.type)));

    auto *values = new QStackedWidget;
    auto *value = new QLineEdit;
    value->setObjectName(QStringLiteral("notePropertyValue"));
    value->setClearButtonEnabled(true);
    auto *boolean = new QComboBox;
    boolean->setObjectName(QStringLiteral("notePropertyBoolean"));
    boolean->addItem(tr("False"), QStringLiteral("false"));
    boolean->addItem(tr("True"), QStringLiteral("true"));
    boolean->setCurrentIndex(property.value == QLatin1String("true") ? 1 : 0);
    const QDate parsedDate = QDate::fromString(property.value, Qt::ISODate);
    auto *date = new QDateEdit;
    date->setObjectName(QStringLiteral("notePropertyDate"));
    date->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    date->setDateRange(QDate(1, 1, 1), QDate(9999, 12, 31));
    date->setCalendarPopup(true);
    date->setKeyboardTracking(false);
    // Some Qt versions clamp very early dates. Keep them editable as ISO text,
    // rather than changing the property's date on an otherwise unchanged save.
    const bool useCalendar = !parsedDate.isValid() || parsedDate >= date->minimumDate();
    date->setDate(parsedDate.isValid() ? parsedDate : QDate::currentDate());

    auto *list = new NotePropertyListEditor(property.type == Type::List
                                                ? FrontMatter::listItems(property.value)
                                                : QVector<FrontMatter::ListItem>());
    values->addWidget(value);
    values->addWidget(boolean);
    values->addWidget(date);
    value->setMaxLength(qMax(value->maxLength(), int(property.value.size())));
    if (property.type != Type::List) {
        value->setText(property.value);
    }

    auto *valueLabel = new QLabel(tr("&Value:"));
    auto *hint = new QLabel;
    hint->setWordWrap(true);
    if (valueOnly) {
        key->hide();
        type->hide();
    } else {
        form->addRow(tr("&Name:"), name ? static_cast<QWidget *>(name) : key);
        form->addRow(tr("&Type:"), type);
    }
    form->addRow(valueLabel, values);
    form->addRow(QString(), hint);
    layout->addWidget(list, 1);

    // Reserve room for two lines so switching types doesn't move the footer.
    hint->setMinimumHeight(hint->fontMetrics().lineSpacing() * 2);
    auto *error = new QLabel(&dialog);
    error->setWordWrap(true);
    auto *warning = new QLabel(&dialog);
    const int iconSize = dialog.style()->pixelMetric(QStyle::PM_SmallIconSize);
    warning->setPixmap(dialog.style()->standardIcon(QStyle::SP_MessageBoxWarning).pixmap(iconSize));
    warning->setAlignment(Qt::AlignTop);
    auto *feedback = new QWidget(&dialog);
    auto *feedbackLayout = new QHBoxLayout(feedback);
    feedbackLayout->setContentsMargins(0, 0, 0, 0);
    feedbackLayout->addWidget(warning);
    feedbackLayout->addWidget(error, 1);
    feedback->hide();
    layout->addWidget(feedback);
    list->hideFeedbackOnEdit(feedback);

    const auto selectedType = [type]() { return Type(type->currentData().toInt()); };
    const auto currentEditor = [&]() -> QWidget * {
        return selectedType() == Type::List ? static_cast<QWidget *>(list)
                                            : values->currentWidget();
    };
    const auto updateEditor = [&]() {
        const bool showingList = selectedType() == Type::List;
        const bool changedLayout = showingList != list->isVisibleTo(&dialog);
        valueLabel->setVisible(!showingList);
        values->setVisible(!showingList);
        hint->setVisible(!showingList);
        list->setVisible(showingList);
        switch (selectedType()) {
            case Type::Text:
                values->setCurrentWidget(value);
                value->setPlaceholderText(tr("e.g. unread"));
                hint->setText(tr("Text stays text, even if it looks like a number or a date."));
                break;
            case Type::Number:
                values->setCurrentWidget(value);
                value->setPlaceholderText(tr("e.g. 3.5"));
                hint->setText(tr("Use a decimal point for fractions."));
                break;
            case Type::Boolean:
                values->setCurrentWidget(boolean);
                hint->setText(tr("Use for properties that are either true or false."));
                break;
            case Type::Date:
                if (useCalendar) {
                    values->setCurrentWidget(date);
                    hint->setText(tr("Type a date or choose one from the calendar."));
                } else {
                    values->setCurrentWidget(value);
                    value->setPlaceholderText(QStringLiteral("YYYY-MM-DD"));
                    hint->setText(tr("Enter a date as YYYY-MM-DD."));
                }
                break;
            case Type::List:
                break;
        }
        valueLabel->setBuddy(values->currentWidget());
        values->currentWidget()->setAccessibleDescription(hint->text());
        feedback->hide();
        if (changedLayout && dialog.isVisible()) {
            // Fit the active editor without changing the user's chosen dialog width.
            layout->activate();
            dialog.resize(dialog.width(), layout->totalSizeHint().height());
        }
    };
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    connect(type, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog, updateEditor);
#else
    connect(type, &QComboBox::currentIndexChanged, &dialog, updateEditor);
#endif
    connect(key, &QLineEdit::textChanged, feedback, &QWidget::hide);
    connect(value, &QLineEdit::textChanged, feedback, &QWidget::hide);

    auto *buttons =
        new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    auto *saveButton = buttons->button(QDialogButtonBox::Save);
    saveButton->setText(add ? tr("&Add property") : tr("&Save changes"));
    saveButton->setDefault(true);
    layout->addWidget(buttons);
    updateEditor();
    dialog.setMinimumWidth(440);
    dialog.adjustSize();

    FrontMatter::Property updated = property;
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
        if (key->text().trimmed().isEmpty()) {
            error->setText(tr("Enter a property name."));
            key->setFocus();
        } else {
            const Type currentType = selectedType();
            QString currentValue = value->text();
            if (currentType == Type::Date && useCalendar) {
                currentValue = date->date().toString(Qt::ISODate);
            } else if (currentType == Type::Boolean) {
                currentValue = boolean->currentData().toString();
            } else if (currentType == Type::List) {
                currentValue = list->value();
            }
            updated = {key->text(), currentType, currentValue};
            if (snapshot.setProperty(property.key, updated).isValid()) {
                dialog.accept();
                return;
            }
            bool duplicate = false;
            for (const auto &existing : snapshot.properties()) {
                if (existing.key != property.key && existing.key == key->text()) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) {
                error->setText(tr("A property with this name already exists."));
                key->setFocus();
                key->selectAll();
            } else if (currentType == Type::List && currentValue.isEmpty()) {
                error->setText(tr("Check the value of list item %1 for its selected type.")
                                   .arg(list->focusInvalidItem()));
            } else {
                error->setText(
                    valueOnly ? tr("Enter a valid %1 value.").arg(typeLabel(currentType))
                              : tr("Check the property name and value for the selected type."));
                currentEditor()->setFocus();
            }
        }
        feedback->show();
    });
    if (add) {
        key->setFocus();
    } else {
        currentEditor()->setFocus();
        if (currentEditor() == value) {
            value->selectAll();
        }
    }
    if (dialog.exec() != QDialog::Accepted) return std::nullopt;
    return updated;
}

void NotePropertiesWidget::removeProperty() {
    refresh();
    if (_remove->isEnabled()) {
        applyEdit(
            _frontMatter.removeProperty(_frontMatter.properties().at(_table->currentRow()).key));
    }
}

void NotePropertiesWidget::applyEdit(const FrontMatter::Edit &edit) {
    if (!edit.isValid() || (edit.length == 0 && edit.replacement.isEmpty())) {
        return;
    }
    QTextCursor cursor(_editor->document());
    cursor.setPosition(edit.start);
    cursor.setPosition(edit.start + edit.length, QTextCursor::KeepAnchor);
    cursor.beginEditBlock();
    cursor.insertText(edit.replacement);
    cursor.endEditBlock();
    refresh();
}
