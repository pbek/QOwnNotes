#include "urlhandler.h"

#include <QDesktopServices>
#include <QFileInfo>

#include "entities/note.h"
#include "entities/notefolder.h"
#include "entities/notesubfolder.h"
#include "mainwindow.h"
#include "services/nextclouddeckservice.h"
#include "utils/gui.h"
#include "utils/misc.h"
#include "widgets/navigationwidget.h"
#include "widgets/notesubfoldertree.h"
#include "widgets/qownnotesmarkdowntextedit.h"

UrlHandler::UrlHandler() = default;

bool UrlHandler::isUrlSchemeLocal(const QUrl &url) {
    const QString scheme = url.scheme();
    return scheme == QLatin1String("note") || scheme == QLatin1String("noteid") ||
           scheme == QLatin1String("task") || scheme == QLatin1String("checkbox") ||
           scheme == QStringLiteral("deck") || scheme == QStringLiteral("wikilink") ||
           (scheme == QLatin1String("file") && Note::fileUrlIsNoteInCurrentNoteFolder(url));
}

void UrlHandler::openUrl(QString urlString, const bool openInNewTab) {
    /* examples:
     * - <note://MyNote> opens the note "MyNote"
     * - <note://my-note-with-spaces-in-the-name> opens the note "My Note with
     * spaces in the name"
     * - <https://www.qownnotes.org> opens the web page
     * - <file:///path/to/my/note/folder/subfolder/My%20note.pdf> opens the note
     * "My note" in the subfolder "subfolder"
     * - <file:///path/to/my/file/QOwnNotes.pdf> opens the file
     * "/path/to/my/file/QOwnNotes.pdf" if the operating system supports that
     * handler
     */
    if (urlString.isEmpty()) {
        return;
    }

    // Handle wikilink: scheme early - it uses "wikilink:target" (no double slash)
    // so isValidUrl() would wrongly classify it as invalid and try to treat it
    // as a relative filename, producing a bogus file:// URL.
    if (urlString.startsWith(QStringLiteral("wikilink:"))) {
        handleWikiLinkUrl(urlString, openInNewTab);
        return;
    }

    bool urlWasNotValid = !QOwnNotesMarkdownTextEdit::isValidUrl(urlString);
    QString fragment;
    if (urlWasNotValid) {
        fragment = Note::getURLFragmentFromFileName(urlString);
        urlString =
            MainWindow::instance()->getCurrentNote().getFileURLFromFileName(urlString, true);
    } else {
        fragment = QUrl(urlString).fragment();
    }

    QUrl url = QUrl(urlString);
    const bool isExistingNoteFileUrl = Note::fileUrlIsExistingNoteInCurrentNoteFolder(url);
    const bool isNoteFileUrl = Note::fileUrlIsNoteInCurrentNoteFolder(url);
    const QString scheme = url.scheme();

    if (urlString.startsWith(QStringLiteral("file://..")) && !isExistingNoteFileUrl) {
        handleFileUrl(urlString);
    } else if (urlString.startsWith(QStringLiteral("file://attachments"))) {
        handleFileAttachmentUrl(urlString);
    } else if (scheme == QStringLiteral("noteid")) {
        handleNoteIdUrl(urlString, openInNewTab);
    } else if (scheme == QStringLiteral("wikilink")) {
        handleWikiLinkUrl(urlString, openInNewTab);
    } else if (scheme == QStringLiteral("note") || isNoteFileUrl) {
        handleNoteUrl(urlString, fragment, openInNewTab);
    } else if (scheme == QStringLiteral("task")) {
        MainWindow::instance()->openTodoDialog(url.host());
    } else if (scheme == QStringLiteral("deck")) {
        // We currently don't need that
    } else if (scheme == QStringLiteral("checkbox")) {
        handleCheckboxUrl(urlString);
    } else if (scheme == QStringLiteral("file")) {
        const auto fileUrl = localFileUrlForDesktopOpen(urlString);
        auto res = QDesktopServices::openUrl(fileUrl);
        if (!res) {
            qWarning() << "Failed to open local file url" << fileUrl << urlString;
        }
    } else if ((scheme == QStringLiteral("http") || scheme == QStringLiteral("https")) &&
               NextcloudDeckService::isCardUrl(urlString)) {
        qDebug() << __func__ << "Nextcloud Deck URL found, urlString: " << urlString;
        handleNextcloudDeckUrl(urlString);
    }
}

namespace {
struct UrlWikiLinkParts {
    QString heading;
    QString subfolderPath;
    QString noteName;
};

static UrlWikiLinkParts parseUrlWikiLinkParts(QString target) {
    UrlWikiLinkParts parts;
    const int hashPos = target.indexOf(QChar('#'));
    if (hashPos >= 0) {
        parts.heading = target.mid(hashPos + 1).trimmed();
        target = target.left(hashPos).trimmed();
    }

    target = Utils::Misc::removeIfStartsWith(target, QStringLiteral("/"));
    const int slashPos = target.lastIndexOf(QChar('/'));
    if (slashPos >= 0) {
        parts.subfolderPath = target.left(slashPos).trimmed();
        parts.noteName = target.mid(slashPos + 1).trimmed();
    } else {
        parts.noteName = target.trimmed();
    }

    return parts;
}

void jumpToNoteHeading(MainWindow *window, const QString &heading) {
    if (heading.isEmpty()) {
        return;
    }
    const auto nodes = NavigationWidget::parseDocument(window->activeNoteTextEdit()->document());
    const QString label = heading.simplified();
    int fallback = -1;
    for (const auto &node : nodes) {
        if (node.text.compare(label, Qt::CaseInsensitive) == 0 ||
            Note::wikiHeadingLabel(node.text).compare(label, Qt::CaseInsensitive) == 0) {
            window->onNavigationWidgetPositionClicked(node.pos);
            return;
        }
        // Preserve existing links that use only part of the heading.
        if (fallback < 0 && node.text.contains(heading)) {
            fallback = node.pos;
        }
    }
    if (fallback >= 0) {
        window->onNavigationWidgetPositionClicked(fallback);
    }
}
}    // namespace

void UrlHandler::openNoteEmbed(const QString &target, bool openInNewTab) {
    auto *window = MainWindow::instance();
    if (window == nullptr) {
        return;
    }

    const QString linkTarget = target.section(QLatin1Char('|'), 0, 0).trimmed();
    const Note source =
        Note::resolveNoteEmbed(linkTarget, window->getCurrentNote().getNoteSubFolderId());
    if (!source.isFetched()) {
        return;
    }

    if (openInNewTab) {
        window->openNoteInTab(source, true);
    } else {
        window->setCurrentNote(source);
    }
    jumpToNoteHeading(window, parseUrlWikiLinkParts(linkTarget).heading);
}

void UrlHandler::handleWikiLinkUrl(const QString &urlString, bool openInNewTab) {
    if (!Note::isWikiLinkSupportEnabled()) {
        return;
    }

    // Extract the target by stripping the scheme prefix and percent-decoding.
    // Using QUrl::host() is avoided because Qt normalises the host to lowercase,
    // which would corrupt note names that have uppercase letters.
    // Use "wikilink:" (no double-slash) so Qt treats the rest as a URL path
    // rather than an authority/host. The authority form "wikilink://name"
    // causes Qt to parse the note name as a hostname, applying hostname
    // validation (no spaces) and lowercasing, which corrupts note names.
    static const QString scheme = QStringLiteral("wikilink:");
    const QString rawTarget =
        urlString.startsWith(scheme) ? urlString.mid(scheme.length()) : urlString;
    const QString target = QUrl::fromPercentEncoding(rawTarget.toUtf8());

    auto mw = MainWindow::instance();
    const Note currentNote = mw->getCurrentNote();
    const Note resolvedNote = Note::resolveWikiLink(target, currentNote.getNoteSubFolderId());

    if (resolvedNote.isFetched()) {
        if (openInNewTab) {
            mw->openNoteInTab(resolvedNote, true);
        } else {
            mw->setCurrentNote(resolvedNote);
        }

        jumpToNoteHeading(mw, parseUrlWikiLinkParts(target).heading);
        return;
    }

    const UrlWikiLinkParts parts = parseUrlWikiLinkParts(target);
    if (parts.noteName.isEmpty()) {
        return;
    }

    // Wiki links come from note text, so never create notes or subfolders
    // outside the note folder
    const QString relativeTargetPath = parts.subfolderPath.isEmpty()
                                           ? parts.noteName
                                           : parts.subfolderPath + QChar('/') + parts.noteName;
    if (!Utils::Misc::isSafeRelativePath(relativeTargetPath)) {
        qWarning() << __func__ << " - Refusing to create note outside of the note folder:"
                   << relativeTargetPath;
        return;
    }

    QString prompt = QObject::tr("Note '%1' does not exist. Create it?").arg(parts.noteName);
    if (!parts.subfolderPath.isEmpty()) {
        prompt = QObject::tr("Note '%1' does not exist in '%2'. Create it?")
                     .arg(parts.noteName, parts.subfolderPath);
    }

    if (Utils::Gui::questionNoSkipOverride(nullptr, QObject::tr("Note was not found"), prompt,
                                           QStringLiteral("open-wikilink-create-note")) !=
        QMessageBox::Yes) {
        return;
    }

    NoteSubFolder targetSubFolder = currentNote.getNoteSubFolder();
    const QString targetDirectory = parts.subfolderPath.isEmpty()
                                        ? targetSubFolder.fullPath()
                                        : Note::getFullFilePathForFile(parts.subfolderPath);
    if (!Utils::Misc::isPathInDirectory(targetDirectory, Note::getFullFilePathForFile(QString()))) {
        return;
    }
    if (!parts.subfolderPath.isEmpty()) {
        targetSubFolder = NoteSubFolder::fetchByPathData(parts.subfolderPath, QStringLiteral("/"));

        if (!targetSubFolder.isFetched()) {
            NoteSubFolder parentSubFolder;
            for (const QString &folderName : parts.subfolderPath.split(QChar('/'),
#if QT_VERSION < QT_VERSION_CHECK(5, 15, 0)
                                                                       QString::SkipEmptyParts)) {
#else
                                                                       Qt::SkipEmptyParts)) {
#endif
                NoteSubFolder next =
                    NoteSubFolder::fetchByNameAndParentId(folderName, parentSubFolder.getId());
                if (!next.isFetched()) {
                    next.setName(folderName);
                    next.setParentId(parentSubFolder.getId());
                    next.store();
                }
                parentSubFolder = next;
            }
            targetSubFolder = parentSubFolder;
        }

        if (targetSubFolder.isFetched()) {
            mw->noteSubFolderTree()->reset();
            mw->jumpToNoteSubFolder(targetSubFolder.getId());
        }
    }

    if (targetSubFolder.isFetched()) {
        targetSubFolder.setAsActive();
    }

    mw->createNewNote(parts.noteName, false);
}

void UrlHandler::handleNextcloudDeckUrl(const QString &urlString) {
    // Parse the card ID directly from the URL path to avoid requiring
    // a pre-configured board ID that exactly matches the URL
    const int boardId = NextcloudDeckService::parseBoardIdFromUrlDirectly(urlString);
    auto cardId = NextcloudDeckService::parseCardIdFromUrlDirectly(urlString);
    qDebug() << __func__ << "boardId: " << boardId << "cardId: " << cardId;

    if (cardId > 0) {
        // Open the Nextcloud Deck dialog with the cardId.
        // We do not require isEnabled() here because the user explicitly clicked
        // a Deck link and we should honour that regardless of whether the Deck
        // integration is fully configured for card creation.
        MainWindow::instance()->openNextcloudDeckDialog(cardId, boardId);
    }
}

void UrlHandler::handleNoteIdUrl(const QString &urlString, bool openInNewTab) {
    static const QRegularExpression re(QStringLiteral(R"(^noteid:\/\/(\d+)$)"));
    QRegularExpressionMatch match = re.match(urlString);

    if (match.hasMatch()) {
        int noteId = match.captured(1).toInt();
        Note note = Note::fetch(noteId);
        if (note.isFetched()) {
            auto mw = MainWindow::instance();
            if (openInNewTab) {
                mw->openNoteInTab(note, true);
            } else {
                // set current note
                mw->setCurrentNote(std::move(note));
            }
        }
    } else {
        qWarning() << "NoteIdUrlHandler malformed url: " << urlString;
    }
}

void UrlHandler::handleNoteUrl(const QString &urlString, const QString &fragment,
                               bool openInNewTab) {
    qDebug() << __func__ << " - urlString:" << urlString << " - openInNewTab:" << openInNewTab;

    Note note;
    const QUrl url(urlString);
    auto mw = MainWindow::instance();
    const auto &currentNote = mw->getCurrentNote();

    const bool isNoteFileUrl = Note::fileUrlIsNoteInCurrentNoteFolder(url);

    if (isNoteFileUrl) {
        note = Note::fetchByFileUrl(url);
    } else {
        // try to fetch a note from the url string
        note = Note::fetchByUrlString(urlString);
    }

    // does this note really exist?
    if (note.isFetched()) {
        qDebug() << __func__ << " - note fetched, isFetched:" << note.isFetched()
                 << " - openInNewTab:" << openInNewTab;
        if (openInNewTab) {
            // open note in a new tab
            qDebug() << __func__ << " - calling openNoteInTab";
            mw->openNoteInTab(note, true);
        } else {
            // set current note
            mw->setCurrentNote(std::move(note));
        }

        // Jump to the Markdown heading in the note that is represented by the url fragment
        jumpToNoteHeading(mw, fragment);
    } else {
        QString fileName;
        QUrl filePath;

        if (!isNoteFileUrl) {
            // if the name of the linked note only consists of numbers we cannot
            // use host() to get the filename, it would get converted to an
            // ip-address
            static const QRegularExpression re(QStringLiteral(R"(^\w+:\/\/(\d+)$)"));
            QRegularExpressionMatch match = re.match(urlString);
            fileName = match.hasMatch() ? match.captured(1) : url.host();

            // try to generate a useful title for the note
            fileName = Utils::Misc::toStartCase(
                fileName.replace(QStringLiteral("_"), QStringLiteral(" ")));
        } else {
            fileName = url.fileName();
            filePath = url.adjusted(QUrl::RemoveFilename);
        }

        // remove file extension
        QFileInfo fileInfo(fileName);
        fileName = fileInfo.baseName();
        QString relativeFilePath = Note::fileUrlInCurrentNoteFolderToRelativePath(filePath);
        QString currentNoteRelativeSubFolderPath = currentNote.getNoteSubFolder().relativePath();

        // remove the current relative sub-folder path from the relative path
        // of the future note to be able to create the correct path afterward
        if (!currentNoteRelativeSubFolderPath.isEmpty()) {
            relativeFilePath.remove(QRegularExpression(
                "^" + QRegularExpression::escape(currentNoteRelativeSubFolderPath) + "\\/"));
        }

        // Open attachments with extensions that are used for notes externally.
        // "media" is the same kind of resource folder as "attachments".
        static const QRegularExpression resourceFolderRe(
            QStringLiteral(R"(^(attachments|media)(\/|$))"));
        if (relativeFilePath.contains(resourceFolderRe)) {
            if (QDesktopServices::openUrl(url)) {
                return;
            }
        }

        if (!relativeFilePath.isEmpty() && !NoteFolder::isCurrentHasSubfolders()) {
            Utils::Gui::warning(nullptr, QObject::tr("Note was not found"),
                                QObject::tr("Could not find note.<br />Unable to automatically "
                                            "create note at location, because subfolders are "
                                            "disabled for the current note folder."),
                                "cannot-create-note-not-has-subfolders");
            return;
        }

        QString promptQuestion;

        if (relativeFilePath.isEmpty()) {
            promptQuestion = QObject::tr(
                                 "Note was not found, create new note "
                                 "<strong>%1</strong>?")
                                 .arg(fileName);
        } else {
            promptQuestion = QObject::tr(
                                 "Note was not found, create new note "
                                 "<strong>%1</strong> at path <strong>%2</strong>?")
                                 .arg(fileName, relativeFilePath);
        }

        // ask if we want to create a new note if note wasn't found
        if (Utils::Gui::questionNoSkipOverride(
                nullptr, QObject::tr("Note was not found"), promptQuestion,
                QStringLiteral("open-url-create-note")) == QMessageBox::Yes) {
            NoteSubFolder noteSubFolder = currentNote.getNoteSubFolder();
            bool subFolderCreationFailed(false);

            if (!relativeFilePath.isEmpty()) {
                for (const QString &folderName : relativeFilePath.split("/")) {
                    if (folderName.isEmpty()) {
                        break;
                    }

                    NoteSubFolder subFolder =
                        NoteSubFolder::fetchByNameAndParentId(folderName, noteSubFolder.getId());
                    if (!subFolder.isFetched()) {
                        mw->createNewNoteSubFolder(folderName);
                        noteSubFolder = NoteSubFolder::fetchByNameAndParentId(
                            folderName, noteSubFolder.getId());
                        if (!noteSubFolder.isFetched()) {
                            qWarning() << "Failed to create subfolder: " << folderName
                                       << "when attempting to create path: " << relativeFilePath;
                            subFolderCreationFailed = true;
                            break;
                        }
                    } else {
                        noteSubFolder = subFolder;
                    }

                    noteSubFolder.setAsActive();
                }
            }

            if (!subFolderCreationFailed) {
                if (!relativeFilePath.isEmpty()) {
                    mw->noteSubFolderTree()->reset();
                    mw->jumpToNoteSubFolder(noteSubFolder.getId());
                }
                mw->createNewNote(fileName, false);
            } else {
                Utils::Gui::warning(nullptr, QObject::tr("Failed to create note"),
                                    QObject::tr("Note creation failed"), "note-create-failed");
            }
            return;
        }
    }
}

/**
 * Handles a checkbox:// url
 *
 * @param urlString
 */
void UrlHandler::handleCheckboxUrl(const QString &urlString) {
    auto mw = MainWindow::instance();

    // Check if read-only mode is enabled and allow to get out of it
    if (!(mw && mw->doNoteEditingCheck())) {
        return;
    }

    const auto text = mw->noteTextEdit()->toPlainText();
    const QUrl url(urlString);

    int index = url.host().mid(1).toInt();
    static const QRegularExpression re(R"((^|\n)\s*[-*+]\s\[([xX ]?)\])",
                                       QRegularExpression::CaseInsensitiveOption);
    int pos = 0;
    while (true) {
        QRegularExpressionMatch match;
        pos = text.indexOf(re, pos, &match);
        if (pos == -1)    // not found
            return;
        auto cursor = mw->noteTextEdit()->textCursor();
        int matchedLength = match.capturedLength();
        qDebug() << __func__ << "match.capturedLength(): " << match.capturedLength();
        cursor.setPosition(pos + match.capturedLength() - 1);
        if (cursor.block().userState() == MarkdownHighlighter::HighlighterState::List) {
            if (index == 0) {
                auto ch = match.captured(2);
                if (ch.isEmpty())
                    cursor.insertText(QStringLiteral("x"));
                else {
                    cursor.movePosition(QTextCursor::PreviousCharacter, QTextCursor::KeepAnchor);
                    cursor.insertText(ch == QStringLiteral(" ") ? QStringLiteral("x")
                                                                : QStringLiteral(" "));
                }

                // refresh instantly
                mw->refreshNotePreview();
                break;
            }
            --index;
        }
        pos += matchedLength;
    }
}

void UrlHandler::handleFileUrl(QString urlString) {
    QString windowsSlash = QString();

#ifdef Q_OS_WIN32
    // we need another slash for Windows
    windowsSlash = QStringLiteral("/");
#endif

    urlString.replace(QLatin1String("file://.."), QStringLiteral("file://") + windowsSlash +
                                                      NoteFolder::currentLocalPath() +
                                                      QStringLiteral("/.."));

    QDesktopServices::openUrl(QUrl(urlString));
}

void UrlHandler::handleFileAttachmentUrl(QString urlString) {
    QString windowsSlash = QString();

#ifdef Q_OS_WIN32
    // we need another slash for Windows
    windowsSlash = QStringLiteral("/");
#endif

    urlString.replace(QLatin1String("file://attachments"),
                      QStringLiteral("file://") + windowsSlash + NoteFolder::currentLocalPath() +
                          QStringLiteral("/attachments"));

    QDesktopServices::openUrl(QUrl(urlString));
}
