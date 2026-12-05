#include "notepropertieswidget.h"

#include <QComboBox>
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
#include <QStackedWidget>
#include <QStyle>
#include <QTableWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QTimer>
#include <QVBoxLayout>

using FrontMatter = Utils::NoteFrontMatter;
using Type = FrontMatter::Type;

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

QString NotePropertiesWidget::typeLabel(Type type) {
    switch (type) {
        case Type::Text:
            return tr("Text");
        case Type::Number:
            return tr("Number");
        case Type::Boolean:
            return tr("Boolean");
        case Type::Date:
            return tr("Date");
        case Type::List:
            return tr("List");
    }
    return {};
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

    QDialog dialog(this);
    dialog.setWindowTitle(add ? tr("Add note property") : tr("Edit note property"));
    dialog.setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 18, 18, 16);
    layout->setSpacing(12);
    auto *description = new QLabel(tr("Properties are stored in the note’s Markdown."), &dialog);
    description->setWordWrap(true);
    layout->addWidget(description);

    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setHorizontalSpacing(14);
    form->setVerticalSpacing(9);
    layout->addLayout(form);

    auto *key = new QLineEdit(property.key);
    key->setPlaceholderText(tr("e.g. status"));
    key->setClearButtonEnabled(true);
    key->setObjectName(QStringLiteral("notePropertyKey"));
    auto *type = new QComboBox;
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

    values->addWidget(value);
    values->addWidget(boolean);
    values->addWidget(date);
    value->setMaxLength(qMax(value->maxLength(), int(property.value.size())));
    value->setText(property.value);

    auto *valueLabel = new QLabel(tr("&Value:"));
    auto *hint = new QLabel;
    hint->setWordWrap(true);
    form->addRow(tr("&Name:"), key);
    form->addRow(tr("&Type:"), type);
    form->addRow(valueLabel, values);
    form->addRow(QString(), hint);

    // Reserve room for two lines so switching types doesn't move the footer.
    hint->setMinimumHeight(hint->fontMetrics().lineSpacing() * 2);
    auto *error = new QLabel(&dialog);
    error->setWordWrap(true);
    auto *warning = new QLabel(&dialog);
    const int iconSize = style()->pixelMetric(QStyle::PM_SmallIconSize);
    warning->setPixmap(style()->standardIcon(QStyle::SP_MessageBoxWarning).pixmap(iconSize));
    warning->setAlignment(Qt::AlignTop);
    auto *feedback = new QWidget(&dialog);
    auto *feedbackLayout = new QHBoxLayout(feedback);
    feedbackLayout->setContentsMargins(0, 0, 0, 0);
    feedbackLayout->addWidget(warning);
    feedbackLayout->addWidget(error, 1);
    feedback->hide();
    layout->addWidget(feedback);
    layout->addStretch();

    const auto selectedType = [type]() { return Type(type->currentData().toInt()); };
    const auto updateEditor = [&]() {
        values->setCurrentWidget(value);
        switch (selectedType()) {
            case Type::Text:
                value->setPlaceholderText(tr("e.g. unread"));
                hint->setText(tr("Text stays text, even if it looks like a number or a date."));
                break;
            case Type::Number:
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
                    value->setPlaceholderText(QStringLiteral("YYYY-MM-DD"));
                    hint->setText(tr("Enter a date as YYYY-MM-DD."));
                }
                break;
            case Type::List:
                // This placeholder is an example of literal YAML list syntax.
                value->setPlaceholderText(QStringLiteral("[\"red\", \"blue\"]"));
                hint->setText(
                    tr("Separate items with commas inside brackets. Quote text that "
                       "contains commas."));
                break;
        }
        valueLabel->setBuddy(values->currentWidget());
        values->currentWidget()->setAccessibleDescription(hint->text());
        feedback->hide();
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
    dialog.setMinimumWidth(420);
    dialog.adjustSize();

    FrontMatter::Edit edit;
    const FrontMatter snapshot = _frontMatter;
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
            }
            edit = snapshot.setProperty(property.key, {key->text(), currentType, currentValue});
            if (edit.isValid()) {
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
            } else {
                error->setText(tr("Check the property name and value for the selected type."));
                values->currentWidget()->setFocus();
            }
        }
        feedback->show();
    });
    if (add) {
        key->setFocus();
    } else {
        values->currentWidget()->setFocus();
        if (values->currentWidget() == value) {
            value->selectAll();
        }
    }
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    // While the dialog was open, a sync or script could have changed the note.
    if (noteReference != _noteReference || !canEdit() || source != frontMatterSource()) {
        QMessageBox::information(
            this, tr("Note properties"),
            tr("The note or its editing state changed. No property was saved."));
        refresh();
        return;
    }
    applyEdit(edit);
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
