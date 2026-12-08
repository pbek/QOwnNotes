#include "quickopennotedialog.h"

#include <entities/note.h>
#include <entities/notehistory.h>
#include <entities/notesubfolder.h>
#include <utils/gui.h>

#include <QCoreApplication>
#include <QEvent>
#include <QFrame>
#include <QHash>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QSet>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QVBoxLayout>
#include <algorithm>

#include "libraries/fuzzy/kfuzzymatcher.h"

namespace {
constexpr int NoteIdRole = Qt::UserRole;
constexpr int PathRole = Qt::UserRole + 1;
constexpr int NewNoteTitleRole = Qt::UserRole + 2;
constexpr int RecentLimit = 12;
constexpr int SearchLimit = 100;

using MatchRank = QPair<int, int>;

MatchRank rankMatch(const QString &query, const QString &text) {
    if (text.compare(query, Qt::CaseInsensitive) == 0) return {4, 0};
    if (text.startsWith(query, Qt::CaseInsensitive)) return {3, 0};
    if (text.contains(query, Qt::CaseInsensitive)) return {2, 0};
    // The scored matcher stores character offsets in one byte.
    if (text.size() < 256) {
        const auto match = KFuzzyMatcher::match(query, text);
        if (match.matched) return {1, match.score};
    }
    return KFuzzyMatcher::matchSimple(query, text) ? MatchRank{1, 0} : MatchRank{0, 0};
}

class NoteResultDelegate : public QStyledItemDelegate {
   public:
    explicit NoteResultDelegate(QObject *parent)
        : QStyledItemDelegate(parent),
          _icon(QIcon::fromTheme(
              QStringLiteral("text-x-generic"),
              QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/text-x-generic.svg")))),
          _createIcon(QIcon::fromTheme(
              QStringLiteral("document-new"),
              QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/document-new.svg")))) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override {
        return {0, option.fontMetrics.height() * 2 + 17};
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        painter->save();
        const auto &palette = option.palette;
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        const QRect row = option.rect.adjusted(2, 1, -2, -1);
        if (selected || option.state.testFlag(QStyle::State_MouseOver)) {
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(Qt::NoPen);
            painter->setBrush(selected ? palette.highlight() : palette.alternateBase());
            painter->drawRoundedRect(row, 7, 7);
        }

        const auto direction = option.direction;
        const QRect iconRect(row.x() + 10, row.center().y() - 8, 16, 16);
        const QIcon &icon = index.data(NewNoteTitleRole).isValid() ? _createIcon : _icon;
        icon.paint(painter, QStyle::visualRect(direction, row, iconRect), Qt::AlignCenter,
                   selected ? QIcon::Selected : QIcon::Normal);

        const int lineHeight = option.fontMetrics.height();
        const int top = row.y() + (row.height() - 2 * lineHeight) / 2;
        const QRect titleRect(row.x() + 36, top, qMax(0, row.width() - 46), lineHeight);
        const QRect pathRect = titleRect.translated(0, lineHeight);
        const auto alignment =
            QStyle::visualAlignment(direction, Qt::AlignLeading | Qt::AlignVCenter);
        QFont titleFont = option.font;
        titleFont.setWeight(QFont::DemiBold);
        painter->setFont(titleFont);
        const QColor foreground =
            selected ? palette.highlightedText().color() : palette.text().color();
        painter->setPen(foreground);
        painter->drawText(QStyle::visualRect(direction, row, titleRect), alignment,
                          QFontMetrics(titleFont).elidedText(index.data().toString(),
                                                             Qt::ElideRight, titleRect.width()));

        painter->setFont(option.font);
        if (!selected) {
            painter->setPen(palette.color(QPalette::PlaceholderText));
        }
        painter->drawText(QStyle::visualRect(direction, row, pathRect), alignment,
                          option.fontMetrics.elidedText(index.data(PathRole).toString(),
                                                        Qt::ElideMiddle, pathRect.width()));
        painter->restore();
    }

   private:
    const QIcon _icon;
    const QIcon _createIcon;
};
}    // namespace

QuickOpenNoteDialog::QuickOpenNoteDialog(const NoteHistory &history, int currentNoteId,
                                         QWidget *parent, Mode mode)
    : QDialog(parent),
      _mode(mode),
      _search(new QLineEdit(this)),
      _section(new QLabel(this)),
      _results(new QListWidget(this)),
      _keys(new QLabel(this)),
      _resultStack(new QStackedWidget(this)) {
    const bool selectReference = _mode == Mode::SelectReference;
    setWindowTitle(selectReference ? tr("Choose Reference Note") : tr("Quick Open Note"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    resize(620, 480);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 16, 18, 12);
    layout->setSpacing(10);

    _search->setPlaceholderText(selectReference
                                    ? tr("Search by title or filename…")
                                    : tr("Search by title or filename, or create a note…"));
    _search->setAccessibleName(tr("Search notes"));
    _search->setClearButtonEnabled(true);
    _search->setMinimumHeight(_search->fontMetrics().height() + 20);
    _search->addAction(
        QIcon::fromTheme(QStringLiteral("edit-find"),
                         QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/edit-find.svg"))),
        QLineEdit::LeadingPosition);
    layout->addWidget(_search);

    QFont headingFont = _section->font();
    headingFont.setWeight(QFont::DemiBold);
    _section->setFont(headingFont);
    _section->setIndent(4);
    Utils::Gui::setMutedTextColor(_section);
    layout->addWidget(_section);

    _results->setAccessibleName(tr("Quick Open results"));
    _results->setFrameShape(QFrame::NoFrame);
    _results->setFocusPolicy(Qt::NoFocus);
    _results->setUniformItemSizes(true);
    _results->setMouseTracking(true);
    _results->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    _results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    _results->setItemDelegate(new NoteResultDelegate(_results));
    _resultStack->addWidget(_results);

    auto *empty = new QWidget(_resultStack);
    auto *emptyLayout = new QVBoxLayout(empty);
    _emptyTitle = new QLabel(empty);
    auto *emptyHint = new QLabel(tr("Type a title to create a note."), empty);
    _emptyTitle->setFont(headingFont);
    _emptyTitle->setAlignment(Qt::AlignCenter);
    emptyHint->setAlignment(Qt::AlignCenter);
    emptyHint->setWordWrap(true);
    Utils::Gui::setMutedTextColor(emptyHint);
    emptyLayout->addStretch();
    emptyLayout->addWidget(_emptyTitle);
    emptyLayout->addWidget(emptyHint);
    emptyHint->setVisible(!selectReference);
    emptyLayout->addStretch();
    _resultStack->addWidget(empty);
    layout->addWidget(_resultStack, 1);

    auto *separator = new QFrame(this);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);
    layout->addWidget(separator);
    _keys->setWordWrap(true);
    Utils::Gui::setMutedTextColor(_keys);
    layout->addWidget(_keys);

    if (!selectReference) {
        const auto destination = NoteSubFolder::activeNoteSubFolder();
        _destinationSubfolderId = destination.getId();
        _creationDestination = destination.isFetched() ? tr("In %1").arg(destination.relativePath())
                                                       : tr("In the note folder");
    }

    // Load only indexed metadata, not note bodies. Cache paths by subfolder.
    const auto notes = Note::fetchFileEntries();
    _entries.reserve(notes.size());
    QHash<int, QString> folderPaths{{0, QString()}};
    QHash<QPair<QString, QString>, int> entriesByTitle;
    int currentEntry = -1;
    for (const auto &note : notes) {
        if (!folderPaths.contains(note.subfolderId)) {
            folderPaths.insert(note.subfolderId,
                               NoteSubFolder::fetch(note.subfolderId).relativePath());
        }
        const QString folder = folderPaths.value(note.subfolderId);
        const QString path =
            folder.isEmpty() ? note.fileName : folder + QLatin1Char('/') + note.fileName;
        const int index = _entries.size();
        if (note.id == currentNoteId) {
            currentEntry = index;
        }
        const auto key = qMakePair(folder, note.name);
        if (!entriesByTitle.contains(key)) {
            entriesByTitle.insert(key, index);
        }
        _entries.append({note.id, note.name.isEmpty() ? note.fileName : note.name, note.fileName,
                         path, note.subfolderId});
    }

    const auto historyItems = history.getNoteHistoryItems();
    QSet<int> seen;
    if (currentEntry >= 0) seen.insert(currentEntry);
    for (auto it = historyItems.crbegin();
         it != historyItems.crend() && _recentEntries.size() < RecentLimit; ++it) {
        QString folder = it->getNoteSubFolderPathData();
        folder.replace(QLatin1Char('\n'), QLatin1Char('/'));
        const int index = entriesByTitle.value(qMakePair(folder, it->getNoteName()), -1);
        if (index >= 0 && !seen.contains(index)) {
            seen.insert(index);
            _recentEntries.append(index);
        }
    }

    connect(_search, &QLineEdit::textChanged, this, &QuickOpenNoteDialog::refreshResults);
    connect(_search, &QLineEdit::returnPressed, this,
            [this] { openResult(_results->currentItem()); });
    connect(_results, &QListWidget::itemActivated, this, &QuickOpenNoteDialog::openResult);
    connect(_results, &QListWidget::currentItemChanged, this, &QuickOpenNoteDialog::updateKeyHints);
    _search->installEventFilter(this);
    refreshResults();
    _search->setFocus();
}

void QuickOpenNoteDialog::refreshResults() {
    const QString query = _search->text().trimmed();
    _results->clear();

    const auto addEntry = [this](const Entry &entry) {
        auto *item = new QListWidgetItem(entry.title, _results);
        item->setData(NoteIdRole, entry.id);
        item->setData(PathRole, entry.path);
        item->setData(Qt::AccessibleTextRole, tr("%1 — %2").arg(entry.title, entry.path));
        item->setToolTip(entry.path.toHtmlEscaped());
    };

    if (query.isEmpty()) {
        if (_recentEntries.isEmpty()) {
            _section->setText(tr("Recently modified"));
            for (int i = 0; i < _entries.size() && i < RecentLimit; ++i) {
                addEntry(_entries.at(i));
            }
        } else {
            _section->setText(tr("Recently opened"));
            for (const int index : _recentEntries) {
                addEntry(_entries.at(index));
            }
        }
    } else {
        struct Match {
            int index;
            MatchRank rank;
        };
        QVector<Match> matches;
        bool hasExactMatch = false;
        const bool allowCreation = _mode == Mode::OpenOrCreate;
        const QString newFileName =
            allowCreation ? Note::generateNoteFileNameFromName(query) : QString();
        for (int i = 0; i < _entries.size(); ++i) {
            const auto &entry = _entries.at(i);
            // Treat a filename collision in the destination as an exact match, too.
            const bool filenameCollision =
                allowCreation && entry.subfolderId == _destinationSubfolderId &&
                entry.fileName.compare(newFileName, Qt::CaseInsensitive) == 0;
            const auto rank = filenameCollision ? MatchRank{4, 0}
                                                : std::max(rankMatch(query, entry.title),
                                                           rankMatch(query, entry.fileName));
            if (rank.first > 0) matches.append({i, rank});
            if (rank.first == 4) hasExactMatch = true;
        }

        const int shown = qMin(SearchLimit, int(matches.size()));
        // Keep the index order (most recently modified first) for equal matches.
        std::partial_sort(matches.begin(), matches.begin() + shown, matches.end(),
                          [](const Match &left, const Match &right) {
                              return left.rank != right.rank ? left.rank > right.rank
                                                             : left.index < right.index;
                          });
        for (int i = 0; i < shown; ++i) {
            addEntry(_entries.at(matches.at(i).index));
        }
        if (shown == 0) {
            _section->setText(tr("No matching notes"));
        } else {
            _section->setText(shown < matches.size()
                                  ? tr("Top %1 of %2 results").arg(shown).arg(matches.size())
                                  : tr("Search results"));
        }

        if (allowCreation && !hasExactMatch) {
            auto *item = new QListWidgetItem(tr("Create note “%1”").arg(query), _results);
            item->setData(NewNoteTitleRole, query);
            item->setData(PathRole, _creationDestination);
            item->setData(Qt::AccessibleTextRole,
                          tr("%1 — %2").arg(item->text(), _creationDestination));
            item->setToolTip(item->text().toHtmlEscaped());
        }
    }

    if (_results->count() == 0) {
        _emptyTitle->setText(query.isEmpty() ? tr("No notes in this folder")
                                             : tr("No matching notes"));
        _section->hide();
        _resultStack->setCurrentIndex(1);
    } else {
        _section->show();
        _resultStack->setCurrentIndex(0);
        _results->setCurrentRow(0);
    }
    updateKeyHints();
}

void QuickOpenNoteDialog::updateKeyHints() {
    const auto *item = _results->currentItem();
    if (item == nullptr) {
        _keys->setText(tr("Esc  Close"));
    } else if (item->data(NewNoteTitleRole).isValid()) {
        _keys->setText(_results->count() == 1
                           ? tr("Enter  Create     ·     Esc  Close")
                           : tr("↑ ↓  Navigate     ·     Enter  Create     ·     Esc  Close"));
    } else {
        _keys->setText(_mode == Mode::SelectReference
                           ? tr("↑ ↓  Navigate     ·     Enter  Select     ·     Esc  Close")
                           : tr("↑ ↓  Navigate     ·     Enter  Open     ·     Esc  Close"));
    }
}

bool QuickOpenNoteDialog::eventFilter(QObject *watched, QEvent *event) {
    if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
        auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier) {
            key->accept();
            if (event->type() == QEvent::KeyPress) reject();
            return true;
        }
        if (watched == _search && key->modifiers() == Qt::NoModifier &&
            (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down ||
             key->key() == Qt::Key_PageUp || key->key() == Qt::Key_PageDown)) {
            if (event->type() == QEvent::KeyPress && _results->count() != 0) {
                QCoreApplication::sendEvent(_results, event);
            }
            key->accept();
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void QuickOpenNoteDialog::openResult(const QListWidgetItem *item) {
    if (item == nullptr) return;
    _noteId = item->data(NoteIdRole).toInt();
    _newNoteTitle = item->data(NewNoteTitleRole).toString();
    accept();
}
