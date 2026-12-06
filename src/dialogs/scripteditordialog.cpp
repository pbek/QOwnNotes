#include "scripteditordialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPaintEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QUrl>
#include <QVBoxLayout>

#include "services/scriptingservice.h"
#include "utils/misc.h"

namespace {
const QByteArray utf8Bom = QByteArray::fromHex("efbbbf");

QString editorSource(const QPlainTextEdit *editor) {
    // Unlike toPlainText(), raw text preserves non-breaking spaces in QML strings.
    return editor->document()->toRawText().replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
}

class ScriptSourceEdit : public QPlainTextEdit {
    class Gutter : public QWidget {
       public:
        explicit Gutter(ScriptSourceEdit *editor) : QWidget(editor), _editor(editor) {
            setObjectName(QStringLiteral("scriptLineNumbers"));
        }

       protected:
        void paintEvent(QPaintEvent *event) override {
            QPainter painter(this);
            // The dark stylesheet sets Base and Text on the editor, but may leave AlternateBase
            // light.
            const auto palette = _editor->palette();
            const QColor textColor = palette.color(QPalette::Text);
            painter.fillRect(event->rect(), palette.base());
            QColor tint = textColor;
            tint.setAlpha(20);
            painter.fillRect(event->rect(), tint);
            painter.setFont(_editor->font());
            painter.setPen(textColor);
            const int current = _editor->textCursor().blockNumber();
            auto block = _editor->firstVisibleBlock();
            while (block.isValid()) {
                const int top = qRound(_editor->blockBoundingGeometry(block)
                                           .translated(_editor->contentOffset())
                                           .top());
                if (top > event->rect().bottom()) {
                    break;
                }
                const int height = qRound(_editor->blockBoundingRect(block).height());
                if (block.isVisible() && top + height >= event->rect().top()) {
                    painter.setOpacity(block.blockNumber() == current ? 1.0 : 0.75);
                    painter.drawText(0, top, width() - 8, _editor->fontMetrics().height(),
                                     Qt::AlignRight, QString::number(block.blockNumber() + 1));
                }
                block = block.next();
            }
        }

       private:
        ScriptSourceEdit *_editor;
    };

   public:
    explicit ScriptSourceEdit(QWidget *parent) : QPlainTextEdit(parent), _gutter(this) {
        setLayoutDirection(Qt::LeftToRight);
        setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);
        setLineWrapMode(QPlainTextEdit::NoWrap);
        connect(this, &QPlainTextEdit::blockCountChanged, this, &ScriptSourceEdit::updateGutter);
        connect(this, &QPlainTextEdit::cursorPositionChanged, &_gutter,
                qOverload<>(&QWidget::update));
        connect(this, &QPlainTextEdit::updateRequest, this,
                [this](const QRect &, int) { _gutter.update(); });
        updateGutter();
    }

   protected:
    void resizeEvent(QResizeEvent *event) override {
        QPlainTextEdit::resizeEvent(event);
        positionGutter();
    }

    void changeEvent(QEvent *event) override {
        QPlainTextEdit::changeEvent(event);
        if (event->type() == QEvent::PaletteChange) {
            _gutter.update();
            if (auto *highlighter = document()->findChild<QSyntaxHighlighter *>()) {
                highlighter->rehighlight();
            }
        }
    }

   private:
    void positionGutter() {
        const QRect area = contentsRect();
        _gutter.setGeometry(QRect(area.left(), area.top(), _width, area.height()));
    }

    void updateGutter() {
        _width = 16 + fontMetrics().horizontalAdvance(QLatin1Char('9')) *
                          qMax(2, int(QString::number(blockCount()).size()));
        setViewportMargins(_width, 0, 0, 0);
        positionGutter();
    }

    Gutter _gutter;
    int _width = 0;
};

class ScriptHighlighter : public QSyntaxHighlighter {
   public:
    explicit ScriptHighlighter(QPlainTextEdit *editor)
        : QSyntaxHighlighter(editor->document()), _editor(editor) {}

   protected:
    void highlightBlock(const QString &text) override {
        static const QRegularExpression tokens(QStringLiteral(
            R"qml(//.*|/\*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|`(?:\\.|[^`\\])*`|)qml"
            R"qml(\b(?:0[xX][0-9a-fA-F]+|\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)\b|)qml"
            R"qml(\b(?:import|as|property|signal|readonly|required|alias|function|return|var|let|const|)qml"
            R"qml(if|else|for|while|do|switch|case|break|continue|in|of|new|throw|try|catch|finally|)qml"
            R"qml(true|false|null|undefined|this|typeof|void|delete|default)\b|)qml"
            R"qml(\b[A-Z][A-Za-z0-9_]*\b)qml"));
        const QPalette palette = _editor->palette();
        const bool dark = palette.color(QPalette::Base).lightness() < 128;
        QTextCharFormat comment, literal, number, keyword, type;
        comment.setForeground(dark ? QColor("#a0af9a") : QColor("#51634b"));
        literal.setForeground(dark ? QColor("#9ed894") : QColor("#287035"));
        number.setForeground(dark ? QColor("#f8c08b") : QColor("#91420b"));
        keyword.setForeground(dark ? QColor("#d3afff") : QColor("#63349a"));
        keyword.setFontWeight(QFont::DemiBold);
        type.setForeground(palette.color(QPalette::Link));

        setCurrentBlockState(0);
        int offset = 0;
        bool inComment = previousBlockState() == 1;
        while (offset < text.size() || inComment) {
            if (inComment) {
                const int end = text.indexOf(QLatin1String("*/"), offset);
                if (end < 0) {
                    setFormat(offset, text.size() - offset, comment);
                    setCurrentBlockState(1);
                    return;
                }
                setFormat(offset, end + 2 - offset, comment);
                offset = end + 2;
                inComment = false;
            }
            const auto match = tokens.match(text, offset);
            if (!match.hasMatch()) {
                break;
            }
            const QString token = match.captured();
            const QChar first = token.at(0);
            offset = match.capturedEnd();
            if (token == QLatin1String("/*")) {
                setFormat(match.capturedStart(), 2, comment);
                inComment = true;
            } else {
                const auto &format = first == QLatin1Char('/') ? comment
                                     : first == QLatin1Char('"') || first == QLatin1Char('\'') ||
                                             first == QLatin1Char('`')
                                         ? literal
                                     : first.isDigit() ? number
                                     : first.isUpper() ? type
                                                       : keyword;
                setFormat(match.capturedStart(), match.capturedLength(), format);
            }
        }
    }

   private:
    QPlainTextEdit *_editor;
};

struct ScriptTemplate {
    QString fileName;
    const char *description;
};

const ScriptTemplate templates[] = {
    {QStringLiteral("new-script"),
     QT_TRANSLATE_NOOP("ScriptEditorDialog", "A minimal QML script to build on.")},
    {QStringLiteral("new-note-properties"),
     QT_TRANSLATE_NOOP("ScriptEditorDialog", "Give new notes a default status and creation date.")},
    {QStringLiteral("new-note-name"),
     QT_TRANSLATE_NOOP("ScriptEditorDialog", "Prefix new note headings with the current date.")},
};
}    // namespace

ScriptEditorDialog::ScriptEditorDialog(QWidget *parent, const QString &path, bool enabled)
    : QDialog(parent), _path(path), _enabled(enabled) {
    const bool creating = _path.isEmpty();
    setWindowTitle(creating ? tr("Create a local script") : tr("Edit local script"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setWindowFlag(Qt::WindowMaximizeButtonHint);
    resize(760, 580);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 16);
    layout->setSpacing(10);
    auto *heading = new QLabel(creating ? tr("Start with a template or write your own QML script.")
                                        : QFileInfo(_path).fileName(),
                               this);
    heading->setTextFormat(Qt::PlainText);
    heading->setWordWrap(true);
    QFont headingFont = heading->font();
    headingFont.setBold(true);
    heading->setFont(headingFont);
    layout->addWidget(heading);

    const QString location = QDir::toNativeSeparators(creating ? localScriptsPath() : _path);
    auto *locationLabel = new QLabel(creating ? tr("Save to: %1").arg(location) : location, this);
    locationLabel->setTextFormat(Qt::PlainText);
    locationLabel->setWordWrap(true);
    locationLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(locationLabel);

    if (creating) {
        auto *form = new QFormLayout;
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        _templates = new QComboBox(this);
        // Paint text-only rows as list items so highlighting doesn't add a menu checkmark inset.
        _templates->setItemDelegate(new QStyledItemDelegate(_templates));
        _templates->addItems({tr("Blank script"), tr("Add properties to new notes"),
                              tr("Change the name of new notes")});
        form->addRow(tr("&Template:"), _templates);
        _description = new QLabel(this);
        _description->setWordWrap(true);
        form->addRow(QString(), _description);
        _fileName = new QLineEdit(this);
        _fileName->setMaxLength(100);
        _fileName->setToolTip(tr("The .qml extension is added automatically."));
        form->addRow(tr("&File name:"), _fileName);
        layout->addLayout(form);
    }

    _editor = new ScriptSourceEdit(this);
    _editor->setAccessibleName(tr("QML source"));
    new ScriptHighlighter(_editor);
    layout->addWidget(_editor, 1);

    auto *status = new QHBoxLayout;
    const QString helpLinks =
        creating ? tr("<a href=\"%1\">Scripting documentation</a> · "
                      "<a href=\"%2\">Report an issue</a>")
                       .arg(documentationUrl(),
                            QStringLiteral("https://github.com/pbek/QOwnNotes/issues"))
                 : tr("<a href=\"%1\">Scripting documentation</a>").arg(documentationUrl());
    auto *help = new QLabel(helpLinks, this);
    help->setOpenExternalLinks(true);
    help->setTextInteractionFlags(Qt::TextBrowserInteraction);
    status->addWidget(help);
    status->addStretch();
    _position = new QLabel(this);
    status->addWidget(_position);
    layout->addLayout(status);

    _message = new QLabel(this);
    _message->setTextFormat(Qt::PlainText);
    _message->setWordWrap(true);
    _message->setTextInteractionFlags(Qt::TextSelectableByMouse);
    _message->hide();
    layout->addWidget(_message);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    _checkButton = buttons->addButton(tr("Check syntax"), QDialogButtonBox::ActionRole);
    _saveButton = buttons->addButton(creating ? tr("Create script") : tr("Save changes"),
                                     QDialogButtonBox::AcceptRole);
    _saveButton->setToolTip(creating ? tr("Create the script without enabling it.")
                                     : tr("Save the script to its original file."));
    connect(_checkButton, &QPushButton::clicked, this, &ScriptEditorDialog::checkSource);
    connect(buttons, &QDialogButtonBox::accepted, this, &ScriptEditorDialog::save);
    connect(buttons, &QDialogButtonBox::rejected, this, &ScriptEditorDialog::reject);
    auto *saveShortcut = new QShortcut(QKeySequence::Save, this);
    connect(saveShortcut, &QShortcut::activated, this, &ScriptEditorDialog::save);
    layout->addWidget(buttons);

    connect(_editor, &QPlainTextEdit::cursorPositionChanged, this,
            &ScriptEditorDialog::updateEditorStatus);
    connect(_editor, &QPlainTextEdit::textChanged, this, [this]() { showMessage({}); });
    connect(_editor->document(), &QTextDocument::modificationChanged, this,
            [this](bool changed) { _saveButton->setEnabled(_fileName != nullptr || changed); });

    if (creating) {
        selectTemplate(0);
        connect(_templates, qOverload<int>(&QComboBox::currentIndexChanged), this,
                &ScriptEditorDialog::selectTemplate);
        connect(_fileName, &QLineEdit::textChanged, this, [this]() {
            const bool valid = !targetPath().isEmpty();
            _saveButton->setEnabled(valid);
            _checkButton->setEnabled(valid);
            showMessage(valid ? QString()
                              : tr("Enter a file name using letters, numbers, spaces, "
                                   "hyphens or underscores."));
        });
        _fileName->setFocus();
        _fileName->selectAll();
    } else {
        _saveButton->setEnabled(false);
        _editor->setFocus();
    }
    updateEditorStatus();
}

QString ScriptEditorDialog::localScriptsPath() {
    const QString path = Utils::Misc::appDataPath();
    return path.isEmpty() ? QString() : QDir(path).filePath(QStringLiteral("local-scripts"));
}

QString ScriptEditorDialog::documentationUrl() {
    return QStringLiteral("https://www.qownnotes.org/scripting/");
}

bool ScriptEditorDialog::load() {
    if (_path.isEmpty()) {
        return true;
    }
    _canonicalPath = QFileInfo(_path).canonicalFilePath();
    const QFileInfo info(_canonicalPath);
    QFile file(_canonicalPath);
    if (!info.isFile() || !file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(parentWidget(), windowTitle(), tr("Could not read the script file."));
        return false;
    }
    _original = file.readAll();
    _hasBom = _original.startsWith(utf8Bom);
    const QByteArray content = _hasBom ? _original.mid(utf8Bom.size()) : _original;
    const QString text = QString::fromUtf8(content);
    if (file.error() != QFileDevice::NoError || text.toUtf8() != content ||
        content.contains('\0')) {
        QMessageBox::warning(parentWidget(), windowTitle(),
                             tr("The script could not be read as UTF-8 text."));
        return false;
    }
    if (content.contains("\r\n")) {
        _lineEnding = "\r\n";
    } else if (content.contains('\r')) {
        _lineEnding = "\r";
    }
    _editor->setPlainText(text);
    return true;
}

QString ScriptEditorDialog::targetPath() const {
    if (_fileName == nullptr) {
        return _path;
    }
    QString name = _fileName->text().trimmed();
    if (name.endsWith(QLatin1String(".qml"), Qt::CaseInsensitive)) {
        name.chop(4);
        name = name.trimmed();
    }
    static const QRegularExpression allowed(
        QStringLiteral(R"(\A[\p{L}\p{N}_-][\p{L}\p{M}\p{N}_ -]*\z)"));
    static const QRegularExpression reserved(
        QStringLiteral(R"(\A(?:con|prn|aux|nul|com[0-9¹²³]|lpt[0-9¹²³])\z)"),
        QRegularExpression::CaseInsensitiveOption);
    const QString directory = localScriptsPath();
    if (directory.isEmpty() || !allowed.match(name).hasMatch() || reserved.match(name).hasMatch()) {
        return {};
    }
    return QDir(directory).filePath(name + QStringLiteral(".qml"));
}

QByteArray ScriptEditorDialog::source() const {
    QByteArray result = editorSource(_editor).toUtf8();
    if (_lineEnding != "\n") {
        result.replace("\n", _lineEnding);
    }
    return _hasBom ? utf8Bom + result : result;
}

bool ScriptEditorDialog::checkSource() {
    const QString path = targetPath();
    if (path.isEmpty()) {
        return false;
    }
    QString error;
    const bool valid = ScriptingService::checkScriptSource(editorSource(_editor).toUtf8(),
                                                           QUrl::fromLocalFile(path), error);
    showMessage(valid ? tr("No syntax errors found. The script was not run.")
                      : tr("QML check failed:\n%1").arg(error.trimmed()));
    return valid;
}

void ScriptEditorDialog::save() {
    const QString path = targetPath();
    if (path.isEmpty() || (!_path.isEmpty() && !_editor->document()->isModified())) {
        return;
    }
    const QByteArray data = source();
    if (_path.isEmpty()) {
        if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
            showMessage(tr("Could not create the local scripts folder."));
            return;
        }
        QFile file(path);
        // Reserve the name without replacing an existing file or following a symlink.
        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            showMessage(
                tr("Could not create %1: %2").arg(QFileInfo(path).fileName(), file.errorString()));
            return;
        }
        if (file.write(data) != data.size() || !file.flush()) {
            showMessage(tr("Could not write the script: %1").arg(file.errorString()));
            file.remove();
            return;
        }
    } else {
        if (_enabled && !checkSource()) {
            return;
        }
        QFile existing(_canonicalPath);
        if (QFileInfo(path).canonicalFilePath() != _canonicalPath ||
            !existing.open(QIODevice::ReadOnly) || existing.readAll() != _original ||
            existing.error() != QFileDevice::NoError) {
            showMessage(
                tr("The script changed on disk. Copy your edits and reopen the editor "
                   "before trying again."));
            return;
        }
        existing.close();
        QSaveFile file(_canonicalPath);
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
            showMessage(tr("Could not save the script: %1").arg(file.errorString()));
            return;
        }
    }
    _savedPath = path;
    accept();
}

void ScriptEditorDialog::selectTemplate(int index) {
    if (_editor->document()->isModified() &&
        QMessageBox::question(this, tr("Change template"),
                              tr("Replace your current edits with the selected template?"),
                              QMessageBox::Discard | QMessageBox::Cancel,
                              QMessageBox::Cancel) != QMessageBox::Discard) {
        const QSignalBlocker blocker(_templates);
        _templates->setCurrentIndex(_templateIndex);
        return;
    }
    const auto &selected = templates[index];
    QFile file(QStringLiteral(":/scripting/templates/") + selected.fileName +
               QStringLiteral(".qml"));
    if (!file.open(QIODevice::ReadOnly)) {
        const QSignalBlocker blocker(_templates);
        _templates->setCurrentIndex(_templateIndex);
        showMessage(tr("The selected script template could not be opened."));
        return;
    }
    if (_fileName->text().isEmpty() || _fileName->text() == templates[_templateIndex].fileName) {
        _fileName->setText(selected.fileName);
    }
    _templateIndex = index;
    _description->setText(tr(selected.description));
    _editor->setPlainText(QString::fromUtf8(file.readAll()));
}

void ScriptEditorDialog::updateEditorStatus() {
    const QTextCursor cursor = _editor->textCursor();
    _position->setText(tr("QML  ·  Ln %1, Col %2")
                           .arg(cursor.blockNumber() + 1)
                           .arg(cursor.positionInBlock() + 1));

    QTextEdit::ExtraSelection line;
    QColor background = _editor->palette().color(QPalette::Highlight);
    background.setAlpha(30);
    line.format.setBackground(background);
    line.format.setProperty(QTextFormat::FullWidthSelection, true);
    line.cursor = cursor;
    line.cursor.clearSelection();
    _editor->setExtraSelections({line});
}

void ScriptEditorDialog::showMessage(const QString &message) {
    _message->setText(message);
    _message->setVisible(!message.isEmpty());
}

void ScriptEditorDialog::reject() {
    if (!_editor->document()->isModified() ||
        QMessageBox::question(this, tr("Discard changes"), tr("Discard your unsaved script edits?"),
                              QMessageBox::Discard | QMessageBox::Cancel,
                              QMessageBox::Cancel) == QMessageBox::Discard) {
        QDialog::reject();
    }
}
