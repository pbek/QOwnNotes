#include "entities/note.h"

#include <botanwrapper.h>
#include <services/cloudservice.h>
#include <services/scriptingservice.h>
#include <utils/gui.h>
#include <utils/misc.h>
#include <utils/notefrontmatter.h>
#include <utils/schema.h>
#include <utils/startuptiming.h>

#include <QApplication>
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QHash>
#include <QImageReader>
#include <QImageWriter>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QQueue>
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#include <QRegularExpressionMatchIterator>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlRecord>
#include <QTemporaryFile>
#include <QTextBoundaryFinder>
#include <QTextDocumentFragment>
#include <QThread>
#include <QUrl>
#include <QXmlStreamReader>
#include <QtConcurrent/QtConcurrentRun>
#include <QtEndian>
#include <algorithm>
#include <atomic>
#include <utility>

#include "api/noteapi.h"
#include "cloudconnection.h"
#include "dialogs/textdiffdialog.h"
#include "entities/bookmark.h"
#include "entities/commandsnippet.h"
#include "helpers/codetohtmlconverter.h"
#include "libraries/md4c/src/md4c-html.h"
#include "libraries/md4c/src/md4c.h"
#include "libraries/simplecrypt/simplecrypt.h"
#include "mainwindow.h"
#include "notefolder.h"
#include "notesubfolder.h"
#include "services/settingsservice.h"
#include "tag.h"
#include "trashitem.h"
#include "utils/callouts.h"
#include "utils/urlhandler.h"

#ifdef Q_OS_WIN32
// for restoreCreatedDate()
#include <windows.h>
#endif

Note::Note()
    : _id{0},
      _noteSubFolderId{0},
      _cryptoKey{0},
      _fileSize{0},
      _shareId{0},
      _sharePermissions{0},
      _hasDirtyData{false} {}

namespace {
void copyNoteResource(const QString &sourceDirectory, const QString &destinationDirectory,
                      const QString &fileName) {
    // Resource names come from note text, so they must stay inside their folders
    if (!Utils::Misc::isSafeRelativePath(fileName)) {
        return;
    }

    QFile resourceFile(sourceDirectory + QDir::separator() + fileName);
    const QString destination = destinationDirectory + QDir::separator() + fileName;
    if (resourceFile.exists() &&
        Utils::Misc::isPathInDirectory(resourceFile.fileName(), sourceDirectory) &&
        QDir().mkpath(destinationDirectory) &&
        Utils::Misc::isPathInDirectory(destination, destinationDirectory)) {
        QDir().mkpath(QFileInfo(destination).path());
        resourceFile.copy(destination);
    }
}

struct WikiLinkParts {
    QString rawTarget;
    QString resolvedTarget;
    QString displayText;
    QString heading;
    QString subfolderPath;
    QString noteName;
    bool rootRelative = false;
};

// Changes to the index can change both the contents and resolution of an embed.
// Only previews that actually contain embeds need to consult this revision.
static std::atomic<quint64> noteIndexRevision{0};

struct ParsedWikiLink {
    QString fullMatch;
    int start = -1;
    int length = 0;
    WikiLinkParts parts;
};

struct NoteEncryptionEnvelope {
    bool isV2 = false;
    QString cipherText;
    QString kdf;
    QString cipher;
    QString salt;
    QString nonce;
    QString mac;
    size_t iterations = 0;
};

constexpr int NoteEncryptionVersion = 2;
constexpr int NoteEncryptionSaltBytes = 32;
constexpr int NoteEncryptionNonceBytes = 16;
constexpr size_t NoteEncryptionKdfIterations = 300000;
const auto NoteEncryptionKdf = QStringLiteral("PBKDF2-HMAC-SHA1");
const auto NoteEncryptionCipher = QStringLiteral("AES-256-CBC-PKCS7-HMAC-SHA1");

static const QRegularExpression &wikiLinkRegex() {
    static const QRegularExpression regex(QStringLiteral(R"(\[\[([^\[\]]+?)\]\])"));
    return regex;
}

// The address of a link to a file in the media or attachments folder
struct FileLink {
    int start;
    int folderLength;    // Length of the part before the file name, like "../media/"
    QString fileName;
    QVector<int> brackets;    // The brackets in the label that have to be escaped
};

// Replaces code, HTML tags and addresses that contain other links by "x", so that no links are
// found in them. Adds the position of the address of each Markdown link to "addresses".
static QString maskNonLinks(QString text, QSet<int> &addresses, int offset = 0,
                            unsigned int parserFlags = 0) {
    // Escaped characters like "\[" don't start or end a link. "\`" can end code.
    static const QRegularExpression escapedRegex(QStringLiteral(R"(\\[!-/:-@\[-_{-~])"));
    text.replace(escapedRegex, QStringLiteral("xx"));

    // With one byte for each character, MD4C returns the positions in the text. It returns copies
    // of addresses with a "&" or "\". Text like "[Anna]: ![map](media/map.png)" or a footnote would
    // be a link definition without the "x" after "[Anna]".
    QByteArray markdown(text.size(), '%');
    for (int i = 0; i < text.size(); ++i) {
        const QChar character = text.at(i);
        if (character == QChar('&') ||
            (character == QChar('\\') && text.mid(i + 1, 1) != QLatin1String("`")) ||
            (character == QChar(':') && i > 0 && text.at(i - 1) == QChar(']'))) {
            markdown[i] = 'x';
        } else if (character.unicode() < 128) {
            markdown[i] = char(character.unicode());
        }
    }

    struct Scan {
        QString &text;
        const QByteArray &markdown;
        QSet<int> &addresses;
        const int offset;
        QString html;
        bool inCodeBlock;

        // Returns -1 for text of MD4C itself, like a line break
        int position(const MD_CHAR *part) const {
            const auto start = quintptr(part) - quintptr(markdown.constData());
            return start < quintptr(markdown.size()) ? int(start) : -1;
        }

        void mask(int start, int size) {
            std::fill_n(text.begin() + start, size, QLatin1Char('x'));
        }

        void maskAddress(const MD_ATTRIBUTE &address, bool isTitle) {
            const int start = position(address.text);
            if (start < 0) {
                return;
            }

            addresses.insert(offset + start);
            // In "[3](](attachments/3.pdf)" for a file called "3](", the address isn't one
            static const QRegularExpression linkRegex(QStringLiteral(R"(([/?]|^mailto:).*\]\()"));
            const QString part = text.mid(start, int(address.size));
            if (isTitle ? part.contains(QLatin1String("](")) : part.contains(linkRegex)) {
                mask(start, int(address.size));
            }
        }
    } scan{text, markdown, addresses, offset, QString(text.size(), QChar(' ')), false};
    MD_PARSER parser{};
    parser.flags = MD_DIALECT_GITHUB | parserFlags;
    parser.enter_block = [](MD_BLOCKTYPE type, void *, void *data) {
        static_cast<Scan *>(data)->inCodeBlock = type == MD_BLOCK_CODE;
        return 0;
    };
    parser.leave_block = [](MD_BLOCKTYPE, void *, void *data) {
        static_cast<Scan *>(data)->inCodeBlock = false;
        return 0;
    };
    parser.enter_span = [](MD_SPANTYPE type, void *detail, void *data) {
        // This includes autolinks like "<https://example.com/?q=[text](media/map.png)>"
        auto &scan = *static_cast<Scan *>(data);
        if (type == MD_SPAN_A) {
            scan.maskAddress(static_cast<MD_SPAN_A_DETAIL *>(detail)->href, false);
            scan.maskAddress(static_cast<MD_SPAN_A_DETAIL *>(detail)->title, true);
        } else if (type == MD_SPAN_IMG) {
            scan.maskAddress(static_cast<MD_SPAN_IMG_DETAIL *>(detail)->src, false);
            scan.maskAddress(static_cast<MD_SPAN_IMG_DETAIL *>(detail)->title, true);
        }
        return 0;
    };
    parser.leave_span = [](MD_SPANTYPE, void *, void *) { return 0; };
    parser.text = [](MD_TEXTTYPE type, const MD_CHAR *chunk, MD_SIZE size, void *data) {
        auto &scan = *static_cast<Scan *>(data);
        const int start = scan.position(chunk);
        if (start < 0) {
            return 0;
        }

        const QString part = scan.text.mid(start, int(size));
        if (type == MD_TEXT_HTML) {
            scan.html.replace(start, int(size), part);
        }

        if (type == MD_TEXT_HTML || (type == MD_TEXT_CODE && scan.inCodeBlock)) {
            // Links in HTML blocks and indented code can be clicked in the editor
            scan.text.replace(
                start, int(size),
                maskNonLinks(part, scan.addresses, scan.offset + start, MD_FLAG_NOHTML));
        } else if (type == MD_TEXT_CODE || type == MD_TEXT_FENCED_CODE) {
            scan.mask(start, int(size));
        }
        return 0;
    };
    md_parse(markdown.constData(), MD_SIZE(markdown.size()), &parser, &scan);

    static const QRegularExpression tagRegex(
        QStringLiteral(R"(<[a-zA-Z](?:[^>"']++|"[^"]*+"|'[^']*+')*+>)"));
    // Addresses of link definitions like "[site]: https://example.com/?q=[text](media/map.png)"
    static const QRegularExpression definitionRegex(
        QStringLiteral(R"(\[[^\[\]\n]+\]:\s*<?(\w+://|mailto:)[^\s<>|]*=!?\[[^\s\]]*\]\([^\s)]+)"));
    for (auto i : {tagRegex.globalMatch(scan.html), definitionRegex.globalMatch(QString(text))}) {
        while (i.hasNext()) {
            const auto match = i.next();
            scan.mask(int(match.capturedStart()), int(match.capturedLength()));
        }
    }
    return text;
}

// Checks if a link leads to the folder. After a move, "notePaths" are the old and the new folder of
// the note.
static bool leadsToFolder(const QString &linkPath, const QString &fileName, const QDir &folder,
                          const QStringList &notePaths) {
    for (const QString &notePath : notePaths) {
        const QDir linkedFolder(QDir::cleanPath(QDir(notePath).filePath(linkPath)));
        if (linkedFolder.exists(fileName)) {
            return linkedFolder == folder;
        }
    }

    // Also find links with a wrong number of "../" to files in the folder
    static const QRegularExpression parentRegex(QStringLiteral(R"(^(/?|\.\./(.*/)?)\w+$)"));
    const QDir linkedFolder(QDir::cleanPath(QDir(notePaths.first()).filePath(linkPath)));
    return linkedFolder == folder ||
           (folder.exists(fileName) && QDir::cleanPath(linkPath).contains(parentRegex));
}

// Returns the end of the link with its "](" at "pos", or -1 if it leads nowhere. In the label
// "[contract.v3](signed).pdf" of an inserted file, "](signed)" is only a part of the file name.
static int findLinkEnd(const QString &text, const QString &maskedText, int pos,
                       const QStringList &notePaths) {
    // An address with "<" and ">", a title or an address with pairs of parentheses. All can have a
    // "]" in them, like "https://example.com/?tags[]=a", but no "]("
    static const QRegularExpression linkRegex(
        QStringLiteral(
            R"(\G\]\(((?:[^()<\]\s]++|<(?:[^<>\]\n]++|%1)*+>|[ \t]"(?:[^"\]\n]++|%1)*+"|)"
            R"([^()\]\n]|%1|(\((?:[^()\]\n]|%1|(?2))*+\)))*+)(?:[^)\]\n]++|%1)*+\))")
            .arg(QStringLiteral(R"(\](?!\())")));
    // The "<" and ">" of an address and its title
    static const QRegularExpression titleRegex(
        QStringLiteral(R"re(^<|>[^>]*$|[ \t]+(["'].*|\([^()]*\))$)re"));
    static const QRegularExpression addressRegex(QStringLiteral(R"(^#|/|^\w+:|\.md(#|$))"));
    const auto match = linkRegex.match(maskedText, pos);
    if (!match.hasMatch()) {
        return -1;
    }

    const QString address = text.mid(int(match.capturedStart(1)), int(match.capturedLength(1)))
                                .trimmed()
                                .remove(titleRegex);
    bool isLink = address.contains(addressRegex);
    // Links to files can have a position like "contract.pdf#page=2"
    for (const QString &part : {address, address.section(QChar('#'), 0, 0)}) {
        const QString path = QUrl::fromPercentEncoding(part.toUtf8());
        for (const QString &notePath : notePaths) {
            isLink = isLink || QFileInfo(QDir(notePath), path).isFile();
        }
    }
    return isLink ? int(match.capturedEnd()) : -1;
}

// Finds the links to files in the media or attachments folder, like "](../media/map.png)". Links to
// websites are left out, even with "media/" in their address.
static QVector<FileLink> findFileLinks(const QString &text, const QString &folderName,
                                       const QStringList &notePaths) {
    // Paths can contain pairs of parentheses, like "map (1).png". The folder of
    // "media/media/map.png" is the first "media/". On Windows, "//example.com/media/" would be a
    // folder on another computer. An address as long as an embedded picture,
    // "data:image/png;base64,...", would stop the search for all links behind it.
    const QRegularExpression linkRegex(
        QStringLiteral(
            R"(\]\((?![^()\n]{10000})[ \t]*+<?+(?!//|(?!file:)\w+://)((?:(?![ \t]["'])[^()\n]|%2)*(?<![/(<\s]%1/)%1/))"
            R"((?=((?:[^()\n]|%2)++(?=\))|[^)\n]++)\)))")
            .arg(folderName, QStringLiteral(R"(\([^()\n]*\))")));
    // The end of an address like <media/map.png>, a position like "#page=2" or a title
    static const QRegularExpression endRegex(
        QStringLiteral(R"((#[^.\s>]*)?>?([ \t]+(".*"|'.*'))?[ \t]*$)"));
    const QDir folder(NoteFolder::currentLocalPath() + QChar('/') + folderName);
    QVector<FileLink> links;
    QSet<int> addresses;
    const QString maskedText = maskNonLinks(text, addresses);
    QRegularExpressionMatchIterator i = linkRegex.globalMatch(maskedText);

    int pos = 0;
    int openBrackets = 0;
    int linkEnd = 0;    // The end of the last link to something else in the line
    int pathEnd = 0;    // The same for a link with a "/", which can't be in a file name
    bool hasImage = false;

    while (i.hasNext()) {
        const QRegularExpressionMatch match = i.next();
        const int labelEnd = int(match.capturedStart());
        // Text like "](media/map.png)" is only a link after an open "[" in the same line
        for (; pos < labelEnd; ++pos) {
            if (text.at(pos) == QChar('\n')) {
                openBrackets = 0;
                linkEnd = pathEnd = pos + 1;
                hasImage = false;
            } else if (maskedText.at(pos) == QChar('[')) {
                ++openBrackets;
            } else if (maskedText.at(pos) == QChar(']') && maskedText.at(pos + 1) == QChar('(')) {
                const int end = findLinkEnd(text, maskedText, pos, notePaths);
                if (end >= 0) {
                    openBrackets = qMax(0, openBrackets - 1);
                    linkEnd = end;
                    pathEnd = text.mid(pos, end - pos).contains(QChar('/')) ? end : pathEnd;
                }
            }
            hasImage |= text.at(pos) == QChar('!') && text.at(pos + 1) == QChar('[');
        }
        // Plain links to media files are only updated after a "![" in the same line, as before.
        // Without this, links that worked after a move would break.
        if (folderName == QLatin1String("media") && !hasImage) {
            continue;
        }

        const int start = int(match.capturedStart(1));
        const int folderLength = int(match.capturedLength(1));
        QString path = text.mid(start, folderLength);
        // The old link setting gave "file%3A//media/", which can't be opened
        path.replace(QLatin1String("file%3A"), QLatin1String("file:"));
        path = path.startsWith(QLatin1String("file://"))
                   ? QUrl(UrlHandler::expandRelativeFileUrl(path)).toLocalFile()
                   : QUrl::fromPercentEncoding(path.toUtf8());
        QString name = text.mid(int(match.capturedStart(2)), int(match.capturedLength(2)));
        const QString fullName = QDir::cleanPath(QUrl::fromPercentEncoding(name.toUtf8()));
        name.remove(endRegex);
        QString fileName = QDir::cleanPath(QUrl::fromPercentEncoding(name.toUtf8()));
        // The "#" in "C#" doesn't start a position
        if (!folder.exists(fileName) && folder.exists(fullName)) {
            fileName = fullName;
        }
        if (!leadsToFolder(path, fileName, folder, notePaths)) {
            continue;
        }

        QVector<int> brackets;
        if (!addresses.contains(start)) {
            // The label of an inserted file starts like the name of the stored file, "contract.pdf"
            // or "contract-1.pdf". Longer names are cut when a file is inserted.
            static const QRegularExpression numberRegex(QStringLiteral(R"((-\d+)?$)"));
            const QString baseName = fileName.section(QChar('.'), 0, 0);
            const QString number = numberRegex.match(baseName).captured();
            const QString suffix = fileName.mid(baseName.size());
            const QString namePattern =
                QStringLiteral(R"(\[%1(?:%2)?%3)")
                    .arg(QRegularExpression::escape(baseName.chopped(number.size())),
                         QRegularExpression::escape(number),
                         baseName.size() < 200 ? QStringLiteral(R"((?=\.|$))") : QString());
            const QString label = maskedText.mid(pathEnd, labelEnd - pathEnd);
            // The text "[contract.pdf [1]][doc]" or "[contract.pdf]" can be in front of the name
            const QRegularExpression nameRegex(
                namePattern + QStringLiteral(R"((?![^\[\]]*(?:\[[^\[\]]*\][^\[\]]*)*+\](?!\()))"));
            int nameStart = int(label.indexOf(nameRegex, linkEnd - pathEnd)) + 1;
            QRegularExpressionMatch nameMatch;
            if (nameStart == 0) {
                // "[contract.v3](trip.md).pdf" and "[contract.pdf](#2)" can be file names, too, but
                // "[contract.pdf](trip.md)" is a link
                const QRegularExpression linkRegex(namePattern +
                                                   QStringLiteral(R"((%1\]\((?!#|[^()]*\)%1$))?)")
                                                       .arg(QRegularExpression::escape(suffix)));
                nameStart = int(label.lastIndexOf(linkRegex, -1, &nameMatch)) + 1;
            }
            // Behind a link, "[trip](trip.md) and contract.pdf](contract.pdf)" only counts because
            // of the file name
            const bool isBehindLink = linkEnd > 0 && text.at(linkEnd - 1) == QChar(')');
            if (openBrackets == 0 && nameStart == 0 &&
                !(isBehindLink && label.endsWith(fileName))) {
                continue;
            }

            // In another label, only the last "](" has to be escaped
            if (nameStart == 0 || nameMatch.capturedLength(1) > 0) {
                const int lastLink = int(label.lastIndexOf(QLatin1String("](")));
                nameStart =
                    pathEnd + lastLink < linkEnd
                        ? int(label.size())
                        : qMax(linkEnd - pathEnd, int(label.lastIndexOf(QChar('['), lastLink)) + 1);
            }
            // The address of an inserted file has no space. With one, it isn't a link anyway.
            for (int j = name.contains(QChar(' ')) ? int(label.size()) : nameStart;
                 j < label.size(); ++j) {
                if (label.at(j) == QChar('[') || label.at(j) == QChar(']') ||
                    (label.at(j) == QChar('(') && j > 0 && label.at(j - 1) == QChar(']'))) {
                    brackets.append(pathEnd + j);
                }
            }
        }
        links.append({start, folderLength, fileName, brackets});
        // The label of the next link can't start before this one
        linkEnd = qMax(linkEnd, start);
        pathEnd = qMax(pathEnd, start);
    }

    return links;
}

static void replaceLinkFolder(QString &text, const FileLink &link, const QString &newFolder) {
    text.replace(link.start, link.folderLength, newFolder);

    // Without a "\" before its brackets, "[contract.v3](signed).pdf](contract.pdf)" would open
    // "signed"
    for (auto pos = link.brackets.crbegin(); pos != link.brackets.crend(); ++pos) {
        text.insert(*pos, QChar('\\'));
    }
}

// Changes the folder in the links to media files or attachments, for example from "../media/" to
// "media/". Links that start with "file://" stay as they are.
static void replaceLinkFolders(QString &text, const QString &folderName,
                               const QStringList &notePaths, QString newFolder) {
    const QVector<FileLink> links = findFileLinks(text, folderName, notePaths);
    newFolder.replace(QLatin1String("file%3A"), QLatin1String("file:"));

    // Start with the last link to keep the positions of the others
    for (auto link = links.crbegin(); link != links.crend(); ++link) {
        if (text.mid(link->start, 7) != QLatin1String("file://")) {
            replaceLinkFolder(text, *link, newFolder);
        }
    }
}

static const QRegularExpression &noteEmbedLineRegex() {
    static const QRegularExpression regex(
        QStringLiteral(R"(^[ \t]*(!)\[\[([^\[\]\r\n]+)\]\][ \t]*\r?$)"),
        QRegularExpression::MultilineOption);
    return regex;
}

static QString escapeLikePattern(QString text) {
    text.replace(QChar('\\'), QStringLiteral("\\\\"));
    text.replace(QChar('%'), QStringLiteral("\\%"));
    text.replace(QChar('_'), QStringLiteral("\\_"));
    return text;
}

static QString stripNoteExtension(const QString &fileName) {
    return QFileInfo(fileName).completeBaseName();
}

static QString wikiLinkPath(const QString &subFolderPath, const QString &noteName) {
    const QString path = QLatin1Char('/') + noteName;
    return subFolderPath.isEmpty() ? path : QLatin1Char('/') + subFolderPath + path;
}

static WikiLinkParts parseWikiLinkTarget(QString target, int currentNoteSubFolderId,
                                         const QString &connectionName = QStringLiteral("memory")) {
    WikiLinkParts parts;
    parts.rawTarget = target.trimmed();
    parts.resolvedTarget = parts.rawTarget;

    const int pipePos = parts.resolvedTarget.indexOf(QChar('|'));
    if (pipePos >= 0) {
        parts.displayText = parts.resolvedTarget.mid(pipePos + 1).trimmed();
        parts.resolvedTarget = parts.resolvedTarget.left(pipePos).trimmed();
    }

    const int hashPos = parts.resolvedTarget.indexOf(QChar('#'));
    if (hashPos >= 0) {
        parts.heading = parts.resolvedTarget.mid(hashPos + 1).trimmed();
        parts.resolvedTarget = parts.resolvedTarget.left(hashPos).trimmed();
    }

    parts.rootRelative = parts.resolvedTarget.startsWith(QLatin1Char('/'));
    QString resolvedPath =
        Utils::Misc::removeIfStartsWith(parts.resolvedTarget, QStringLiteral("/"));
    const int slashPos = resolvedPath.lastIndexOf(QChar('/'));
    if (slashPos >= 0) {
        parts.subfolderPath = resolvedPath.left(slashPos).trimmed();
        parts.noteName = resolvedPath.mid(slashPos + 1).trimmed();

        if (!parts.rootRelative && !parts.subfolderPath.isEmpty() && currentNoteSubFolderId > 0) {
            const NoteSubFolder currentSubFolder =
                NoteSubFolder::fetch(currentNoteSubFolderId, connectionName);
            if (currentSubFolder.isFetched()) {
                const QString currentPath = currentSubFolder.relativePath('/', connectionName);
                if (!currentPath.isEmpty()) {
                    parts.subfolderPath = currentPath + QStringLiteral("/") + parts.subfolderPath;
                }
            }
        }
    } else {
        parts.noteName = resolvedPath.trimmed();
    }

    return parts;
}

static QVector<int> fetchNoteSubFolderIdsBreadthFirst(
    int rootNoteSubFolderId, const QString &connectionName = QStringLiteral("memory")) {
    QVector<int> ids;
    QQueue<int> queue;
    queue.enqueue(rootNoteSubFolderId);

    while (!queue.isEmpty()) {
        const int id = queue.dequeue();
        ids.append(id);

        const QVector<NoteSubFolder> children = NoteSubFolder::fetchAllByParentId(
            id, QStringLiteral("file_last_modified DESC"), connectionName);
        for (const NoteSubFolder &child : children) {
            // Skip excluded subfolders
            if (NoteFolder::isCurrentSubfolderPathExcluded(
                    child.relativePath('/', connectionName))) {
                continue;
            }
            queue.enqueue(child.getId());
        }
    }

    return ids;
}

static Note selectBestWikiLinkMatch(const QString &name, int subFolderId,
                                    const QString &connectionName) {
    // Only fetch the body of the matching note. Loading all note bodies here
    // makes repeated wiki and embed resolution expensive in large folders.
    QSqlQuery query(QSqlDatabase::database(connectionName));
    query.setForwardOnly(true);
    QString sql = QStringLiteral("SELECT id, name, file_name FROM note");
    if (subFolderId >= 0) {
        sql += QStringLiteral(" WHERE note_sub_folder_id = :folder");
    }
    sql += QStringLiteral(" ORDER BY file_last_modified DESC");
    query.prepare(sql);
    if (subFolderId >= 0) {
        query.bindValue(QStringLiteral(":folder"), subFolderId);
    }
    if (!query.exec()) {
        qWarning() << __func__ << query.lastError();
        return {};
    }
    while (query.next()) {
        if (query.value(1).toString().compare(name, Qt::CaseInsensitive) == 0 ||
            stripNoteExtension(query.value(2).toString()).compare(name, Qt::CaseInsensitive) == 0) {
            const int id = query.value(0).toInt();
            query.finish();
            return Note::fetch(id, connectionName);
        }
    }
    return {};
}

static QVector<ParsedWikiLink> parseWikiLinksFromText(
    const QString &text, int currentNoteSubFolderId,
    const QString &connectionName = QStringLiteral("memory")) {
    QVector<ParsedWikiLink> links;
    auto iterator = wikiLinkRegex().globalMatch(text);

    while (iterator.hasNext()) {
        const QRegularExpressionMatch match = iterator.next();
        ParsedWikiLink parsed;
        parsed.fullMatch = match.captured(0);
        parsed.start = match.capturedStart(0);
        parsed.length = match.capturedLength(0);
        parsed.parts =
            parseWikiLinkTarget(match.captured(1), currentNoteSubFolderId, connectionName);
        if (!parsed.parts.noteName.isEmpty()) {
            links.append(parsed);
        }
    }

    return links;
}

static QString buildWikiLinkTarget(const Note &note, const ParsedWikiLink &parsed,
                                   int sourceNoteSubFolderId, bool preferQualifiedPath) {
    QString target;
    if (parsed.parts.rootRelative) {
        const QString folder = note.relativeNoteSubFolderPath();
        target = QStringLiteral("/");
        if (!folder.isEmpty()) {
            target += folder + QLatin1Char('/');
        }
        target += note.getName();
    } else if (preferQualifiedPath || !parsed.parts.subfolderPath.isEmpty()) {
        QString noteSubFolderPath = note.relativeNoteSubFolderPath();
        if (sourceNoteSubFolderId > 0) {
            const NoteSubFolder sourceSubFolder = NoteSubFolder::fetch(sourceNoteSubFolderId);
            if (sourceSubFolder.isFetched()) {
                const QString sourcePath = sourceSubFolder.relativePath();
                if (!sourcePath.isEmpty() &&
                    noteSubFolderPath.startsWith(sourcePath + QChar('/'))) {
                    noteSubFolderPath.remove(0, sourcePath.length() + 1);
                } else if (noteSubFolderPath == sourcePath) {
                    noteSubFolderPath.clear();
                }
            }
        }

        target = noteSubFolderPath.isEmpty()
                     ? note.getName()
                     : noteSubFolderPath + QStringLiteral("/") + note.getName();
    } else {
        target = note.getName();
    }

    if (!parsed.parts.heading.isEmpty()) {
        target += QStringLiteral("#") + parsed.parts.heading;
    }

    if (!parsed.parts.displayText.isEmpty()) {
        target += QStringLiteral("|") + parsed.parts.displayText;
    }

    return target;
}

static QString replaceWikiLinksForTarget(QString text, const Note &oldNote, const Note &newNote,
                                         int sourceNoteSubFolderId) {
    const QVector<ParsedWikiLink> links = parseWikiLinksFromText(text, sourceNoteSubFolderId);

    for (int i = links.count() - 1; i >= 0; --i) {
        const ParsedWikiLink &parsed = links.at(i);
        const Note resolvedNote =
            Note::resolveWikiLink(parsed.parts.rawTarget, sourceNoteSubFolderId);
        if (!resolvedNote.isFetched() || !resolvedNote.isSameFile(oldNote)) {
            continue;
        }

        const bool preferQualifiedPath =
            !parsed.parts.subfolderPath.isEmpty() ||
            oldNote.getNoteSubFolderId() != newNote.getNoteSubFolderId();
        const QString replacement =
            QStringLiteral("[[") +
            buildWikiLinkTarget(newNote, parsed, sourceNoteSubFolderId, preferQualifiedPath) +
            QStringLiteral("]]");
        text.replace(parsed.start, parsed.length, replacement);
    }

    return text;
}

/**
 * Post-processes the HTML to add the "notelink" CSS class to anchor tags
 * that link to internal notes (file:// links pointing to note files and
 * legacy note:// links), so they can be styled independently from external
 * links via the LinkInternal highlighter state color.
 */
static QString postProcessInternalNoteLinksHtml(QString html) {
    // Build a regex alternative from all configured note file extensions
    const QStringList extensions = Note::noteFileExtensionList();
    const QString extAlternation = extensions.join(QChar('|'));

    // Match <a href="file://..."> tags whose href ends with a note file
    // extension (with an optional URL fragment), and <a href="note://...">
    // legacy note links. We capture the href attribute so we can keep it
    // while injecting the class attribute.
    const QRegularExpression fileNoteRE(
        QStringLiteral(R"(<a (href="file://[^"]+\.(?:%1)(?:#[^"]*)?"))").arg(extAlternation),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression noteLinkRE(QStringLiteral(R"(<a (href="note://[^"]*"))"));

    // Add "notelink" class to file:// note links
    html.replace(fileNoteRE, QStringLiteral(R"(<a class="notelink" \1)"));

    // Add "notelink" class to note:// links
    html.replace(noteLinkRE, QStringLiteral(R"(<a class="notelink" \1)"));

    return html;
}

static QString noteSourceUrl(const Note &note, const QString &heading = {}) {
    QUrl url = QUrl::fromLocalFile(note.fullNoteFilePath());
    if (!heading.isEmpty()) {
        url.setFragment(heading, QUrl::DecodedMode);
    }
    return QString::fromUtf8(url.toEncoded()).toHtmlEscaped();
}

static QString decodeWikiLinkTarget(const QString &htmlTarget) {
    return QUrl::fromPercentEncoding(Utils::Misc::unescapeHtml(htmlTarget, true).toUtf8());
}

static QString postProcessWikiLinksHtml(QString html, int currentNoteSubFolderId,
                                        bool embedded = false) {
    static const QRegularExpression regex(
        QStringLiteral(R"wiki(<x-wikilink data-target="([^"]*?)">(.*?)</x-wikilink>)wiki"),
        QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator iterator = regex.globalMatch(html);
    QVector<QRegularExpressionMatch> matches;
    while (iterator.hasNext()) {
        matches.append(iterator.next());
    }

    for (int i = matches.count() - 1; i >= 0; --i) {
        const QRegularExpressionMatch &match = matches.at(i);
        const QString target = decodeWikiLinkTarget(match.captured(1));
        const QString linkText = match.captured(2);
        const Note note = Note::resolveWikiLink(target, currentNoteSubFolderId);
        // Percent-encode the target so that it forms a valid href URL (spaces and
        // special characters would break QUrl parsing in the click handler otherwise)
        const QString encodedTarget =
            QString::fromUtf8(QUrl::toPercentEncoding(target, QByteArrayLiteral("/-#")));
        QString replacement;
        if (embedded && note.isFetched()) {
            replacement =
                QStringLiteral("<a class=\"wikilink\" href=\"%1\">%2</a>")
                    .arg(noteSourceUrl(note, parseWikiLinkTarget(target, 0).heading), linkText);
        } else if (embedded) {
            replacement = QStringLiteral("<span class=\"wikilink broken\">%1</span>").arg(linkText);
        } else {
            const auto cssClass =
                note.isFetched() ? QStringLiteral("wikilink") : QStringLiteral("wikilink broken");
            replacement = QStringLiteral("<a class=\"%1\" href=\"wikilink:%2\">%3</a>")
                              .arg(cssClass, encodedTarget, linkText);
        }
        html.replace(match.capturedStart(0), match.capturedLength(0), replacement);
    }

    return html;
}

static NoteEncryptionEnvelope parseNoteEncryptionEnvelope(const QString &payload) {
    NoteEncryptionEnvelope envelope;
    envelope.cipherText = payload.trimmed();

    const QStringList lines = payload.trimmed().split(QChar('\n'));
    if (lines.isEmpty() || lines.constFirst().trimmed() != QStringLiteral("qon-crypto: 2")) {
        return envelope;
    }

    QHash<QString, QString> metadata;
    int cipherTextLine = -1;
    for (int i = 0; i < lines.count(); ++i) {
        const QString line = lines.at(i).trimmed();
        if (line.isEmpty()) {
            cipherTextLine = i + 1;
            break;
        }

        const int separatorIndex = line.indexOf(QChar(':'));
        if (separatorIndex <= 0) {
            return envelope;
        }

        metadata.insert(line.left(separatorIndex).trimmed(),
                        line.mid(separatorIndex + 1).trimmed());
    }

    if (cipherTextLine < 0 || cipherTextLine >= lines.count()) {
        return envelope;
    }

    bool iterationsOk = false;
    const size_t iterations =
        metadata.value(QStringLiteral("kdf-iterations")).toULongLong(&iterationsOk);
    const QString cipherText = lines.mid(cipherTextLine).join(QChar('\n')).trimmed();

    if (!iterationsOk ||
        metadata.value(QStringLiteral("qon-crypto")) != QString::number(NoteEncryptionVersion) ||
        metadata.value(QStringLiteral("kdf")) != NoteEncryptionKdf ||
        metadata.value(QStringLiteral("cipher")) != NoteEncryptionCipher ||
        metadata.value(QStringLiteral("salt")).isEmpty() ||
        metadata.value(QStringLiteral("nonce")).isEmpty() ||
        metadata.value(QStringLiteral("mac")).isEmpty() || cipherText.isEmpty()) {
        return envelope;
    }

    envelope.isV2 = true;
    envelope.cipherText = cipherText;
    envelope.kdf = metadata.value(QStringLiteral("kdf"));
    envelope.cipher = metadata.value(QStringLiteral("cipher"));
    envelope.salt = metadata.value(QStringLiteral("salt"));
    envelope.nonce = metadata.value(QStringLiteral("nonce"));
    envelope.mac = metadata.value(QStringLiteral("mac"));
    envelope.iterations = iterations;
    return envelope;
}

static QString buildNoteEncryptionEnvelope(const QString &cipherText, const QString &salt,
                                           const QString &nonce, const QString &mac) {
    return QStringLiteral(
               "qon-crypto: %1\n"
               "kdf: %2\n"
               "kdf-iterations: %3\n"
               "salt: %4\n"
               "cipher: %5\n"
               "nonce: %6\n"
               "mac: %7\n\n"
               "%8")
        .arg(QString::number(NoteEncryptionVersion), NoteEncryptionKdf,
             QString::number(NoteEncryptionKdfIterations), salt, NoteEncryptionCipher, nonce, mac,
             cipherText);
}

static QString encryptNoteTextWithBotan(const QString &text, const QString &password) {
    BotanWrapper botanWrapper;
    botanWrapper.setPassword(password);
    const QString salt = BotanWrapper::randomBytesBase64(NoteEncryptionSaltBytes);
    const QString nonce = BotanWrapper::randomBytesBase64(NoteEncryptionNonceBytes);
    QString mac;
    const QString encryptedText =
        botanWrapper.EncryptV2(text, salt, nonce, NoteEncryptionKdfIterations, &mac);

    return encryptedText.isEmpty() ? encryptedText
                                   : buildNoteEncryptionEnvelope(encryptedText, salt, nonce, mac);
}

static QString encryptNoteTextWithBotanInBackground(const QString &text, const QString &password) {
    if (qApp == nullptr || QThread::currentThread() != qApp->thread()) {
        return encryptNoteTextWithBotan(text, password);
    }

    QFutureWatcher<QString> watcher;
    QEventLoop loop;
    QObject::connect(&watcher, &QFutureWatcher<QString>::finished, &loop, &QEventLoop::quit);
    watcher.setFuture(
        QtConcurrent::run([text, password]() { return encryptNoteTextWithBotan(text, password); }));

    if (!watcher.isFinished()) {
        loop.exec();
    }

    return watcher.result();
}
}    // namespace

int Note::getId() const { return this->_id; }

QString Note::getName() const { return this->_name; }

/**
 * Extracts a leading emoji from the given text.
 * Returns the emoji string if found at the start, or an empty string if none.
 * An emoji is identified by checking if the first Unicode code point falls
 * within common emoji ranges or is a regional indicator / modifier.
 */
QString Note::extractLeadingEmoji(const QString &text) {
    if (text.isEmpty()) {
        return QString();
    }

    // Use QTextBoundaryFinder to get the first grapheme cluster
#if QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)
    QString::const_iterator it = text.cbegin();
    const QString::const_iterator end = text.cend();

    // Read the first Unicode code point (may be a surrogate pair)
    uint codePoint = 0;
    if (it != end) {
        QChar first = *it;
        if (first.isHighSurrogate() && (it + 1) != end) {
            codePoint = QChar::surrogateToUcs4(first, *(it + 1));
        } else {
            codePoint = first.unicode();
        }
    }

    // Check common emoji ranges
    bool isEmoji = false;

    // Miscellaneous symbols & pictographs, transport & map, emoticons, etc.
    if ((codePoint >= 0x1F300 && codePoint <= 0x1FAFF)) {
        isEmoji = true;
    }
    // Dingbats
    else if (codePoint >= 0x2702 && codePoint <= 0x27B0) {
        isEmoji = true;
    }
    // Enclosed alphanumerics supplement
    else if (codePoint >= 0x1F100 && codePoint <= 0x1F1FF) {
        isEmoji = true;
    }
    // Miscellaneous symbols (e.g. ♠ ♣)
    else if (codePoint >= 0x2600 && codePoint <= 0x26FF) {
        isEmoji = true;
    }
    // Regional indicators (flags)
    else if (codePoint >= 0x1F1E0 && codePoint <= 0x1F1FF) {
        isEmoji = true;
    }

    if (!isEmoji) {
        return QString();
    }

    // Collect the full grapheme cluster (emoji + variation selectors + ZWJ sequences)
    // Use QTextBoundaryFinder to find the boundary of the first grapheme cluster
    QTextBoundaryFinder boundaryFinder(QTextBoundaryFinder::Grapheme, text);
    boundaryFinder.setPosition(0);
    const int nextBoundary = boundaryFinder.toNextBoundary();
    if (nextBoundary <= 0) {
        // Fallback: return the first character(s)
        if (!text.isEmpty() && text[0].isHighSurrogate() && text.size() > 1) {
            return text.left(2);
        }
        return text.left(1);
    }

    // Collect the grapheme up to the boundary
    QString grapheme = text.left(nextBoundary);

    // Also consume any immediately following variation selectors (U+FE0F etc.)
    // and ZWJ sequences to get the full visible emoji
    int pos = nextBoundary;
    while (pos < text.size()) {
        const QChar ch = text[pos];
        uint cp = ch.unicode();
        // Variation selector 16 (text/emoji presentation)
        if (cp == 0xFE0F || cp == 0xFE0E) {
            grapheme += ch;
            ++pos;
            continue;
        }
        // Zero-width joiner
        if (cp == 0x200D && pos + 1 < text.size()) {
            grapheme += ch;
            ++pos;
            // Consume the next grapheme cluster too (ZWJ sequence)
            QTextBoundaryFinder bf(QTextBoundaryFinder::Grapheme, text.mid(pos));
            bf.setPosition(0);
            const int nb = bf.toNextBoundary();
            if (nb > 0) {
                grapheme += text.mid(pos, nb);
                pos += nb;
            }
            continue;
        }
        // Emoji modifiers (skin tone)
        if (cp >= 0x1F3FB && cp <= 0x1F3FF) {
            grapheme += ch;
            ++pos;
            if (pos < text.size() && text[pos].isLowSurrogate()) {
                grapheme += text[pos];
                ++pos;
            }
            continue;
        }
        break;
    }

    return grapheme;
#else
    // Qt < 5.6 fallback: basic surrogate pair check only
    const QChar first = text[0];
    if (first.isHighSurrogate() && text.size() > 1) {
        uint codePoint = QChar::surrogateToUcs4(first, text[1]);
        if (codePoint >= 0x1F300 && codePoint <= 0x1FAFF) {
            return text.left(2);
        }
    }
    return QString();
#endif
}

/**
 * Returns the first-line headline of the note text, with frontmatter,
 * HTML comments, and a leading "#+ " Markdown prefix stripped.
 * This mirrors the logic in handleNoteTextFileName() and is the canonical
 * source of the "display title" regardless of what ended up in _name/_fileName.
 *
 * Optimised to avoid copying and splitting the full note text: only the
 * minimum prefix needed to find the first line is examined.
 */
static QString noteHeadline(const QString &noteText) {
    // Find the headline, skipping over any YAML front matter or HTML comment block.
    int startPos = Utils::NoteFrontMatter::bodyStart(noteText);
    if (startPos == 0 && noteText.startsWith(QLatin1String("<!--"))) {
        // Skip leading HTML comment block
        static const QRegularExpression reComment(
            QStringLiteral(R"(^<!--.+?-->((\r\n)|(\n\r)|\r|\n))"),
            QRegularExpression::DotMatchesEverythingOption);
        const QRegularExpressionMatch m = reComment.match(noteText);
        if (m.hasMatch()) {
            startPos = m.capturedEnd();
        }
    }

    // Skip any leading whitespace/blank lines after the frontmatter
    while (startPos < noteText.size() && noteText[startPos].isSpace()) {
        // Stop at the first non-whitespace character, but advance past CR/LF
        if (noteText[startPos] != QLatin1Char('\r') && noteText[startPos] != QLatin1Char('\n')) {
            break;
        }
        ++startPos;
    }

    // Find the end of the first line
    int endPos = startPos;
    const int len = noteText.size();
    while (endPos < len) {
        const QChar c = noteText[endPos];
        if (c == QLatin1Char('\n') || c == QLatin1Char('\r')) {
            break;
        }
        ++endPos;
    }

    // Extract just the first line — no full-text copy or split
    QString headline = noteText.mid(startPos, endPos - startPos).trimmed();

    // Strip leading "# " / "## " etc. Markdown heading marker
    static const QRegularExpression reHeading(QStringLiteral("^#+\\s"));
    headline.remove(reHeading);

    return headline;
}

/**
 * Returns the leading emoji from the note's first-line headline, or an empty
 * string if there is none. Using the note text (not _name) means the emoji is
 * found even when it was already stripped from the filename.
 * For encrypted notes that are currently being edited, the live decrypted text
 * is used so the icon updates immediately as the user types.
 */
QString Note::getLeadingEmoji() const {
    // Prefer the live decrypted text when editing an encrypted note; otherwise
    // fall back to _noteText (which contains the unencrypted title line even
    // for encrypted notes stored on disk).
    const QString &text = _decryptedNoteText.isEmpty() ? _noteText : _decryptedNoteText;
    return extractLeadingEmoji(noteHeadline(text));
}

/**
 * Returns the display name for the note with any leading emoji (and following
 * whitespace) stripped. The emoji is sourced from the note text headline so
 * that it is available even when the filename setting removed it from _name.
 * Independent filenames are returned unchanged so list editing uses the filename.
 * For encrypted notes being edited, the live decrypted text is used.
 */
QString Note::getNameWithoutLeadingEmoji() const {
    // Keep the editable filename independent of the headline, including its emoji.
    if (allowDifferentFileName()) {
        return _name;
    }

    const QString &text = _decryptedNoteText.isEmpty() ? _noteText : _decryptedNoteText;
    const QString headline = noteHeadline(text);
    const QString emoji = extractLeadingEmoji(headline);
    if (emoji.isEmpty()) {
        return _name;
    }

    // Strip the emoji from the headline and return that as the display name
    QString result = headline.mid(emoji.length());
    while (!result.isEmpty() && result[0].isSpace()) {
        result = result.mid(1);
    }

    // Fall back to _name if stripping left us with nothing
    return result.isEmpty() ? _name : result;
}

bool Note::isConflictedCopy() const {
    static const QRegularExpression reConflictedCopy(
        QStringLiteral("\\s\\(conflicted copy \\d{4}-\\d{2}-\\d{2} \\d{6}\\)(?:\\.[^./\\\\]+)?$"));

    return _fileName.contains(reConflictedCopy);
}

QString Note::conflictedCopyEmoji() { return QStringLiteral("⚠️"); }

QDateTime Note::getFileLastModified() const { return this->_fileLastModified; }

QDateTime Note::getFileCreated() const { return this->_fileCreated; }

QDateTime Note::getModified() const { return this->_modified; }

qint64 Note::getCryptoKey() const { return this->_cryptoKey; }

QString Note::getCryptoPassword() const { return this->_cryptoPassword; }

QString Note::getFileChecksum() const { return this->_fileChecksum; }

void Note::setFileChecksum(const QString &checksum) { this->_fileChecksum = checksum; }

QString Note::getShareUrl() const { return this->_shareUrl; }

int Note::getShareId() const { return this->_shareId; }

unsigned int Note::getSharePermissions() const { return this->_sharePermissions; }

/**
 * Check 2nd bit for edit permissions
 *
 * @return
 */
bool Note::isShareEditAllowed() const { return _sharePermissions & 2; }

int Note::getFileSize() const { return this->_fileSize; }

bool Note::isShared() const { return this->_shareId > 0; }

QString Note::getFileName() const { return this->_fileName; }

NoteSubFolder Note::getNoteSubFolder(const QString &connectionName) const {
    return NoteSubFolder::fetch(this->_noteSubFolderId, connectionName);
}

int Note::getNoteSubFolderId() const { return this->_noteSubFolderId; }

bool Note::isInCurrentNoteSubFolder() const {
    const int currentNoteSubFolderId = NoteSubFolder::activeNoteSubFolderId();

    // beware: the special "All notes" note subfolder also uses the id 0
    if (currentNoteSubFolderId < 0) {
        return true;
    }

    return this->_noteSubFolderId == currentNoteSubFolderId;
}

void Note::setNoteSubFolder(const NoteSubFolder &noteSubFolder) {
    setNoteSubFolderId(noteSubFolder.getId());
}

void Note::setNoteSubFolderId(int id) { this->_noteSubFolderId = id; }

QString Note::getNoteText() const { return this->_noteText; }

void Note::setHasDirtyData(const bool hasDirtyData) { this->_hasDirtyData = hasDirtyData; }

bool Note::getHasDirtyData() const { return this->_hasDirtyData; }

void Note::setName(QString text) { this->_name = std::move(text); }

void Note::setShareUrl(QString url) { this->_shareUrl = std::move(url); }

void Note::setShareId(int id) { this->_shareId = id; }

void Note::setSharePermissions(unsigned int permissions) { this->_sharePermissions = permissions; }

/**
 * Gets the Nextcloud file link for this note
 *
 * @return the Nextcloud file link URL, empty if not available
 */
QString Note::getNextcloudFileLink() const {
    if (!CloudService::isCloudSupportEnabled() || !CloudService::hasCloudSettings()) {
        return {};
    }

    // Get the OwnCloud service instance
    CloudService *cloudService = CloudService::instance();
    if (cloudService == nullptr) {
        return {};
    }

    // Fetch the file ID from Nextcloud
    QString fileId = cloudService->fetchNoteFileId(*this);
    if (fileId.isEmpty()) {
        return {};
    }

    // Get the server URL and construct the file link
    auto cloudConnection = CloudConnection::currentCloudConnection();
    QString serverUrl = cloudConnection.getServerUrlWithoutPath();

    if (serverUrl.isEmpty()) {
        return {};
    }

    // Get the directory path for the "dir" parameter
    QString noteRelativePath = relativeNoteFilePath(QStringLiteral("/"));
    QString notesPath = NoteFolder::currentRemotePath();
    QString fullPath = notesPath + QStringLiteral("/") + noteRelativePath;

    // Extract the directory part
    QFileInfo fileInfo(fullPath);
    QString dirPath = fileInfo.dir().path();

    // Construct the Nextcloud file link
    // Format: https://server/apps/files/files/FILEID?dir=/path&opendetails=true
    const QString fileLink = serverUrl + QStringLiteral("/apps/files/files/") + fileId +
                             QStringLiteral("?dir=") + QUrl::toPercentEncoding(dirPath) +
                             QStringLiteral("&opendetails=true");

    return fileLink;
}

/**
 * Gets the Nextcloud Notes link for this note
 *
 * @return the Nextcloud Notes link URL, empty if not available
 */
QString Note::getNextcloudNotesLink() const {
    if (!CloudService::isCloudSupportEnabled() || !CloudService::hasCloudSettings()) {
        return {};
    }

    // Get the OwnCloud service instance
    CloudService *cloudService = CloudService::instance();
    if (cloudService == nullptr) {
        return {};
    }

    // Fetch the file ID from Nextcloud
    QString fileId = cloudService->fetchNoteFileId(*this);
    if (fileId.isEmpty()) {
        return {};
    }

    // Get the server URL and construct the file link
    auto cloudConnection = CloudConnection::currentCloudConnection();
    QString serverUrl = cloudConnection.getServerUrlWithoutPath();

    if (serverUrl.isEmpty()) {
        return {};
    }

    // Construct the Nextcloud Notes link
    // Format: https://server/apps/notes/note/FILEID
    const QString link = serverUrl + QStringLiteral("/apps/notes/note/") + fileId;

    return link;
}

/**
 * @brief Get a unique identifier for this note (subfolder path + filename)
 * @return Unique identifier string
 */
QString Note::getFavoriteIdentifier() const {
    // Combine subfolder path and filename to create a unique identifier
    QString subFolderPath = relativeNoteSubFolderPath();
    if (subFolderPath.isEmpty()) {
        return _fileName;
    }
    return subFolderPath + QStringLiteral("/") + _fileName;
}

/**
 * @brief Check if this note is marked as favorite
 * @return true if the note is favorite, false otherwise
 */
bool Note::isFavorite() const {
    const QStringList favoriteIdentifiers = getFavoriteNoteIdentifiers();
    return favoriteIdentifiers.contains(getFavoriteIdentifier());
}

/**
 * @brief Toggle the favorite status of this note
 * @return true if the note is now favorite, false otherwise
 */
bool Note::toggleFavorite() {
    NoteFolder noteFolder = NoteFolder::currentNoteFolder();
    QStringList favoriteIdentifiers = getFavoriteNoteIdentifiers();
    QString identifier = getFavoriteIdentifier();

    bool wasFavorite = favoriteIdentifiers.contains(identifier);

    if (wasFavorite) {
        // Remove from favorites
        favoriteIdentifiers.removeAll(identifier);
    } else {
        // Add to favorites
        favoriteIdentifiers.append(identifier);
    }

    // Store the updated list
    noteFolder.setSettingsValue(QStringLiteral("favoriteNoteIdentifiers"), favoriteIdentifiers);

    return !wasFavorite;
}

/**
 * @brief Get the list of favorite note identifiers for the current note folder
 * @return List of favorite note identifiers (subfolderPath/filename)
 */
QStringList Note::getFavoriteNoteIdentifiers() {
    NoteFolder noteFolder = NoteFolder::currentNoteFolder();
    return noteFolder.settingsValue(QStringLiteral("favoriteNoteIdentifiers")).toStringList();
}

/**
 * @brief Migrate a favorite note identifier when a note is moved
 * @param oldIdentifier The old identifier (before the move)
 */
void Note::migrateFavoriteIdentifier(const QString &oldIdentifier) {
    QStringList favoriteIdentifiers = getFavoriteNoteIdentifiers();

    // Check if the old identifier was in the favorites list
    if (favoriteIdentifiers.contains(oldIdentifier)) {
        // Remove the old identifier
        favoriteIdentifiers.removeAll(oldIdentifier);

        // Add the new identifier
        QString newIdentifier = getFavoriteIdentifier();
        if (!favoriteIdentifiers.contains(newIdentifier)) {
            favoriteIdentifiers.append(newIdentifier);
        }

        // Store the updated list
        NoteFolder noteFolder = NoteFolder::currentNoteFolder();
        noteFolder.setSettingsValue(QStringLiteral("favoriteNoteIdentifiers"), favoriteIdentifiers);

        qDebug() << __func__ << "Migrated favorite from" << oldIdentifier << "to" << newIdentifier;
    }
}

/**
 * @brief Clean up favorite notes list by removing entries for notes that no longer exist
 */
void Note::cleanupFavoriteNotes() {
    NoteFolder noteFolder = NoteFolder::currentNoteFolder();
    QStringList favoriteIdentifiers = getFavoriteNoteIdentifiers();
    QStringList validIdentifiers;

    QString noteFolderPath = noteFolder.getLocalPath();

    for (const QString &identifier : favoriteIdentifiers) {
        // Build the full file path
        QString filePath = noteFolderPath + QDir::separator() + identifier;

        // Check if the file exists
        QFile file(filePath);
        if (file.exists()) {
            validIdentifiers.append(identifier);
        } else {
            qDebug() << __func__ << "Removing non-existent favorite:" << identifier;
        }
    }

    // Only update if something changed
    if (validIdentifiers.count() != favoriteIdentifiers.count()) {
        noteFolder.setSettingsValue(QStringLiteral("favoriteNoteIdentifiers"), validIdentifiers);
        qDebug() << __func__ << "Cleaned up"
                 << (favoriteIdentifiers.count() - validIdentifiers.count()) << "favorite entries";
    }
}

void Note::setCryptoKey(const qint64 cryptoKey) { this->_cryptoKey = cryptoKey; }

void Note::setNoteText(QString text) { this->_noteText = std::move(text); }

void Note::setDecryptedNoteText(QString text) { this->_decryptedNoteText = std::move(text); }

bool Note::addNote(const QString &name, const QString &fileName, const QString &text) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    query.prepare(
        QStringLiteral("INSERT INTO note ( name, file_name, note_text ) "
                       "VALUES ( :name, :file_name, :note_text )"));
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":file_name"), fileName);
    query.bindValue(QStringLiteral(":note_text"), text);
    return query.exec();
}

Note Note::fetch(int id, const QString &connectionName) {
    const QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery query(db);

    query.prepare(QStringLiteral("SELECT * FROM note WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        if (query.first()) {
            return noteFromQuery(query);
        }
    }

    return Note();
}

/**
 * Fetches a note by note name with a regular expression
 *
 * @param regExp
 * @param noteSubFolderId if not set all notes will be searched
 * @return
 */
Note Note::fetchByName(const QRegularExpression &regExp, int noteSubFolderId) {
    const QVector<Note> noteList =
        noteSubFolderId == -1 ? fetchAll() : fetchAllByNoteSubFolderId(noteSubFolderId);

    // since there is no regular expression search in Qt's sqlite
    // implementation we have to iterate
    for (const Note &note : noteList) {
        const bool match = regExp.match(note.getName()).hasMatch();
        if (match) {
            return note;
        }
    }

    return Note();
}

Note Note::fetchByFileName(const QString &fileName, int noteSubFolderId, int excludeNoteId) {
    Note note;
    // get the active note subfolder id if none was set
    if (noteSubFolderId == -1) {
        noteSubFolderId = NoteSubFolder::activeNoteSubFolderId();
    }

    note.fillByFileName(fileName, noteSubFolderId, excludeNoteId);
    return note;
}

Note Note::fetchByFileName(const QString &fileName, const QString &noteSubFolderPathData) {
    auto noteSubFolder = NoteSubFolder::fetchByPathData(noteSubFolderPathData, QStringLiteral("/"));
    return fetchByFileName(fileName, noteSubFolder.getId());
}

bool Note::fillByFileName(const QString &fileName, int noteSubFolderId, int excludeNoteId) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    // get the active note subfolder id if none was set
    if (noteSubFolderId == -1) {
        noteSubFolderId = NoteSubFolder::activeNoteSubFolderId();
    }

    // Excluding by id directly in the query (rather than fetching and
    // checking the id afterwards) matters for databases already affected by
    // the duplicate-name bug this is guarding against: with duplicate rows
    // for the same (file_name, note_sub_folder_id) already present, SQLite's
    // row order without ORDER BY is unspecified, so a post-fetch self-check
    // could land on the caller's own row first and miss the other duplicate
    // entirely.
    QString queryString = QStringLiteral(
        "SELECT * FROM note WHERE file_name = :file_name AND "
        "note_sub_folder_id = :note_sub_folder_id");
    if (excludeNoteId > 0) {
        queryString += QStringLiteral(" AND id != :exclude_note_id");
    }
    query.prepare(queryString);
    query.bindValue(QStringLiteral(":file_name"), fileName);
    query.bindValue(QStringLiteral(":note_sub_folder_id"), noteSubFolderId);
    if (excludeNoteId > 0) {
        query.bindValue(QStringLiteral(":exclude_note_id"), excludeNoteId);
    }

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        if (query.first()) {
            this->fillFromQuery(query);
            return true;
        }
    }

    return false;
}

/**
 * Fetches a note by its file path relative to the note folder it is in
 *
 * @brief Note::fetchByRelativeFilePath
 * @param relativePath
 * @return
 */
Note Note::fetchByRelativeFilePath(const QString &relativePath) {
    const QFileInfo fileInfo(relativePath);

    // load note subfolder and note from the relative path
    // be aware that there must not be a ".." in the path, a canonical path must
    // be presented!
    const auto noteSubFolder = NoteSubFolder::fetchByPathData(fileInfo.path(), QStringLiteral("/"));

    if ((fileInfo.path() != ".") && !noteSubFolder.isFetched()) {
        return Note();
    }

    return Note::fetchByFileName(fileInfo.fileName(), noteSubFolder.getId());
}

/**
 * Fetches a note by its full file url
 *
 * @brief Note::fetchByFileUrl
 * @param url
 * @return
 */
Note Note::fetchByFileUrl(const QUrl &url) {
    const QString &relativePath = Note::fileUrlInCurrentNoteFolderToRelativePath(url);

    const Note note = Note::fetchByRelativeFilePath(relativePath);
    return note;
}

bool Note::remove(bool withFile) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    query.prepare(QStringLiteral("DELETE FROM note WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), this->_id);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
        return false;
    } else {
        if (withFile) {
            // Remove from favorites if it was marked as favorite
            QString identifier = getFavoriteIdentifier();
            QStringList favoriteIdentifiers = getFavoriteNoteIdentifiers();
            if (favoriteIdentifiers.contains(identifier)) {
                favoriteIdentifiers.removeAll(identifier);
                NoteFolder noteFolder = NoteFolder::currentNoteFolder();
                noteFolder.setSettingsValue(QStringLiteral("favoriteNoteIdentifiers"),
                                            favoriteIdentifiers);
                qDebug() << __func__ << "Removed favorite:" << identifier;
            }

            this->removeNoteFile();

            // remove all links to tags
            Tag::removeAllLinksToNote(*this);
        }

        noteIndexRevision.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
}

/**
 * @brief Copies a note to another path
 *
 * @param destinationPath
 * @return bool
 */
bool Note::copyToPath(const QString &destinationPath, QString noteFolderPath) {
    return copyToPath(destinationPath, std::move(noteFolderPath), nullptr);
}

bool Note::copyToPath(const QString &destinationPath, QString noteFolderPath,
                      QString *copiedFilePath) {
    if (copiedFilePath) {
        copiedFilePath->clear();
    }
    QDir d;
    if (this->fileExists() && (d.exists(destinationPath))) {
        QFile file(fullNoteFilePath());
        QString destinationFileName = destinationPath + QDir::separator() + this->_fileName;

        if (d.exists(destinationFileName)) {
            qDebug() << destinationFileName << "already exists!";

            // find a new filename for the note
            const QDateTime currentDateTime = QDateTime::currentDateTime();
            destinationFileName =
                destinationPath + QDir::separator() + this->_name + QChar(' ') +
                currentDateTime.toString(Qt::ISODate).replace(QChar(':'), QChar('_')) + QChar('.') +
                defaultNoteFileExtension();

            qDebug() << "New file name:" << destinationFileName;
        }

        // copy the note file to the destination
        const bool isFileCopied = file.copy(destinationFileName);
        if (!isFileCopied) {
            return false;
        }
        if (copiedFilePath) {
            *copiedFilePath = destinationFileName;
        }

        if (noteFolderPath.isEmpty()) {
            noteFolderPath = destinationPath;
        }

        if (!NoteFolder::isPathNoteFolder(noteFolderPath)) {
            return true;
        }

        const QStringList notePaths{fullNoteFileDirPath()};

        // Copy media files to the media folder inside destinationPath
        const QVector<FileLink> mediaLinks =
            findFileLinks(getNoteText(), QStringLiteral("media"), notePaths);
        if (!mediaLinks.empty()) {
            const QDir mediaDir(noteFolderPath + QDir::separator() + QStringLiteral("media"));

            // Create the media folder if it doesn't exist
            if (!mediaDir.exists()) {
                mediaDir.mkpath(mediaDir.path());
            }

            for (const FileLink &link : mediaLinks) {
                copyNoteResource(NoteFolder::currentMediaPath(), mediaDir.path(), link.fileName);
            }
        }

        // Copy attachment files to the attachments folder inside destinationPath
        const QVector<FileLink> attachmentLinks =
            findFileLinks(getNoteText(), QStringLiteral("attachments"), notePaths);
        if (!attachmentLinks.empty()) {
            const QDir attachmentsDir(noteFolderPath + QDir::separator() +
                                      QStringLiteral("attachments"));

            // Create the attachments folder if it doesn't exist
            if (!attachmentsDir.exists()) {
                attachmentsDir.mkpath(attachmentsDir.path());
            }

            for (const FileLink &link : attachmentLinks) {
                copyNoteResource(NoteFolder::currentAttachmentsPath(), attachmentsDir.path(),
                                 link.fileName);
            }
        }

        // Rewrite media and attachment links in the destination note file so they
        // point to the correct location at the root of the destination note folder
        // (depth=0, so no "../" prefixes are needed)
        if (!mediaLinks.empty() || !attachmentLinks.empty()) {
            QFile destFile(destinationFileName);

            if (destFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
                QString noteContent = destFile.readAll();
                destFile.close();

                const QString originalContent = noteContent;

                replaceLinkFolders(noteContent, QStringLiteral("media"), notePaths,
                                   QStringLiteral("media/"));
                replaceLinkFolders(noteContent, QStringLiteral("attachments"), notePaths,
                                   QStringLiteral("attachments/"));

                if (noteContent != originalContent) {
                    if (destFile.open(QIODevice::WriteOnly | QIODevice::Text |
                                      QIODevice::Truncate)) {
                        QTextStream out(&destFile);
                        out << noteContent;
                        destFile.close();
                    }
                }
            }
        }

        return true;
    }

    return false;
}

/**
 * Exports a note to destinationPath as Markdown file
 *
 * @param destinationPath of the note file (with note name and extension)
 * @param withAttachedFiles if true media files and attachments will be exported too
 * @return
 */
bool Note::exportToPath(const QString &destinationPath, bool withAttachedFiles) {
    auto noteText = getNoteText();
    QFile file(destinationPath);
    QFileInfo fileInfo(destinationPath);
    auto absolutePath = fileInfo.absolutePath();

    if (withAttachedFiles) {
        const QStringList notePaths{fullNoteFileDirPath()};
        // The files by their path in the export, ignoring case, and the links by their position
        QHash<QString, QFileInfo> exportedFiles{{fileInfo.fileName().toCaseFolded(), fileInfo}};
        const auto isFree = [&](const QString &path, const QFileInfo &resource) {
            if (exportedFiles.contains(path.toCaseFolded())) {
                return exportedFiles.value(path.toCaseFolded()) == resource;
            }

            // Files that are already there are kept. A file can't be used as a folder either.
            for (int i = path.indexOf(QChar('/')); i > 0; i = path.indexOf(QChar('/'), i + 1)) {
                if (QFileInfo(absolutePath + QChar('/') + path.left(i)).isFile()) {
                    return false;
                }
            }
            const QFileInfo target(absolutePath + QChar('/') + path);
            return !target.exists() || !resource.exists() ||
                   (target.isFile() && target.size() == resource.size() &&
                    Utils::Misc::isSameFile(target.filePath(), resource.filePath()));
        };
        QMap<int, QPair<FileLink, QString>> newFolders;
        for (const QString &folderName : {QStringLiteral("media"), QStringLiteral("attachments")}) {
            const QString folderPath = NoteFolder::currentLocalPath() + QChar('/') + folderName;
            for (const FileLink &link : findFileLinks(noteText, folderName, notePaths)) {
                // "attachments/../media/map.png" is a file in "media"
                if (!Utils::Misc::isSafeRelativePath(link.fileName)) {
                    continue;
                }
                const QFileInfo resource(folderPath + QChar('/') + link.fileName);
                // Files in subfolders keep their path. If the name of another file is taken, it
                // goes to "media/" or "media-1/", too.
                QString newFolder =
                    link.fileName.contains(QChar('/')) ? folderName + QChar('/') : QString();
                for (int i = 0; !isFree(newFolder + link.fileName, resource); ++i) {
                    newFolder =
                        folderName + (i > 0 ? QStringLiteral("-%1/").arg(i) : QStringLiteral("/"));
                }
                exportedFiles.insert((newFolder + link.fileName).toCaseFolded(), resource);
                copyNoteResource(folderPath, absolutePath + QChar('/') + newFolder, link.fileName);
                newFolders.insert(link.start, {link, QStringLiteral("./") + newFolder});
            }
        }

        // Start with the last link to keep the positions of the others
        for (auto i = newFolders.constEnd(); i != newFolders.constBegin();) {
            --i;
            replaceLinkFolder(noteText, i.value().first, i.value().second);
        }
    }

    qDebug() << "exporting note file: " << destinationPath;

    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCritical() << file.errorString();

        return false;
    }

    QTextStream out(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    out.setCodec("UTF-8");
#endif
    out << noteText;

    file.flush();
    file.close();
    Utils::Misc::openFolderSelect(destinationPath,
                                  QStringLiteral("show-exported-note-in-file-manager"));

    return true;
}

/**
 * @brief Moves a note to another path
 *
 * @param destinationPath
 * @return bool
 */
bool Note::moveToPath(const QString &destinationPath, const QString &noteFolderPath) {
    const bool result = copyToPath(destinationPath, noteFolderPath);
    if (result) {
        return remove(true);
    }

    return false;
}

/**
 * Returns a list of all linked image files of the media folder of the current
 * note
 * @return
 */
QStringList Note::getMediaFileList() const {
    QStringList fileList;

    // match image links like ![media-qV920](file://media/608766373.gif)
    // or  ![media-qV920](media/608766373.gif)
    static const QRegularExpression re(QStringLiteral(R"(!\[.*?\]\(.*media/(.+?)\))"));
    QRegularExpressionMatchIterator i = re.globalMatch(_noteText);

    while (i.hasNext()) {
        QRegularExpressionMatch match = i.next();
        const QString fileName = match.captured(1);
        // We want to decode the file name parsed from the note, because it can be encoded
        // For example the image dialog will automatically encode the file name
        const QString decodedFileName = QUrl::fromPercentEncoding(fileName.toUtf8());
        if (Utils::Misc::isSafeRelativePath(decodedFileName)) {
            fileList << decodedFileName;
        }
    }

    return fileList;
}

bool Note::hasMediaFiles() { return !getMediaFileList().empty(); }

bool Note::updateRelativeMediaFileLinks(const QString &oldNotePath) {
    QString newText = getNoteText();
    replaceLinkFolders(newText, QStringLiteral("media"), {oldNotePath, fullNoteFileDirPath()},
                       mediaUrlStringForFileName(QString()));
    if (newText == getNoteText()) {
        return false;
    }

    storeNewText(std::move(newText));
    return true;
}

/**
 * Returns a list of all linked attachments of the current note
 * @return
 */
QStringList Note::getAttachmentsFileList() const {
    const QString text = getNoteText();
    QStringList fileList;

    // match attachment links like [956321614](file://attachments/956321614.pdf)
    // or [956321614](attachments/956321614.pdf)
    static const QRegularExpression re(QStringLiteral(R"(\[.*?\]\(.*attachments/(.+?)\))"));
    QRegularExpressionMatchIterator i = re.globalMatch(text);

    while (i.hasNext()) {
        QRegularExpressionMatch match = i.next();
        const QString fileName = match.captured(1);

        // We want to decode the file name parsed from the note, because it can be encoded
        // For example the attachment dialog will automatically encode the file name
        const QString decodedFileName = QUrl::fromPercentEncoding(fileName.toUtf8());
        if (Utils::Misc::isSafeRelativePath(decodedFileName)) {
            fileList << decodedFileName;
        }
    }

    return fileList;
}

bool Note::hasAttachments() { return !getAttachmentsFileList().empty(); }

bool Note::updateRelativeAttachmentFileLinks(const QString &oldNotePath) {
    QString newText = getNoteText();
    replaceLinkFolders(newText, QStringLiteral("attachments"), {oldNotePath, fullNoteFileDirPath()},
                       attachmentUrlStringForFileName(QString()));
    if (newText == getNoteText()) {
        return false;
    }

    storeNewText(std::move(newText));
    return true;
}

/**
 * Fetches a note by its share id
 *
 * @param shareId
 * @return
 */
Note Note::fetchByShareId(int shareId) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    query.prepare(QStringLiteral("SELECT * FROM note WHERE share_id = :share_id"));
    query.bindValue(QStringLiteral(":share_id"), shareId);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        if (query.first()) {
            return noteFromQuery(query);
        }
    }

    return Note();
}

Note Note::fetchByName(const QString &name, const QString &noteSubFolderPathData,
                       const QString &pathDataSeparator) {
    int noteSubFolderId =
        NoteSubFolder::fetchByPathData(noteSubFolderPathData, pathDataSeparator).getId();

    return fetchByName(name, noteSubFolderId);
}

bool Note::isWikiLinkSupportEnabled() {
    return SettingsService().value(QStringLiteral("Editor/wikiLinkSupport"), false).toBool();
}

bool Note::isNoteEmbedSupportEnabled() {
    return SettingsService().value(QStringLiteral("Editor/noteEmbedSupport"), true).toBool();
}

Note Note::resolveWikiLink(const QString &target, int currentNoteSubFolderId,
                           const QString &connectionName) {
    if (!isWikiLinkSupportEnabled()) {
        return Note();
    }

    return resolveNoteLinkTarget(target, currentNoteSubFolderId, connectionName);
}

Note Note::resolveNoteEmbed(const QString &target, int currentNoteSubFolderId) {
    return isNoteEmbedSupportEnabled() ? resolveNoteLinkTarget(target, currentNoteSubFolderId)
                                       : Note();
}

QRegularExpressionMatch Note::matchNoteEmbedLine(const QString &line) {
    return noteEmbedLineRegex().match(line);
}

Note Note::resolveNoteLinkTarget(const QString &target, int currentNoteSubFolderId,
                                 const QString &connectionName) {
    if (currentNoteSubFolderId == -1) {
        currentNoteSubFolderId = NoteSubFolder::activeNoteSubFolderId();
    }

    const WikiLinkParts parts = parseWikiLinkTarget(target, currentNoteSubFolderId, connectionName);
    if (parts.noteName.isEmpty()) {
        return Note();
    }

    if (parts.rootRelative && parts.subfolderPath.isEmpty()) {
        return selectBestWikiLinkMatch(parts.noteName, 0, connectionName);
    }
    if (!parts.subfolderPath.isEmpty()) {
        const NoteSubFolder subFolder = NoteSubFolder::fetchByPathData(
            parts.subfolderPath, QStringLiteral("/"), connectionName);
        if (!subFolder.isFetched()) {
            return Note();
        }

        return selectBestWikiLinkMatch(parts.noteName, subFolder.getId(), connectionName);
    }

    if (currentNoteSubFolderId >= 0) {
        const Note note =
            selectBestWikiLinkMatch(parts.noteName, currentNoteSubFolderId, connectionName);
        if (note.isFetched()) {
            return note;
        }
    }

    if (currentNoteSubFolderId > 0) {
        const QVector<int> subFolderIds =
            fetchNoteSubFolderIdsBreadthFirst(currentNoteSubFolderId, connectionName);
        for (const int subFolderId : subFolderIds) {
            if (subFolderId == currentNoteSubFolderId) {
                continue;
            }
            const Note note = selectBestWikiLinkMatch(parts.noteName, subFolderId, connectionName);
            if (note.isFetched()) {
                return note;
            }
        }
    }

    return selectBestWikiLinkMatch(parts.noteName, -1, connectionName);
}

/**
 * Returns the names of the note and then their paths, which can lead to the note if they
 * are the target of a wiki link
 */
static QStringList wikiLinkTargets(const Note &note, const QString &subFolderPath) {
    QStringList names;
    for (const QString &name : {note.getName(), stripNoteExtension(note.getFileName())}) {
        if (name == name.trimmed() && !name.contains(QLatin1Char('/')) &&
            !names.contains(name, Qt::CaseInsensitive)) {
            names.append(name);
        }
    }
    QStringList targets = names;
    for (const QString &name : Utils::asConst(names)) {
        targets.append(wikiLinkPath(subFolderPath, name));
    }
    return targets;
}

static QString renderMd4c(const QString &markdown, unsigned flags);

/**
 * Checks if the preview shows a link to exactly this name or path
 */
static bool isWikiLinkTargetUsable(const QString &target, const QString &heading) {
    // The editor ignores links with brackets, and the preview turns "<file.txt>" into a link of
    // its own. A wiki link splits its target at "#" and "|", and trims the names.
    static const QRegularExpression unusableRegex(
        QStringLiteral(R"([\[\]#|]|<[^*<>@]+\.\w+>|\s/|/\s)"),
        QRegularExpression::UseUnicodePropertiesOption);
    if (target.contains(unusableRegex)) {
        return false;
    }

    // MD4C ignores long targets and decodes "&amp;" or "\_", and the preview decodes "%41"
    static const QRegularExpression linkRegex(
        QStringLiteral(R"re(^<p><x-wikilink data-target="([^"]*)">x<)re"));
    const auto link =
        linkRegex.match(renderMd4c(QStringLiteral("[[") + target + heading + QStringLiteral("|x]]"),
                                   MD_DIALECT_GITHUB | MD_FLAG_WIKILINKS));
    return link.hasMatch() &&
           decodeWikiLinkTarget(link.captured(1)).section(QLatin1Char('#'), 0, 0) == target;
}

/**
 * Finds the note names, paths and YAML aliases that contain the filter text
 */
QVector<WikiLinkCompletion> Note::wikiLinkCompletions(const QString &filterText,
                                                      int currentNoteSubFolderId,
                                                      const QString &heading) {
    // Reuse the aliases of unchanged front matter. The text itself is the key, so
    // edited, moved or removed notes and other note folders can't leave stale aliases.
    static QHash<QString, QStringList> aliasCache;
    QHash<QString, QStringList> currentAliases;
    QHash<QString, int> aliasCounts;
    QHash<QString, int> targetCounts;
    QVector<QPair<const Note *, QString>> aliasMatches;
    QSet<QString> names;

    const QVector<Note> notes = fetchAll();
    for (const Note &note : notes) {
        const QString subfolderPath = note.relativeNoteSubFolderPath();
        names.insert(note.getName());
        if (!subfolderPath.isEmpty()) {
            names.insert(subfolderPath + QLatin1Char('/') + note.getName());
        }
        const QStringList targets = wikiLinkTargets(note, subfolderPath);
        for (const QString &target : targets) {
            ++targetCounts[target.toCaseFolded()];
        }

        const int bodyStart = Utils::NoteFrontMatter::bodyStart(note._noteText);
        if (bodyStart == 0) {
            continue;
        }
        const QString frontMatter = note._noteText.left(bodyStart);
        const auto cached = aliasCache.constFind(frontMatter);
        const QStringList aliases = cached == aliasCache.constEnd()
                                        ? Utils::NoteFrontMatter(frontMatter).aliases()
                                        : cached.value();
        currentAliases.insert(frontMatter, aliases);
        const QStringList matches = aliases.filter(filterText, Qt::CaseInsensitive);
        if (matches.isEmpty() || note.hasEncryptedNoteText()) {
            continue;
        }
        for (const QString &alias : matches) {
            ++aliasCounts[alias.toCaseFolded()];
            aliasMatches.append({&note, alias});
        }
    }
    aliasCache = std::move(currentAliases);

    QVector<WikiLinkCompletion> completions;
    for (const QString &name : Utils::asConst(names)) {
        if (name != filterText && name.contains(filterText, Qt::CaseInsensitive)) {
            completions.append({name, name, QString()});
        }
    }
    for (const auto &match : Utils::asConst(aliasMatches)) {
        const Note &note = *match.first;
        const QString subfolderPath = note.relativeNoteSubFolderPath();
        const bool isInCurrentSubFolder = note.getNoteSubFolderId() == currentNoteSubFolderId;
        QString target;
        // A target that no other note has always leads to the note, while a shared name leads
        // to the note that was modified last. A name in the current subfolder comes first.
        const QStringList candidates = wikiLinkTargets(note, subfolderPath);
        for (const QString &candidate : candidates) {
            const bool isUnique =
                targetCounts.value(candidate.toCaseFolded()) == 1 ||
                (isInCurrentSubFolder &&
                 targetCounts.value(wikiLinkPath(subfolderPath, candidate).toCaseFolded()) == 1);
            if (isUnique && isWikiLinkTargetUsable(candidate, heading)) {
                target = candidate;
                break;
            }
        }
        // A shared name can still lead to the note, for example in a nested subfolder
        for (auto it = candidates.cbegin(); target.isEmpty() && it != candidates.cend(); ++it) {
            if (isWikiLinkTargetUsable(*it, heading) &&
                resolveNoteLinkTarget(*it, currentNoteSubFolderId).getId() == note.getId()) {
                target = *it;
            }
        }
        if (target.isEmpty()) {
            continue;
        }
        const bool isSharedAlias = aliasCounts.value(match.second.toCaseFolded()) > 1;
        completions.append(
            {match.second + QStringLiteral(" → ") +
                 (isSharedAlias ? note.relativeNoteFilePath(QStringLiteral("/")) : note.getName()),
             target, match.second});
    }
    std::sort(completions.begin(), completions.end(),
              [](const WikiLinkCompletion &a, const WikiLinkCompletion &b) {
                  const int order = a.label.compare(b.label, Qt::CaseInsensitive);
                  return order == 0 ? a.label < b.label : order < 0;
              });
    return completions;
}

QString Note::wikiEmbedTarget(const Note &source) const {
    if (!isFetched() || !source.isFetched() || isSameFile(source) || hasEncryptedNoteText()) {
        return {};
    }
    static const QRegularExpression invalidTarget(QStringLiteral(R"([\[\]#|\r\n])"));
    const QString folder = relativeNoteSubFolderPath();
    const QString qualifiedPrefix =
        folder.isEmpty() ? QStringLiteral("/") : QStringLiteral("/") + folder + QLatin1Char('/');
    for (const QString &name : {getName(), stripNoteExtension(getFileName())}) {
        for (const QString &target : {name, qualifiedPrefix + name}) {
            if (!target.contains(invalidTarget) &&
                resolveNoteLinkTarget(target, source.getNoteSubFolderId()).getId() == getId()) {
                return target;
            }
        }
    }
    return {};
}

int Note::fetchNoteIdByName(const QString &name, int noteSubFolderId) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    // get the active note subfolder id if none was set
    if (noteSubFolderId == -1) {
        noteSubFolderId = NoteSubFolder::activeNoteSubFolderId();
    }

    query.prepare(
        QStringLiteral("SELECT id FROM note WHERE name = :name AND "
                       "note_sub_folder_id = :note_sub_folder_id"));
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":note_sub_folder_id"), noteSubFolderId);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        if (query.first()) {
            return query.value(QStringLiteral("id")).toInt();
        }
    }
    return -1;
}

Note Note::fetchByName(const QString &name, int noteSubFolderId) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    // get the active note subfolder id if none was set
    if (noteSubFolderId == -1) {
        noteSubFolderId = NoteSubFolder::activeNoteSubFolderId();
    }

    query.prepare(
        QStringLiteral("SELECT * FROM note WHERE name = :name AND "
                       "note_sub_folder_id = :note_sub_folder_id"));
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":note_sub_folder_id"), noteSubFolderId);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        if (query.first()) {
            return noteFromQuery(query);
        }
    }
    return Note();
}

QVector<Note> Note::fetchAllByName(const QString &name, const QString &connectionName) {
    const QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery query(db);
    QVector<Note> noteList;

    query.prepare(QStringLiteral(
        "SELECT * FROM note WHERE name = :name "
        "ORDER BY CASE WHEN note_sub_folder_id = 0 THEN 1 ELSE 0 END, modified DESC"));
    query.bindValue(QStringLiteral(":name"), name);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
        return noteList;
    }

    while (query.next()) {
        noteList.append(noteFromQuery(query));
    }

    return noteList;
}

Note Note::noteFromQuery(const QSqlQuery &query) { return Note().fillFromQuery(query); }

Note Note::fillFromQuery(const QSqlQuery &query) {
    _id = query.value(QStringLiteral("id")).toInt();
    _name = query.value(QStringLiteral("name")).toString();
    _fileName = query.value(QStringLiteral("file_name")).toString();
    _shareUrl = query.value(QStringLiteral("share_url")).toString();
    _shareId = query.value(QStringLiteral("share_id")).toInt();
    _sharePermissions = query.value(QStringLiteral("share_permissions")).toInt();
    _noteSubFolderId = query.value(QStringLiteral("note_sub_folder_id")).toInt();
    _noteText = query.value(QStringLiteral("note_text")).toString();
    _decryptedNoteText = query.value(QStringLiteral("decrypted_note_text")).toString();
    _cryptoKey = query.value(QStringLiteral("crypto_key")).toLongLong();
    _fileSize = query.value(QStringLiteral("file_size")).toLongLong();
    _cryptoPassword = query.value(QStringLiteral("crypto_password")).toString();
    _fileChecksum = query.value(QStringLiteral("file_checksum")).toString();
    _hasDirtyData = query.value(QStringLiteral("has_dirty_data")).toInt() == 1;
    _fileCreated = query.value(QStringLiteral("file_created")).toDateTime();
    _fileLastModified = query.value(QStringLiteral("file_last_modified")).toDateTime();
    _created = query.value(QStringLiteral("created")).toDateTime();
    _modified = query.value(QStringLiteral("modified")).toDateTime();
    return *this;
}

QVector<Note> Note::fetchAll(int limit, const QString &connectionName) {
    const QSqlDatabase db = QSqlDatabase::database(connectionName);
    QVector<Note> noteList;

    if (!db.tables().contains(QStringLiteral("note"), Qt::CaseInsensitive)) {
        return noteList;
    }

    QSqlQuery query(db);

    const QString sql = limit >= 0
                            ? QStringLiteral(
                                  "SELECT * FROM note ORDER BY file_last_modified DESC "
                                  "LIMIT :limit")
                            : QStringLiteral("SELECT * FROM note ORDER BY file_last_modified DESC");

    query.prepare(sql);

    if (limit >= 0) {
        noteList.reserve(limit);
        query.bindValue(QStringLiteral(":limit"), limit);
    }

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        // there is no way to get the num of rows returned by the query,
        // so we use static int to save the size after first query to
        // prevent extra allocations
        static int r = 0;
        noteList.reserve(r);
        for (r = 0; query.next(); r++) {
            noteList.append(noteFromQuery(query));
        }
    }

    return noteList;
}

QVector<Note::FileEntry> Note::fetchFileEntries() {
    QSqlQuery query(QSqlDatabase::database(QStringLiteral("memory")));
    QVector<FileEntry> entries;
    if (!query.exec(QStringLiteral("SELECT id, note_sub_folder_id, name, file_name FROM note "
                                   "ORDER BY file_last_modified DESC, id DESC"))) {
        qWarning() << __func__ << ": " << query.lastError();
        return entries;
    }

    while (query.next()) {
        entries.append({query.value(0).toInt(), query.value(1).toInt(), query.value(2).toString(),
                        query.value(3).toString()});
    }
    return entries;
}

QVector<int> Note::fetchAllIds(int limit, int offset) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    QVector<int> noteIdList;
    QString sql = QStringLiteral("SELECT id FROM note ORDER BY id");

    if (limit >= 0) {
        sql += QStringLiteral(" LIMIT :limit");
    }

    if (offset >= 0) {
        sql += QStringLiteral(" OFFSET :offset");
    }

    query.prepare(sql);

    if (limit >= 0) {
        noteIdList.reserve(limit);
        query.bindValue(QStringLiteral(":limit"), limit);
    }

    if (offset >= 0) {
        query.bindValue(QStringLiteral(":offset"), offset);
    }

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        for (int r = 0; query.next(); r++) {
            int id = query.value(QStringLiteral("id")).toInt();
            noteIdList.append(id);
        }
    }

    return noteIdList;
}

QVector<Note> Note::fetchAllByNoteSubFolderId(int noteSubFolderId, const QString &connectionName) {
    const QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery query(db);

    QVector<Note> noteList;
    const QString sql = QStringLiteral(
        "SELECT * FROM note WHERE note_sub_folder_id = "
        ":note_sub_folder_id ORDER BY file_last_modified DESC");

    query.prepare(sql);
    query.bindValue(QStringLiteral(":note_sub_folder_id"), noteSubFolderId);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        for (int r = 0; query.next(); r++) {
            noteList.append(noteFromQuery(query));
        }
    }

    return noteList;
}

QVector<int> Note::fetchAllIdsByNoteSubFolderId(int noteSubFolderId) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    QVector<int> noteList;
    const QString sql = QStringLiteral(
        "SELECT id FROM note WHERE note_sub_folder_id = "
        ":note_sub_folder_id ORDER BY file_last_modified DESC");

    query.prepare(sql);
    query.bindValue(QStringLiteral(":note_sub_folder_id"), noteSubFolderId);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        for (int r = 0; query.next(); r++) {
            int id = query.value(QStringLiteral("id")).toInt();
            noteList.append(id);
        }
    }

    return noteList;
}

/**
 * Gets a list of note ids from a note list
 */
QVector<int> Note::noteIdListFromNoteList(const QVector<Note> &noteList) {
    QVector<int> idList;
    idList.reserve(noteList.size());

    QVector<Note>::const_iterator i;
    for (i = noteList.constBegin(); i != noteList.constEnd(); ++i) {
        idList.append((*i).getId());
    }
    return idList;
}

/**
 * Returns all notes names that are not tagged
 */
QVector<int> Note::fetchAllNotTaggedIds() {
    QVector<Note> noteList = Note::fetchAll();
    QVector<int> untaggedNoteIdList;
    untaggedNoteIdList.reserve(noteList.size());

    QVector<Note>::const_iterator it = noteList.constBegin();
    for (; it != noteList.constEnd(); ++it) {
        if (!Tag::noteHasTags(*it, QString())) {
            untaggedNoteIdList << it->getId();
        }
    }

    return untaggedNoteIdList;
}

/**
 * Counts all notes that are not tagged
 */
int Note::countAllNotTagged(int activeNoteSubFolderId) {
    QVector<Note> noteList;
    QString path;
    if (activeNoteSubFolderId < 0) {
        noteList = Note::fetchAll();
    } else {
        noteList = Note::fetchAllByNoteSubFolderId(activeNoteSubFolderId);
        path = NoteSubFolder::fetch(activeNoteSubFolderId).relativePath();
    }

    QVector<Note>::const_iterator i;
    int count = 0;
    for (i = noteList.constBegin(); i != noteList.constEnd(); ++i) {
        if (!Tag::noteHasTags(*i, path)) {
            count++;
        }
    }
    return count;
}

QVector<Note> Note::search(const QString &text) {
    QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    QVector<Note> noteList;

    query.prepare(
        QStringLiteral("SELECT * FROM note WHERE note_text LIKE :text "
                       "ORDER BY file_last_modified DESC"));
    query.bindValue(QStringLiteral(":text"), QStringLiteral("%") + text + QStringLiteral("%"));

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        for (int r = 0; query.next(); r++) {
            noteList.append(noteFromQuery(query));
        }
    }

    return noteList;
}

QVector<QString> Note::searchAsNameListInCurrentNoteSubFolder(const QString &text,
                                                              bool searchInNameOnly) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    QVector<QString> nameList;
    const QString textSearchSql =
        !searchInNameOnly ? QStringLiteral("OR note_text LIKE :text ") : QLatin1String("");
    const int noteSubFolderId = NoteSubFolder::activeNoteSubFolderId();

    query.prepare(QStringLiteral("SELECT name FROM note WHERE (name LIKE :text ") + textSearchSql +
                  QStringLiteral(") AND note_sub_folder_id = :note_sub_folder_id "
                                 "ORDER BY file_last_modified DESC"));
    query.bindValue(QStringLiteral(":text"), QStringLiteral("%") + text + QStringLiteral("%"));
    query.bindValue(QStringLiteral(":note_sub_folder_id"), noteSubFolderId);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        for (int r = 0; query.next(); r++) {
            nameList.append(query.value(QStringLiteral("name")).toString());
        }
    }

    return nameList;
}

QVector<QString> Note::searchAsNameList(const QString &text, bool searchInNameOnly) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    QVector<QString> nameList;
    const QString textSearchSql =
        !searchInNameOnly ? QStringLiteral("OR note_text LIKE :text ") : QLatin1String("");

    query.prepare(QStringLiteral("SELECT name FROM note WHERE (name LIKE :text ") + textSearchSql +
                  QStringLiteral(") ORDER BY file_last_modified DESC"));
    query.bindValue(QStringLiteral(":text"), QStringLiteral("%") + text + QStringLiteral("%"));

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        for (int r = 0; query.next(); r++) {
            nameList.append(query.value(QStringLiteral("name")).toString());
        }
    }

    return nameList;
}

bool Note::isNameSearch(const QString &searchTerm) {
    return searchTerm.startsWith(QStringLiteral("name:")) ||
           searchTerm.startsWith(QStringLiteral("n:"));
}

QString Note::removeNameSearchPrefix(QString searchTerm) {
    static const QRegularExpression re("^(name:|n:)");
    return searchTerm.remove(re);
}

namespace {
/**
 * Returns the regular expression pattern to find a search term in a text that
 * was already prepared for the search term (accents folded for
 * accent-insensitive search terms)
 */
QString preparedTextSearchTermPattern(const NoteSearchTerm &searchTerm) {
    const QString escapedText = QRegularExpression::escape(searchTerm.text);
    if (!searchTerm.wholeWord) {
        return escapedText;
    }

    return QStringLiteral("\\b") + escapedText + QStringLiteral("\\b");
}

/**
 * Checks if a text, that was already prepared for the search term (accents
 * folded for accent-insensitive search terms), matches the search term
 */
bool preparedTextMatchesSearchTerm(const QString &text, const NoteSearchTerm &searchTerm) {
    if (!searchTerm.wholeWord) {
        return text.contains(searchTerm.text, Qt::CaseInsensitive);
    }

    const QRegularExpression expression(
        preparedTextSearchTermPattern(searchTerm),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    return expression.match(text).hasMatch();
}

/**
 * Prepares a text for being searched with a search term
 */
QString prepareTextForSearchTerm(const QString &text, const NoteSearchTerm &searchTerm) {
    return searchTerm.accentInsensitive ? Utils::Misc::foldLatinAccents(text) : text;
}
}    // namespace

/**
 * Searches for text in notes and returns the note ids
 *
 * By default notes that contain every single word will be found, `word1
 * word2` will find all notes that are containing `word1` and `word2`
 *
 * You can search for longer texts by using quotes, `"this word1" word2`
 * will find all notes that are containing `this word1` and `word2`
 *
 * The `word:` and `w:` operators match complete words instead of substrings.
 *
 * If `ignoreAccents` is true, search terms without accented Latin characters
 * also match text with accented Latin characters (e.g. `avion` finds `Avión`)
 */
QVector<int> Note::searchInNotes(QString search, bool ignoreNoteSubFolder, int noteSubFolderId,
                                 const QString &connectionName, bool ignoreAccents) {
    const QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery query(db);
    auto noteIdList = QVector<int>();
    QStringList sqlList;

    // get the active note subfolder id if none was set
    if ((noteSubFolderId == -1) && !ignoreNoteSubFolder) {
        noteSubFolderId = NoteSubFolder::activeNoteSubFolderId();
    }

    // build the string list of the search string
    const QVector<NoteSearchTerm> searchTerms =
        buildSearchTermList(std::move(search), ignoreAccents);
    if (searchTerms.isEmpty()) {
        return noteIdList;
    }

    // SQLite LIKE only performs ASCII case folding and can't ignore accents, so
    // whole-word and accent-insensitive terms are checked in Qt
    const auto isCheckedInQt = [](const NoteSearchTerm &searchTerm) {
        return searchTerm.wholeWord || searchTerm.accentInsensitive;
    };
    const bool hasQtCheckedSearch =
        std::any_of(searchTerms.cbegin(), searchTerms.cend(), isCheckedInQt);
    const bool hasAccentInsensitiveSearch =
        std::any_of(searchTerms.cbegin(), searchTerms.cend(),
                    [](const NoteSearchTerm &searchTerm) { return searchTerm.accentInsensitive; });

    sqlList.reserve(searchTerms.count());

    // we want to search for the text in the note text and the filename
    for (const NoteSearchTerm &searchTerm : searchTerms) {
        if (isCheckedInQt(searchTerm)) {
            sqlList.append(QStringLiteral("1"));
            continue;
        }

        // if we just want to search in the name we use different columns
        // skip encrypted notes if search term is not found in (file) name of note
        sqlList.append(
            searchTerm.nameOnly
                ? QStringLiteral("(name LIKE ? OR file_name LIKE ?)")
                : QStringLiteral(
                      "((note_text LIKE ? AND note_text NOT LIKE '%\n%1\n%') OR name LIKE ?)")
                      .arg(NOTE_TEXT_ENCRYPTION_PRE_STRING));
    }

    QString sql;
    const QString columns = hasQtCheckedSearch ? QStringLiteral("id, name, file_name, note_text")
                                               : QStringLiteral("id");

    // build the query
    if (ignoreNoteSubFolder) {
        sql = QStringLiteral("SELECT %1 FROM note WHERE ").arg(columns) +
              sqlList.join(QStringLiteral(" AND "));
        query.prepare(sql);
    } else {
        sql = QStringLiteral(
                  "SELECT %1 FROM note WHERE note_sub_folder_id = "
                  ":note_sub_folder_id AND ")
                  .arg(columns) +
              sqlList.join(QStringLiteral(" AND "));
        query.prepare(sql);
        query.bindValue(0, noteSubFolderId);
    }

    // add the values to the query
    int bindPosition = ignoreNoteSubFolder ? 0 : 1;
    for (const NoteSearchTerm &searchTerm : searchTerms) {
        if (isCheckedInQt(searchTerm)) {
            continue;
        }

        // bind the values for the note text (or name) and the filename
        const QString queryString = QStringLiteral("%") + searchTerm.text + QStringLiteral("%");
        query.bindValue(bindPosition++, queryString);
        query.bindValue(bindPosition++, queryString);
    }

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        for (int r = 0; query.next(); r++) {
            if (!hasQtCheckedSearch) {
                noteIdList.append(query.value(QStringLiteral("id")).toInt());
                continue;
            }

            const QString name = query.value(QStringLiteral("name")).toString();
            const QString fileName = query.value(QStringLiteral("file_name")).toString();
            const QString noteText = query.value(QStringLiteral("note_text")).toString();
            const bool hasEncryptedText = noteText.contains(
                QStringLiteral("\n%1\n").arg(QStringLiteral(NOTE_TEXT_ENCRYPTION_PRE_STRING)));
            bool matches = true;

            // Fold the accents only once per note, not once per search term
            QString foldedName;
            QString foldedFileName;
            QString foldedNoteText;
            if (hasAccentInsensitiveSearch) {
                foldedName = Utils::Misc::foldLatinAccents(name);
                foldedFileName = Utils::Misc::foldLatinAccents(fileName);
                if (!hasEncryptedText) {
                    foldedNoteText = Utils::Misc::foldLatinAccents(noteText);
                }
            }

            // LIKE narrows the candidates; validate word boundaries and accent-insensitive
            // matches in Qt because SQLite has no built-in support for them.
            for (const NoteSearchTerm &searchTerm : searchTerms) {
                if (!isCheckedInQt(searchTerm)) {
                    continue;
                }

                const bool folded = searchTerm.accentInsensitive;
                const QString &termName = folded ? foldedName : name;
                const QString &termFileName = folded ? foldedFileName : fileName;
                const QString &termNoteText = folded ? foldedNoteText : noteText;

                const bool termMatches =
                    searchTerm.nameOnly
                        ? preparedTextMatchesSearchTerm(termName, searchTerm) ||
                              preparedTextMatchesSearchTerm(termFileName, searchTerm)
                        : preparedTextMatchesSearchTerm(termName, searchTerm) ||
                              (!hasEncryptedText &&
                               preparedTextMatchesSearchTerm(termNoteText, searchTerm));
                if (!termMatches) {
                    matches = false;
                    break;
                }
            }

            if (matches) {
                noteIdList.append(query.value(QStringLiteral("id")).toInt());
            }
        }
    }

    return noteIdList;
}

int Note::countSearchTextInNote(const QString &search) const {
    return _noteText.count(search, Qt::CaseInsensitive);
}

int Note::countSearchTextInNote(const NoteSearchTerm &searchTerm) const {
    if (!searchTerm.wholeWord && !searchTerm.accentInsensitive) {
        return countSearchTextInNote(searchTerm.text);
    }

    const QString text = prepareTextForSearchTerm(_noteText, searchTerm);
    if (!searchTerm.wholeWord) {
        return text.count(searchTerm.text, Qt::CaseInsensitive);
    }

    const QRegularExpression expression(
        preparedTextSearchTermPattern(searchTerm),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    int count = 0;
    QRegularExpressionMatchIterator iterator = expression.globalMatch(text);
    while (iterator.hasNext()) {
        iterator.next();
        ++count;
    }

    return count;
}

/**
 * Builds the list of search terms of a search string
 *
 * If `ignoreAccents` is true, search terms without accented Latin characters
 * will be marked as accent-insensitive
 */
QVector<NoteSearchTerm> Note::buildSearchTermList(QString searchString, bool ignoreAccents) {
    QVector<NoteSearchTerm> searchTerms;
    const auto appendSearchTerm = [&searchTerms, ignoreAccents](QString text) {
        const QString originalText = text;
        NoteSearchTerm searchTerm;
        static const QRegularExpression prefixExpression(QStringLiteral("^(name:|word:|n:|w:)"));

        QRegularExpressionMatch prefixMatch;
        while ((prefixMatch = prefixExpression.match(text)).hasMatch()) {
            const QString prefix = prefixMatch.captured(1);
            if (prefix == QStringLiteral("name:") || prefix == QStringLiteral("n:")) {
                searchTerm.nameOnly = true;
                searchTerm.namePrefix = prefix;
            } else {
                searchTerm.wholeWord = true;
                searchTerm.wordPrefix = prefix;
            }
            text.remove(0, prefix.size());
        }

        searchTerm.text = text;
        if (searchTerm.text.isEmpty() || originalText.size() < 2) {
            return;
        }

        searchTerm.accentInsensitive =
            ignoreAccents && Utils::Misc::isAccentInsensitiveSearchText(searchTerm.text);

        const auto duplicate = std::find_if(
            searchTerms.cbegin(), searchTerms.cend(), [&searchTerm](const NoteSearchTerm &term) {
                return term.text == searchTerm.text && term.nameOnly == searchTerm.nameOnly &&
                       term.wholeWord == searchTerm.wholeWord;
            });
        if (duplicate == searchTerms.cend()) {
            searchTerms.append(searchTerm);
        }
    };

    // Keep quoted text together, including any preceding search operators.
    static const QRegularExpression quotedExpression(
        QStringLiteral("((?:(?:name:|word:|n:|w:))*)\"([^\"]+)\""));
    QRegularExpressionMatchIterator iterator = quotedExpression.globalMatch(searchString);
    QStringList quotedStrings;
    while (iterator.hasNext()) {
        const QRegularExpressionMatch match = iterator.next();
        appendSearchTerm(match.captured(1) + match.captured(2));
        quotedStrings.append(match.captured(0));
    }
    for (const QString &quotedString : quotedStrings) {
        searchString.remove(quotedString);
    }

    searchString.remove(QChar('"'));
    const QStringList unquotedStrings = searchString.simplified().split(QChar(' '));
    for (const QString &text : unquotedStrings) {
        appendSearchTerm(text);
    }

    return searchTerms;
}

/**
 * Returns a regular expression pattern to find the search term in unmodified
 * text, e.g. to highlight it
 *
 * The pattern is meant to be used case-insensitively.
 */
QString Note::searchTermRegularExpression(const NoteSearchTerm &searchTerm) {
    const QString pattern =
        searchTerm.accentInsensitive
            ? Utils::Misc::accentInsensitiveRegularExpressionPattern(searchTerm.text)
            : QRegularExpression::escape(searchTerm.text);
    if (!searchTerm.wholeWord) {
        return pattern;
    }

    return QStringLiteral("\\b") + pattern + QStringLiteral("\\b");
}

bool Note::textMatchesSearchTerm(const QString &text, const NoteSearchTerm &searchTerm) {
    return preparedTextMatchesSearchTerm(prepareTextForSearchTerm(text, searchTerm), searchTerm);
}

/**
 * Builds a string list of a search string
 */
QStringList Note::buildQueryStringList(QString searchString, bool escapeForRegularExpression,
                                       bool removeSearchPrefix) {
    const QVector<NoteSearchTerm> searchTerms = buildSearchTermList(std::move(searchString));
    QStringList queryStrings;
    queryStrings.reserve(searchTerms.count());
    for (const NoteSearchTerm &searchTerm : searchTerms) {
        QString text = escapeForRegularExpression ? QRegularExpression::escape(searchTerm.text)
                                                  : searchTerm.text;
        if (!removeSearchPrefix) {
            text.prepend(searchTerm.namePrefix + searchTerm.wordPrefix);
        }
        queryStrings.append(text);
    }

    return queryStrings;
}

QStringList Note::fetchNoteNamesInCurrentNoteSubFolder() {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    QStringList list;
    const int noteSubFolderId = NoteSubFolder::activeNoteSubFolderId();

    query.prepare(
        QStringLiteral("SELECT DISTINCT(name) FROM note WHERE "
                       "note_sub_folder_id = :note_sub_folder_id "
                       "ORDER BY file_last_modified DESC"));
    query.bindValue(QStringLiteral(":note_sub_folder_id"), noteSubFolderId);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        for (int r = 0; query.next(); r++) {
            QString name = query.value(QStringLiteral("name")).toString();
            if (!name.isEmpty()) {
                list.append(name);
            }
        }
    }

    return list;
}

QStringList Note::fetchNoteNames() {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    QStringList list;

    query.prepare(
        QStringLiteral("SELECT DISTINCT(name) FROM note "
                       "ORDER BY file_last_modified DESC"));

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        for (int r = 0; query.next(); r++) {
            const QString name = query.value(QStringLiteral("name")).toString();
            if (!name.isEmpty()) {
                list.append(name);
            }
        }
    }

    return list;
}

QStringList Note::fetchNoteFileNames() {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    QStringList list;

    query.prepare(QStringLiteral("SELECT file_name FROM note ORDER BY file_last_modified DESC"));
    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        for (int r = 0; query.next(); r++) {
            list.append(query.value(QStringLiteral("file_name")).toString());
        }
    }

    return list;
}

/**
 * Fetches the ids of all notes that contain a text part in their note text
 *
 * If `ignoreAccents` is true, accents of Latin characters are ignored in
 * both the text part and the note text, and the case of all characters is
 * ignored (e.g. `avion` and `Avión` find both `Avion` and `avión`)
 */
QVector<int> Note::fetchAllIdsByNoteTextPart(const QString &textPart, bool ignoreAccents) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    QVector<int> list;

    if (ignoreAccents) {
        // SQLite can't ignore accents, so we need to check the note texts in Qt
        query.prepare(
            QStringLiteral("SELECT id, note_text FROM note "
                           "ORDER BY file_last_modified DESC"));
    } else {
        query.prepare(
            QStringLiteral("SELECT id FROM note WHERE note_text LIKE :text "
                           "ORDER BY file_last_modified DESC"));
        query.bindValue(QStringLiteral(":text"),
                        QStringLiteral("%") + textPart + QStringLiteral("%"));
    }

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else {
        const QString foldedTextPart =
            ignoreAccents ? Utils::Misc::foldLatinAccents(textPart) : QString();

        for (int r = 0; query.next(); r++) {
            if (ignoreAccents &&
                !Utils::Misc::foldLatinAccents(query.value(QStringLiteral("note_text")).toString())
                     .contains(foldedTextPart, Qt::CaseInsensitive)) {
                continue;
            }

            list.append(query.value(QStringLiteral("id")).toInt());
        }
    }

    return list;
}

bool Note::storeNewText(QString text) {
    if (!this->fileWriteable() || !Utils::Misc::isNoteEditingAllowed()) {
        return false;
    }

    // Prevent storing empty text over existing note content
    // This protects against accidentally clearing notes with substantial content
    if (text.isEmpty() && _fileSize > 100) {
        qWarning() << __func__ << " - Refusing to store empty text over existing note with size"
                   << _fileSize << " - file:" << fullNoteFilePath();
        return false;
    }

    this->_noteText = std::move(text);
    this->_hasDirtyData = true;

    return this->store();
}

void Note::setDecryptedText(QString text) { this->_decryptedNoteText = std::move(text); }

bool Note::storeNewDecryptedText(QString text, bool persistDecryptedText) {
    if (!Utils::Misc::isNoteEditingAllowed()) {
        return false;
    }

    const QString currentDecryptedText = _decryptedNoteText.isEmpty() && hasEncryptedNoteText()
                                             ? fetchDecryptedNoteText()
                                             : _decryptedNoteText;

    if (text == currentDecryptedText) {
        return false;
    }

    const bool wasDirty = _hasDirtyData;
    this->_decryptedNoteText = std::move(text);
    this->_hasDirtyData = true;

    if (persistDecryptedText) {
        return this->store();
    }

    return wasDirty || this->storeDirtyStateOnly();
}

bool Note::storeDirtyStateOnly() {
    if (_id <= 0) {
        return store();
    }

    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral("UPDATE note SET has_dirty_data = :has_dirty_data, "
                       "modified = :modified WHERE id = :id"));

    const QDateTime modified = QDateTime::currentDateTime();
    query.bindValue(QStringLiteral(":has_dirty_data"), _hasDirtyData ? 1 : 0);
    query.bindValue(QStringLiteral(":modified"), modified);
    query.bindValue(QStringLiteral(":id"), _id);

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
        return false;
    }

    _modified = modified;
    return true;
}

/**
 * Returns the default note file extension (`md`, `txt` or custom extensions)
 */
QString Note::defaultNoteFileExtension() {
    return SettingsService()
        .value(QStringLiteral("defaultNoteFileExtension"), QStringLiteral("md"))
        .toString();
}

/**
 * Returns the a list of all note file extensions
 */
QStringList Note::noteFileExtensionList(const QString &prefix) {
    const SettingsService settings;
    QStringList list = settings.value(QStringLiteral("noteFileExtensionList")).toStringList();
    list.removeDuplicates();

    if (list.isEmpty()) {
        list << defaultNoteFileExtension();
    }

    if (!prefix.isEmpty()) {
        list.replaceInStrings(QRegularExpression(QStringLiteral("^")), prefix);
    }

    return list;
}

/**
 * Checks if it is allowed to have a different note file name than the headline
 */
bool Note::allowDifferentFileName() {
    return NoteFolder::currentNoteFolder()
        .settingsValue(QStringLiteral("allowDifferentNoteFileName"))
        .toBool();
}

//
// inserts or updates a note object in the database
//
bool Note::store() {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    if (_fileName.isEmpty()) {
        // don't store notes with empty filename and empty name
        if (_name.isEmpty()) {
            return false;
        }

        generateFileNameFromName();
    }

    if (_id > 0) {
        query.prepare(
            QStringLiteral("UPDATE note SET "
                           "name = :name,"
                           "share_url = :share_url,"
                           "share_id = :share_id,"
                           "share_permissions = :share_permissions,"
                           "file_name = :file_name,"
                           "file_size = :file_size,"
                           "note_sub_folder_id = :note_sub_folder_id,"
                           "note_text = :note_text,"
                           "decrypted_note_text = :decrypted_note_text,"
                           "has_dirty_data = :has_dirty_data, "
                           "file_last_modified = :file_last_modified,"
                           "file_created = :file_created,"
                           "crypto_key = :crypto_key,"
                           "crypto_password = :crypto_password,"
                           "file_checksum = :file_checksum,"
                           "modified = :modified "
                           "WHERE id = :id"));
        query.bindValue(QStringLiteral(":id"), _id);
    } else {
        query.prepare(
            QStringLiteral("INSERT INTO note"
                           "(name, share_url, share_id, share_permissions, file_name, "
                           "file_size, note_text, has_dirty_data, "
                           "file_last_modified, file_created, crypto_key,"
                           "modified, crypto_password, decrypted_note_text, "
                           "note_sub_folder_id, file_checksum) "
                           "VALUES (:name, :share_url, :share_id, :share_permissions, "
                           ":file_name, :file_size, :note_text,"
                           ":has_dirty_data, :file_last_modified,"
                           ":file_created, :crypto_key, :modified,"
                           ":crypto_password, :decrypted_note_text,"
                           ":note_sub_folder_id, :file_checksum)"));
    }

    const QDateTime modified = QDateTime::currentDateTime();

    // get the size of the note text
    const QByteArray &bytes = _noteText.toUtf8();
    _fileSize = bytes.size();

    query.bindValue(QStringLiteral(":name"), _name);
    query.bindValue(QStringLiteral(":share_url"), _shareUrl);
    query.bindValue(QStringLiteral(":share_id"), _shareId);
    query.bindValue(QStringLiteral(":share_permissions"), _sharePermissions);
    query.bindValue(QStringLiteral(":file_name"), _fileName);
    query.bindValue(QStringLiteral(":file_size"), _fileSize);
    query.bindValue(QStringLiteral(":note_sub_folder_id"), _noteSubFolderId);
    query.bindValue(QStringLiteral(":note_text"), _noteText);
    query.bindValue(QStringLiteral(":decrypted_note_text"), _decryptedNoteText);
    query.bindValue(QStringLiteral(":has_dirty_data"), _hasDirtyData ? 1 : 0);
    query.bindValue(QStringLiteral(":file_created"), _fileCreated);
    query.bindValue(QStringLiteral(":file_last_modified"), _fileLastModified);
    query.bindValue(QStringLiteral(":crypto_key"), _cryptoKey);
    query.bindValue(QStringLiteral(":crypto_password"), _cryptoPassword);
    query.bindValue(QStringLiteral(":file_checksum"), _fileChecksum);
    query.bindValue(QStringLiteral(":modified"), modified);

    // on error
    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
        return false;
    } else if (_id == 0) {    // on insert
        _id = query.lastInsertId().toInt();
    }

    this->_modified = modified;
    noteIndexRevision.fetch_add(1, std::memory_order_relaxed);
    return true;
}

/**
 * Stores a note text file to disk
 * The file name will be changed if needed
 *
 * @return true if note was stored
 */
bool Note::storeNoteTextFileToDisk() {
    bool currentNoteTextChanged = false;

    // We couldn't set a default parameter for currentNoteTextChanged, because that
    // would only work with a pointer and then the app would crash when
    // currentNoteTextChanged would get assigned a value
    return storeNoteTextFileToDisk(currentNoteTextChanged);
}

/**
 * Stores a note text file to disk
 * The file name will be changed if needed
 *
 * @param currentNoteTextChanged true if the note text was changed during a rename
 * @param wasCancelledDueToExternalModification true if the save was cancelled because file was
 * modified externally
 * @return true if note was stored
 */
bool Note::storeNoteTextFileToDisk(bool &currentNoteTextChanged,
                                   bool *wasCancelledDueToExternalModification) {
#ifdef INTEGRATION_TESTS
    Q_UNUSED(wasCancelledDueToExternalModification)
#endif

    const Note oldNote = *this;
    // Never silently drop the password when saving an already encrypted note.
    // Keep both the ciphertext and pending edits intact if credentials were lost.
    // Check decryption only for missing passwords, so normal autosaves avoid another expensive KDF.
    // Passwordless encryption scripts may still be able to decrypt the note.
    if (!_decryptedNoteText.isEmpty() && _cryptoPassword.isEmpty() && hasEncryptedNoteText() &&
        !canDecryptNoteText()) {
        qWarning() << __func__ << " - Refusing to save encrypted note with missing credentials";
        return false;
    }

    const QString oldName = _name;
    const QString oldNoteFilePath = fullNoteFilePath();
    const bool oldNoteFilePathIsSafe = Utils::Misc::isSafeRelativePath(relativeNoteFilePath()) &&
                                       NoteFolder::isCurrentNotePathAllowed(oldNoteFilePath);
    TrashItem trashItem = TrashItem::prepare(this);

    // Keep the user-created link name when the linked note's headline changes.
    const bool preserveLinkName = QFileInfo(oldNoteFilePath).isSymLink();
    if (!preserveLinkName && allowDifferentFileName()) {
        // check if a QML function wants to set another note file name and
        // modify it accordingly
        modifyNoteTextFileNameFromQMLHook();
    } else if (!preserveLinkName) {
        // checks if filename has to be changed (and change it if needed)
        handleNoteTextFileName();
    }

    const QString newName = _name;
    bool noteFileWasRenamed = false;

    // Names can come from synced, imported or linked data. Require containment
    // unless this note folder explicitly trusts external symlinks.
    if (!Utils::Misc::isSafeRelativePath(relativeNoteFilePath()) ||
        !NoteFolder::isCurrentNotePathAllowed(fullNoteFilePath())) {
        qWarning() << __func__ << " - Refusing to store note outside of the note folder:"
                   << relativeNoteFilePath();
        return false;
    }

    // rename the current note file if the file name changed
    if (oldName != newName) {
        QFile oldFile(oldNoteFilePath);

        // rename the note file
        // A new headline may have started as a path before filename cleanup.
        // Save its cleaned name, but never inspect or rename that unsafe old path.
        if (oldNoteFilePathIsSafe && oldFile.exists()) {
            noteFileWasRenamed = oldFile.rename(fullNoteFilePath());
            qDebug() << __func__ << " - 'noteFileWasRenamed': " << noteFileWasRenamed;

            // Restore the created date of the current note under Windows,
            // because it gets set to the current date when note is renamed
            restoreCreatedDate();
        }

        // Skip external modification checks for this save cycle because the
        // filename change is an internal operation.
        _fileChecksum.clear();
    }

    QFile::OpenMode flags = QIODevice::WriteOnly;
    const SettingsService settings;
    const bool useUNIXNewline = settings.value(QStringLiteral("useUNIXNewline")).toBool();

    if (!useUNIXNewline) {
        flags |= QIODevice::Text;
    }

    // Check if we should ignore all changes
    const bool ignoreAllExternalModifications =
        settings.value(QStringLiteral("ignoreAllExternalModifications")).toBool();

    // Check if checksum checks are enabled
    const bool enableNoteChecksumChecks =
        settings.value(QStringLiteral("enableNoteChecksumChecks"), false).toBool();

    // Static set to track files that currently have a TextDiffDialog open
    static QSet<QString> filesWithOpenDiffDialog;

    // Check if the file was modified externally by comparing checksums
    if (enableNoteChecksumChecks && !ignoreAllExternalModifications && fileExists() &&
        !_fileChecksum.isEmpty()) {
        // Read the current file content using the same flags as when writing
        // to ensure newline handling is consistent (important on Windows)
        QFile checkFile(fullNoteFilePath());
        if (checkFile.open(Utils::Misc::getNoteFileOpenFlags())) {
            QTextStream checkIn(&checkFile);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            checkIn.setCodec("UTF-8");
#endif
            QString currentFileText = checkIn.readAll();
            checkFile.close();

            // Calculate checksum of current file content
            QString currentChecksum = calculateChecksum(currentFileText);

            // If checksums don't match, the file was modified externally
            if (currentChecksum != _fileChecksum) {
                qWarning() << "Note file was modified externally, showing diff dialog";
#ifndef INTEGRATION_TESTS
                const QString noteFilePath = fullNoteFilePath();

                // Check if NoteDiffDialog is open - if so, skip showing the diff dialog
                MainWindow *mainWindow = MainWindow::instance();
                if (mainWindow != nullptr && mainWindow->isNoteDiffDialogOpen()) {
                    qDebug() << "NoteDiffDialog is open, skipping TextDiffDialog";
                    // Just update the checksum and return false to prevent saving
                    _noteText = currentFileText;
                    _fileChecksum = currentChecksum;

                    if (wasCancelledDueToExternalModification != nullptr) {
                        *wasCancelledDueToExternalModification = true;
                    }

                    return false;
                }

                // Check if TextDiffDialog is already open for this file
                if (filesWithOpenDiffDialog.contains(noteFilePath)) {
                    qDebug() << "TextDiffDialog is already open for this file, skipping";
                    // Just update the checksum and return false to prevent saving
                    _noteText = currentFileText;
                    _fileChecksum = currentChecksum;

                    if (wasCancelledDueToExternalModification != nullptr) {
                        *wasCancelledDueToExternalModification = true;
                    }

                    return false;
                }

                // Mark this file as having a dialog open
                filesWithOpenDiffDialog.insert(noteFilePath);

                // Show diff dialog to let user decide what to do
                TextDiffDialog dialog(
                    nullptr, QObject::tr("Note file was modified externally"),
                    QObject::tr(
                        "The note file '%1' was modified externally while you had unsaved "
                        "changes.\n\n"
                        "The editor below shows YOUR version. The differences view shows changes "
                        "between "
                        "the external file (in red) and your version (in green).\n\n"
                        "Click 'OK' to save YOUR version and overwrite the external changes.\n"
                        "Click 'Cancel' to discard your changes and keep the external version.")
                        .arg(_fileName),
                    currentFileText, _noteText, QStringLiteral("note-checksum-diff"));

                int dialogResult = dialog.exec();

                // Remove file from tracking set when dialog closes
                filesWithOpenDiffDialog.remove(noteFilePath);

                if (dialogResult == QDialog::Accepted) {
                    if (dialog.resultAccepted()) {
                        // User chose to use their edited text from the dialog
                        _noteText = dialog.resultText();
                    } else {
                        // User chose to cancel, keep the external version
                        _noteText = currentFileText;
                        _fileChecksum = currentChecksum;

                        // Mark that we cancelled due to external modification
                        if (wasCancelledDueToExternalModification != nullptr) {
                            *wasCancelledDueToExternalModification = true;
                        }

                        return false;
                    }
                } else {
                    // Dialog was closed without accepting, keep the external version
                    _noteText = currentFileText;
                    _fileChecksum = currentChecksum;

                    // Mark that we cancelled due to external modification
                    if (wasCancelledDueToExternalModification != nullptr) {
                        *wasCancelledDueToExternalModification = true;
                    }

                    return false;
                }
#endif
            }
        }
    }

    const bool fileExists = this->fileExists();

    // assign the tags to the new name if the name has changed
    if (oldName != newName) {
        if (oldNoteFilePathIsSafe && !noteFileWasRenamed && QFileInfo::exists(oldNoteFilePath) &&
            TrashItem::isLocalTrashEnabled()) {
            qDebug() << __func__ << " - 'trashItem': " << trashItem;

            // trash the old note
            trashItem.doTrashing();
        }

        // rename the note file names of note tag links
        Tag::renameNoteFileNamesOfLinks(oldName, newName, this->getNoteSubFolder());

        // handle the replacing of all note urls if a note was renamed
        // (we couldn't make currentNoteTextChanged a pointer or the app would crash)
        currentNoteTextChanged = handleNoteMoving(oldNote);
    }

    const bool ensureFinalNewline =
        settings.value(QStringLiteral("Editor/ensureEmptyLastLine"), false).toBool();
    if (ensureFinalNewline) {
        ensureEmptyLastLine();
    }

    // if we find a decrypted text to encrypt, then we attempt to encrypt it
    if (!_decryptedNoteText.isEmpty()) {
        const QString decryptedNoteText = _decryptedNoteText;
        Note encryptedNote = *this;
        encryptedNote._noteText = decryptedNoteText;
        const QString encryptedNoteText = encryptedNote.encryptNoteText(false);
        if (encryptedNoteText.isEmpty()) {
            return false;
        }

        if (_id > 0) {
            const Note latestNote = Note::fetch(_id);
            if (latestNote.isFetched() && !latestNote._decryptedNoteText.isEmpty() &&
                latestNote._decryptedNoteText != decryptedNoteText) {
                qDebug()
                    << __func__
                    << " - encrypted note changed while encryption was running, deferring save";
                return false;
            }
        }

        _noteText = encryptedNoteText;
        _decryptedNoteText = QLatin1String("");
    }

    // Encrypted notes also need a newline after their encrypted envelope.
    if (ensureFinalNewline) {
        ensureEmptyLastLine(_noteText);
    }

    // transform all types of newline to \n
    // (maybe the ownCloud-sync works better then)
    const QString text = Utils::Misc::transformLineFeeds(this->_noteText);

    // Prevent writing empty notes to disk if the note previously had content
    // This protects against accidentally overwriting notes with empty content
    if (text.isEmpty() && ((_fileSize > 100 && fileExists) || oldNote.hasEncryptedNoteText())) {
        qWarning() << __func__ << " - Refusing to write empty note to disk when note previously had"
                   << _fileSize << "bytes - file:" << fullNoteFilePath();
        return false;
    }

    QFile file(fullNoteFilePath());

    qDebug() << "storing note file: " << this->_fileName;

    if (!file.open(flags)) {
        qCritical() << QObject::tr(
                           "Could not store note file: %1 - Error "
                           "message: %2")
                           .arg(file.fileName(), file.errorString());

#ifndef INTEGRATION_TESTS
        MainWindow::instance()->showStatusBarMessage(
            QObject::tr("Could not store note file: %1 - Error "
                        "message: %2")
                .arg(relativeNoteFilePath(), file.errorString()),
            QStringLiteral("❌️"), 20000);
#endif

        return false;
    }

    //    diff_match_patch *diff = new diff_match_patch();
    //    QList<Diff> diffList = diff->diff_main( this->noteText, text );

    //    QString html = diff->diff_prettyHtml( diffList );
    //    diff->diff_cleanupSemantic( diffList );
    //    qDebug() << __func__ << " - 'diffList': " << diffList[0].toString();
    //    qDebug() << __func__ << " - 'html': " << html;

    QTextStream out(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    out.setCodec("UTF-8");
#endif
    out << text;
    out.flush();
    file.flush();
    file.close();

    // Update the checksum after writing to disk (if enabled)
    if (enableNoteChecksumChecks) {
        this->_fileChecksum = calculateChecksum(text);
    } else {
        this->_fileChecksum.clear();
    }

    this->_hasDirtyData = false;
    const QDateTime fileLastModified = QFileInfo(fullNoteFilePath()).lastModified();
    this->_fileLastModified =
        fileLastModified.isValid() ? fileLastModified : QDateTime::currentDateTime();

    if (!fileExists || !this->_fileCreated.isValid()) {
        this->_fileCreated = this->_fileLastModified;
    }

    const bool noteStored = this->store();

    // if note was stored but the note file wasn't renamed do some more checks
    // whether we need to remove the old note file
    if (noteStored && !noteFileWasRenamed && oldNoteFilePathIsSafe) {
        QFile oldFile(oldNoteFilePath);
        const QFileInfo oldFileInfo(oldFile);
        const QFile newFile(fullNoteFilePath());
        const QFileInfo newFileInfo(newFile);

        // in the end we want to remove the old note file if note was stored and
        // filename has changed
        // #1190: we also need to check if the files are the same even if the
        // name is not the same for NTFS
        if ((fullNoteFilePath() != oldNoteFilePath) && (oldFileInfo != newFileInfo)) {
            // remove the old note file
            if (oldFile.exists() && oldFileInfo.isFile() && oldFileInfo.isReadable() &&
                oldFile.remove()) {
                qInfo() << QObject::tr("Renamed note-file was removed: %1").arg(oldFile.fileName());

            } else {
                qWarning() << QObject::tr(
                                  "Could not remove renamed note-file: %1"
                                  " - Error message: %2")
                                  .arg(oldFile.fileName(), oldFile.errorString());
            }
        }
    }

    return noteStored;
}

/**
 * Restores the created date of the current note under Windows,
 * because it gets set to the current date when note is renamed
 *
 * See: https://github.com/pbek/QOwnNotes/issues/1743
 */
void Note::restoreCreatedDate() {
#ifdef Q_OS_WIN32
    // QDateTime to FILETIME conversion
    // see: https://stackoverflow.com/questions/19704817/qdatetime-to-filetime
    QDateTime origin(QDate(1601, 1, 1), QTime(0, 0, 0, 0), Qt::UTC);
    const qint64 _100nanosecs = 10000 * origin.msecsTo(_fileCreated);
    FILETIME fileTime;
    fileTime.dwLowDateTime = _100nanosecs;
    fileTime.dwHighDateTime = (_100nanosecs >> 32);

    LPCWSTR filePath = (const wchar_t *)QDir::toNativeSeparators(fullNoteFilePath()).utf16();
    HANDLE fileHandle =
        CreateFile(filePath, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

    // set the created date to the old created date before the rename
    // see:
    // https://stackoverflow.com/questions/10041651/changing-the-file-creation-date-in-c-using-windows-h-in-windows-7
    SetFileTime(fileHandle, &fileTime, (LPFILETIME) nullptr, (LPFILETIME) nullptr);
    CloseHandle(fileHandle);
#endif
}

/**
 * Does a file name cleanup
 */
QString Note::cleanupFileName(QString name) {
    // remove characters from the name that are problematic
    static const QRegularExpression re(QStringLiteral(R"([\/\\:])"));
    name.remove(re);

    // remove multiple whitespaces from the name
    static const QRegularExpression re1(QStringLiteral("\\s+"));
    name.replace(re1, QStringLiteral(" "));

    return name;
}

/**
 * Does the extended filename cleanup
 * Will be triggered mainly on FAT and NTFS filesystems
 *
 * @param name
 * @return
 */
QString Note::extendedCleanupFileName(QString name) {
    // replace characters that cause problems on certain filesystems when
    // present in filenames with underscores
    static const QRegularExpression re(QStringLiteral(R"([\/\\:<>\"\|\?\*])"));
    name.replace(re, QStringLiteral(" "));

    return name;
}

/**
 * Checks if a QML function wants to set another note file name and
 * modifies it accordingly
 */
bool Note::modifyNoteTextFileNameFromQMLHook() {
    // check if a QML function wants to set another note name
    const QString newName = ScriptingService::instance()->callHandleNoteTextFileNameHook(this);

    // set the file name from the QML hook
    if (!newName.isEmpty() && (newName != _name)) {
        qDebug() << __func__ << " - 'newName': " << newName;

        // store new name and filename
        _name = newName;
        _fileName = newName + QStringLiteral(".") + fileNameSuffix();
        return store();
    }

    return false;
}

/**
 * Checks if the filename has to be changed
 * Generates a new name and filename and removes the old file
 * (the new file is not stored to a note text file!)
 *
 * @return (bool) true if filename was changed
 */
bool Note::handleNoteTextFileName() {
    QString noteText = _noteText;

    // Remove front matter before deriving the filename.
    noteText.remove(0, Utils::NoteFrontMatter::bodyStart(noteText));

    // remove html comment from start of Markdown text
    if (noteText.startsWith(QLatin1String("<!--"))) {
        static const QRegularExpression re(QStringLiteral(R"(^<!--.+?-->((\r\n)|(\n\r)|\r|\n))"),
                                           QRegularExpression::DotMatchesEverythingOption);
        noteText.remove(re);
    }

    // split the text into a string list
    static const QRegularExpression re(QStringLiteral(R"((\r\n)|(\n\r)|\r|\n)"));
    const QStringList noteTextLines = noteText.trimmed().split(re);
    const int noteTextLinesCount = noteTextLines.count();

    // do nothing if there is no text
    if (noteTextLinesCount == 0) {
        return false;
    }

    QString name = noteTextLines.at(0).trimmed();
    // do nothing if the first line is empty
    if (name.isEmpty()) {
        return false;
    }

    // remove a leading "# " for Markdown headlines
    static const QRegularExpression headlinesRE(QStringLiteral("^#\\s"));
    name.remove(headlinesRE);

    // If the user enabled "don't use leading emojis in note filename", strip
    // the leading emoji (and any following space) from the name before it is
    // used to derive the filename
    if (Utils::Misc::isStripLeadingEmojiFromNoteFilename()) {
        const QString emoji = extractLeadingEmoji(name);
        if (!emoji.isEmpty()) {
            name = name.mid(emoji.length()).trimmed();
        }
    }

    // cleanup additional characters
    name = cleanupFileName(name);

    if (name.isEmpty()) {
        name = QObject::tr("Note");
    }

    // check if name has changed
    if (name != this->_name) {
        qDebug() << __func__ << " - 'name' was changed: " << name;
        QString fileName = generateNoteFileNameFromName(name);

        // only try to find a new name if the filename in lowercase has changed
        // to prevent troubles on case-insensitive filesystems like NTFS
        if (fileName.toLower() != this->_fileName.toLower()) {
            int nameCount = 0;
            const QString nameBase = name;

            // Check if a *different* note with this filename already exists
            // in the subfolder this note is actually being stored in.
            //
            // Without the explicit subfolder id, fetchByFileName() falls
            // back to whatever subfolder happens to be active in the UI,
            // which is frequently not this note's own subfolder (e.g.
            // during a Joplin/Evernote import into a specific target
            // subfolder) -- that let two notes with an identical title
            // inside the same target subfolder collide undetected, silently
            // overwriting one another on disk.
            //
            // Excluding this note's own id matters because
            // handleNoteTextFileName() is called again for every note from
            // storeNoteTextFileToDisk() (up to a few times per note during
            // import, as image/attachment handling re-save the note text).
            // The note's *text* never has its title line rewritten with the
            // chosen suffix (see the comment below), so "name" recomputed
            // from the text keeps not matching the already-suffixed
            // "_name" on every later call, re-entering this loop. Once this
            // note has stored itself once under, say, "Title 1", it would
            // otherwise find its own row at that candidate and treat it as
            // a collision with itself, escalating to "Title 2", "Title 3",
            // ... on every subsequent call instead of keeping its name.
            //
            // The exclusion is done inside the query itself (fetchByFileName's
            // excludeNoteId) rather than via a post-fetch id check, so that a
            // database already holding duplicate rows for this filename --
            // the exact state this loop is meant to clean up -- still turns
            // up the *other* row instead of matching this note's own first.
            const int excludeNoteId = this->_id > 0 ? this->_id : -1;
            while (true) {
                const Note existingNote =
                    Note::fetchByFileName(fileName, this->_noteSubFolderId, excludeNoteId);
                if (!existingNote.isFetched()) {
                    break;
                }

                // find new filename for the note
                name = nameBase + QStringLiteral(" ") + QString::number(++nameCount);
                fileName = generateNoteFileNameFromName(name);
                qDebug() << __func__ << " - 'override fileName': " << fileName;

                if (nameCount > 1000) {
                    break;
                }
            }
        }

        // update the first line of the note text
        // TODO(pbek): UI has to be updated too then!
        // update: we now try not to change the first line of the note,
        //         this doesn't seem to trouble Nextcloud / ownCloud notes
        //         a lot, but it renames the notes to its own liking
        //        noteTextLines[0] = name;
        //        this->noteText = noteTextLines.join("\n");

        // set the new name and filename
        this->_name = name;
        generateFileNameFromName();

        // let's check if we would be able to write to the file
        if (!canWriteToNoteFile()) {
            qDebug() << __func__ << " - cannot write to file " << this->_fileName
                     << " - we will try another filename";

            // we try to replace some more characters (mostly for Windows
            // filesystems)
            name = extendedCleanupFileName(name);

            this->_name = name;
            generateFileNameFromName();
        }

        return this->store();
    }

    return false;
}

/**
 * Generates a note filename from a name
 *
 * @param name
 * @return
 */
QString Note::generateNoteFileNameFromName(const QString &name) {
    return name + QStringLiteral(".") + defaultNoteFileExtension();
}

/**
 * Generates filename of the note from it's name
 */
void Note::generateFileNameFromName() { _fileName = generateNoteFileNameFromName(_name); }

/**
 * Checks if we can write to the note file
 *
 * @return
 */
bool Note::canWriteToNoteFile() {
    const QString path = fullNoteFilePath();
    // Filename cleanup calls this probe before the main save guard.
    if (!Utils::Misc::isSafeRelativePath(relativeNoteFilePath()) ||
        !NoteFolder::isCurrentNotePathAllowed(path)) {
        return false;
    }
    // Capture existence *before* opening -- opening below can itself create
    // the file, which would make a post-open check always see it as
    // "already there".
    const bool fileExistedBefore = QFile::exists(path);

    QFile file(path);
    // WriteOnly | Append probes writability without truncating: WriteOnly
    // alone implies Truncate, but combining it with Append suppresses that,
    // same as ReadWrite would. Unlike ReadWrite though, this doesn't also
    // require read permission on the file, so it won't misreport a
    // write-only-permissioned file as unwritable.
    const bool canWrite = file.open(QIODevice::WriteOnly | QIODevice::Append);

    if (file.isOpen()) {
        file.close();

        if (!fileExistedBefore) {
            file.remove();
        }
    }

    return canWrite;
}

QString Note::readPropertyEditSource() const {
    const QString path = fullNoteFilePath();
    if (!isFetched() || !Utils::Misc::isSafeRelativePath(relativeNoteFilePath()) ||
        !NoteFolder::isCurrentNotePathAllowed(path) || !QFileInfo(path).isFile()) {
        return {};
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    const QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) return {};

    // Keep the BOM and original line endings, and refuse a lossy UTF-8 conversion.
    QString source = QString::fromUtf8(bytes);
    if (bytes.startsWith("\xef\xbb\xbf")) source.prepend(QChar(0xfeff));
    return source.toUtf8() == bytes ? source : QString();
}

Note::PropertySaveResult Note::savePropertyValue(const QString &source,
                                                 const Utils::NoteFrontMatter::Property &property) {
    using FrontMatter = Utils::NoteFrontMatter;
    using Result = PropertySaveResult;
    if (source.isNull() || !isFetched() || !Utils::Misc::isNoteEditingAllowed() ||
        !Utils::Misc::isSafeRelativePath(relativeNoteFilePath()) ||
        !NoteFolder::isCurrentNotePathAllowed(fullNoteFilePath()) || !fileWriteable() ||
        hasEncryptedNoteText() || property.key.isEmpty()) {
        return Result::Unavailable;
    }
    if (getHasDirtyData() || Note::fetch(getId()).getHasDirtyData()) return Result::Conflict;
    const QString path = fullNoteFilePath();
    // Write to the actual note rather than replacing a user-created symlink.
    const QString target = QFileInfo(path).canonicalFilePath();
    if (target.isEmpty() || readPropertyEditSource() != source) return Result::Conflict;

    const FrontMatter frontMatter(source);
    const auto &properties = frontMatter.properties();
    const auto original =
        std::find_if(properties.cbegin(), properties.cend(),
                     [&property](const auto &item) { return item.key == property.key; });
    if (original == properties.cend() || original->type != property.type)
        return Result::Unavailable;
    const auto edit = frontMatter.setProperty(property.key, property);
    if (!edit.isValid()) return Result::Unavailable;
    if (edit.length == 0 && edit.replacement.isEmpty()) return Result::Unchanged;

    QString updated = source;
    updated.replace(edit.start, edit.length, edit.replacement);
    const QByteArray bytes = updated.toUtf8();
    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size())
        return Result::WriteFailed;
    // Recheck the file immediately before replacing it in case sync ran during the write.
    if (readPropertyEditSource() != source || QFileInfo(path).canonicalFilePath() != target)
        return Result::Conflict;
    if (!file.commit()) return Result::WriteFailed;

    return updateNoteTextFromDisk() && store() ? Result::Saved : Result::IndexFailed;
}

bool Note::updateNoteTextFromDisk() {
    if (!isFetched()) {
        return false;
    }

    QFile file(fullNoteFilePath());

    // Use the same flags as when writing to ensure consistent newline handling
    if (!file.open(Utils::Misc::getNoteFileOpenFlags())) {
        qDebug() << __func__ << " - 'file': " << file.fileName();
        qDebug() << __func__ << " - " << file.errorString();
        return false;
    }

    // Update the last modified date
    QFileInfo fileInfo;
    fileInfo.setFile(file);
    this->_fileLastModified = fileInfo.lastModified();

    // Check the file size before reading
    const qint64 fileSize = fileInfo.size();

    // Prevent overwriting notes with empty or suspiciously small files
    // If the current note has content (file size > 0) and the file on disk is empty or very small,
    // this might indicate file corruption or accidental truncation
    if (_fileSize > 100 && fileSize == 0) {
        qWarning() << __func__ << " - Refusing to load empty file over existing note with size"
                   << _fileSize << " - file:" << file.fileName();
        file.close();
        return false;
    }

    // If the file size dropped significantly (more than 90% reduction) and is now very small,
    // this is suspicious and might indicate corruption
    if (_fileSize > 1000 && fileSize > 0 && fileSize < 50 && fileSize < (_fileSize * 0.1)) {
        qWarning() << __func__ << " - Refusing to load suspiciously small file (size" << fileSize
                   << ") over existing note with size" << _fileSize
                   << " - file:" << file.fileName();
        file.close();
        return false;
    }

    QTextStream in(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    in.setCodec("UTF-8");
#endif
    this->_noteText = in.readAll();
    file.close();

    // strangely it sometimes gets null
    if (this->_noteText.isNull()) this->_noteText = QLatin1String("");

    // Additional safety check: if we loaded an empty text but previously had content,
    // refuse the update
    if (this->_noteText.isEmpty() && _fileSize > 100) {
        qWarning() << __func__
                   << " - Refusing to overwrite existing note with empty content - file:"
                   << fullNoteFilePath();
        return false;
    }

    // Calculate and store the checksum of the loaded text (if enabled)
    const SettingsService settings;
    const bool enableNoteChecksumChecks =
        settings.value(QStringLiteral("enableNoteChecksumChecks"), false).toBool();
    if (enableNoteChecksumChecks) {
        this->_fileChecksum = calculateChecksum(this->_noteText);
    } else {
        this->_fileChecksum.clear();
    }

    return true;
}

QString Note::getFullFilePathForFile(const QString &fileName) {
    const SettingsService settings;

    // prepend the portable data path if we are in portable mode
    const QString notesPath = Utils::Misc::prependPortableDataPathIfNeeded(
        settings.value(QStringLiteral("notesPath")).toString());

    const QString path = Utils::Misc::removeIfEndsWith(std::move(notesPath), QStringLiteral("/")) +
                         Utils::Misc::dirSeparator() + fileName;
    const QFileInfo fileInfo(path);

    // we can't get a canonical path if the path doesn't exist
    if (!fileInfo.exists()) {
        return path;
    }

    // Use an absolute path for portable mode, but preserve symlinks so the
    // note-folder policy can check both the lexical path and its real target.
    return fileInfo.absoluteFilePath();
}

QString Note::getFilePathRelativeToNote(const Note &note, const QString &connectionName,
                                        bool resolveFileSystemPaths) const {
    const QDir dir(resolveFileSystemPaths
                       ? fullNoteFilePath(connectionName)
                       : relativeNoteFilePath(QStringLiteral("/"), connectionName));

    // for some reason there is a leading "../" too much
    static const QRegularExpression re(QStringLiteral(R"(^\.\.\/)"));
    const QString notePath = resolveFileSystemPaths
                                 ? note.fullNoteFilePath(connectionName)
                                 : note.relativeNoteFilePath(QStringLiteral("/"), connectionName);
    QString path = dir.relativeFilePath(notePath).remove(re);

    // if "note" is the current note we want to use the real filename
    if (path == QChar('.')) {
        path = note.getFileName();
    }

    return path;
}

QString Note::getNoteUrlForLinkingTo(const Note &note, bool forceLegacy) const {
    const SettingsService settings;
    QString noteUrl;

    if (forceLegacy || settings.value(QStringLiteral("legacyLinking")).toBool()) {
        const QString noteNameForLink = Note::generateTextForLink(note.getName());
        noteUrl = QStringLiteral("note://") + noteNameForLink;
    } else {
        noteUrl = urlEncodeNoteUrl(getFilePathRelativeToNote(note));

        // if one of the link characters `<>()` were found in the note url use
        // the legacy way of linking because otherwise the "url" would break the
        // Markdown link
        static const QRegularExpression re(QRegularExpression(R"([<>()])"));
        if (noteUrl.contains(re)) {
            noteUrl = getNoteUrlForLinkingTo(note, true);
        }
    }

    return noteUrl;
}

/**
 * Returns an url string that is fit to be placed in a note link
 *
 * Example:
 * "Note with one bracket].md" will get "Note%20with%20one%20bracket%5D.md"
 */
QString Note::urlEncodeNoteUrl(const QString &url, bool escapeSlashes) {
    auto encoded = QString(QUrl::toPercentEncoding(url));

    // We don't really need to escape slashes in the note url
    // https://github.com/pbek/QOwnNotes/issues/1717#issuecomment-2336767704
    if (!escapeSlashes) {
        encoded.replace(QStringLiteral("%2F"), QStringLiteral("/"));
    }

    return encoded;
}

/**
 * Returns the url decoded representation of a string to e.g. fetch a note from
 * the note database if url came from a note link
 *
 * Example:
 * "Note%20with%20one%20bracket%5D.md" will get "Note with one bracket].md"
 * "Note%20with&#32;one bracket].md" will also get "Note with one bracket].md"
 */
QString Note::urlDecodeNoteUrl(QString url) {
    return QUrl::fromPercentEncoding(
        url.replace(QStringLiteral("&#32;"), QStringLiteral(" ")).toUtf8());
}

/**
 * Returns the full path of the note file
 */
QString Note::fullNoteFilePath(const QString &connectionName) const {
    return getFullFilePathForFile(relativeNoteFilePath(QString(), connectionName));
}

/**
 * Returns the full path of directory of the note file
 */
QString Note::fullNoteFileDirPath() const {
    QFileInfo fileInfo;
    fileInfo.setFile(fullNoteFilePath());
    return fileInfo.dir().path();
}

/**
 * Returns the relative path of the note file
 */
QString Note::relativeNoteFilePath(QString separator, const QString &connectionName) const {
    QString fullFileName = _fileName;

    if (separator.isEmpty()) {
        separator = Utils::Misc::dirSeparator();
    }

    if (_noteSubFolderId > 0) {
        const NoteSubFolder noteSubFolder = getNoteSubFolder(connectionName);
        if (noteSubFolder.isFetched()) {
            fullFileName.prepend(noteSubFolder.relativePath('/', connectionName) + separator);
        }
    }

    return fullFileName;
}

/**
 * Returns the relative path of the note subfolder
 */
QString Note::relativeNoteSubFolderPath() const {
    QString path = QLatin1String("");

    if (_noteSubFolderId > 0) {
        const NoteSubFolder noteSubFolder = getNoteSubFolder();
        if (noteSubFolder.isFetched()) {
            path = noteSubFolder.relativePath();
        }
    }

    return path;
}

/**
 * Returns the path-data of the note subfolder file
 */
QString Note::noteSubFolderPathData() const {
    QString path = QLatin1String("");

    if (_noteSubFolderId > 0) {
        const NoteSubFolder noteSubFolder = getNoteSubFolder();
        if (noteSubFolder.isFetched()) {
            path = noteSubFolder.pathData();
        }
    }

    return path;
}

/**
 * Returns the full url of the note file
 */
QUrl Note::fullNoteFileUrl() const {
    QString windowsSlash = QLatin1String("");

#ifdef Q_OS_WIN32
    // we need another slash for Windows
    windowsSlash = QStringLiteral("/");
#endif

    return QUrl(QStringLiteral("file://") + windowsSlash +
                QUrl::toPercentEncoding(fullNoteFilePath(), QByteArrayLiteral(":/")));
}

/**
 * Stores all notes that were changed to disk
 *
 * @param currentNote will be set by this method if the filename of the current
 * note has changed
 * @param currentNoteChanged true if current note was changed
 * @param noteWasRenamed true if a note was renamed
 * @param currentNoteTextChanged true if the current note text was changed during a rename
 * @return amount of notes that were saved
 */
int Note::storeDirtyNotesToDisk(Note &currentNote, bool *currentNoteChanged, bool *noteWasRenamed,
                                bool *currentNoteTextChanged, bool skipCurrentNote) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);
    ScriptingService *scriptingService = ScriptingService::instance();
    //    qDebug() << "storeDirtyNotesToDisk";

    query.prepare(QStringLiteral("SELECT * FROM note WHERE has_dirty_data = 1"));
    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
        return 0;
    }
    int count = 0;
    for (int r = 0; query.next(); r++) {
        Note note = noteFromQuery(query);
        if (skipCurrentNote && note.getId() == currentNote.getId()) {
            continue;
        }
        if (currentNote.getHasDirtyData() && (note.getId() == currentNote.getId())) {
            note = currentNote;
        }

        const QString &oldName = note.getName();
        bool wasCancelledDueToExternalModification = false;
        const bool noteWasStored = note.storeNoteTextFileToDisk(
            *currentNoteTextChanged, &wasCancelledDueToExternalModification);

        // If the save was cancelled due to external modification and this is the current note,
        // we need to reload the note text to show the external version
        if (wasCancelledDueToExternalModification && note.isSameFile(currentNote)) {
            // Update the current note with the external version
            currentNote = note;
            *currentNoteTextChanged = true;

            // Store the note to persist the new checksum and text
            note.setHasDirtyData(false);
            note.store();

            qDebug() << "Note save cancelled due to external modification, reloading current note";
        }

        // continue if note couldn't be stored
        if (!noteWasStored) {
            continue;
        }

        const QString &newName = note.getName();

        // check if the file name has changed
        if (oldName != newName) {
            // rename the note file names of note tag links
            Tag::renameNoteFileNamesOfLinks(oldName, newName, note.getNoteSubFolder());
            *noteWasRenamed = true;

            // override the current note because the file name has changed
            if (note.isSameFile(currentNote)) {
                currentNote = note;
            }

            // handle the replacing of all note urls if a note was renamed
            // we don't need to do that here, it would be called two
            // times this way
            //                Note::handleNoteRenaming(oldName, newName);
        }

        // Emit the signal for QML scripts with a temporary API object.
        // The object can hold large note text, so don't keep it after the hook ran.
        NoteApi *noteApi = NoteApi::fromNote(note);
        emit scriptingService->noteStored(QVariant::fromValue(static_cast<QObject *>(noteApi)));
        noteApi->deleteLater();

        // reassign currentNote if filename of currentNote has changed
        if (note.isSameFile(currentNote)) {
            currentNote = note;
            *currentNoteChanged = true;
        }

        qDebug() << "stored note: " << note;
        count++;
    }

    return count;
}

bool Note::hasDirtyNotes() {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    query.prepare(QStringLiteral("SELECT COUNT(*) AS cnt FROM note WHERE has_dirty_data = 1"));
    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
        return true;
    }

    return !query.first() || (query.value(QStringLiteral("cnt")).toInt() > 0);
}

/**
 * Strips trailing whitespaces off the note text
 *
 * @param skipLine skip that line (e.g. the current line)
 * @return
 */
bool Note::stripTrailingSpaces(int skipLine) {
    QStringList noteTextLines = getNoteTextLines();
    const int lineCount = noteTextLines.count();
    bool wasStripped = false;

    for (int l = 0; l < lineCount; l++) {
        if (l == skipLine) {
            continue;
        }

        const auto lineText = noteTextLines.at(l);
        if (lineText.endsWith(QChar(' '))) {
            noteTextLines[l] = Utils::Misc::rstrip(Utils::Misc::rstrip(lineText));
            wasStripped = true;
        }
    }

    if (wasStripped) {
        _noteText = noteTextLines.join(detectNewlineCharacters());

        // Clear the checksum before storing to skip the external modification check
        // since we're making an internal modification (stripping trailing spaces).
        // The checksum will be recalculated and stored after writing to disk.
        _fileChecksum.clear();

        store();
    }

    return wasStripped;
}

/**
 * Ensures that the note text ends with an empty last line
 *
 * @return
 */
bool Note::ensureEmptyLastLine() {
    QString &text = _decryptedNoteText.isEmpty() ? _noteText : _decryptedNoteText;
    return ensureEmptyLastLine(text);
}

bool Note::ensureEmptyLastLine(QString &text) {
    if (text.isEmpty() || text.endsWith(QChar('\n')) || text.endsWith(QChar('\r'))) {
        return false;
    }

    text.append(QChar('\n'));

    return true;
}

QString Note::detectNewlineCharacters() {
    if (_noteText.contains(QStringLiteral("\r\n"))) {
        return QStringLiteral("\r\n");
    } else if (_noteText.contains(QStringLiteral("\n\r"))) {
        return QStringLiteral("\n\r");
    } else if (_noteText.contains(QStringLiteral("\r"))) {
        return QStringLiteral("\r");
    }

    return QStringLiteral("\n");
}

void Note::createFromFile(QFile &file, int noteSubFolderId, bool withNoteNameHook,
                          StartupTiming *startupTiming) {
    // Use the same flags as when writing to ensure consistent newline handling
    if (StartupTiming::measure(startupTiming, &StartupTiming::indexFileRead,
                               [&] { return file.open(Utils::Misc::getNoteFileOpenFlags()); })) {
        QFileInfo fileInfo;
        fileInfo.setFile(file);

        const SettingsService settings;
        const bool allowEmptyNotes =
            settings.value(QStringLiteral("allowEmptyNotes"), true).toBool();

        // Check file size before reading - skip empty files as they might indicate corruption
        const qint64 fileSize = fileInfo.size();
        if (fileSize == 0) {
            if (allowEmptyNotes) {
                qWarning() << __func__ << " - Opened empty file:" << file.fileName();
            } else {
                qWarning() << __func__ << " - Skipping empty file:" << file.fileName();
                file.close();
                return;
            }
        }

        QTextStream in(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        in.setCodec("UTF-8");
#endif

        // qDebug() << file.size() << in.readAll();
        const QString noteText =
            StartupTiming::measure(startupTiming, &StartupTiming::indexFileRead, [&] {
                QString text = in.readAll();
                file.close();
                return text;
            });

        // Verify that we actually read some content
        if (fileSize > 0 && noteText.isEmpty()) {
            if (allowEmptyNotes) {
                qWarning() << __func__ << " - Read empty text from file:" << file.fileName();
            } else {
                qWarning() << __func__ << " - Read empty text from file:" << file.fileName();
                return;
            }
        }

        // create a nicer name by removing the extension
        // TODO(pbek): make sure name is ownCloud Notes conform
        QString name = fileInfo.fileName();

        const int lastPoint = name.lastIndexOf(QLatin1Char('.'));
        name = name.left(lastPoint);

        this->_name = std::move(name);
        this->_fileName = fileInfo.fileName();
        this->_noteSubFolderId = noteSubFolderId;
        this->_noteText = noteText;

#if QT_VERSION < QT_VERSION_CHECK(5, 10, 0)
        this->_fileCreated = fileInfo.created();
#else
        this->_fileCreated = fileInfo.birthTime();
#endif

        this->_fileLastModified = fileInfo.lastModified();

        // Calculate the checksum before storing (if enabled)
        const bool enableNoteChecksumChecks =
            settings.value(QStringLiteral("enableNoteChecksumChecks"), false).toBool();
        if (enableNoteChecksumChecks) {
            this->_fileChecksum = calculateChecksum(this->_noteText);
        } else {
            this->_fileChecksum.clear();
        }

        StartupTiming::measure(startupTiming, &StartupTiming::indexDatabase, [this] { store(); });

        if (withNoteNameHook) {
            // check if a name was set in a script
            const QString hookName = ScriptingService::instance()->callHandleNoteNameHook(this);

            if (!hookName.isEmpty()) {
                this->_name = std::move(hookName);
                StartupTiming::measure(startupTiming, &StartupTiming::indexDatabase,
                                       [this] { store(); });
            }
        }
    }
}

/**
 * Updates or creates a note from a file
 *
 * @param file
 * @param noteSubFolder
 * @return
 */
Note Note::updateOrCreateFromFile(QFile &file, const NoteSubFolder &noteSubFolder,
                                  bool withNoteNameHook, bool *wasUpdated, bool forceRead,
                                  StartupTiming *startupTiming) {
    const QFileInfo fileInfo(file);
    Note note = StartupTiming::measure(startupTiming, &StartupTiming::indexDatabase, [&] {
        return fetchByFileName(fileInfo.fileName(), noteSubFolder.getId());
    });

    // Regardless if the file was found or not, if the size differs or the
    // file was modified after the internal note was modified we want to load
    // the note content again
    if (forceRead || fileInfo.size() != note.getFileSize() ||
        fileInfo.lastModified() > note.getModified()) {
        // Load file data and store note
        note.createFromFile(file, noteSubFolder.getId(), withNoteNameHook, startupTiming);

        // Notify the caller that the note was actually updated from disk
        if (wasUpdated != nullptr) {
            *wasUpdated = true;
        }

        //        qDebug() << __func__ << " - 'file modified': " <<
        //        file.fileName();
    }

    return note;
}

//
// deletes all notes in the database
//
bool Note::deleteAll() {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    // no truncate in sqlite
    query.prepare(QStringLiteral("DELETE FROM note"));
    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
        return false;
    } else {
        noteIndexRevision.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
}

/**
 * Checks if file of note exists in the filesystem and is readable
 *
 * @return bool
 */
bool Note::fileExists() const { return Utils::Misc::fileExists(fullNoteFilePath()); }

/**
 * Checks if file of note exists in the filesystem and is writable
 *
 * @return bool
 */
bool Note::fileWriteable() const {
    const QFile file(fullNoteFilePath());
    const QFileInfo fileInfo(file);
    return file.exists() && fileInfo.isFile() && fileInfo.isWritable();
}

//
// checks if the current note still exists in the database
//
bool Note::exists() const { return noteIdExists(this->_id); }

bool Note::noteIdExists(int id) { return fetch(id)._id > 0; }

//
// reloads the current Note (by fileName)
//
bool Note::refetch() { return this->fillByFileName(_fileName, _noteSubFolderId); }

/**
 * Returns the suffix of the note file name
 */
QString Note::fileNameSuffix() const { return QFileInfo(_fileName).suffix(); }

/**
 * Returns the base name of the note file name
 */
QString Note::fileBaseName(bool withFullName) {
    if (withFullName) {
        QStringList parts = _fileName.split(QChar('.'));
        parts.removeLast();
        return parts.join(QChar('.'));
    }
    QFileInfo fileInfo;
    fileInfo.setFile(_fileName);
    return fileInfo.baseName();
}

/**
 * Renames a note file
 *
 * @param newName new file name (without file-extension)
 * @return
 */
bool Note::renameNoteFile(QString newName) {
    // cleanup not allowed characters
    newName = cleanupFileName(std::move(newName));

    // add the old file suffix to the name
    const QString newFileName = newName + QChar('.') + fileNameSuffix();

    // check if name has really changed
    if (_name == newName) {
        return false;
    }

    // Check if a *different* note with this name already exists in the
    // subfolder this note actually lives in. Same wrong-scope pattern as
    // handleNoteTextFileName(): without the explicit subfolder id,
    // fetchByName() falls back to whatever subfolder happens to be active
    // in the UI, not this note's own -- a false negative here lets
    // _fileName/_name/store() below run for a name that DOES already exist
    // in this note's subfolder, and only the final file.rename() call
    // (which safely refuses when the destination exists) stops the rename
    // from actually happening -- but by then the DB row has already been
    // updated to a file_name that doesn't match what's on disk.
    const Note existingNote = Note::fetchByName(newName, this->_noteSubFolderId);
    if (existingNote.isFetched() && (existingNote.getId() != _id)) {
        return false;
    }

    if (TrashItem::isLocalTrashEnabled()) {
        // add note to trash
        bool trashResult = TrashItem::add(this);
        qDebug() << __func__ << " - 'trashResult': " << trashResult;
    }

    // get the note file to rename it
    QFile file(fullNoteFilePath());

    // store the new note file name
    _fileName = std::move(newFileName);
    _name = std::move(newName);
    store();

    // rename the note file name
    return file.rename(fullNoteFilePath());
}

/**
 * Removes the file of the note
 *
 * @return
 */
bool Note::removeNoteFile() {
    if (this->fileExists()) {
        if (TrashItem::isLocalTrashEnabled()) {
            // add note to trash
            bool trashResult = TrashItem::add(this);
            qDebug() << __func__ << " - 'trashResult': " << trashResult;
        }

        QFile file(fullNoteFilePath());
        qDebug() << __func__ << " - 'this->fileName': " << this->_fileName;
        qDebug() << __func__ << " - 'file': " << file.fileName();

#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
        if (TrashItem::isSystemTrashEnabled()) {
            return file.moveToTrash();
        }
#endif

        return file.remove();
    }

    return false;
}

/**
 * @brief Returns html rendered Markdown of the note text
 * @param notesPath for transforming relative local urls to absolute ones
 * @param maxImageWidth defined maximum image width (ignored if forExport is
 * true)
 * @param forExport defines whether the export or preview stylesheet
 * @return
 */
QString Note::toMarkdownHtml(const QString &notesPath, int maxImageWidth, bool forExport,
                             bool decrypt, bool base64Images) {
    // get the decrypted note text (or the normal note text if there isn't any)
    QString str = decrypt ? fetchDecryptedNoteText() : getNoteText();
    const bool wikiLinks = isWikiLinkSupportEnabled();
    const bool noteEmbeds = isNoteEmbedSupportEnabled();
    const quint64 indexRevision = noteIndexRevision.load(std::memory_order_relaxed);

    // create a hash of the note text and the parameters
    const QString toHash =
        str + QString::number(maxImageWidth) + (forExport ? QChar('1') : QChar('0')) +
        (decrypt ? QChar('1') : QChar('0')) + (base64Images ? QChar('1') : QChar('0')) +
        (wikiLinks ? QChar('1') : QChar('0')) + (noteEmbeds ? QChar('1') : QChar('0')) + QChar(0) +
        notesPath;
    const QString hash =
        QString(QCryptographicHash::hash(toHash.toLocal8Bit(), QCryptographicHash::Sha1).toHex());

    // check if the hash changed, if not return the old note text html
    if (hash == _noteTextHtmlConversionHash &&
        (!_noteHtmlHasEmbeds || indexRevision == _noteHtmlIndexRevision)) {
        return _noteTextHtml;
    }

    _noteTextHtml = renderMarkdownHtml(std::move(str), notesPath, maxImageWidth, forExport,
                                       base64Images, wikiLinks, noteEmbeds, _noteHtmlHasEmbeds);
    _noteTextHtmlConversionHash = hash;
    _noteHtmlIndexRevision = indexRevision;

    return _noteTextHtml;
}

static void captureHtmlFragment(const MD_CHAR *data, MD_SIZE data_size, void *userData) {
    QByteArray *array = static_cast<QByteArray *>(userData);

    if (data_size > 0) {
        array->append(data, int(data_size));
    }
}

/**
 * @brief Masks code blocks and inline code in the markdown text by replacing
 * their content with placeholders. This prevents link transformations from
 * modifying content inside code blocks (e.g., `<stdio.h>` being converted to a link).
 * @return A list of the original code block contents for later restoration.
 */
static QStringList maskCodeBlocks(QString &str) {
    QStringList maskedBlocks;

    // Mask fenced code blocks (``` and ~~~)
    for (const QString &fence : {QStringLiteral("```"), QStringLiteral("~~~")}) {
        int pos = 0;
        while (true) {
            // Find opening fence
            int start = str.indexOf(fence, pos);
            if (start == -1) break;

            // Find end of opening fence line
            int endOfOpeningLine = str.indexOf(QChar('\n'), start);
            if (endOfOpeningLine == -1) break;

            // Check for inline code (closing fence on the same line as opening)
            const QString lang = str.mid(start + 3, endOfOpeningLine - (start + 3));
            if (lang.contains(fence)) {
                pos = endOfOpeningLine + 1;
                continue;
            }

            // Find closing fence
            int end = str.indexOf(fence, endOfOpeningLine + 1);
            if (end == -1) break;

            // Replace everything from opening fence to end of closing fence with placeholder
            int blockLen = end + fence.length() - start;
            const QString original = str.mid(start, blockLen);
            const QString placeholder = QStringLiteral(
                                            "\x01"
                                            "CODEBLOCK_%1\x01")
                                            .arg(maskedBlocks.size());
            maskedBlocks.append(original);
            str.replace(start, blockLen, placeholder);
            pos = start + placeholder.length();
        }
    }

    // Mask 4-space (or tab) indented code blocks
    // In Markdown, lines indented by 4+ spaces or a tab are code blocks.
    // We treat consecutive indented lines (including blank lines between them)
    // as a single code block.
    {
        static const QRegularExpression indentedCodeRE(
            QStringLiteral("(^|\\n)((?:(?:[ ]{4}|\\t).+(?:\\n|$))+)"),
            QRegularExpression::MultilineOption);
        QRegularExpressionMatchIterator it = indentedCodeRE.globalMatch(str);

        // Collect matches in reverse order to replace from end to start
        QList<QRegularExpressionMatch> matches;
        while (it.hasNext()) {
            matches.append(it.next());
        }

        for (int i = matches.size() - 1; i >= 0; --i) {
            const QRegularExpressionMatch &match = matches[i];
            // Only replace the indented block part (group 2), not the
            // leading newline/start anchor (group 1)
            const QString original = match.captured(2);

            // Skip if this block already contains a masked placeholder from
            // Phase 1 (fenced code blocks). This happens when a fenced code
            // block has tab/space-indented fences — the placeholder line
            // itself starts with a tab, matching the indented-code regex.
            // See: https://github.com/pbek/QOwnNotes/issues/2671
            if (original.contains(QLatin1String("\x01"
                                                "CODEBLOCK_"))) {
                continue;
            }

            const QString placeholder = QStringLiteral(
                                            "\x01"
                                            "CODEBLOCK_%1\x01")
                                            .arg(maskedBlocks.size());
            maskedBlocks.append(original);
            str.replace(match.capturedStart(2), match.capturedLength(2), placeholder);
        }
    }

    // Mask inline code (single/double backticks, but not triple)
    // Match `...` or ``...`` but not ```
    static const QRegularExpression inlineCodeRE(
        QStringLiteral("(?<!`)(`{1,2})(?!`)(.+?)(?<!`)\\1(?!`)"),
        QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator it = inlineCodeRE.globalMatch(str);

    // Collect matches in reverse order to replace from end to start
    QList<QRegularExpressionMatch> matches;
    while (it.hasNext()) {
        matches.append(it.next());
    }

    for (int i = matches.size() - 1; i >= 0; --i) {
        const QRegularExpressionMatch &match = matches[i];
        const QString original = match.captured(0);
        const QString placeholder = QStringLiteral(
                                        "\x01"
                                        "CODEBLOCK_%1\x01")
                                        .arg(maskedBlocks.size());
        maskedBlocks.append(original);
        str.replace(match.capturedStart(), match.capturedLength(), placeholder);
    }

    return maskedBlocks;
}

/**
 * @brief Restores previously masked code blocks by replacing placeholders
 * with the original content.
 */
static void unmaskCodeBlocks(QString &str, const QStringList &maskedBlocks) {
    // Unmask in reverse order because later phases (e.g. indented code block
    // detection) may re-mask lines that already contain a placeholder from an
    // earlier phase, creating nested placeholders. Replacing the outermost
    // (highest index) placeholders first ensures the inner ones are visible
    // in the string when their turn comes.
    // See: https://github.com/pbek/QOwnNotes/issues/2671
    for (int i = maskedBlocks.size() - 1; i >= 0; --i) {
        const QString placeholder = QStringLiteral(
                                        "\x01"
                                        "CODEBLOCK_%1\x01")
                                        .arg(i);
        str.replace(placeholder, maskedBlocks[i]);
    }
}

// Markdown examples can contain other fences and anything the preview would
// normally rewrite, such as links and footnotes. Protect the whole example
// until MD4C renders it. Match fence lines rather than arbitrary marker runs.
static QList<QPair<QString, QString>> maskMarkdownFences(QString &text, bool highlight = false,
                                                         bool underline = false) {
    QList<QPair<QString, QString>> masked;
    if (!text.contains(QLatin1String("markdown"), Qt::CaseInsensitive) &&
        !text.contains(QLatin1String("md"), Qt::CaseInsensitive)) {
        return masked;
    }

    QString prefix = QStringLiteral("\x01QONMARKDOWNFENCE");
    while (text.contains(prefix)) prefix += QLatin1Char('X');
    QString marker;
    int opening = -1;
    int body = 0;
    int indent = 0;
    const auto mask = [&](int closing, int end) {
        const QString token = prefix + QString::number(masked.size()) + QLatin1Char('\x01');
        QString original = text.mid(opening, end - opening);
        if (highlight) {
            original.replace(body - opening, closing - body,
                             CodeToHtmlConverter::markdownHighlighter(
                                 text.mid(body, closing - body), indent, underline));
        }
        masked.append({token, original});
        text.replace(opening, end - opening, token);
        return opening + int(token.size());
    };

    for (int start = 0; start < text.size();) {
        const int newline = text.indexOf(QLatin1Char('\n'), start);
        const int end = newline < 0 ? int(text.size()) : newline;
        const int next = newline < 0 ? end : end + 1;
        const QString line = text.mid(start, end - start);
        if (!marker.isEmpty()) {
            if (CodeToHtmlConverter::closesFence(line, marker)) {
                marker.clear();
                if (opening >= 0) {
                    start = mask(start, end) + (newline >= 0 ? 1 : 0);
                    opening = -1;
                    continue;
                }
            }
        } else {
            const auto candidate = CodeToHtmlConverter::fenceMarker(line);
            if (!candidate.isEmpty()) {
                indent = line.indexOf(candidate);
                const auto info = line.mid(indent + candidate.size());
                if (candidate.at(0) != QLatin1Char('`') || !info.contains(QLatin1Char('`'))) {
                    marker = candidate;
                    if (CodeToHtmlConverter::isMarkdownLanguage(
                            CodeToHtmlConverter::fenceLanguage(info))) {
                        opening = start;
                        body = next;
                    }
                }
            }
        }
        start = next;
    }
    if (opening >= 0) mask(text.size(), text.size());
    return masked;
}

static void unmaskMarkdownFences(QString &text, const QList<QPair<QString, QString>> &masked) {
    for (const auto &fence : masked) text.replace(fence.first, fence.second);
}

/**
 * @brief Converts code blocks to highlighted code
 */
static void highlightCode(QString &str, const QString &type, int cbCount,
                          const QString &otherFenceType = QString()) {
    if (cbCount >= 1) {
        const int firstBlock = str.indexOf(type, 0);
        int currentCbPos = firstBlock;
        for (int i = 0; i < cbCount; ++i) {
            // find endline
            const int endline = str.indexOf(QChar('\n'), currentCbPos);
            // something invalid? => just skip it
            if (endline == -1) {
                break;
            }

            if (currentCbPos >= 4) {
                bool fourSpaces =
                    std::all_of(str.cbegin() + (currentCbPos - 4), str.cbegin() + currentCbPos,
                                [](QChar c) { return c == QChar(' '); });
                if (fourSpaces) {
                    continue;
                }
            }

            const QString lang = str.mid(currentCbPos + 3, endline - (currentCbPos + 3));
            // we skip it because it is inline code and not codeBlock
            if (lang.contains(type)) {
                int nextEnd = str.indexOf(type, currentCbPos + 3);
                nextEnd += 3;
                currentCbPos = str.indexOf(type, nextEnd);
                continue;
            }
            // move start pos to after the endline
            currentCbPos = endline + 1;
            // find the codeBlock end
            int next = str.indexOf(type, currentCbPos);
            if (next == -1) {
                break;
            }
            // extract the codeBlock
#if QT_VERSION < QT_VERSION_CHECK(5, 15, 2)
            const QStringRef codeBlock = str.midRef(currentCbPos, next - currentCbPos);
#else
            QStringView str_view = str;
            QStringView codeBlock = str_view.mid(currentCbPos, next - currentCbPos);
#endif
            // Skip highlighting if the block's content contains a fence of the
            // other delimiter type (e.g. a tilde block whose content contains a
            // backtick code block). The outer block should not escape the inner
            // block's already-injected spans.
            // See: https://github.com/pbek/QOwnNotes/issues/2671
            if (!otherFenceType.isEmpty() && codeBlock.contains(otherFenceType)) {
                next += 3;
                currentCbPos = str.indexOf(type, next);
                continue;
            }
            QString highlightedCodeBlock;
            if (!(codeBlock.isEmpty() && lang.isEmpty())) {
                const CodeToHtmlConverter c(lang);
                highlightedCodeBlock = c.process(codeBlock);
                // take care of the null char
                highlightedCodeBlock.replace(QChar('\u0000'), QLatin1String(""));
                str.replace(currentCbPos, next - currentCbPos, highlightedCodeBlock);
                // recalculate next because string has now changed
                next = str.indexOf(type, currentCbPos);
            }
            // move next pos to after the backticks
            next += 3;
            // find the start of the next code block
            currentCbPos = str.indexOf(type, next);
        }
    }
}

/**
 * @brief Temporarily mask all tilde-fenced code blocks (~~~...~~~) in @p str
 * with unique placeholders, storing the originals in @p masked.
 * Used to prevent backtick highlightCode from processing backtick fences that
 * appear inside tilde fences. See: https://github.com/pbek/QOwnNotes/issues/2671
 */
static QStringList maskTildeFences(QString &str) {
    QStringList masked;
    const QString fence = QStringLiteral("~~~");
    int pos = 0;
    for (;;) {
        int start = str.indexOf(fence, pos);
        if (start == -1) break;
        int endOfOpeningLine = str.indexOf(QChar('\n'), start);
        if (endOfOpeningLine == -1) break;
        // Skip inline (closing fence on the same line)
        const QString lang = str.mid(start + 3, endOfOpeningLine - (start + 3));
        if (lang.contains(fence)) {
            pos = endOfOpeningLine + 1;
            continue;
        }
        int end = str.indexOf(fence, endOfOpeningLine + 1);
        if (end == -1) break;
        int blockLen = end + fence.length() - start;
        const QString original = str.mid(start, blockLen);
        const QString placeholder = QStringLiteral("\x01TILDECB_%1\x01").arg(masked.size());
        masked.append(original);
        str.replace(start, blockLen, placeholder);
        pos = start + placeholder.length();
    }
    return masked;
}

/**
 * @brief Restore tilde-fenced code blocks previously masked by maskTildeFences().
 */
static void unmaskTildeFences(QString &str, const QStringList &masked) {
    for (int i = 0; i < masked.size(); ++i) {
        const QString placeholder = QStringLiteral("\x01TILDECB_%1\x01").arg(i);
        str.replace(placeholder, masked[i]);
    }
}

/**
 * @brief Temporarily mask all 4-space/tab indented code blocks in @p str with
 * unique placeholders, storing the originals for later restoration.
 * Used to prevent highlightCode from processing fenced code blocks (e.g.
 * ```ini) that appear inside indented code blocks — which would inject
 * highlight spans into content that MD4C will render as verbatim text.
 * See: https://github.com/pbek/QOwnNotes/issues/2671
 */
static QStringList maskIndentedCodeBlocks(QString &str) {
    QStringList masked;
    // Match one or more consecutive lines that start with 4 spaces or a tab
    static const QRegularExpression indentedRE(
        QStringLiteral("(^|\\n)((?:(?:[ ]{4}|\\t)[^\\n]*(?:\\n|$))+)"),
        QRegularExpression::MultilineOption);

    // Build a list of (start, end) ranges for backtick-fenced code blocks so
    // we can skip indented lines that fall inside them.  Tilde fences are
    // already masked at this point, so we only need to handle backticks.
    QList<QPair<int, int>> fencedRanges;
    {
        const QString fence = QStringLiteral("```");
        int pos = 0;
        while (true) {
            int start = str.indexOf(fence, pos);
            if (start == -1) break;
            // Find the end of the opening fence line
            int eol = str.indexOf(QChar('\n'), start);
            if (eol == -1) break;
            // Find the closing fence
            int end = str.indexOf(fence, eol + 1);
            if (end == -1) break;
            // Find end of closing fence line (or end of string)
            int endLine = str.indexOf(QChar('\n'), end);
            if (endLine == -1) endLine = str.length();
            fencedRanges.append(qMakePair(start, endLine));
            pos = endLine + 1;
        }
    }

    // Collect all matches first (forward order)
    QList<QRegularExpressionMatch> matches;
    QRegularExpressionMatchIterator it = indentedRE.globalMatch(str);
    while (it.hasNext()) {
        QRegularExpressionMatch match = it.next();
        // Skip this match if it falls inside a backtick-fenced code block
        int matchStart = match.capturedStart(2);
        bool insideFence = false;
        for (const auto &range : fencedRanges) {
            if (matchStart >= range.first && matchStart < range.second) {
                insideFence = true;
                break;
            }
        }
        if (!insideFence) {
            matches.append(match);
        }
    }

    // Replace in reverse order to keep earlier positions valid, but assign
    // placeholder indices in forward order so masked[i] pairs with INDENTCB_i.
    for (int i = matches.size() - 1; i >= 0; --i) {
        const QRegularExpressionMatch &match = matches[i];
        // Group 2 is the indented block; group 1 is the preceding newline/start
        masked.prepend(match.captured(2));
        const QString placeholder = QStringLiteral("\x01INDENTCB_%1\x01").arg(i);
        str.replace(match.capturedStart(2), match.capturedLength(2), placeholder);
    }

    return masked;
}

/**
 * @brief Restore indented code blocks previously masked by maskIndentedCodeBlocks().
 */
static void unmaskIndentedCodeBlocks(QString &str, const QStringList &masked) {
    for (int i = 0; i < masked.size(); ++i) {
        const QString placeholder = QStringLiteral("\x01INDENTCB_%1\x01").arg(i);
        str.replace(placeholder, masked[i]);
    }
}

static inline int nonOverlapCount(const QString &str, const QChar c = '`') {
    const auto len = str.length();
    int count = 0;
    for (int i = 0; i < len; ++i) {
        if (str[i] == c && i + 2 < len && str[i + 1] == c && str[i + 2] == c) {
            ++count;
            i += 2;
        }
    }
    return count;
}

struct ImageSize {
    QString fileName;
    int size;
};
static std::vector<ImageSize> *getImageSizeCache() {
    static std::vector<ImageSize> _imageSizesCache;
    if (_imageSizesCache.size() > 100) _imageSizesCache.erase(_imageSizesCache.begin());
    return &_imageSizesCache;
}

namespace {
using Utils::Callouts::Callout;

/**
 * @brief Replaces the callout headers in @p text with the result of @p replacement
 */
template <typename Replacement>
void replaceCallouts(QString &text, const QVector<Callout> &callouts, Replacement replacement) {
    for (int i = int(callouts.size()) - 1; i >= 0; --i) {
        text.replace(callouts.at(i).start, callouts.at(i).length, replacement(i));
    }
}

QString calloutTypeName(const QString &type) {
    if (type == QLatin1String("tip")) {
        return QObject::tr("Tip");
    }
    return type == QLatin1String("warning") ? QObject::tr("Warning") : QObject::tr("Note");
}

/**
 * @brief Returns the empty quote line that has to follow a callout header if the next
 * line starts a table, because MD4C only supports tables at the start of a paragraph
 */
QString calloutTableSeparator(const QString &text, const Callout &callout) {
    static const QRegularExpression tableRE(QStringLiteral(
        R"(^\r?\n([ \t>]*>)[^\n]*\n([ \t>]*>)(?=[^\n]*\|)[ \t]*\|?[ \t]*:?-+:?[ \t]*(?:\|[ \t]*:?-+:?[ \t]*)*\|?[ \t\r]*(?:\n|$))"));
    const int end = callout.start + callout.length;
    // The two lines of a table header are rarely longer
    const auto table = tableRE.match(text.mid(end, 10000));
    if (!table.hasMatch()) {
        return {};
    }
    const int lineStart = int(text.lastIndexOf(QLatin1Char('\n'), callout.start)) + 1;
    const auto depth = text.mid(lineStart, callout.start - lineStart).count(QLatin1Char('>'));
    return table.captured(1).count(QLatin1Char('>')) == depth &&
                   table.captured(2).count(QLatin1Char('>')) == depth
               ? QLatin1Char('\n') + table.captured(1)
               : QString();
}

/**
 * @brief Turns the blockquotes that start with a callout marker into callouts and
 * restores the source of all other markers
 */
void renderCallouts(QString &html, const QString &source, const QVector<Callout> &callouts,
                    const QString &marker) {
    if (callouts.isEmpty()) {
        return;
    }
    const QRegularExpression markerRE(QStringLiteral("(<blockquote>\n<p>)?") + marker +
                                      QStringLiteral("([0-9]+)Z(</p>|\n)?"));
    QString result;
    qsizetype offset = 0;
    auto matches = markerRE.globalMatch(html);
    while (matches.hasNext()) {
        const auto match = matches.next();
        const Callout callout = callouts.value(match.captured(2).toInt());
        const QString ending = match.captured(3);
        result += html.mid(offset, match.capturedStart() - offset);
        offset = match.capturedEnd();

        if (match.captured(1).isEmpty() || ending.isEmpty()) {
            result += match.captured(1) +
                      source.mid(callout.start, callout.length).toHtmlEscaped() + ending;
            continue;
        }

        // The name always identifies the type, so readers don't depend on the color
        QString title = calloutTypeName(callout.type);
        if (!callout.title.isEmpty() && callout.title.compare(title, Qt::CaseInsensitive) != 0) {
            title += QStringLiteral(": ") + callout.title;
        }
        result += QStringLiteral(
                      "<blockquote class=\"callout callout-%1\">\n"
                      "<p class=\"callout-title callout-title-%1\">%2</p>")
                      .arg(callout.type, title.toHtmlEscaped());
        // The lines after the header belong to the same paragraph
        if (ending == QLatin1String("\n")) {
            result += QStringLiteral("\n<p>");
        }
    }
    html = result + html.mid(offset);
}

QString calloutStyle(bool forExport) {
    // The accent is limited to the border and the title, because QTextBrowser would
    // draw a background separately behind every line of the callout
    QString style = QStringLiteral(
        "blockquote.callout { padding-left: 1em; border-left: 4px solid; }"
        ".callout-title { font-weight: bold; }");
    // Exports have a white background, so the accents of a dark schema can't be used
    const auto *schema = Utils::Schema::schemaSettings;
    const QString schemaKey = forExport && schema->currentSchemaIsDark()
                                  ? Utils::Schema::lightEditorSchemaKey()
                                  : QString();
    for (const auto &type :
         {QStringLiteral("note"), QStringLiteral("tip"), QStringLiteral("warning")}) {
        style +=
            QStringLiteral(
                "blockquote.callout-%1 { border-left-color: %2; }"
                ".callout-title-%1 { color: %2; }")
                .arg(type, schema->getForegroundColor(Utils::Callouts::schemaIndex(type), schemaKey)
                               .name());
    }
    return style;
}
}    // namespace

/**
 * Converts a Markdown string for a note to html
 *
 * @param str
 * @param notesPath
 * @param maxImageWidth
 * @param forExport
 * @param base64Images
 * @return
 */
static unsigned markdownRenderingFlags(bool wikiLinks) {
    // MD4C flags
    unsigned flags = MD_DIALECT_GITHUB | MD_FLAG_WIKILINKS | MD_FLAG_LATEXMATHSPANS;
    // we parse the task lists ourselves

    // we render checkboxes when using qlitehtml
#ifndef USE_QLITEHTML
    flags &= ~MD_FLAG_TASKLISTS;
#endif

    const SettingsService settings;
    // Enable underline extension when the setting is on so that _text_ and
    // __text__ are rendered as <u> tags instead of italic/bold.
    // Note: MD_DIALECT_GITHUB does not include MD_FLAG_UNDERLINE, so we must
    // add it explicitly when the feature is enabled.
    if (settings.value(QStringLiteral("MainWindow/noteTextView.underline"), true).toBool()) {
        flags |= MD_FLAG_UNDERLINE;
    }
    if (!wikiLinks) {
        flags &= ~MD_FLAG_WIKILINKS;
    }
    return flags;
}

static QString renderMd4c(const QString &markdown, unsigned flags) {
    if (markdown.isEmpty()) {
        return {};
    }
    const auto data = markdown.toUtf8();
    QByteArray html;
    if (md_html(data.constData(), MD_SIZE(data.size()), &captureHtmlFragment, &html, flags, 0) !=
        0) {
        qWarning() << "MD4C Failure!";
        return {};
    }
    return QString::fromUtf8(html);
}

QString Note::renderLinkPreviewExcerpt(const QString &markdown) {
    // Use the same Markdown dialect without any preview hooks, raw HTML, or embed expansion.
    QString html =
        renderMd4c(markdown, markdownRenderingFlags(isWikiLinkSupportEnabled()) | MD_FLAG_NOHTML);
    static const QRegularExpression images(
        QStringLiteral(R"re(<img src="[^"]*" alt="([^"]*)"[^>]*>)re"));
    return html.replace(images, QStringLiteral("\\1"));
}

Note::MarkdownBody Note::renderMarkdownBody(QString str, const QString &notesPath, bool forExport,
                                            bool embedded, bool wikiLinks, bool noteEmbeds) {
    const unsigned flags = markdownRenderingFlags(wikiLinks);

    QString windowsSlash;

#ifdef Q_OS_WIN32
    // we need another slash for Windows
    windowsSlash = "/";
#endif

    // Hide front matter from the preview even when its YAML is unsupported by the panel.
    str.remove(0, Utils::NoteFrontMatter::bodyStart(str));

    // Callout titles are plain text, so protect them from the transformations below
    const bool calloutsEnabled = Utils::Callouts::isRenderingEnabled();
    const auto protectedCallouts =
        calloutsEnabled ? Utils::Callouts::find(str) : QVector<Callout>();
    const QString protectedSource = protectedCallouts.isEmpty() ? QString() : str;
    replaceCallouts(str, protectedCallouts, [](int i) {
        return QStringLiteral(
                   "\x01"
                   "CALLOUT_%1\x01")
            .arg(i);
    });

    // Mask code blocks and inline code to prevent link transformations from
    // modifying content inside them (e.g., <stdio.h> being converted to a link)
    // See: https://github.com/pbek/QOwnNotes/issues/3084
    const auto maskedMarkdown = maskMarkdownFences(str);
    const QStringList maskedBlocks = maskCodeBlocks(str);

    // parse for relative file urls and make them absolute
    // (for example to show images under the note path)
    static const QRegularExpression re(QStringLiteral(R"(([\(<])file:\/\/([^\/].+?)([\)>]))"));
    if (!embedded) {
        str.replace(re, QStringLiteral("\\1file://") + windowsSlash +
                            QRegularExpression::escape(notesPath) + QStringLiteral("/\\2\\3"));
    }

    // transform images without "file://" urls to file-urls (but we better do
    // that in the html, not the Markdown!)
    //    str.replace(
    //            QRegularExpression(R"((\!\[.*\]\()((?!file:\/\/).+)(\)))"),
    //            "\\1file://" + windowsSlash +
    //            QRegularExpression::escape(notesPath)
    //            + "/\\2\\3");

    QRegularExpressionMatchIterator i;

    // Try to replace links like <my-note.md> or <file.pdf> with proper file
    // links We need to do that in the Markdown because Hoedown would not create
    // a link tag This is a "has not '\w+:\/\/' in it" regular expression see:
    // http://stackoverflow.com/questions/406230/regular-expression-to-match-line-that-doesnt-contain-a-word
    // TODO: maybe we could do that per QTextBlock to check if it's done in comment blocks?
    // Important: The `\n` is needed to not crash under Windows if there is just
    // an opening `<` and a lot of other text after it
    // Note: If we find an `@` in the link we don't replace it because it's an email address
    static const QRegularExpression linkRE(
        QStringLiteral("<(((?!\\w+:\\/\\/)[^\\*<>@\n])+\\.[\\w\\d]+)>"));
    i = linkRE.globalMatch(str);

    while (i.hasNext()) {
        QRegularExpressionMatch match = i.next();
        const QString fileLink = match.captured(1);
        const QString url = embedded ? fileLink : getFileURLFromFileName(fileLink, true, true);

        str.replace(match.captured(0), QStringLiteral("[") + fileLink + QStringLiteral("](") + url +
                                           QStringLiteral(")"));
    }

    // Try to replace links like [my note](my-note.md) or [file](file.md) with
    // proper file links This is currently also is handling relative image and
    // attachment links! We are using `{1,500}` instead of `+` because there
    // were crashes with regular expressions running wild
    // TODO: In theory we could convert relative note links in the html (and not
    // in the Markdown) to prevent troubles with code blocks
    if (!embedded) {
        i = QRegularExpression(QStringLiteral(R"(\[(.*?)\]\((((?!\w+:\/\/)[^<>]){1,500}?)\))"))
                .globalMatch(str);

        while (i.hasNext()) {
            const QRegularExpressionMatch match = i.next();
            const QString fileText = match.captured(1);
            const QString fileLink = match.captured(2);

            // ignore links to remote Nextcloud images
            if (fileLink.startsWith(QLatin1String("/core/preview"))) {
                continue;
            }

            const QString url = getFileURLFromFileName(fileLink, true, true);

            str.replace(match.captured(0), QStringLiteral("[") + fileText + QStringLiteral("](") +
                                               url + QStringLiteral(")"));
        }
    }

    // Wrap bare note:// URLs (legacy links not already inside angle brackets,
    // parentheses or quotes) in <> so that MD4C renders them as clickable
    // autolinks in the preview.  The lookbehind excludes URLs that are already
    // part of <note://…> autolinks, [text](note://…) bracket links, or
    // href="note://…" HTML attributes.
    // Examples that are wrapped: note://MyNote  note://Note_2018_06_26T22_11_10
    // Examples that are left alone: <note://MyNote>  [t](note://MyNote)
    {
        static const QRegularExpression bareNoteUrlRE(
            QStringLiteral(R"((?<![<("'])(note:\/\/[^\s<>"')]+))"));
        str.replace(bareNoteUrlRE, QStringLiteral("<\\1>"));
    }

    // MD4C rejects some valid characters in permissive URL autolinks, such as
    // '@' in paths and '=' or '/' in fragments. Wrap bare HTTP URLs explicitly
    // without touching existing Markdown or HTML links.
    {
        static const QRegularExpression bareHttpUrlRE(
            QStringLiteral(R"((?<![<\["'])(?<!\]\()(https?:\/\/[^\s<>"')\]]*[\w~\/%#=+\-]))"));
        str.replace(bareHttpUrlRE, QStringLiteral("<\\1>"));
    }

    // Restore masked code blocks after link transformations are done
    unmaskCodeBlocks(str, maskedBlocks);
    unmaskMarkdownFences(str, maskedMarkdown);
    for (int i = 0; i < protectedCallouts.size(); ++i) {
        const auto &callout = protectedCallouts.at(i);
        str.replace(QStringLiteral("\x01"
                                   "CALLOUT_%1\x01")
                        .arg(i),
                    protectedSource.mid(callout.start, callout.length));
    }

    // check if there is a script that wants to modify the Markdown
    if (!embedded) {
        const QString preScriptResult =
            ScriptingService::instance()->callPreNoteToMarkdownHtmlHook(this, str, forExport);
        if (!preScriptResult.isEmpty()) {
            str = preScriptResult;
        }
    }

    // Replace the callout headers with plain text, so the blockquotes keep their structure
    const auto callouts = calloutsEnabled ? Utils::Callouts::find(str) : QVector<Callout>();
    const QString calloutSource = callouts.isEmpty() ? QString() : str;
    QString calloutMarker = QStringLiteral("QONCALLOUTMARKER");
    while (!callouts.isEmpty() && str.contains(calloutMarker)) {
        calloutMarker += QLatin1Char('X');
    }
    replaceCallouts(str, callouts, [&](int i) {
        return calloutMarker + QString::number(i) + QLatin1Char('Z') +
               calloutTableSeparator(calloutSource, callouts.at(i));
    });

    const auto highlightedMarkdown = maskMarkdownFences(str, true, flags & MD_FLAG_UNDERLINE);

    // MD4C has no footnote extension. Convert footnote labels to HTML anchors
    // while leaving definition text at its original position in the note.
    {
        const QStringList maskedFootnoteCode = maskCodeBlocks(str);
        static const QRegularExpression definitionRE(
            QStringLiteral(R"(^([ \t]{0,3})\[\^([^\]\r\n]+)\]:[ \t]*(.*)$)"),
            QRegularExpression::MultilineOption);
        static const QRegularExpression referenceRE(QStringLiteral(R"(\[\^([^\]\r\n]+)\])"));
        QSet<QString> definitions;
        auto definitionIterator = definitionRE.globalMatch(str);
        while (definitionIterator.hasNext()) {
            definitions.insert(definitionIterator.next().captured(2));
        }

        QString converted;
        int offset = 0;
        QHash<QString, int> referenceCounts;
        auto referenceIterator = referenceRE.globalMatch(str);
        while (referenceIterator.hasNext()) {
            const QRegularExpressionMatch match = referenceIterator.next();
            const QString label = match.captured(1);
            if (!definitions.contains(label) || (match.capturedEnd() < str.size() &&
                                                 str.at(match.capturedEnd()) == QLatin1Char(':'))) {
                continue;
            }
            converted += str.mid(offset, match.capturedStart() - offset);
            const QString id = QString::fromUtf8(QUrl::toPercentEncoding(label));
            const int count = ++referenceCounts[label];
            const QString referenceId =
                count == 1 ? QStringLiteral("qon-footnote-ref-%1").arg(id)
                           : QStringLiteral("qon-footnote-ref-%1-%2").arg(id).arg(count);
            converted += QStringLiteral("<a id=\"%1\" href=\"#qon-footnote-%2\">[^%3]</a>")
                             .arg(referenceId, id, label.toHtmlEscaped());
            offset = match.capturedEnd();
        }
        converted += str.mid(offset);
        str = std::move(converted);

        converted.clear();
        offset = 0;
        definitionIterator = definitionRE.globalMatch(str);
        while (definitionIterator.hasNext()) {
            const QRegularExpressionMatch match = definitionIterator.next();
            converted += str.mid(offset, match.capturedStart() - offset);
            const QString id = QString::fromUtf8(QUrl::toPercentEncoding(match.captured(2)));
            converted +=
                match.captured(1) +
                QStringLiteral(
                    "<a id=\"qon-footnote-%1\" href=\"#qon-footnote-ref-%1\">[^%2]</a>: %3")
                    .arg(id, match.captured(2).toHtmlEscaped(), match.captured(3));
            offset = match.capturedEnd();
        }
        converted += str.mid(offset);
        str = std::move(converted);
        unmaskCodeBlocks(str, maskedFootnoteCode);
    }

    /*CODE HIGHLIGHTING*/
    int cbTildeCount = nonOverlapCount(str, '~');
    if (cbTildeCount % 2 != 0) --cbTildeCount;

    // divide by two to get actual number of code blocks
    cbTildeCount /= 2;

    // This will also add html in the code blocks, so we will do this at the very end.
    // Before processing backtick fences, temporarily mask:
    //   1. Tilde-fenced blocks (~~~...~~~) — so a backtick fence nested inside a
    //      tilde fence is not highlighted (the outer tilde block would HTML-escape
    //      the injected spans).
    //   2. 4-space/tab indented code blocks — so a backtick fence appearing as
    //      literal content inside an indented block is not highlighted (MD4C
    //      renders indented blocks verbatim, so injected spans would show as raw
    //      HTML in the preview).
    // See: https://github.com/pbek/QOwnNotes/issues/2671
    const QStringList maskedTildeFences = maskTildeFences(str);
    const QStringList maskedIndentedBlocks = maskIndentedCodeBlocks(str);
    // Recount backtick blocks after masking (masked placeholders contain no
    // backtick triples, so the count is accurate)
    int cbCount = nonOverlapCount(str, '`');
    if (cbCount % 2 != 0) --cbCount;
    cbCount /= 2;
    highlightCode(str, QStringLiteral("```"), cbCount);
    unmaskIndentedCodeBlocks(str, maskedIndentedBlocks);
    unmaskTildeFences(str, maskedTildeFences);
    highlightCode(str, QStringLiteral("~~~"), cbTildeCount, QStringLiteral("```"));

    // Parse and strip image dimension attributes like { width=300 height=200 }
    // from Markdown image syntax before MD4C processing, since MD4C doesn't
    // support curly-brace attribute extensions.
    // We encode dimensions as a URL fragment (#qon-w=300&h=200) so that each
    // specific image occurrence carries its own dimensions through MD4C, even
    // when the same image URL appears multiple times with different attributes.
    // See: https://github.com/pbek/QOwnNotes/issues/2898
    {
        static const QRegularExpression imgDimRE(QStringLiteral(
            R"(!\[([^\]]*)\]\(([^\)]*)\)\s*\{\s*((?:width=\d+\s*)?(?:height=\d+\s*)?(?:width=\d+\s*)?)\})"));
        static const QRegularExpression widthRE(QStringLiteral(R"(width=(\d+))"));
        static const QRegularExpression heightRE(QStringLiteral(R"(height=(\d+))"));

        QRegularExpressionMatchIterator dimIter = imgDimRE.globalMatch(str);
        while (dimIter.hasNext()) {
            const QRegularExpressionMatch dimMatch = dimIter.next();
            const QString imgUrl = dimMatch.captured(2);
            const QString attrs = dimMatch.captured(3);

            int w = 0, h = 0;
            QRegularExpressionMatch wMatch = widthRE.match(attrs);
            if (wMatch.hasMatch()) w = wMatch.captured(1).toInt();
            QRegularExpressionMatch hMatch = heightRE.match(attrs);
            if (hMatch.hasMatch()) h = hMatch.captured(1).toInt();

            if (w > 0 || h > 0) {
                // Encode dimensions as a URL fragment that MD4C passes through
                QString fragment = QStringLiteral("#qon-dim");
                if (w > 0) fragment += QStringLiteral("&w=%1").arg(w);
                if (h > 0) fragment += QStringLiteral("&h=%1").arg(h);

                const QString original = dimMatch.captured(0);
                const QString replacement =
                    QStringLiteral("![%1](%2%3)").arg(dimMatch.captured(1), imgUrl, fragment);
                str.replace(original, replacement);
            }
        }
    }

    QString embedMarker;
    QStringList embedTargets;
    if (noteEmbeds && str.contains(QLatin1String("![["))) {
        // Start the marker with an entity so only Markdown text decodes it to the
        // expandable form. Raw HTML and code keep the entity and are restored later.
        auto matches = noteEmbedLineRegex().globalMatch(str);
        if (matches.hasNext()) {
            embedMarker = QStringLiteral("QONEMBEDMARKER");
            while (str.contains(embedMarker)) {
                embedMarker += QLatin1Char('X');
            }
            QString marked;
            qsizetype offset = 0;
            while (matches.hasNext()) {
                const auto match = matches.next();
                marked += str.mid(offset, match.capturedStart(1) - offset) +
                          QStringLiteral("&#81;") + embedMarker.mid(1) +
                          QString::number(embedTargets.size()) + QLatin1Char('Z');
                embedTargets.append(match.captured(2));
                offset = match.capturedEnd(1);
            }
            str = marked + str.mid(offset);
        }
    }
    unmaskMarkdownFences(str, highlightedMarkdown);
    QString result = renderMd4c(str, flags);
    if (result.isEmpty()) {
        return {};
    }
    renderCallouts(result, calloutSource, callouts, calloutMarker);

    // Inject width/height attributes from the #qon-dim URL fragment into
    // the HTML <img> tags and remove the fragment from the src attribute.
    // Only images that originally had { width=X height=Y } carry this marker.
    // Note: MD4C escapes '&' as '&amp;' in URLs, so we match both forms.
    {
        static const QRegularExpression dimFragRE(QStringLiteral(
            R"(<img src="([^"]*?)#qon-dim(?:(?:&amp;|&)w=(\d+))?(?:(?:&amp;|&)h=(\d+))?" )"));
        QRegularExpressionMatch dimMatch = dimFragRE.match(result);
        while (dimMatch.hasMatch()) {
            const QString fullMatch = dimMatch.captured(0);
            const QString cleanUrl = dimMatch.captured(1);
            const QString wStr = dimMatch.captured(2);
            const QString hStr = dimMatch.captured(3);

            QString replacement = QStringLiteral("<img src=\"%1\" ").arg(cleanUrl);
            if (!wStr.isEmpty()) replacement += QStringLiteral("width=\"%1\" ").arg(wStr);
            if (!hStr.isEmpty()) replacement += QStringLiteral("height=\"%1\" ").arg(hStr);

            result.replace(fullMatch, replacement);
            dimMatch = dimFragRE.match(result);
        }
    }

    return {std::move(result), std::move(embedMarker), std::move(embedTargets)};
}

namespace {
struct EmbedHeading {
    QString title;
    qsizetype start;
    int level;
};

QString renderedHeadingLabel(const QString &html) {
    return QTextDocumentFragment::fromHtml(html).toPlainText().simplified();
}

QVector<EmbedHeading> embedHeadings(const QString &html) {
    // MD4C emits complete heading tags. Ignore headings inside containers so a
    // section is always a balanced HTML fragment, even if it contains quotes or lists.
    static const QRegularExpression blocks(
        QStringLiteral(
            R"re(<!--.*?-->|<h([1-6])>(.*?)</h\1>|<(/?)(blockquote|ul|ol|table|pre|div|details|section)\b(?:[^>"']|"[^"]*"|'[^']*')*>)re"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    QVector<EmbedHeading> headings;
    int depth = 0;
    auto it = blocks.globalMatch(html);
    while (it.hasNext()) {
        const auto match = it.next();
        if (!match.captured(4).isEmpty()) {
            depth = match.captured(3).isEmpty() ? depth + 1 : qMax(0, depth - 1);
        } else if (depth == 0 && !match.captured(1).isEmpty()) {
            headings.append({renderedHeadingLabel(match.captured(2)), match.capturedStart(),
                             match.captured(1).toInt()});
        }
    }
    return headings;
}

QString rebaseEmbedUrls(const QString &html, const Note &source) {
    // Work on rendered attributes so inline, reference-style and HTML links
    // all use the same source directory without touching examples in code.
    static const QRegularExpression urls(
        QStringLiteral(
            R"re(<(?:a|img|source|video|audio)\s+(?:[^>"']|"[^"]*"|'[^']*')*?\s*(?<![\w-])(href|src)\s*=\s*(?:"([^"]*)"|'([^']*)'))re"),
        QRegularExpression::CaseInsensitiveOption);
    const QUrl base = QUrl::fromLocalFile(source.fullNoteFilePath());
    QString rebased;
    qsizetype offset = 0;
    auto it = urls.globalMatch(html);
    while (it.hasNext()) {
        const auto match = it.next();
        const int group = match.capturedStart(2) >= 0 ? 2 : 3;
        QString value = Utils::Misc::unescapeHtml(match.captured(group), true);
        if (value.startsWith(QLatin1String("checkbox:"), Qt::CaseInsensitive)) {
            rebased += html.mid(offset, match.capturedStart(group) - offset);
            offset = match.capturedEnd(group);
            continue;
        }
        if (value.isEmpty() || value.startsWith(QLatin1String("/core/preview")) ||
            value.startsWith(QLatin1String("//"))) {
            continue;
        }
        if (value.startsWith(QLatin1String("file://")) &&
            !value.startsWith(QLatin1String("file:///"))) {
            // QOwnNotes also recognizes file://media/... as a relative file URL.
            value.remove(0, 7);
        }
        const QUrl url = QUrl::fromEncoded(value.toUtf8());
        if (!url.isRelative()) {
            continue;
        }
        rebased += html.mid(offset, match.capturedStart(group) - offset);
        rebased += QString::fromUtf8(base.resolved(url).toEncoded())
                       .toHtmlEscaped()
                       .replace(QLatin1Char('\''), QStringLiteral("&#39;"));
        offset = match.capturedEnd(group);
    }
    return offset == 0 ? html : rebased + html.mid(offset);
}

QVector<QRegularExpressionMatch> embedLinesOutsideInlineTags(const QString &content,
                                                             const QRegularExpression &embedLine) {
    auto embeds = embedLine.globalMatch(content);
    if (!embeds.hasNext()) {
        return {};
    }
    // A line can still be inside e.g. a multiline emphasis span. Do not split
    // the paragraph at that point and leave the span's HTML unbalanced.
    static const QRegularExpression tag(
        QStringLiteral(R"re(<(/?)([\w-]+)\b(?:[^>"']|"[^"]*"|'[^']*')*>)re"));
    static const QSet<QString> voidTags{QStringLiteral("br"),    QStringLiteral("img"),
                                        QStringLiteral("input"), QStringLiteral("wbr"),
                                        QStringLiteral("hr"),    QStringLiteral("source")};
    auto tags = tag.globalMatch(content);
    auto nextTag = tags.hasNext() ? tags.next() : QRegularExpressionMatch();
    QStringList openTags;
    QVector<QRegularExpressionMatch> matches;
    while (embeds.hasNext()) {
        const auto match = embeds.next();
        while (nextTag.hasMatch() && nextTag.capturedStart() < match.capturedStart()) {
            const auto name = nextTag.captured(2).toLower();
            if (!voidTags.contains(name) && !nextTag.captured().endsWith(QLatin1String("/>"))) {
                if (nextTag.captured(1).isEmpty()) {
                    openTags.append(name);
                } else if (!openTags.isEmpty() && openTags.constLast() == name) {
                    openTags.removeLast();
                }
            }
            nextTag = tags.hasNext() ? tags.next() : QRegularExpressionMatch();
        }
        if (openTags.isEmpty()) {
            matches.append(match);
        }
    }
    return matches;
}
}    // namespace

class Note::NoteEmbedRenderer {
   public:
    NoteEmbedRenderer(const QString &notesPath, bool forExport, bool wikiLinks)
        : _notesPath(notesPath), _forExport(forExport), _wikiLinks(wikiLinks) {}

    QString expand(MarkdownBody body, const Note &host) {
        if (body.embedMarker.isEmpty()) {
            return body.html;
        }

        // Block embeds occupy their own line. Split soft-wrapped paragraphs
        // around them so both preview engines receive valid block markup.
        static const QRegularExpression blocks(
            QStringLiteral(R"re(<!--.*?-->|<p>(.*?)</p>|<li>((?:(?!</?li\b|<p>).)*)</li>)re"),
            QRegularExpression::DotMatchesEverythingOption);
        const QString markerPattern = body.embedMarker + QStringLiteral("([0-9]+)Z");
        const QRegularExpression marker(QStringLiteral("(?:Q|&(?:amp;)?#81;)") +
                                        markerPattern.mid(1));
        // Without wikilinks, Markdown may render the inner brackets as a reference link.
        const QString targetPattern =
            _wikiLinks
                ? QStringLiteral(R"re(<x-wikilink data-target="([^"]*)">[^\n]*?</x-wikilink>)re")
                : QStringLiteral(R"re(\[[^\n]*\])re");
        const QRegularExpression embedLine(
            QStringLiteral(R"re(^[ \t]*%1%2[ \t]*(?:<br\s*/?>)?[ \t]*$)re")
                .arg(markerPattern, targetPattern),
            QRegularExpression::MultilineOption);

        QString result;
        qsizetype offset = 0;
        const auto appendOriginal = [&](qsizetype end) {
            result += body.html.mid(offset, end - offset).replace(marker, QStringLiteral("!"));
        };
        auto blocksIt = blocks.globalMatch(body.html);
        while (blocksIt.hasNext()) {
            const auto block = blocksIt.next();
            const bool inList = block.capturedStart(2) >= 0;
            const QString content = block.captured(inList ? 2 : 1);
            if (!content.contains(body.embedMarker)) {
                continue;
            }
            const auto embeds = embedLinesOutsideInlineTags(content, embedLine);
            if (embeds.isEmpty()) {
                continue;
            }
            appendOriginal(block.capturedStart());
            if (inList) {
                result += QStringLiteral("<li>");
            }
            qsizetype textStart = 0;
            const auto appendParagraph = [&](qsizetype end) {
                const QString text = content.mid(textStart, end - textStart)
                                         .trimmed()
                                         .replace(marker, QStringLiteral("!"));
                if (!text.isEmpty()) {
                    result += QStringLiteral("<p>") + text + QStringLiteral("</p>\n");
                }
            };
            for (const auto &match : embeds) {
                appendParagraph(match.capturedStart());
                const auto index = match.captured(1).toInt();
                const QString target = Utils::Misc::unescapeHtml(
                    _wikiLinks ? match.captured(2) : body.embedTargets.value(index), true);
                hasEmbeds = true;
                result += render(target, host);
                textStart = match.capturedEnd();
            }
            appendParagraph(content.size());
            if (inList) {
                result += QStringLiteral("</li>");
            }
            offset = block.capturedEnd();
        }
        appendOriginal(body.html.size());
        return result;
    }

    bool hasEmbeds = false;

   private:
    struct Source {
        MarkdownBody body;
        QVector<EmbedHeading> headings;
        bool headingsLoaded = false;
    };

    QString render(const QString &target, const Note &host) {
        const auto parts = parseWikiLinkTarget(target, 0);
        QString label = parts.resolvedTarget;
        if (!parts.heading.isEmpty()) {
            label += QStringLiteral(" › ") + parts.heading;
        }
        const auto unavailable = [&label](const QString &reason) {
            return QStringLiteral(
                       "<blockquote class=\"note-embed note-embed-error\">"
                       "<p><b>%1</b><br>%2</p></blockquote>\n")
                .arg(label.toHtmlEscaped(), reason.toHtmlEscaped());
        };

        // Bound both nesting and fan-out so repetitive or very large embeds
        // cannot dominate the preview. The rest of the host stays visible.
        if (_active.size() >= 8 || _embedCount++ >= 128 || _remainingHtml <= 0) {
            return unavailable(QObject::tr("Note embed preview limit reached."));
        }
        const auto key = qMakePair(host.getNoteSubFolderId(), parts.resolvedTarget);
        auto resolved = _resolved.constFind(key);
        if (resolved == _resolved.cend()) {
            resolved =
                _resolved.insert(key, Note::resolveNoteLinkTarget(parts.resolvedTarget, key.first));
        }
        Note source = resolved.value();
        if (!source.isFetched()) {
            return unavailable(QObject::tr("Embedded note not found."));
        }
        if (source.isSameFile(host) || _active.contains(source.getId())) {
            return unavailable(QObject::tr("Circular note embed."));
        }
        if (source.hasEncryptedNoteText()) {
            return unavailable(QObject::tr("Encrypted notes cannot be embedded."));
        }
        if (!_sources.contains(source.getId())) {
            if (source.getFileSize() > 4 * 1024 * 1024) {
                return unavailable(QObject::tr("Note embed preview limit reached."));
            }
            auto body = source.renderMarkdownBody(source.getNoteText(), _notesPath, _forExport,
                                                  true, _wikiLinks, true);
            _sources.insert(source.getId(), {std::move(body), {}, false});
        }
        auto &cached = _sources[source.getId()];
        MarkdownBody section = cached.body;
        if (!parts.heading.isEmpty()) {
            if (!cached.headingsLoaded) {
                cached.headings = embedHeadings(cached.body.html);
                cached.headingsLoaded = true;
            }
            const auto &headings = cached.headings;
            auto heading =
                std::find_if(headings.cbegin(), headings.cend(), [&parts](const auto &h) {
                    return h.title.compare(parts.heading.simplified(), Qt::CaseInsensitive) == 0;
                });
            if (heading == headings.cend()) {
                return unavailable(QObject::tr("Embedded heading not found."));
            }
            const auto next = std::find_if(heading + 1, headings.cend(), [heading](const auto &h) {
                return h.level <= heading->level;
            });
            const qsizetype end = next == headings.cend() ? section.html.size() : next->start;
            section.html = section.html.mid(heading->start, end - heading->start);
        }
        _remainingHtml -= section.html.size();
        if (_remainingHtml < 0) {
            return unavailable(QObject::tr("Note embed preview limit reached."));
        }

        section.html = rebaseEmbedUrls(section.html, source);
        section.html = Utils::Misc::parseTaskList(section.html, false);
        // Each child must resolve its own links before joining its parent's HTML.
        _active.insert(host.getId());
        QString html = expand(std::move(section), source);
        _active.remove(host.getId());
        if (_wikiLinks) {
            html = postProcessWikiLinksHtml(std::move(html), source.getNoteSubFolderId(), true);
        }
        label = source.getName();
        if (!parts.heading.isEmpty()) {
            label += QStringLiteral(" › ") + parts.heading;
        }
        return QStringLiteral(
                   "<blockquote class=\"note-embed\"><p class=\"note-embed-source\">"
                   "<a class=\"notelink\" href=\"%1\" title=\"%2\">&#8599; %3</a></p>"
                   "%4</blockquote>\n")
            .arg(noteSourceUrl(source, parts.heading),
                 QObject::tr("Open source note").toHtmlEscaped(), label.toHtmlEscaped(), html);
    }

    const QString &_notesPath;
    bool _forExport;
    bool _wikiLinks;
    int _embedCount = 0;
    qsizetype _remainingHtml = 4 * 1024 * 1024;
    QSet<int> _active;
    QHash<QPair<int, QString>, Note> _resolved;
    QHash<int, Source> _sources;
};

QStringList Note::wikiEmbedHeadings() {
    const auto body = renderMarkdownBody(getNoteText(), QString(), false, true,
                                         isWikiLinkSupportEnabled(), false);
    static const QRegularExpression invalidHeading(QStringLiteral(R"([\[\]|])"));
    QStringList headings;
    for (const auto &heading : embedHeadings(body.html)) {
        if (!heading.title.isEmpty() && !heading.title.contains(invalidHeading)) {
            headings.append(heading.title);
        }
    }
    headings.removeDuplicates();
    return headings;
}

QString Note::wikiHeadingLabel(const QString &markdown) {
    const QByteArray data = (QStringLiteral("# ") + markdown).toUtf8();
    QByteArray html;
    unsigned flags = MD_DIALECT_GITHUB | MD_FLAG_WIKILINKS;
    if (md_html(data.constData(), MD_SIZE(data.size()), &captureHtmlFragment, &html, flags, 0) !=
        0) {
        return markdown;
    }
    return renderedHeadingLabel(QString::fromUtf8(html));
}

QString Note::textToMarkdownHtml(QString str, const QString &notesPath, int maxImageWidth,
                                 bool forExport, bool base64Images) {
    bool hasEmbeds = false;
    return renderMarkdownHtml(std::move(str), notesPath, maxImageWidth, forExport, base64Images,
                              isWikiLinkSupportEnabled(), isNoteEmbedSupportEnabled(), hasEmbeds);
}

QString Note::renderMarkdownHtml(QString str, const QString &notesPath, int maxImageWidth,
                                 bool forExport, bool base64Images, bool wikiLinks, bool noteEmbeds,
                                 bool &hasEmbeds) {
    const SettingsService settings;
    QString windowsSlash;
#ifdef Q_OS_WIN32
    windowsSlash = QStringLiteral("/");
#endif
    auto body =
        renderMarkdownBody(std::move(str), notesPath, forExport, false, wikiLinks, noteEmbeds);
    QString result = std::move(body.html);
    hasEmbeds = false;
    if (result.isEmpty()) {
        return {};
    }
    if (!body.embedMarker.isEmpty()) {
        body.html = std::move(result);
        NoteEmbedRenderer embeds(notesPath, forExport, wikiLinks);
        result = embeds.expand(std::move(body), *this);
        hasEmbeds = embeds.hasEmbeds;
    }
    if (wikiLinks) {
        result = postProcessWikiLinksHtml(std::move(result), _noteSubFolderId);
    }

    // Add the "notelink" CSS class to internal note links so the
    // LinkInternal highlighter state color is applied in the preview
    result = postProcessInternalNoteLinksHtml(result);

    // transform remote preview image tags
    Utils::Misc::transformRemotePreviewImages(result, maxImageWidth, externalImageHash());

    if (CloudService::isCloudSupportEnabled()) {
        // transform Nextcloud preview image tags
        Utils::Misc::transformNextcloudPreviewImages(result, maxImageWidth, externalImageHash());
    }

    // transform images without "file://" urls to file-urls
    // Note: this is currently handled above in Markdown
    //       if we want to activate this code again we need to take care of
    //       remote http(s) links to images! see:
    //       https://github.com/pbek/QOwnNotes/issues/1286
    /*
        const QString subFolderPath = getNoteSubFolder().relativePath("/");
        const QString notePath = notesPath + (subFolderPath.isEmpty() ? "" : "/"
       + subFolderPath); result.replace( QRegularExpression(R"((<img
       src=\")((?!file:\/\/).+)\")"),
                "\\1file://" + windowsSlash + notePath + "/\\2\"");
    */

    const QString fontString = Utils::Misc::previewCodeFontString();

    // set the stylesheet for the <code> blocks
    QString codeStyleSheet = QLatin1String("");
    if (!fontString.isEmpty()) {
        // set the note text view font
        QFont font;
        font.fromString(fontString);

        // add the font for the code block
        codeStyleSheet =
            QStringLiteral("pre, code { %1; }").arg(Utils::Schema::encodeCssFont(font));

        // ignore code font size to allow zooming (#1202)
        if (settings.value(QStringLiteral("MainWindow/noteTextView.ignoreCodeFontSize"), true)
                .toBool()) {
            codeStyleSheet.remove(QRegularExpression(QStringLiteral(R"(font-size: \d+\w+;)")));
        }
    }

    const bool darkModeColors =
        !forExport && settings.value(QStringLiteral("darkModeColors")).toBool();

    const QString codeForegroundColor =
        darkModeColors ? QStringLiteral("#ffffff") : QStringLiteral("#000000");
    const QString codeBackgroundColor =
        darkModeColors ? QStringLiteral("#444444") : QStringLiteral("#f1f1f1");
    const QString tableBorderColor =
        darkModeColors ? QStringLiteral("#ffffff") : QStringLiteral("#000000");
    const QString wikiLinkStyle =
        QStringLiteral(
            "a.wikilink { color: %1; text-decoration: underline; "
            "text-decoration-style: dotted; }"
            ".wikilink.broken { color: %2; text-decoration-style: dashed; }"
            "a.notelink { color: %3; text-decoration: underline; }")
            .arg(Utils::Schema::schemaSettings
                     ->getForegroundColor(MarkdownHighlighter::HighlighterState::Link)
                     .name(),
                 Utils::Schema::schemaSettings
                     ->getForegroundColor(MarkdownHighlighter::HighlighterState::BrokenLink)
                     .name(),
                 Utils::Schema::schemaSettings
                     ->getForegroundColor(MarkdownHighlighter::HighlighterState::LinkInternal)
                     .name());
    const QString noteEmbedStyle =
        QStringLiteral(
            "blockquote.note-embed { margin: 1em 0; padding: 0.65em 1em; "
            "border-left: 3px solid %1; background-color: %2; border-radius: 4px; }"
            ".note-embed-source { font-size: small; margin: 0 0 0.75em 0; }"
            ".note-embed-source a { font-weight: 600; text-decoration: none; }"
            ".note-embed-source a:hover { text-decoration: underline; }"
            "blockquote.note-embed-error { border-left-style: dashed; }")
            .arg(darkModeColors ? QStringLiteral("#7795ae") : QStringLiteral("#56748e"),
                 darkModeColors ? QStringLiteral("rgba(130, 160, 185, 0.10)")
                                : QStringLiteral("rgba(80, 110, 135, 0.08)"));

    const QString blockStyle =
        (hasEmbeds ? noteEmbedStyle : QString()) +
        (result.contains(QLatin1String("<blockquote class=\"callout ")) ? calloutStyle(forExport)
                                                                        : QString());

    // do some more code formatting
    // the "pre" styles are for the full-width code block background color
    codeStyleSheet += QString(
                          "pre { display: block; background-color: %1;"
                          " white-space: pre-wrap } "
                          "code { padding: 3px; overflow: auto;"
                          " line-height: 1.45em; background-color: %1;"
                          " border-radius: 5px; color: %2; }"
                          "pre > code { padding: 0; }")
                          .arg(codeBackgroundColor, codeForegroundColor);

    // TODO: We should probably make a stylesheet for this
    codeStyleSheet += QStringLiteral(" .code-comment { color: #75715E;}");
    codeStyleSheet += QStringLiteral(" .code-string { color: #E6DB74;}");
    codeStyleSheet += QStringLiteral(" .code-literal { color: #AE81FF;}");
    codeStyleSheet += QStringLiteral(" .code-type { color: #66D9EF;}");
    codeStyleSheet += QStringLiteral(" .code-builtin { color: #A6E22E;}");
    codeStyleSheet += QStringLiteral(" .code-keyword { color: #F92672;}");
    codeStyleSheet += QStringLiteral(" .code-other { color: #F92672;}");
    codeStyleSheet += QStringLiteral(" .code-console-prompt { font-weight: bold;}");

    // correct the strikeout tag
    result.replace(QRegularExpression(QStringLiteral("<del>([^<]+)<\\/del>")),
                   QStringLiteral("<s>\\1</s>"));
    const bool rtl = settings.value(QStringLiteral("MainWindow/noteTextView.rtl")).toBool();
    const QString rtlStyle =
        rtl ? QStringLiteral("body {text-align: right; direction: rtl;}") : QLatin1String("");

    if (forExport) {
        // get defined body font from settings
        const QString bodyFontString = Utils::Misc::exportFontString();

        // create export stylesheet
        QString exportStyleSheet = QLatin1String("");
        if (!bodyFontString.isEmpty()) {
            QFont bodyFont;
            bodyFont.fromString(bodyFontString);

            exportStyleSheet =
                QStringLiteral("body { %1; }").arg(Utils::Schema::encodeCssFont(bodyFont));
        }

        result = QString(
                     "<html><head><meta charset=\"utf-8\"/>"
                     "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\"/>"
                     "<style>"
                     "h1 { margin: 5px 0 20px 0; }"
                     "h2, h3 { margin: 10px 0 15px 0; }"
                     "img { max-width: 100%; }"
                     "pre { background-color: %5; border-radius: 5px; padding: "
                     "10px; }"
                     "table {border-spacing: 0; border-style: solid; "
                     "border-width: 1px; "
                     "border-collapse: collapse; margin-top: 0.5em;}"
                     "th, td {padding: 2px 5px; border: 1px solid %6;}"
                     "a { color: #FF9137; text-decoration: none; } %1 %2 %4 %7 %8"
                     "</style></head><body class=\"export\">%3</body></html>")
                     .arg(codeStyleSheet, exportStyleSheet, result, rtlStyle, codeBackgroundColor,
                          tableBorderColor, wikiLinkStyle, blockStyle);

        // remove trailing newline in code blocks
        result.replace(QStringLiteral("\n</code>"), QStringLiteral("</code>"));
    } else {
        const QString schemaStyles = Utils::Misc::isPreviewUseEditorStyles()
                                         ? Utils::Schema::getSchemaStyles()
                                         : QLatin1String("");

        // for preview
        result = QStringLiteral(
                     "<html><head><style>"
                     "h1 { margin: 5px 0 20px 0; }"
                     "h2, h3 { margin: 10px 0 15px 0; }"
                     "table {border-spacing: 0; border-style: solid; border-width: "
                     "1px; border-collapse: collapse; margin-top: 0.5em;}"
                     "th, td {padding: 2px 5px; border: 1px solid %5;}"
                     "body { cursor: text; }"
                     "a { color: #FF9137; text-decoration: none; cursor: pointer; }"
                     "a:hover { color: %7; text-decoration: underline; }"
                     "a.task-list-item-checkbox { color: #FF9137; text-decoration: none; cursor: "
                     "pointer; margin-right: 6px; }"
                     "a.task-list-item-checkbox:focus { outline: none; }"
                     "%1 %3 %4 %6 %8"
                     "</style></head><body class=\"preview\">%2</body></html>")
                     .arg(codeStyleSheet, result, rtlStyle, schemaStyles, tableBorderColor,
                          wikiLinkStyle,
                          Utils::Schema::schemaSettings
                              ->getForegroundColor(Utils::Schema::LinkHoverPresetIndex)
                              .name(),
                          blockStyle);
        // remove trailing newline in code blocks
        result.replace(QStringLiteral("\n</code>"), QStringLiteral("</code>"));
    }

    // check if width of embedded local images is too high
    static const QRegularExpression imgRE(QStringLiteral("<img src=\"(file:\\/\\/[^\"]+)\""));
    auto i = imgRE.globalMatch(result);

    auto getImageSizeFromCache = [](const QString &image) {
        auto cache = getImageSizeCache();
        auto it = std::find_if(cache->begin(), cache->end(),
                               [image](const ImageSize &i) { return i.fileName == image; });
        return it == cache->end() ? -1 : it->size;
    };

    while (i.hasNext()) {
        const QRegularExpressionMatch match = i.next();
        const QString fileUrl = match.captured(1);
        const QString fileName = QUrl(Utils::Misc::unescapeHtml(fileUrl, true)).toLocalFile();

        // Skip images that already have explicit width/height from Markdown
        // dimension attributes like { width=300 height=200 }
        // (for https://github.com/pbek/QOwnNotes/issues/2898)
        {
            const int matchEnd = match.capturedEnd(0);
            const int lookAhead = qMin(50, result.length() - matchEnd);
            const QString remainder = result.mid(matchEnd, lookAhead);
            if (remainder.contains(QStringLiteral("width=\"")) ||
                remainder.contains(QStringLiteral("height=\""))) {
                continue;
            }
        }

        int imageWidth = 0;

        // If file is greater than 1MB just limit its width already
        constexpr int OneMB = 1000 * 1000;
        if (QFileInfo(fileName).size() > OneMB) {
            imageWidth = maxImageWidth;
        }

        // try the cache
        if (imageWidth == 0) {
            imageWidth = getImageSizeFromCache(fileName);
        }

        // get image size using QImage and cache it
        if (imageWidth == -1) {
            const QImage image(fileName);
            imageWidth = image.width();
            getImageSizeCache()->push_back({fileName, imageWidth});
        }

        auto fileNameWithPercentSpaces = fileName;
        fileNameWithPercentSpaces.replace(QChar(' '), QStringLiteral("%20"));

        if (forExport) {
            result.replace(QRegularExpression(QStringLiteral(R"(<img src="file:\/\/)") +
                                              QRegularExpression::escape(
                                                  windowsSlash + fileNameWithPercentSpaces) +
                                              QStringLiteral("\"")),
                           QStringLiteral("<img src=\"file://%2\"").arg(windowsSlash + fileName));
        } else {
            // for preview
            // cap the image width at maxImageWidth (note text view width)
            const int originalWidth = imageWidth;
            const int displayWidth =
                (originalWidth > maxImageWidth) ? maxImageWidth : originalWidth;

            // Use a regex with a negative lookahead so that images which
            // already carry explicit width/height attributes (from Markdown
            // dimension syntax) are not touched by the auto-sizing replace.
            // Without this, a plain `QString::replace` would globally replace
            // ALL <img> tags sharing the same src, including those that already
            // have user-specified dimensions.
            const QRegularExpression autoSizeRE(
                QStringLiteral(R"(<img src="file://)") +
                QRegularExpression::escape(windowsSlash + fileNameWithPercentSpaces) +
                QStringLiteral(R"("(?! width=| height=))"));

            result.replace(autoSizeRE, QStringLiteral(R"(<img width="%1" src="%2")")
                                           .arg(QString::number(displayWidth), fileUrl));
        }

        // encode the image base64
        if (base64Images) {
            QFile file(fileName);

            if (!file.open(QIODevice::ReadOnly)) {
                qWarning() << QObject::tr("Could not read image file: %1").arg(fileName);

                continue;
            }

            QMimeDatabase db;
            const QMimeType contentType =
                db.mimeTypeForFile(file.fileName(), QMimeDatabase::MatchContent);
            QImageReader reader(file.fileName());
            bool recognizedImage =
                contentType.name().startsWith(QLatin1String("image/")) || reader.canRead();
            bool recognizedSvg = false;
            if (!recognizedImage) {
                // Recognize long-header SVGs even when no SVG image plugin is installed.
                QXmlStreamReader xml(&file);
                recognizedSvg = xml.readNextStartElement() && xml.name() == QLatin1String("svg") &&
                                xml.namespaceUri() == QLatin1String("http://www.w3.org/2000/svg");
                recognizedImage = recognizedSvg;
                file.seek(0);
            }

            // Notes can reference any local file as an image, so only embed images
            // to prevent exports from leaking other files like keys or configs
            if (!recognizedImage) {
                qWarning() << __func__ << " - Not embedding non-image file:" << fileName;

                continue;
            }

            const QByteArray ba = file.readAll();
            // Content detection handles extensionless images; the decoder also
            // recognizes SVGs whose long XML headers exceed MIME sniffing limits.
            const QMimeType type = recognizedSvg
                                       ? db.mimeTypeForName(QStringLiteral("image/svg+xml"))
                                       : (contentType.name().startsWith(QLatin1String("image/"))
                                              ? contentType
                                              : db.mimeTypeForFile(file.fileName()));

            result.replace(QRegularExpression(QStringLiteral("<img(.+?)src=\"") +
                                              QRegularExpression::escape(fileUrl) + QChar('"')),
                           QStringLiteral(R"(<img\1src="data:%1;base64,%2")")
                               .arg(type.name(), QString(ba.toBase64())));
        }
    }

    // check if there is a script that wants to modify the content
    const QString scriptResult =
        ScriptingService::instance()->callNoteToMarkdownHtmlHook(this, result, forExport);

    if (!scriptResult.isEmpty()) {
        result = scriptResult;
    }

    //    qDebug() << __func__ << " - 'result': " << result;
    return result;
}

/**
 * Returns the global external image hash instance
 */
Utils::Misc::ExternalImageHash *Note::externalImageHash() {
    auto *instance = qApp->property("externalImageHash").value<Utils::Misc::ExternalImageHash *>();

    if (instance == nullptr) {
        instance = new Utils::Misc::ExternalImageHash;

        qApp->setProperty("externalImageHash",
                          QVariant::fromValue<Utils::Misc::ExternalImageHash *>(instance));
    }

    return instance;
}

bool Note::isFetched() const { return (this->_id > 0); }

/**
 * @brief Generates a text that can be used in a link
 * @param text
 * @return
 */
QString Note::generateTextForLink(QString text) {
    // replace everything but characters and numbers with "_"
    // we want to treat unicode characters as normal characters
    // to support links to notes with unicode characters in their names
    static const QRegularExpression re(
        QStringLiteral("[^\\d\\w]"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    text.replace(re, QStringLiteral("_"));

    // if there are only numbers we also want the "@" added, because
    // otherwise the text will get interpreted as ip address
    static const QRegularExpression re1 = QRegularExpression(QStringLiteral(R"(^(\d+)$)"));
    const QRegularExpressionMatch match = re1.match(text);
    bool addAtSign = match.hasMatch();

    if (!addAtSign) {
        // add a "@" if the text contains numbers and utf8 characters
        // because the url will be invalid then
        static const QRegularExpression re(QStringLiteral("\\d"));
        addAtSign = text.contains(re) && text.toLocal8Bit().size() != text.length();
    }

    // if the hostname of the url will get to long QUrl will not
    // recognize it because of STD 3 rules, so we will use the
    // username for the note name instead of the hostname
    // the limit is 63 characters, but special characters use up
    // far more space
    if (addAtSign || text.length() > 46) {
        text += QChar('@');
    }

    return text;
}

/**
 * Generates a qint64 hash from a QString
 */
qint64 Note::qint64Hash(const QString &str) {
    const QByteArray hash = QCryptographicHash::hash(str.toUtf8(), QCryptographicHash::Md5);
    Q_ASSERT(hash.size() == 16);
    QDataStream stream(hash);
    qint64 a, b;
    stream >> a >> b;
    return a ^ b;
}

// Namespace-scoped variables for checksum timing statistics
namespace {
qint64 g_totalChecksumTime = 0;
int g_checksumCallCount = 0;
}    // namespace

/**
 * Calculates SHA256 checksum of text
 */
QString Note::calculateChecksum(const QString &text) {
    QElapsedTimer timer;
    timer.start();

    const QByteArray hash = QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256);
    const QString result = QString::fromLatin1(hash.toHex());

    const qint64 elapsed = timer.nsecsElapsed();
    g_totalChecksumTime += elapsed;
    g_checksumCallCount++;

    //    qDebug() << "Note::calculateChecksum - Call #" << g_checksumCallCount
    //             << "took" << (elapsed / 1000.0) << "microseconds"
    //             << "| Total time:" << (g_totalChecksumTime / 1000000.0) << "ms"
    //             << "| Average:" << (g_totalChecksumTime / g_checksumCallCount / 1000.0) <<
    //             "microseconds";

    return result;
}

/**
 * Gets checksum calculation statistics
 */
void Note::getChecksumStats(qint64 &totalTime, int &callCount) {
    totalTime = g_totalChecksumTime;
    callCount = g_checksumCallCount;
}

/**
 * Resets checksum calculation statistics
 */
void Note::resetChecksumStats() {
    g_totalChecksumTime = 0;
    g_checksumCallCount = 0;
    qDebug() << "Note::resetChecksumStats - Checksum statistics have been reset";
}

static int publicFrontMatterPrefixEnd(const QString &text, int bodyStart) {
    // Look only for an opening ATX or single-line Setext title, not for later headings.
    static const QRegularExpression openingHeading(QStringLiteral(
        R"(\G(?:[ \t]*(?:\r\n|\n\r|[\r\n]))*)"
        R"((?: {0,3}#{1,6}(?=[ \t\r\n]|\z)[^\r\n]*|[^\r\n]+(?:\r\n|\n\r|[\r\n]) {0,3}(?:=+|-+)[ \t]*))"
        R"((?:\r\n|\n\r|[\r\n]|\z))"));
    const auto match = openingHeading.match(text, bodyStart);
    if (!match.hasMatch()) {
        return bodyStart;
    }

    // Check the first block so a list, fenced code block, or other non-title text
    // followed by dashes isn't mistaken for a Setext heading and exposed.
    bool isHeading = false;
    MD_PARSER parser{};
    parser.enter_block = [](MD_BLOCKTYPE type, void *, void *data) {
        if (type == MD_BLOCK_DOC) {
            return 0;
        }
        *static_cast<bool *>(data) = type == MD_BLOCK_H;
        // A negative return stops the parser before it processes inline content.
        return -1;
    };
    parser.leave_block = [](MD_BLOCKTYPE, void *, void *) { return 0; };
    const QByteArray candidate = Utils::Misc::transformLineFeeds(match.captured()).toUtf8();
    md_parse(candidate.constData(), MD_SIZE(candidate.size()), &parser, &isHeading);
    return isHeading ? match.capturedEnd() : bodyStart;
}

/**
 * Encrypts the note text with the note's crypto key
 */
QString Note::encryptNoteText(bool persist) {
    if (_noteText.isEmpty()) {
        return _noteText;
    }

    QString noteText;
    QString text;
    const int bodyStart = Utils::NoteFrontMatter::bodyStart(_noteText);
    if (bodyStart > 0) {
        const int prefixEnd = publicFrontMatterPrefixEnd(_noteText, bodyStart);
        noteText = _noteText.left(prefixEnd);
        text = _noteText.mid(prefixEnd);
        if (!noteText.endsWith(u'\n') && !noteText.endsWith(u'\r')) {
            noteText += u'\n';
        }
        if (prefixEnd > bodyStart) {
            // Match the title's line ending when inserting the blank line.
            static const QRegularExpression trailingLineBreak(
                QStringLiteral(R"((?:\r\n|\n\r|[\r\n])\z)"));
            noteText +=
                trailingLineBreak.match(noteText, qMax(0, int(noteText.size()) - 2)).captured();
        }
    } else {
        // Keep the existing first-two-line layout for notes without front matter.
        QStringList lines = getNoteTextLines();
        noteText = lines.takeFirst() + QStringLiteral("\n");
        if (!lines.isEmpty()) {
            noteText += lines.takeFirst() + QStringLiteral("\n");
        }
        if (!lines.isEmpty() && lines.first().isEmpty()) {
            lines.removeFirst();
        }
        noteText += u'\n';
        text = lines.join(u'\n');
    }

    // Warn users not to edit the encrypted block manually.
    noteText += QStringLiteral(NOTE_TEXT_ENCRYPTION_WARNING_COMMENT
                               "\n\n" NOTE_TEXT_ENCRYPTION_PRE_STRING "\n");

    // empty notes will be detected as "can't be decrypted",
    // so we will add a space
    if (text.isEmpty()) {
        text = QStringLiteral(" ");
    }

    // check if we have an external encryption method
    QString encryptedText;
    if (ScriptingService *scriptingService = ScriptingService::instanceOrNull()) {
        encryptedText = scriptingService->callEncryptionHook(text, _cryptoPassword, false);
    }

    // check if a hook changed the text
    if (encryptedText.isEmpty()) {
        // Passwordless scripts are allowed, but must not fall back to empty-password Botan
        // encryption.
        if (_cryptoPassword.isEmpty()) {
            qWarning() << __func__ << " - Refusing to encrypt note with an empty password";
            return {};
        }

        // fallback to Botan
        // encrypt the text
        encryptedText = encryptNoteTextWithBotanInBackground(text, _cryptoPassword);

        //    SimpleCrypt *crypto = new
        //    SimpleCrypt(static_cast<quint64>(cryptoKey)); QString
        //    encryptedText = crypto->encryptToString(text);
    }

    // add the encrypted text to the new note text
    if (encryptedText.isEmpty()) {
        return {};
    }

    noteText +=
        encryptedText + QStringLiteral("\n") + QStringLiteral(NOTE_TEXT_ENCRYPTION_POST_STRING);
    _noteText = noteText;

    if (persist) {
        // store note
        store();
    }

    return _noteText;
}

/**
 * Splits the text into a string list
 *
 * @return
 */
QStringList Note::getNoteTextLines() const {
    static const QRegularExpression re(QStringLiteral(R"((\r\n)|(\n\r)|\r|\n)"));
    return _noteText.split(re);
}

/**
 * Returns the regular expression to match encrypted text
 */
QRegularExpression Note::getEncryptedNoteTextRegularExpression() {
    // match the encrypted string
    QRegularExpression re(
        QRegularExpression::escape(QStringLiteral(NOTE_TEXT_ENCRYPTION_PRE_STRING)) +
        QStringLiteral("\\s+(.+)\\s+") +
        QRegularExpression::escape(QStringLiteral(NOTE_TEXT_ENCRYPTION_POST_STRING)));

    re.setPatternOptions(QRegularExpression::MultilineOption |
                         QRegularExpression::DotMatchesEverythingOption);

    return re;
}

/**
 * Returns encrypted note text if it is encrypted
 */
QString Note::getEncryptedNoteText() const { return parseEncryptedNoteText(getNoteText()); }

QString Note::parseEncryptedNoteText(const QString &noteText) {
    // Get regular expression for the encrypted string
    static const QRegularExpression re = getEncryptedNoteTextRegularExpression();

    // Check if we have an encrypted note text and return it if so
    const QRegularExpressionMatch match = re.match(noteText);
    return match.hasMatch() ? match.captured(1) : QLatin1String("");
}

bool Note::isEncryptedTextBegin(const QString &text) {
    return text == NOTE_TEXT_ENCRYPTION_PRE_STRING;
}

bool Note::isEncryptedTextEnd(const QString &text) {
    return text == NOTE_TEXT_ENCRYPTION_POST_STRING;
}

/**
 * Returns encrypted note text if it is encrypted
 */
bool Note::hasEncryptedNoteText() const { return !getEncryptedNoteText().isEmpty(); }

/**
 * Checks if note text can be decrypted
 */
bool Note::canDecryptNoteText() const {
    const QString encryptedNoteText = getEncryptedNoteText();

    if (encryptedNoteText.isEmpty()) {
        return false;
    }

    return !decryptEncryptedNoteText(encryptedNoteText).isEmpty();
}

/**
 * Sets the password to generate the cryptoKey
 */
void Note::setCryptoPassword(const QString &password) {
    _cryptoKey = qint64Hash(password);
    _cryptoPassword = password;
}

/**
 * Returns the decrypted note text
 */
QString Note::getDecryptedNoteText() const { return _decryptedNoteText; }

/**
 * Fetches the decrypted note text if it is encrypted
 * The crypto key has to be set in the object
 */
QString Note::fetchDecryptedNoteText() const {
    // If there is "dirty data" it means that the encrypted note was recently
    // changed, but not stored yet
    // In that case we want to return the already decrypted text, because that
    // text is the most current one
    if (_hasDirtyData && !_decryptedNoteText.isEmpty()) {
        return _decryptedNoteText;
    }

    const QString encryptedNoteText = getEncryptedNoteText();

    if (encryptedNoteText.isEmpty()) {
        return getNoteText();
    }

    return getDecryptedNoteText(encryptedNoteText);
}

QString Note::getDecryptedNoteText(
    const QString &encryptedNoteText) const {    // check if we have an external decryption method
    QString noteText = getNoteText();

    const QString decryptedNoteText = decryptEncryptedNoteText(encryptedNoteText);

    if (decryptedNoteText.isEmpty()) {
        return noteText;
    }

    // Get regular expression for the encrypted string
    static const QRegularExpression re = getEncryptedNoteTextRegularExpression();

    const auto match = re.match(noteText);
    if (match.hasMatch()) {
        // Strip only the generated warning, leaving the original whitespace and
        // inserting the decrypted body literally (even if it contains backreferences).
        auto start = match.capturedStart();
        const auto prefix = QStringView(noteText).left(start);
        for (const auto &warning :
             {QStringLiteral(NOTE_TEXT_ENCRYPTION_WARNING_COMMENT "\n\n"),
              QStringLiteral(NOTE_TEXT_ENCRYPTION_WARNING_COMMENT "\r\n\r\n")}) {
            if (prefix.endsWith(warning)) {
                start -= warning.size();
                const int bodyStart = Utils::NoteFrontMatter::bodyStart(noteText);
                if (bodyStart > 0) {
                    const int titleEnd = publicFrontMatterPrefixEnd(noteText, bodyStart);
                    static const QRegularExpression lineBreak(
                        QStringLiteral(R"(\G(?:\r\n|\n\r|[\r\n]))"));
                    if (titleEnd > bodyStart && titleEnd < start &&
                        lineBreak.match(noteText, titleEnd).capturedEnd() == start) {
                        // Remove the display-only blank line after the public title.
                        start = titleEnd;
                    }
                }
                break;
            }
        }
        noteText.replace(start, match.capturedEnd() - start, decryptedNoteText);
    }

    return noteText;
}

QString Note::decryptEncryptedNoteText(const QString &encryptedNoteText) const {
    QString decryptedNoteText;
    if (ScriptingService *scriptingService = ScriptingService::instanceOrNull()) {
        decryptedNoteText =
            scriptingService->callEncryptionHook(encryptedNoteText, _cryptoPassword, true);
    }

    if (!decryptedNoteText.isEmpty()) {
        return decryptedNoteText;
    }

    const NoteEncryptionEnvelope envelope = parseNoteEncryptionEnvelope(encryptedNoteText);
    BotanWrapper botanWrapper;
    botanWrapper.setPassword(_cryptoPassword);

    if (envelope.isV2) {
        return botanWrapper.DecryptV2(envelope.cipherText, envelope.salt, envelope.nonce,
                                      envelope.mac, envelope.iterations);
    }

    botanWrapper.setSalt(QStringLiteral(BOTAN_SALT));
    decryptedNoteText = botanWrapper.Decrypt(encryptedNoteText);

    if (!decryptedNoteText.isEmpty()) {
        return decryptedNoteText;
    }

    auto *crypto = new SimpleCrypt(static_cast<quint64>(_cryptoKey));
    decryptedNoteText = crypto->decryptToString(encryptedNoteText);
    delete crypto;

    return decryptedNoteText;
}

/**
 * Expires crypto keys after 10 minutes, except for the note with an open decrypted editor.
 */
bool Note::expireCryptoKeys(int unlockedNoteId) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    // 10min ago
    QDateTime expiryDate = QDateTime::currentDateTime();
    expiryDate = expiryDate.addSecs(-600);

    // reset expired crypto keys
    query.prepare(
        QStringLiteral("UPDATE note SET crypto_key = 0, crypto_password = '' WHERE "
                       "modified < :expiryDate AND crypto_key != 0 AND id != :unlockedNoteId"));
    query.bindValue(QStringLiteral(":expiryDate"), expiryDate);
    query.bindValue(QStringLiteral(":unlockedNoteId"), unlockedNoteId);

    // on error
    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
        return false;
    }

    return true;
}

/**
 * Counts all notes
 */
int Note::countAll() {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);

    query.prepare(QStringLiteral("SELECT COUNT(*) AS cnt FROM note"));

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else if (query.first()) {
        return query.value(QStringLiteral("cnt")).toInt();
    }

    return 0;
}

/**
 * Counts all notes by note sub folder id
 */
int Note::countByNoteSubFolderId(int noteSubFolderId, bool recursive) {
    const QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QSqlQuery query(db);
    QVector<int> noteSubFolderIdList;

    if (recursive) {
        noteSubFolderIdList = NoteSubFolder::fetchIdsRecursivelyByParentId(noteSubFolderId);
    } else {
        noteSubFolderIdList << noteSubFolderId;
    }

    QStringList idStringList;
    idStringList.reserve(noteSubFolderIdList.size());
    for (const int id : Utils::asConst(noteSubFolderIdList)) {
        idStringList << QString::number(id);
    }

    query.prepare(QStringLiteral("SELECT COUNT(*) AS cnt FROM note WHERE note_sub_folder_id "
                                 "IN (") +
                  idStringList.join(QChar(',')) + QChar(')'));

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
    } else if (query.first()) {
        return query.value(QStringLiteral("cnt")).toInt();
    }

    return 0;
}

/**
 * Checks if the notes are the same (by file)
 *
 * @param note
 * @return
 */
bool Note::isSameFile(const Note &note) const {
    return (_id == note.getId()) && (_noteSubFolderId == note.getNoteSubFolderId());
}

/**
 * Finds other notes that link to the note with fileName via legacy note:// links or the
 * relative file links
 *
 * @param fileName
 * @return list of note ids
 */
QVector<int> Note::findBacklinkedNoteIds(const QString &connectionName) const {
    QVector<int> noteIdList;

    // Search for legacy links
    const QString linkText = getNoteURL(_name);
    noteIdList << searchInNotes(QChar('<') + linkText + QChar('>'), true, -1, connectionName);
    noteIdList << searchInNotes(QStringLiteral("](") + linkText + QStringLiteral(")"), true, -1,
                                connectionName);

    // Also search for links with hyphens instead of underscores
    // This allows links like <note://Link-test2> to match notes like "Link test2"
    QString linkTextWithHyphens = linkText;
    linkTextWithHyphens.replace(QChar('_'), QChar('-'));
    if (linkTextWithHyphens != linkText) {
        noteIdList << searchInNotes(QChar('<') + linkTextWithHyphens + QChar('>'), true, -1,
                                    connectionName);
        noteIdList << searchInNotes(
            QStringLiteral("](") + linkTextWithHyphens + QStringLiteral(")"), true, -1,
            connectionName);
    }

    // Search for legacy links ending with "@"
    const QString altLinkText = Utils::Misc::appendIfDoesNotEndWith(linkText, QStringLiteral("@"));
    if (altLinkText != linkText) {
        noteIdList << searchInNotes(QChar('<') + altLinkText + QChar('>'), true, -1,
                                    connectionName);
        noteIdList << searchInNotes(QStringLiteral("](") + altLinkText + QChar(')'), true, -1,
                                    connectionName);
    }

    if (isWikiLinkSupportEnabled()) {
        noteIdList << findNotesWithWikiLinkTo(_name, connectionName);
        const QString baseFileName = stripNoteExtension(_fileName);
        if (baseFileName.compare(_name, Qt::CaseInsensitive) != 0) {
            noteIdList << findNotesWithWikiLinkTo(baseFileName, connectionName);
        }
    }

    const auto noteList = Note::fetchAll(-1, connectionName);
    noteIdList.reserve(noteList.size());
    // Search for links to the relative file path in all notes
    for (const Note &note : noteList) {
        const int noteId = note.getId();

        // We also want to search in the current note, but we want to skip the
        // search if we already have found it
        if (noteIdList.contains(noteId)) {
            continue;
        }

        const QString relativePathToNote =
            note.getFilePathRelativeToNote(*this, connectionName, false);

        // We now don't escape slashes in the relative file path, but previously we did,
        // so we need to search for both
        for (bool escapeSlashes : {true, false}) {
            const QString relativeFilePath =
                Note::urlEncodeNoteUrl(relativePathToNote, escapeSlashes);
            const QString noteText = note.getNoteText();

            // Search for links to the relative file path in note
            // The "#" is for notes with a fragment (link to heading in note)
            if (noteText.contains(QStringLiteral("<") + relativeFilePath + QStringLiteral(">")) ||
                noteText.contains(QStringLiteral("](") + relativeFilePath + QStringLiteral(")")) ||
                noteText.contains(QStringLiteral("](") + relativeFilePath + QStringLiteral("#"))) {
                noteIdList.append(note.getId());
            }
        }

        // Also search for non-URL-encoded filename (for links like <My Note.md>)
        if (relativePathToNote != Note::urlEncodeNoteUrl(relativePathToNote, false)) {
            const QString noteText = note.getNoteText();
            if (noteText.contains(QStringLiteral("<") + relativePathToNote + QStringLiteral(">")) ||
                noteText.contains(QStringLiteral("](") + relativePathToNote +
                                  QStringLiteral(")")) ||
                noteText.contains(QStringLiteral("](") + relativePathToNote +
                                  QStringLiteral("#"))) {
                noteIdList.append(note.getId());
            }
        }
    }

    // remove duplicates and return list
    // return noteIdList.toSet().toList();
    // QSet<int>(noteIdList.constBegin(), noteIdList.constEnd());
    std::sort(noteIdList.begin(), noteIdList.end());
    noteIdList.erase(std::unique(noteIdList.begin(), noteIdList.end()), noteIdList.end());
    return noteIdList;
}

QVector<int> Note::findNotesWithWikiLinkTo(const QString &noteName, const QString &connectionName) {
    const QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery query(db);
    QVector<int> noteIdList;

    // Match wiki links that reference noteName in any of these forms:
    //   [[NoteName]]           - exact
    //   [[NoteName|alias]]     - alias
    //   [[NoteName#Heading]]   - heading
    //   [[NoteName#H|alias]]   - heading + alias
    //   [[.../NoteName]]       - qualified (subfolder path)
    //   [[.../NoteName|alias]] - qualified + alias
    //   [[.../NoteName#H]]     - qualified + heading
    //   [[.../NoteName#H|a]]   - qualified + heading + alias
    query.prepare(
        QStringLiteral("SELECT id, note_text FROM note WHERE note_text LIKE :exact ESCAPE '\\' "
                       "OR note_text LIKE :alias ESCAPE '\\' "
                       "OR note_text LIKE :heading ESCAPE '\\' "
                       "OR note_text LIKE :heading_alias ESCAPE '\\' "
                       "OR note_text LIKE :qualified ESCAPE '\\' "
                       "OR note_text LIKE :qualified_alias ESCAPE '\\' "
                       "OR note_text LIKE :qualified_heading ESCAPE '\\' "
                       "OR note_text LIKE :qualified_heading_alias ESCAPE '\\'"));
    const QString escaped = escapeLikePattern(noteName);
    query.bindValue(QStringLiteral(":exact"),
                    QStringLiteral("%[[") + escaped + QStringLiteral("]]%"));
    query.bindValue(QStringLiteral(":alias"),
                    QStringLiteral("%[[") + escaped + QStringLiteral("|%"));
    query.bindValue(QStringLiteral(":heading"),
                    QStringLiteral("%[[") + escaped + QStringLiteral("#%]]%"));
    query.bindValue(QStringLiteral(":heading_alias"),
                    QStringLiteral("%[[") + escaped + QStringLiteral("#%|%"));
    query.bindValue(QStringLiteral(":qualified"),
                    QStringLiteral("%[[%/") + escaped + QStringLiteral("]]%"));
    query.bindValue(QStringLiteral(":qualified_alias"),
                    QStringLiteral("%[[%/") + escaped + QStringLiteral("|%"));
    query.bindValue(QStringLiteral(":qualified_heading"),
                    QStringLiteral("%[[%/") + escaped + QStringLiteral("#%]]%"));
    query.bindValue(QStringLiteral(":qualified_heading_alias"),
                    QStringLiteral("%[[%/") + escaped + QStringLiteral("#%|%"));

    if (!query.exec()) {
        qWarning() << __func__ << ": " << query.lastError();
        return noteIdList;
    }

    while (query.next()) {
        const int noteId = query.value(QStringLiteral("id")).toInt();
        const QString noteText = query.value(QStringLiteral("note_text")).toString();
        const QVector<ParsedWikiLink> links = parseWikiLinksFromText(noteText, -1);
        for (const ParsedWikiLink &parsed : links) {
            if (parsed.parts.noteName.compare(noteName, Qt::CaseInsensitive) == 0) {
                noteIdList.append(noteId);
                break;
            }
        }
    }

    return noteIdList;
}

LinkHit Note::findAndReturnLinkHit(const QString &text, const QString &pattern) {
    if (!text.contains(pattern)) {
        return LinkHit();
    }

    // Generate a display text from the pattern for angle-bracket links
    // For patterns like "<note://Link-test2>" or "<Link test2.md>", extract the link target
    QString displayText = pattern;

    // Remove angle brackets if present
    if (displayText.startsWith(QChar('<')) && displayText.endsWith(QChar('>'))) {
        displayText = displayText.mid(1, displayText.length() - 2);
    }

    // For note:// protocol links, remove the protocol prefix
    if (displayText.startsWith(QStringLiteral("note://"))) {
        displayText = displayText.mid(7);    // Remove "note://"
        // Replace underscores and hyphens with spaces for better readability
        displayText.replace(QChar('_'), QChar(' '));
        displayText.replace(QChar('-'), QChar(' '));
    }

    // For file path links, keep the filename but make it more readable
    // No additional processing needed for now

    return LinkHit(pattern, displayText);
}

QSet<LinkHit> Note::findAndReturnLinkHits(const QString &text, const QRegularExpression &regex) {
    QSet<LinkHit> linkHits;
    QRegularExpressionMatchIterator iterator = regex.globalMatch(text);

    while (iterator.hasNext()) {
        QRegularExpressionMatch match = iterator.next();
        linkHits.insert(LinkHit(match.captured(0), match.captured(1)));
    }

    return linkHits;
}

void Note::addTextToBacklinkNoteHashIfFound(const Note &note, const QString &pattern) {
    const LinkHit linkHit = findAndReturnLinkHit(note.getNoteText(), pattern);

    if (!linkHit.isEmpty()) {
        if (!_backlinkNoteHash.contains(note)) {
            _backlinkNoteHash.insert(note, {linkHit});
        } else {
            _backlinkNoteHash[note] << linkHit;
        }
    }
}

void Note::addTextToLinkedNoteHashIfFound(const Note &note, const QString &noteText,
                                          const QString &pattern) {
    const LinkHit linkHit = findAndReturnLinkHit(noteText, pattern);

    if (!linkHit.isEmpty()) {
        if (!_linkedNoteHash.contains(note)) {
            _linkedNoteHash.insert(note, {linkHit});
        } else {
            _linkedNoteHash[note] << linkHit;
        }
    }
}

void Note::addTextToBacklinkNoteHashIfFound(const Note &note, const QRegularExpression &pattern) {
    const auto linkHits = findAndReturnLinkHits(note.getNoteText(), pattern);

    if (!linkHits.isEmpty()) {
        if (!_backlinkNoteHash.contains(note)) {
            _backlinkNoteHash.insert(note, linkHits);
        } else {
            _linkedNoteHash[note].unite(linkHits);
        }
    }
}

void Note::addTextToLinkedNoteHashIfFound(const Note &note, const QString &noteText,
                                          const QRegularExpression &pattern) {
    const auto linkHits = findAndReturnLinkHits(noteText, pattern);

    if (!linkHits.isEmpty()) {
        if (!_linkedNoteHash.contains(note)) {
            _linkedNoteHash.insert(note, linkHits);
        } else {
            _linkedNoteHash[note].unite(linkHits);
        }
    }
}

/**
 * Finds notes that the current note is linking to
 *
 * @return Hash of notes and the link hits
 */
QHash<Note, QSet<LinkHit>> Note::findLinkedNotes(QVector<Note> noteList,
                                                 const QString &connectionName) {
    const auto noteText = getNoteText();
    _linkedNoteHash.clear();

    if (noteList.isEmpty()) {
        noteList = Note::fetchAll(-1, connectionName);
    }

    QHash<int, QSet<LinkHit>> wikiLinkHitsByNoteId;
    if (noteText.contains(QStringLiteral("[[")) && isWikiLinkSupportEnabled()) {
        const QVector<ParsedWikiLink> wikiLinks =
            parseWikiLinksFromText(noteText, _noteSubFolderId, connectionName);
        for (const ParsedWikiLink &parsed : wikiLinks) {
            const Note resolvedNote =
                Note::resolveWikiLink(parsed.parts.rawTarget, _noteSubFolderId, connectionName);
            if (resolvedNote.isFetched()) {
                wikiLinkHitsByNoteId[resolvedNote.getId()].insert(
                    LinkHit(parsed.fullMatch, parsed.parts.resolvedTarget));
            }
        }
    }

    // Check all notes and look if the current note contains a link to those notes
    // We don't need to care about legacy links, because they don't know subfolders
    for (const Note &note : noteList) {
        const QString &relativePathToNote = getFilePathRelativeToNote(note, connectionName);

        // Get the legacy note URL for note:// protocol links
        const QString noteUrl = getNoteURL(note.getName());

        // We now don't escape slashes in the relative file path, but previously we did,
        // so we need to search for both
        for (bool escapeSlashes : {true, false}) {
            const QString relativeFilePath =
                Note::urlEncodeNoteUrl(relativePathToNote, escapeSlashes);

            // Search for links to the relative file path in note
            // The "#" is for notes with a fragment (link to heading in note)
            addTextToLinkedNoteHashIfFound(
                note, noteText, QStringLiteral("<") + relativeFilePath + QStringLiteral(">"));
            addTextToLinkedNoteHashIfFound(
                note, noteText,
                QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                       QRegularExpression::escape(relativeFilePath) +
                                       QStringLiteral(R"(\))"),
                                   QRegularExpression::MultilineOption));
            addTextToLinkedNoteHashIfFound(
                note, noteText,
                QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                   QRegularExpression::escape(relativeFilePath) +
                                   QStringLiteral(R"(#.+\))")));
        }

        // Also search for non-URL-encoded filename (for links like <My Note.md>)
        if (relativePathToNote != Note::urlEncodeNoteUrl(relativePathToNote, false)) {
            addTextToLinkedNoteHashIfFound(
                note, noteText, QStringLiteral("<") + relativePathToNote + QStringLiteral(">"));
            addTextToLinkedNoteHashIfFound(
                note, noteText,
                QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                   QRegularExpression::escape(relativePathToNote) +
                                   QStringLiteral(R"(\))")));
            addTextToLinkedNoteHashIfFound(
                note, noteText,
                QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                   QRegularExpression::escape(relativePathToNote) +
                                   QStringLiteral(R"(#.+\))")));
        }

        // Search for legacy note:// protocol links
        addTextToLinkedNoteHashIfFound(note, noteText,
                                       QStringLiteral("<") + noteUrl + QStringLiteral(">"));
        addTextToLinkedNoteHashIfFound(
            note, noteText,
            QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                               QRegularExpression::escape(noteUrl) + QStringLiteral(R"(\))")));
        addTextToLinkedNoteHashIfFound(
            note, noteText,
            QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                               QRegularExpression::escape(noteUrl) + QStringLiteral(R"(#.+\))")));

        // Also check if the note name with underscores replaced by hyphens matches
        // This allows links like <note://Link-test2> to match notes like "Link test2"
        QString noteUrlWithHyphens = noteUrl;
        noteUrlWithHyphens.replace(QChar('_'), QChar('-'));
        if (noteUrlWithHyphens != noteUrl) {
            addTextToLinkedNoteHashIfFound(
                note, noteText, QStringLiteral("<") + noteUrlWithHyphens + QStringLiteral(">"));
            addTextToLinkedNoteHashIfFound(
                note, noteText,
                QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                   QRegularExpression::escape(noteUrlWithHyphens) +
                                   QStringLiteral(R"(\))")));
            addTextToLinkedNoteHashIfFound(
                note, noteText,
                QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                   QRegularExpression::escape(noteUrlWithHyphens) +
                                   QStringLiteral(R"(#.+\))")));
        }
    }

    if (!wikiLinkHitsByNoteId.isEmpty()) {
        for (const Note &note : noteList) {
            const auto wikiLinkHits = wikiLinkHitsByNoteId.constFind(note.getId());
            if (wikiLinkHits != wikiLinkHitsByNoteId.constEnd()) {
                _linkedNoteHash[note].unite(wikiLinkHits.value());
            }
        }
    }

    return _linkedNoteHash;
}

QHash<Note, QSet<LinkHit>> Note::findReverseLinkNotes(const QString &connectionName) {
    const QVector<int> noteIdList = this->findBacklinkedNoteIds(connectionName);
    const int noteCount = noteIdList.count();

    if (noteCount == 0) {
        return {};
    }

    _backlinkNoteHash.clear();
    const QString noteUrl = getNoteURL(this->getName());

    for (const int noteId : noteIdList) {
        Note note = Note::fetch(noteId, connectionName);

        if (!note.isFetched()) {
            continue;
        }

        const QString relativePathToNote =
            note.getFilePathRelativeToNote(*this, connectionName, false);

        // Search legacy note:// protocol links
        addTextToBacklinkNoteHashIfFound(note, QStringLiteral("<") + noteUrl + QStringLiteral(">"));
        addTextToBacklinkNoteHashIfFound(
            note,
            QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                               QRegularExpression::escape(noteUrl) + QStringLiteral(R"(\))")));
        addTextToBacklinkNoteHashIfFound(
            note,
            QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                               QRegularExpression::escape(noteUrl) + QStringLiteral(R"(#.+\))")));

        // Also check if the note name with underscores replaced by hyphens matches
        // This allows links like <note://Link-test2> to match notes like "Link test2"
        QString noteUrlWithHyphens = noteUrl;
        noteUrlWithHyphens.replace(QChar('_'), QChar('-'));
        if (noteUrlWithHyphens != noteUrl) {
            addTextToBacklinkNoteHashIfFound(
                note, QStringLiteral("<") + noteUrlWithHyphens + QStringLiteral(">"));
            addTextToBacklinkNoteHashIfFound(
                note, QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                         QRegularExpression::escape(noteUrlWithHyphens) +
                                         QStringLiteral(R"(\))")));
            addTextToBacklinkNoteHashIfFound(
                note, QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                         QRegularExpression::escape(noteUrlWithHyphens) +
                                         QStringLiteral(R"(#.+\))")));
        }

        // Search for legacy links ending with "@"
        const QString altLinkText =
            Utils::Misc::appendIfDoesNotEndWith(noteUrl, QStringLiteral("@"));
        if (altLinkText != noteUrl) {
            addTextToBacklinkNoteHashIfFound(
                note, QStringLiteral("<") + altLinkText + QStringLiteral(">"));
            addTextToBacklinkNoteHashIfFound(
                note, QStringLiteral("](") + altLinkText + QStringLiteral(")"));
        }

        // We now don't escape slashes in the relative file path, but previously we did,
        // so we need to search for both
        for (bool escapeSlashes : {true, false}) {
            const QString relativeFilePath =
                Note::urlEncodeNoteUrl(relativePathToNote, escapeSlashes);

            // Search for links to the relative file path in note
            // The "#" is for notes with a fragment (link to heading in note)
            addTextToBacklinkNoteHashIfFound(
                note, QStringLiteral("<") + relativeFilePath + QStringLiteral(">"));
            addTextToBacklinkNoteHashIfFound(
                note, QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                             QRegularExpression::escape(relativeFilePath) +
                                             QStringLiteral(R"(\))"),
                                         QRegularExpression::MultilineOption));
            addTextToBacklinkNoteHashIfFound(
                note, QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                         QRegularExpression::escape(relativeFilePath) +
                                         QStringLiteral(R"(#.+\))")));
        }

        // Also search for non-URL-encoded filename (for links like <My Note.md>)
        if (relativePathToNote != Note::urlEncodeNoteUrl(relativePathToNote, false)) {
            addTextToBacklinkNoteHashIfFound(
                note, QStringLiteral("<") + relativePathToNote + QStringLiteral(">"));
            addTextToBacklinkNoteHashIfFound(
                note, QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                         QRegularExpression::escape(relativePathToNote) +
                                         QStringLiteral(R"(\))")));
            addTextToBacklinkNoteHashIfFound(
                note, QRegularExpression(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                         QRegularExpression::escape(relativePathToNote) +
                                         QStringLiteral(R"(#.+\))")));
        }

        if (isWikiLinkSupportEnabled()) {
            const QVector<ParsedWikiLink> wikiLinks = parseWikiLinksFromText(
                note.getNoteText(), note.getNoteSubFolderId(), connectionName);
            for (const ParsedWikiLink &parsed : wikiLinks) {
                const Note resolvedNote = Note::resolveWikiLink(
                    parsed.parts.rawTarget, note.getNoteSubFolderId(), connectionName);
                if (resolvedNote.isFetched() && resolvedNote.isSameFile(*this)) {
                    _backlinkNoteHash[note].insert(
                        LinkHit(parsed.fullMatch, parsed.parts.resolvedTarget));
                }
            }
        }
    }

    return _backlinkNoteHash;
}

/**
 * Returns a (legacy) url to a note
 *
 * @param baseName
 * @return
 */
QString Note::getNoteURL(const QString &baseName) {
    return QStringLiteral("note://") + generateTextForLink(baseName);
}

/**
 * Returns the note-id url to a note
 *
 * @return
 */
QString Note::getNoteIdURL() const {
    return QStringLiteral("noteid://note-") + QString::number(getId());
}

/**
 * Returns the url to a note from a file name
 *
 * @param fileName
 * @return
 */
const QString Note::getNoteURLFromFileName(const QString &fileName) {
    const QFileInfo info(fileName);
    // TODO: baseName() will cut names like "Note 2018-07-26T18.24.22.md" down
    // to "Note 2018-07-26T18"!
    return Note::getNoteURL(info.baseName());
}

/**
 * Returns the absolute file url from a relative file name
 *
 * @param fileName
 * @return
 */
QString Note::getFileURLFromFileName(QString fileName, bool urlDecodeFileName,
                                     bool withFragment) const {
    // Remove the url fragment from the filename
    const auto splitList = fileName.split(QChar('#'));
    fileName = splitList.at(0);
    const QString fragment = splitList.count() > 1 ? splitList.at(1) : "";

    if (urlDecodeFileName) {
        fileName = urlDecodeNoteUrl(fileName);
    }

    if (_noteSubFolderId > 0) {
        const NoteSubFolder noteSubFolder = getNoteSubFolder();
        if (noteSubFolder.isFetched()) {
            fileName.prepend(noteSubFolder.relativePath() + QStringLiteral("/"));
        }
    }

    const QString path = this->getFullFilePathForFile(fileName);
    QString url = QUrl::fromLocalFile(path).toEncoded();

    if (withFragment && !fragment.isEmpty()) {
        url += QStringLiteral("#") + fragment;
    }

    return url;
}

QString Note::getURLFragmentFromFileName(const QString &fileName) {
    const auto splitList = fileName.split(QChar('#'));
    const QString fragment = splitList.count() > 1 ? splitList.at(1) : "";

    return QUrl::fromPercentEncoding(fragment.toLocal8Bit());
}

/**
 * @brief Note::fetchByRelativeFileName fetches a note by a relative filename by
 * current note
 * @param fileName
 * @return
 */
Note Note::fetchByRelativeFileName(const QString &fileName) const {
    const QString url = getFileURLFromFileName(fileName);
    return fetchByFileUrl(QUrl(url));
}

bool Note::fileUrlIsNoteInCurrentNoteFolder(const QUrl &url) {
    if (url.scheme() != QStringLiteral("file")) {
        return false;
    }

    const QString path = url.toLocalFile();

    if (!path.startsWith(NoteFolder::currentLocalPath())) {
        return false;
    }

    QListIterator<QString> itr(noteFileExtensionList(QStringLiteral(".")));

    while (itr.hasNext()) {
        const auto fileExtension = itr.next();

        if (path.endsWith(fileExtension, Qt::CaseInsensitive)) {
            return true;
        }
    }

    return false;
}

bool Note::fileUrlIsExistingNoteInCurrentNoteFolder(const QUrl &url) {
    if (url.scheme() != QStringLiteral("file")) {
        return false;
    }

    const QString path = url.toLocalFile();
    if (!QFile(path).exists()) {
        return false;
    }

    return path.startsWith(NoteFolder::currentLocalPath()) &&
           path.endsWith(QLatin1String(".md"), Qt::CaseInsensitive);
}

QString Note::fileUrlInCurrentNoteFolderToRelativePath(const QUrl &url) {
    QString path = url.toLocalFile();
    qDebug() << __func__ << " - 'path': " << path;

    // translates the "a path/../another path" to "another path"
    // needed for Note::fetchByRelativeFilePath!
    const QFileInfo fileInfo(path);
#ifdef Q_OS_WIN32
    // Let's stay with "canonicalFilePath" on Windows in case there is any issue
    // in portable mode
    // path = fileInfo.canonicalFilePath();

    // fileInfo.canonicalFilePath() didn't work when creating new notes when clicking
    // on links to note that were not found (at least in non-portable mode)
    // See: https://github.com/pbek/QOwnNotes/issues/2899
    path = fileInfo.absoluteFilePath();
#else
    // Don't resolve symbolic links
    path = fileInfo.absoluteFilePath();
#endif

    qDebug() << __func__ << " - 'canonicalFilePath': " << path;

    return path.remove(
        Utils::Misc::appendIfDoesNotEndWith(NoteFolder::currentLocalPath(), QStringLiteral("/")));
}

/**
 * @brief Note::relativeFilePath returns the relative path of "path" in regard
 * to the path of the note
 * @param path
 * @return
 */
QString Note::relativeFilePath(const QString &path) const {
    const QDir dir(fullNoteFilePath());
    // for some reason there is a leading "../" too much
    static const QRegularExpression re(QStringLiteral(R"(^\.\.\/)"));
    return dir.relativeFilePath(path).remove(re);
}

/**
 * Handles the replacing of all note urls if the note was renamed or moved
 * (subfolder)
 *
 * @param oldNote
 * @return true if we had to change the current note
 */
bool Note::handleNoteMoving(Note oldNote) {
    const QVector<int> noteIdList = oldNote.findBacklinkedNoteIds();
    const int noteCount = noteIdList.count();
    bool result = false;

    // Migrate favorite status if the note was moved to a different subfolder or renamed
    QString oldIdentifier = oldNote.getFavoriteIdentifier();
    QString newIdentifier = getFavoriteIdentifier();
    if (oldIdentifier != newIdentifier) {
        migrateFavoriteIdentifier(oldIdentifier);
    }

    // Handle incoming note links
    if (noteCount > 0) {
        result = handleBacklinkedNotesAfterMoving(oldNote, noteIdList);
    }

    // Handle outgoing note links (only needed if subfolder was changed)
    if (oldNote.getNoteSubFolderId() != getNoteSubFolderId()) {
        const auto linkedNoteHits = oldNote.findLinkedNotes();
        const int linkedNotesCount = linkedNoteHits.count();
        qDebug() << __func__ << " - 'linkedNoteHits': " << linkedNoteHits;

        if (linkedNotesCount > 0) {
            result |= handleLinkedNotesAfterMoving(linkedNoteHits);
        }
    }

    return result;
}

bool Note::handleBacklinkedNotesAfterMoving(const Note &oldNote, const QVector<int> &noteIdList) {
    const int noteCount = noteIdList.count();
    const QString oldUrl = getNoteURL(oldNote.getName());
    const QString newUrl = getNoteURL(_name);
    QString oldLinkTitle = oldNote.getName();
    QString newLinkTitle = _name;
    oldLinkTitle.remove(QStringLiteral("]"));
    newLinkTitle.remove(QStringLiteral("]"));

    const auto replaceMarkdownLinksToTarget = [&oldLinkTitle, &newLinkTitle](
                                                  QString &text, const QString &oldTarget,
                                                  const QString &newTarget) {
        const QRegularExpression markdownLinkRegex(QStringLiteral(R"(\[([^\[\]]+?)\]\()") +
                                                   QRegularExpression::escape(oldTarget) +
                                                   QStringLiteral(R"((#[^\)]*)?\))"));
        QRegularExpressionMatchIterator iterator = markdownLinkRegex.globalMatch(text);
        QVector<QPair<int, QString>> replacements;

        while (iterator.hasNext()) {
            const QRegularExpressionMatch match = iterator.next();
            QString linkTitle = match.captured(1);

            if (linkTitle == oldLinkTitle) {
                linkTitle = newLinkTitle;
            }

            replacements.append(
                {match.capturedStart(0), QStringLiteral("[") + linkTitle + QStringLiteral("](") +
                                             newTarget + match.captured(2) + QStringLiteral(")")});
        }

        for (int i = replacements.count() - 1; i >= 0; --i) {
            const int start = replacements.at(i).first;
            const int length = markdownLinkRegex.match(text, start).capturedLength(0);
            text.replace(start, length, replacements.at(i).second);
        }
    };

    if (Utils::Gui::questionNoSkipOverride(
            nullptr, QObject::tr("Note file path changed"),
            QObject::tr("A change of the note path was detected. Would you "
                        "like to replace all occurrences of "
                        "<strong>%1</strong> links with "
                        "<strong>%2</strong> and links with filename "
                        "<strong>%3</strong> with <strong>%4</strong>"
                        " in <strong>%n</strong> note file(s)?",
                        "", noteCount)
                .arg(oldUrl, newUrl, oldNote.getFileName(), _fileName),
            QStringLiteral("note-replace-links")) == QMessageBox::Yes) {
        // replace the urls in all found notes
        for (const int noteId : noteIdList) {
            Note note = fetch(noteId);

            if (!note.isFetched()) {
                continue;
            }

            QString text = note.getNoteText();

            // replace legacy links with note://
            text.replace(QStringLiteral("<") + oldUrl + QStringLiteral(">"),
                         QStringLiteral("<") + newUrl + QStringLiteral(">"));
            replaceMarkdownLinksToTarget(text, oldUrl, newUrl);
            text.replace(QStringLiteral("](") + oldUrl + QStringLiteral(")"),
                         QStringLiteral("](") + newUrl + QStringLiteral(")"));

            //
            // replace legacy links with note:// and ending @
            //
            if (!oldUrl.contains(QLatin1String("@"))) {
                text.replace(QStringLiteral("<") + oldUrl + QStringLiteral("@>"),
                             QStringLiteral("<") + newUrl + QStringLiteral(">"));
                replaceMarkdownLinksToTarget(text, oldUrl + QStringLiteral("@"), newUrl);
                text.replace(QStringLiteral("](") + oldUrl + QStringLiteral("@)"),
                             QStringLiteral("](") + newUrl + QStringLiteral(")"));
            }

            QString oldNoteRelativeFilePath = note.getFilePathRelativeToNote(oldNote);
            const QString relativeFilePath =
                urlEncodeNoteUrl(note.getFilePathRelativeToNote(*this));

            //
            // replace non-urlencoded relative file links to the note
            //
            text.replace(QStringLiteral("<") + oldNoteRelativeFilePath + QStringLiteral(">"),
                         QStringLiteral("<") + relativeFilePath + QStringLiteral(">"));
            replaceMarkdownLinksToTarget(text, oldNoteRelativeFilePath, relativeFilePath);
            text.replace(QStringLiteral("](") + oldNoteRelativeFilePath + QStringLiteral(")"),
                         QStringLiteral("](") + relativeFilePath + QStringLiteral(")"));
            text.replace(QStringLiteral("](") + oldNoteRelativeFilePath + QStringLiteral("#"),
                         QStringLiteral("](") + relativeFilePath + QStringLiteral("#"));

            //
            // replace url encoded relative file links to the note
            //
            oldNoteRelativeFilePath = urlEncodeNoteUrl(oldNoteRelativeFilePath);
            text.replace(QStringLiteral("<") + oldNoteRelativeFilePath + QStringLiteral(">"),
                         QStringLiteral("<") + relativeFilePath + QStringLiteral(">"));
            replaceMarkdownLinksToTarget(text, oldNoteRelativeFilePath, relativeFilePath);
            text.replace(QStringLiteral("](") + oldNoteRelativeFilePath + QStringLiteral(")"),
                         QStringLiteral("](") + relativeFilePath + QStringLiteral(")"));
            text.replace(QStringLiteral("](") + oldNoteRelativeFilePath + QStringLiteral("#"),
                         QStringLiteral("](") + relativeFilePath + QStringLiteral("#"));

            if (isWikiLinkSupportEnabled()) {
                text = replaceWikiLinksForTarget(text, oldNote, *this, note.getNoteSubFolderId());
            }

            // if the current note was changed we need to make sure the
            // _noteText is updated
            if (note.getId() == _id) {
                _noteText = text;
            }

            note.storeNewText(std::move(text));
        }
    }

    // return true if we had to change the current note
    return noteIdList.contains(_id);
}

bool Note::handleLinkedNotesAfterMoving(const QHash<Note, QSet<LinkHit>> &linkedNoteHits) {
    const int noteCount = linkedNoteHits.count();
    if (Utils::Gui::questionNoSkipOverride(
            nullptr, QObject::tr("Note file path changed"),
            QObject::tr("A change of the note path was detected. Would you "
                        "like to replace all outgoing links to <strong>%n</strong> note file(s)?",
                        "", noteCount),
            QStringLiteral("note-replace-outgoing-links")) != QMessageBox::Yes) {
        return false;
    }

    QString noteText = getNoteText();
    bool changed = false;

    // Iterate over linkedNoteHits and update the links to the containing notes
    for (auto it = linkedNoteHits.begin(); it != linkedNoteHits.end(); ++it) {
        const Note &linkedNote = it.key();
        const QSet<LinkHit> &linkHits = it.value();

        for (const LinkHit &linkHit : linkHits) {
            const QString oldMarkdown = linkHit.markdown;
            const QString linkText = linkHit.text;

            if (oldMarkdown.startsWith(QStringLiteral("[["))) {
                continue;
            }

            const QString relativeFilePath =
                urlEncodeNoteUrl(getFilePathRelativeToNote(linkedNote));
            const QString newMarkdown = linkText.isEmpty()
                                            ? "<" + relativeFilePath + ">"
                                            : "[" + linkText + "](" + relativeFilePath + ")";

            if (noteText.contains(oldMarkdown)) {
                noteText.replace(oldMarkdown, newMarkdown);
                changed = true;
            }
        }
    }

    if (changed) {
        // At this time the note is not existing anymore in the database, so we need to store a new
        // note
        _id = 0;
        this->_noteText = std::move(noteText);
        this->_hasDirtyData = true;
        store();
        storeNoteTextFileToDisk();
    }

    return changed;
}

bool Note::updateQualifiedWikiLinksForSubfolderRename(const QString &oldRelativePath,
                                                      const QString &newRelativePath) {
    if (!isWikiLinkSupportEnabled()) {
        return false;
    }

    bool changedAny = false;
    const QVector<Note> notes = fetchAll();
    const QString oldPrefix = Utils::Misc::removeIfEndsWith(oldRelativePath, QStringLiteral("/"));
    const QString newPrefix = Utils::Misc::removeIfEndsWith(newRelativePath, QStringLiteral("/"));

    for (const Note &fetchedNote : notes) {
        QString text = fetchedNote.getNoteText();
        const QVector<ParsedWikiLink> wikiLinks =
            parseWikiLinksFromText(text, fetchedNote.getNoteSubFolderId());

        for (int i = wikiLinks.count() - 1; i >= 0; --i) {
            const ParsedWikiLink &parsed = wikiLinks.at(i);
            if (parsed.parts.subfolderPath.isEmpty()) {
                continue;
            }

            if (parsed.parts.subfolderPath == oldPrefix ||
                parsed.parts.subfolderPath.startsWith(oldPrefix + QChar('/'))) {
                QString updatedPath = parsed.parts.subfolderPath;
                updatedPath.replace(0, oldPrefix.length(), newPrefix);
                QString replacementTarget =
                    updatedPath + QStringLiteral("/") + parsed.parts.noteName;
                if (!parsed.parts.heading.isEmpty()) {
                    replacementTarget += QStringLiteral("#") + parsed.parts.heading;
                }
                if (!parsed.parts.displayText.isEmpty()) {
                    replacementTarget += QStringLiteral("|") + parsed.parts.displayText;
                }
                const QString replacement =
                    QStringLiteral("[[") + replacementTarget + QStringLiteral("]]");
                text.replace(parsed.start, parsed.length, replacement);
            }
        }

        if (text != fetchedNote.getNoteText()) {
            Note note = fetchedNote;
            note.storeNewText(std::move(text));
            changedAny = true;
        }
    }

    return changedAny;
}

/**
 * Updates relative Markdown links (both `](path)` and `<path>` forms) across
 * all notes when a subfolder is renamed.  For every note we look for link
 * targets that begin with the old subfolder path (possibly preceded by one or
 * more `../` segments) and rewrite them to use the new path.  Both plain and
 * URL-encoded variants of the path are handled.
 *
 * A confirmation dialog is shown when affected notes are found, giving the
 * user the option to skip the update.
 *
 * @param oldRelativePath  Relative path of the subfolder before renaming
 *                         (e.g. "parent/old_name")
 * @param newRelativePath  Relative path of the subfolder after renaming
 *                         (e.g. "parent/new_name")
 * @return true if at least one note was changed
 */
bool Note::updateRelativeMarkdownLinksForSubfolderRename(const QString &oldRelativePath,
                                                         const QString &newRelativePath) {
    const QString oldPrefix = Utils::Misc::removeIfEndsWith(oldRelativePath, QStringLiteral("/"));
    const QString newPrefix = Utils::Misc::removeIfEndsWith(newRelativePath, QStringLiteral("/"));

    if (oldPrefix.isEmpty() || oldPrefix == newPrefix) {
        return false;
    }

    // The old and new subfolder name as a path segment with trailing slash,
    // in both plain and URL-encoded forms.
    const QString oldSegment = oldPrefix + QChar('/');
    const QString newSegment = newPrefix + QChar('/');
    const QString oldSegmentEncoded = urlEncodeNoteUrl(oldSegment);
    const QString newSegmentEncoded = urlEncodeNoteUrl(newSegment);

    // URL-encoded forms of the bare prefix (for exact-target edge cases)
    const QString oldPrefixEncoded = urlEncodeNoteUrl(oldPrefix);
    const QString newPrefixEncoded = urlEncodeNoteUrl(newPrefix);

    // Helper lambda: apply all substitutions inside Markdown link targets of
    // a single note text.  Returns the modified text (unchanged if no match).
    //
    // Relative links from notes in sub-folders contain "../" traversal
    // segments before the folder name, e.g. "../../Demo/note.md", so we must
    // replace the segment wherever it appears after a "/" inside a link — not
    // only when it appears right after "](":
    //
    //   ](Demo/note.md)         – link from root-level note
    //   ](../Demo/note.md)      – link from one level deep
    //   ](../../Demo/note.md)   – link from two levels deep
    //
    // We therefore replace both "](oldSegment" and "/oldSegment" inside link
    // URLs.  The "/" replacement is safe because it is anchored to a path
    // separator: a folder called "Demo" cannot be confused with one called
    // "DemoExtra" because the match requires the trailing "/".
    const auto rewriteText = [&](const QString &in) -> QString {
        QString text = in;

        // Replace oldSeg with newSeg both at the start of a link target
        // ("](oldSeg") and as an interior path segment ("/oldSeg").
        const auto replaceInLinks = [&](const QString &oldSeg, const QString &newSeg) {
            // At the very start of an inline link target or autolink
            text.replace(QStringLiteral("](") + oldSeg, QStringLiteral("](") + newSeg);
            text.replace(QStringLiteral("<") + oldSeg, QStringLiteral("<") + newSeg);
            // Anywhere as an interior path segment (handles ../../Demo/ etc.)
            text.replace(QStringLiteral("/") + oldSeg, QStringLiteral("/") + newSeg);
        };

        replaceInLinks(oldSegment, newSegment);
        replaceInLinks(oldSegmentEncoded, newSegmentEncoded);

        // Edge-case: link target ends at the folder path itself (no filename)
        const auto replaceExact = [&](const QString &oldSeg, const QString &newSeg) {
            text.replace(QStringLiteral("](") + oldSeg, QStringLiteral("](") + newSeg);
            text.replace(QStringLiteral("<") + oldSeg, QStringLiteral("<") + newSeg);
            text.replace(QStringLiteral("/") + oldSeg, QStringLiteral("/") + newSeg);
        };

        replaceExact(oldPrefix + QStringLiteral(")"), newPrefix + QStringLiteral(")"));
        replaceExact(oldPrefix + QStringLiteral(">"), newPrefix + QStringLiteral(">"));
        replaceExact(oldPrefix + QStringLiteral("#"), newPrefix + QStringLiteral("#"));
        replaceExact(oldPrefixEncoded + QStringLiteral(")"),
                     newPrefixEncoded + QStringLiteral(")"));
        replaceExact(oldPrefixEncoded + QStringLiteral(">"),
                     newPrefixEncoded + QStringLiteral(">"));
        replaceExact(oldPrefixEncoded + QStringLiteral("#"),
                     newPrefixEncoded + QStringLiteral("#"));

        return text;
    };

    // First pass: collect all notes that would be changed so we can inform
    // the user before touching anything.
    const QVector<Note> notes = fetchAll();
    QVector<QPair<Note, QString>> pendingUpdates;
    pendingUpdates.reserve(notes.size());

    for (const Note &fetchedNote : notes) {
        const QString original = fetchedNote.getNoteText();
        const QString updated = rewriteText(original);
        if (updated != original) {
            pendingUpdates.append(qMakePair(fetchedNote, updated));
        }
    }

    if (pendingUpdates.isEmpty()) {
        return false;
    }

    // Ask the user before modifying note files
    if (Utils::Gui::questionNoSkipOverride(
            nullptr, QObject::tr("Subfolder path changed"),
            QObject::tr("The subfolder was renamed from <strong>%1</strong> to "
                        "<strong>%2</strong>. Would you like to update all relative "
                        "Markdown links that point into this subfolder in "
                        "<strong>%n</strong> note file(s)?",
                        "", static_cast<int>(pendingUpdates.size()))
                .arg(oldPrefix, newPrefix),
            QStringLiteral("subfolder-rename-replace-links")) != QMessageBox::Yes) {
        return false;
    }

    // Second pass: apply the pre-computed updates
    for (auto &pair : pendingUpdates) {
        Note note = pair.first;
        note.storeNewText(std::move(pair.second));
    }

    return true;
}

QSet<Note> Note::findBacklinks() const {
    const QVector<int> noteIdList = this->findBacklinkedNoteIds();
    const int noteCount = noteIdList.count();

    if (noteCount == 0) {
        return {};
    }

    QSet<Note> notes;

    for (const int noteId : noteIdList) {
        const Note linkedNote = Note::fetch(noteId);

        if (!linkedNote.isFetched()) {
            continue;
        }

        notes << linkedNote;
    }

    return notes;
}

/**
 * Creates a note headline from a name
 *
 * @param name
 * @return
 */
QString Note::createNoteHeader(const QString &name) {
    SettingsService settings;
    const QString trimmedName = name.trimmed();

    if (!settings.value(QStringLiteral("newNoteUseSetextHeadings")).toBool()) {
        return QStringLiteral("# ") + trimmedName + QStringLiteral("\n\n");
    }

    QString header = trimmedName + QStringLiteral("\n");
    const auto len = std::min<int>(trimmedName.length(), 40);
    header.reserve(header.length() + len + 2);
    header.append(QString(QChar('=')).repeated(len));
    header.append(QStringLiteral("\n\n"));
    return header;
}

namespace {

bool isAnimatedPng(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || !file.seek(8)) {
        return false;
    }

    // Qt reads only the first frame of APNG. Its animation control chunk precedes IDAT.
    QByteArray header;
    while ((header = file.read(8)).size() == 8) {
        const QByteArray type = header.mid(4);
        if (type == "acTL") {
            return true;
        }
        if (type == "IDAT" || type == "IEND") {
            break;
        }
        const quint32 length = qFromBigEndian<quint32>(header.constData());
        if (!file.seek(file.pos() + length + 4)) {
            break;
        }
    }
    return false;
}

bool canReencodeImage(QImageReader &reader) {
    const QByteArray format = reader.format();
    if (format.isEmpty() || format == "svg" || format == "svgz" ||
        (format == "png" && isAnimatedPng(reader.fileName()))) {
        return false;
    }

    const int imageCount = reader.imageCount();
    return imageCount <= 1 && (!reader.supportsAnimation() || imageCount == 1);
}

bool scaleDownImageIfNeeded(QImage &image, const SettingsService &settings) {
    const QSize maximum(
        settings.value(QStringLiteral("imageScaleDownMaximumWidth"), 1024).toInt(),
        settings.value(QStringLiteral("imageScaleDownMaximumHeight"), 1024).toInt());
    if (maximum.isEmpty() ||
        (image.width() <= maximum.width() && image.height() <= maximum.height())) {
        return false;
    }

    image = image.scaled(maximum, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return true;
}

bool convertMediaToWebP(const QString &path, QTemporaryFile &converted,
                        const SettingsService &settings) {
    if (!QImageWriter::supportedImageFormats().contains("webp")) {
        return false;
    }

    QImageReader reader(path);
    reader.setDecideFormatFromContent(true);
    if (reader.format() == "webp" || !canReencodeImage(reader)) {
        return false;
    }

    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull()) {
        return false;
    }
    if (settings.value(QStringLiteral("imageScaleDown"), false).toBool()) {
        scaleDownImageIfNeeded(image, settings);
    }

    // Keep screenshots and other lossless inputs sharp. Qt uses lossless WebP at quality 100.
    const int quality = reader.format() == "jpeg" ? 85 : 100;
    if (!converted.open() || !image.save(&converted, "WEBP", quality) || !converted.flush() ||
        !converted.seek(0)) {
        return false;
    }
    // Some Qt WebP decoders reject very short files, even those written by Qt itself.
    QImageReader previewReader(&converted, "webp");
    if (!previewReader.size().isValid()) {
        return false;
    }
    converted.close();
    return true;
}

}    // namespace

/**
 * Returns the Markdown of the inserted media file into a note
 */
QString Note::getInsertMediaMarkdown(QFile *file, bool addNewLine, bool returnUrlOnly,
                                     QString title) const {
    // The source can be a temporary file just written by the clipboard or download path.
    if (file->isWritable() && !file->flush()) {
        return {};
    }
    // file->exists() is false on Arch Linux for QTemporaryFile!
    if (file->size() == 0) {
        return QLatin1String("");
    }

    QDir mediaDir(NoteFolder::currentMediaPath());

    // create the media folder if it doesn't exist
    if (!mediaDir.exists()) {
        mediaDir.mkpath(mediaDir.path());
    }

    const QFileInfo fileInfo(file->fileName());
    QString suffix = fileInfo.suffix();
    QMimeDatabase db;
    const QMimeType type = db.mimeTypeForFile(file->fileName());

    // try to detect the mime type of the file and use a proper file suffix
    if (type.isValid()) {
        const QStringList suffixes = type.suffixes();
        if (suffixes.count() > 0) {
            suffix = suffixes.at(0);
        }
    }

    const SettingsService settings;
    QTemporaryFile convertedFile;
    const bool converted = settings.value(QStringLiteral("imageConvertToWebP"), false).toBool() &&
                           convertMediaToWebP(file->fileName(), convertedFile, settings);
    QFile *fileToCopy = file;
    if (converted) {
        suffix = QStringLiteral("webp");
        fileToCopy = &convertedFile;
    }

    // The name findAvailableFileName() would give this file on a first (no
    // collision) pass -- base name plus the output suffix, not
    // necessarily the source file's own suffix. The existence check below
    // must test for *this* name: the file actually gets written with
    // `suffix`, so probing for file->fileName()'s original extension instead
    // (e.g. ".jpeg" when the MIME type normalizes to ".jpg") would never
    // find a match and duplicate-import every repeat reference to the same
    // resource.
    QString candidateBaseName = fileInfo.baseName();
    candidateBaseName.truncate(200);
    const QString candidateFileName =
        suffix.isEmpty() ? candidateBaseName : candidateBaseName + QLatin1Char('.') + suffix;

    bool useExistingFile = false;
    // check if image with the same name already exists in media folder
    if (Utils::Misc::fileNameExists(candidateFileName, mediaDir.path())) {
        auto fileHash = Utils::Misc::generateFileSha1Signature(fileToCopy->fileName());
        auto newFileHash = Utils::Misc::generateFileSha1Signature(
            mediaDir.path() + QDir::separator() + candidateFileName);

        // check if files are binary identical and ask if we want to use the existing file
        if (fileHash == newFileHash &&
            Utils::Gui::question(
                nullptr, QObject::tr("Image file exists"),
                QObject::tr("Image file already exists in the media folder, "
                            "do you want to use the existing one instead of creating a new file?"),
                QStringLiteral("insert-media-use-existing-image"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No,
                QMessageBox::StandardButtons()) == QMessageBox::Yes) {
            useExistingFile = true;
        }
    }

    // find a name for the new file
    const QString newFileName = useExistingFile ? candidateFileName
                                                : Utils::Misc::findAvailableFileName(
                                                      file->fileName(), mediaDir.path(), suffix);

    const QString newFilePath = mediaDir.path() + QDir::separator() + newFileName;

    if (!useExistingFile) {
        if (!fileToCopy->copy(newFilePath)) {
            return {};
        }
        if (!converted) {
            QFile newFile(newFilePath);
            scaleDownImageFileIfNeeded(newFile);
        }
    }

    auto mediaUrlString = mediaUrlStringForFileName(newFileName);

    // check if we only want to return the media url string
    if (returnUrlOnly) {
        return mediaUrlString;
    }

    if (title.isEmpty()) {
        title = fileInfo.baseName();
    }

    // return the image link
    // we add a "\n" in the end so that hoedown recognizes multiple images
    return QStringLiteral("![") + title + QStringLiteral("](") + mediaUrlString +
           QStringLiteral(")") + (addNewLine ? QStringLiteral("\n") : QLatin1String(""));
}

QString Note::mediaUrlStringForFileName(const QString &fileName) const {
    QString urlString = QLatin1String("");
    const SettingsService settings;

    if (settings.value(QStringLiteral("legacyLinking")).toBool()) {
        urlString = QStringLiteral("file://media/") + fileName;
    } else {
        const int depth = getNoteSubFolder().depth();

        for (int i = 0; i < depth; ++i) {
            urlString += QStringLiteral("../");
        }

        urlString += QStringLiteral("media/") + fileName;
    }

    // Make sure all spaces and brackets are escaped
    // For example this is important in file names like "image (1).png"
    urlString = Utils::Misc::encodeFilePath(urlString);

    return urlString;
}

QString Note::attachmentUrlStringForFileName(const QString &fileName) const {
    QString urlString = QLatin1String("");
    const SettingsService settings;

    if (settings.value(QStringLiteral("legacyLinking")).toBool()) {
        urlString = QStringLiteral("file://attachments/") + fileName;
    } else {
        const int depth = getNoteSubFolder().depth();

        for (int i = 0; i < depth; ++i) {
            urlString += QStringLiteral("../");
        }

        urlString += QStringLiteral("attachments/") + fileName;
    }

    // Make sure all spaces and brackets are escaped
    // For example this is important in file names like "text (1).txt"
    urlString = Utils::Misc::encodeFilePath(urlString);

    return urlString;
}

/**
 * Returns the Markdown of the inserted attachment file into a note
 */
QString Note::getInsertAttachmentMarkdown(QFile *file, QString title, bool returnUrlOnly,
                                          QString fileName) const {
    // file->exists() was false for QTemporaryFile, so we are using file->size() only
    if (file->size() > 0) {
        const QDir dir(NoteFolder::currentAttachmentsPath());

        // created the attachments folder if it doesn't exist
        if (!dir.exists()) {
            dir.mkpath(dir.path());
        }

        const QFileInfo fileInfo(file->fileName());
        const QString suffix = fileInfo.suffix();

        if (fileName.isEmpty()) {
            fileName = file->fileName();
        }

        // find an available filename for the new file
        const QString newFileName =
            Utils::Misc::findAvailableFileName(fileName, dir.path(), suffix);

        const QString newFilePath = dir.path() + QDir::separator() + newFileName;

        // copy the file to the attachments folder
        file->copy(newFilePath);

        QString attachmentUrlString = attachmentUrlStringForFileName(newFileName);

        // check if we only want to return the attachment url string
        if (returnUrlOnly) {
            return attachmentUrlString;
        }

        if (title.isEmpty()) {
            title = fileInfo.fileName();
        }

        // return the attachment link
        return QStringLiteral("[") + title + QStringLiteral("](") + attachmentUrlString +
               QStringLiteral(")");
    }

    return QLatin1String("");
}

/**
 * Downloads an url to the media folder and returns the Markdown code or the
 * url for it relative to the note
 *
 * @param url
 * @param returnUrlOnly
 * @return
 */
QString Note::downloadUrlToMedia(const QUrl &url, bool returnUrlOnly) {
    // try to get the suffix from the url
    QString suffix = url.toString()
#if (QT_VERSION < QT_VERSION_CHECK(5, 15, 0))
                         .split(QStringLiteral("."), QString::SkipEmptyParts)
#else
                         .split(QStringLiteral("."), Qt::SkipEmptyParts)
#endif
                         .last();

    if (suffix.isEmpty()) {
        suffix = QStringLiteral("image");
    }

    // remove strings like "?b=16068071000" and non-characters from the suffix
    static const QRegularExpression re(QStringLiteral("\\?.+$"));
    static const QRegularExpression re1(QStringLiteral("[^a-zA-Z0-9]"));
    suffix.remove(re).remove(re1);

    QString text;
    QTemporaryFile *tempFile = new QTemporaryFile(QDir::tempPath() + QDir::separator() +
                                                  QStringLiteral("media-XXXXXX.") + suffix);

    if (tempFile->open()) {
        // download the image to the temporary file
        if (Utils::Misc::downloadUrlToFile(url, tempFile)) {
            // copy image to media folder and generate Markdown code for
            // the image
            text = getInsertMediaMarkdown(tempFile, true, returnUrlOnly);
        }
    }

    delete tempFile;

    return text;
}

/**
 * Imports an image from a base64 string and returns the Markdown code
 *
 * @param data
 * @param imageSuffix
 * @return
 */
QString Note::importMediaFromBase64(QString &data, QString imageSuffix, bool returnUrlOnly) const {
    // if data still starts with base64 prefix remove it
    if (data.startsWith(QLatin1String("base64,"), Qt::CaseInsensitive)) {
        data = data.mid(6);
    }

    if (imageSuffix.isEmpty()) {
        imageSuffix = QLatin1String("dat");
    }

    // create a temporary file for the image
    auto *tempFile = new QTemporaryFile(QDir::tempPath() + QDir::separator() +
                                        QStringLiteral("media-XXXXXX.") + imageSuffix);

    if (!tempFile->open()) {
        delete tempFile;
        return QLatin1String("");
    }

    // write image to the temporary file
    tempFile->write(QByteArray::fromBase64(data.toLatin1()));

    // store the temporary image in the media folder and return the Markdown
    // code
    QString markdownCode = getInsertMediaMarkdown(tempFile, true, returnUrlOnly);

    delete tempFile;

    return markdownCode;
}

/**
 * Tries to import a media file into the note and returns the code for the
 * Markdown image tag
 */
QString Note::importMediaFromDataUrl(const QString &dataUrl, bool returnUrlOnly) {
    if (dataUrl.contains(QLatin1String("data:image/"), Qt::CaseInsensitive)) {
        QStringList parts = dataUrl.split(QLatin1String("data:image/"));

        if (parts.count() != 2) {
            return {};
        }

        parts = parts[1].split(QStringLiteral(";base64,"));
        if (parts.count() == 2) {
            auto mimeType = QLatin1String("image/") + parts[0];
            QString fileExtension = Utils::Misc::fileExtensionForMimeType(mimeType);

            return importMediaFromBase64(parts[1], fileExtension, returnUrlOnly);
        }
    }

    return "";
}

/**
 * Downloads or imports all remote (http/https) and inline (data:image/) images
 * of the Markdown text into the media folder and returns the Markdown text
 * with the images pointing to the local media files.
 * Images that couldn't be downloaded keep their original url.
 *
 * @param markdown
 * @param downloadStartedCallback called before an image url is downloaded
 * @return
 */
QString Note::importRemoteImagesInMarkdown(
    const QString &markdown,
    const std::function<void(const QString &url)> &downloadStartedCallback) {
    // Cache already imported images, so the same image isn't stored twice
    QHash<QString, QString> mediaUrlCache;

    return Utils::Misc::replaceRemoteMarkdownImages(
        markdown, [&](const QString &altText, const QString &url) -> QString {
            QString mediaUrl = mediaUrlCache.value(url);

            if (mediaUrl.isEmpty()) {
                if (url.startsWith(QLatin1String("data:"), Qt::CaseInsensitive)) {
                    mediaUrl = importMediaFromDataUrl(url, true);
                } else {
                    const QUrl imageUrl(url);

                    if (!imageUrl.isValid()) {
                        return {};
                    }

                    if (downloadStartedCallback) {
                        downloadStartedCallback(url);
                    }

                    mediaUrl = downloadUrlToMedia(imageUrl, true);
                }

                if (mediaUrl.isEmpty()) {
                    return {};
                }

                mediaUrlCache.insert(url, mediaUrl);
            }

            // Use the media file name as title if there was no alt text
            QString title = altText;
            if (title.isEmpty()) {
                title = QFileInfo(QUrl::fromPercentEncoding(mediaUrl.toUtf8())).completeBaseName();
            }

            return QStringLiteral("![") + title + QStringLiteral("](") + mediaUrl +
                   QStringLiteral(")");
        });
}

/**
 * Scales down an image file if needed
 * The image file will be overwritten in the process
 *
 * @param file
 * @return
 */
bool Note::scaleDownImageFileIfNeeded(QFile &file) {
    const SettingsService settings;

    // load image scaling settings
    const bool scaleImageDown = settings.value(QStringLiteral("imageScaleDown"), false).toBool();

    if (!scaleImageDown) {
        return true;
    }

    QImage image;
    {
        QImageReader reader(file.fileName());
        reader.setDecideFormatFromContent(true);
        if (!canReencodeImage(reader)) {
            return true;
        }
        reader.setAutoTransform(true);
        image = reader.read();
    }
    if (image.isNull()) {
        return false;
    }
    if (!scaleDownImageIfNeeded(image, settings)) {
        return true;
    }

    QSaveFile output(file.fileName());
    return output.open(QIODevice::WriteOnly) &&
           image.save(&output, QFileInfo(file).suffix().toLatin1().constData()) && output.commit();
}

/**
 * Tries to fetch a note from an url string
 *
 * @param urlString
 * @return
 */
Note Note::fetchByUrlString(const QString &urlString) {
    const QUrl url{urlString};

    // if the name of the linked note only consists of numbers we cannot use
    // host() to get the filename, it would get converted to an ip-address
    const QRegularExpressionMatch match =
        QRegularExpression(QStringLiteral(R"(^\w+:\/\/(\d+)$)")).match(urlString);
    QString fileName = match.hasMatch() ? match.captured(1) : url.host();

    // we are using the user name as fallback if the hostname was too long
    if (!url.userName().isEmpty()) {
        fileName = url.userName();
    } else {
        if (fileName.isEmpty()) {
            return Note();
        }

        // add a ".com" to the filename to simulate a valid domain
        fileName += QStringLiteral(".com");

        // convert the ACE to IDN (internationalized domain names) to support
        // links to notes with unicode characters in their names
        // then remove the ".com" again
        fileName = Utils::Misc::removeIfEndsWith(QUrl::fromAce(fileName.toLatin1()),
                                                 QStringLiteral(".com"));

        // if it seem we have unicode characters in our filename let us use
        // wildcards for each number, because full width numbers get somehow
        // translated to normal numbers by the QTextEdit
        if (fileName != url.host()) {
            fileName.replace(QLatin1Char('1'), QStringLiteral("[1１]"))
                .replace(QLatin1Char('2'), QStringLiteral("[2２]"))
                .replace(QLatin1Char('3'), QStringLiteral("[3３]"))
                .replace(QLatin1Char('4'), QStringLiteral("[4４]"))
                .replace(QLatin1Char('5'), QStringLiteral("[5５]"))
                .replace(QLatin1Char('6'), QStringLiteral("[6６]"))
                .replace(QLatin1Char('7'), QStringLiteral("[7７]"))
                .replace(QLatin1Char('8'), QStringLiteral("[8８]"))
                .replace(QLatin1Char('9'), QStringLiteral("[9９]"))
                .replace(QLatin1Char('0'), QStringLiteral("[0０]"));
        }
    }

    // this makes it possible to search for file names containing spaces
    // instead of spaces a "-" has to be used in the note link
    // example: note://my-note-with-spaces-in-the-name
    fileName.replace(QChar('-'), QChar('?')).replace(QChar('_'), QChar('?'));

    // create a regular expression to search in sqlite note table
    QString escapedFileName = QRegularExpression::escape(fileName);
    escapedFileName.replace(QStringLiteral("\\?"), QStringLiteral("."));
    const QRegularExpression regExp =
        QRegularExpression(QLatin1Char('^') + escapedFileName + QLatin1Char('$'),
                           QRegularExpression::CaseInsensitiveOption);

    qDebug() << __func__ << " - 'regExp': " << regExp;

    const int noteSubFolderId = NoteSubFolder::activeNoteSubFolderId();
    Note note;

    qDebug() << __func__ << " - 'noteSubFolderId': " << noteSubFolderId;

    if (noteSubFolderId > 0) {
        note = Note::fetchByName(regExp, noteSubFolderId);
        qDebug() << __func__ << " - 'note in sub folder': " << note;
    }

    // if we haven't found a note we try searching in all note subfolders
    if (!note.isFetched()) {
        note = Note::fetchByName(regExp);
        qDebug() << __func__ << " - 'note in all sub folders': " << note;
    }

    return note;
}

/**
 * Generates the preview text of the note
 *
 * @return
 */
QString Note::getNotePreviewText(bool asHtml, int lines) const {
    QString noteText = getNoteText();

    // remove Windows line breaks
    static const QRegularExpression leRE(QStringLiteral("\r\n"));
    noteText.replace(leRE, QStringLiteral("\n"));

    if (!allowDifferentFileName()) {
        // remove headlines
        static const QRegularExpression re1(QStringLiteral("^.+\n=+\n+"));
        static const QRegularExpression re2(QStringLiteral("^# .+\n+"));
        noteText.remove(re1);
        noteText.remove(re2);
    }

    // remove multiple line breaks
    static const QRegularExpression re(QStringLiteral("\n\n+"));
    noteText.replace(re, QStringLiteral("\n"));

    const QStringList &lineList = noteText.split(QStringLiteral("\n"));

    if (lineList.isEmpty()) {
        return QLatin1String("");
    }

    noteText = QLatin1String("");

    // first line
    QString line = lineList.at(0).trimmed();
    line.truncate(80);
    noteText += line;

    const auto min = std::min<int>(lines, lineList.count());
    for (int i = 1; i < min; i++) {
        noteText += QStringLiteral("\n");

        QString line = lineList.at(i).trimmed();
        line.truncate(80);

        noteText += line;
    }

    if (asHtml) {
        noteText = Utils::Misc::htmlspecialchars(std::move(noteText));
        noteText.replace(QStringLiteral("\n"), QStringLiteral("<br>"));
    }

    return noteText;
}

/**
 * Generate the preview text if multiple notes are selected
 *
 * @param notes
 * @return
 */
QString Note::generateMultipleNotesPreviewText(const QVector<Note> &notes) {
    // Derive colors from the active editor schema so the preview respects
    // whatever theme (including dark themes) the user has configured
    const QColor bgColor = Utils::Schema::schemaSettings->getBackgroundColor(
        MarkdownHighlighter::HighlighterState::NoState);
    const QColor fgColor = Utils::Schema::schemaSettings->getForegroundColor(
        MarkdownHighlighter::HighlighterState::NoState);
    const QColor linkFgColor = Utils::Schema::schemaSettings->getForegroundColor(
        MarkdownHighlighter::HighlighterState::Link);

    // Compute a subtle alternating-row background by blending the base
    // background 85 % toward the foreground color (light on light themes,
    // dark on dark themes)
    const QColor oddBgColor(
        bgColor.red() + static_cast<int>((fgColor.red() - bgColor.red()) * 0.08),
        bgColor.green() + static_cast<int>((fgColor.green() - bgColor.green()) * 0.08),
        bgColor.blue() + static_cast<int>((fgColor.blue() - bgColor.blue()) * 0.08));

    // Use a slightly more prominent shade for the small date text
    const QColor mutedFgColor(
        bgColor.red() + static_cast<int>((fgColor.red() - bgColor.red()) * 0.6),
        bgColor.green() + static_cast<int>((fgColor.green() - bgColor.green()) * 0.6),
        bgColor.blue() + static_cast<int>((fgColor.blue() - bgColor.blue()) * 0.6));

    QString previewHtml =
        QStringLiteral(
            "<html><head><style>"
            "body { background-color: %1; color: %2; width: 100%; margin: 0; padding: 0; }"
            "table { width: 100%; border-collapse: collapse; }"
            "table td { padding: 10px; }"
            "table td.odd { background-color: %3; }"
            "p { margin: 0.5em 0 0 0; }"
            "small { font-size: 0.8em; color: %4; }"
            "h2 { margin-bottom: 0.5em; }"
            "h2 a { text-decoration: none; color: %5; }"
            "</style></head>"
            "<body>"
            "   <table>")
            .arg(bgColor.name(), fgColor.name(), oddBgColor.name(), mutedFgColor.name(),
                 linkFgColor.name());

    const int notesCount = notes.count();
    const int displayedNotesCount = notesCount > 40 ? 40 : notesCount;

    bool isOdd = false;
    for (int i = 0; i < displayedNotesCount; i++) {
        const Note &note = notes.at(i);
        const QString oddStyle = isOdd ? QStringLiteral(" class='odd'") : QLatin1String("");
        const QDateTime modified = note.getFileLastModified();
        const QString noteText = note.getNotePreviewText(true, 5);
        const QString noteLink = note.getNoteIdURL();

        previewHtml += QStringLiteral("<tr><td") + oddStyle +
                       QStringLiteral(
                           ">"
                           "<h2><a href='") +
                       noteLink + QStringLiteral("'>") + note.getName() +
                       QStringLiteral(
                           "</a></h2>"
                           "<small>") +
                       modified.toString() +
                       QStringLiteral(
                           "</small>"
                           "<p>") +
                       noteText +
                       QStringLiteral(
                           "</p>"
                           "</td></tr>");
        isOdd = !isOdd;
    }

    if (displayedNotesCount < notesCount) {
        previewHtml += QStringLiteral("<tr><td>") +
                       QObject::tr("…and %n more note(s)", "", notesCount - displayedNotesCount) +
                       QStringLiteral("</td></tr>");
    }

    previewHtml += QStringLiteral(
        "   </table>"
        "</body>"
        "</html>");

    return previewHtml;
}

/**
 * Returns the parsed bookmarks of the note for the WebSocketServerService
 *
 * @return
 */
QString Note::getParsedBookmarksWebServiceJsonText() const {
    return Bookmark::bookmarksWebServiceJsonText(getParsedBookmarks());
}

/**
 * Returns the parsed bookmarks of the note
 *
 * @return
 */
QVector<Bookmark> Note::getParsedBookmarks() const {
    const QString text = _decryptedNoteText.isEmpty() ? _noteText : _decryptedNoteText;
    return Bookmark::parseBookmarks(text);
}

/**
 * Returns the parsed command snippets of the note
 *
 * @return
 */
QVector<CommandSnippet> Note::getParsedCommandSnippets() const {
    const QString text = _decryptedNoteText.isEmpty() ? _noteText : _decryptedNoteText;
    return CommandSnippet::parseCommandSnippets(text);
}

void Note::resetNoteTextHtmlConversionHash() { _noteTextHtmlConversionHash = QLatin1String(""); }

bool Note::applyIgnoredNotesSetting(QStringList &fileNames) {
    const SettingsService settings;
    const QStringList ignoredFileRegExpList =
        settings.value(QStringLiteral("ignoredNoteFiles")).toString().split(QLatin1Char(';'));

    if (ignoredFileRegExpList.isEmpty()) {
        return false;
    }

    auto newFileNames = QStringList();

    for (const QString &fileName : fileNames) {
        if (!Utils::Misc::regExpInListMatches(fileName, ignoredFileRegExpList)) {
            newFileNames.append(fileName);
        }
    }

    fileNames = newFileNames;

    return true;
}

/**
 * Fetches all tags of the note
 */
// QList<Tag> Note::tags() {
//    return Tag::fetchAllOfNote(this);
//}

QDebug operator<<(QDebug dbg, const Note &note) {
    const NoteSubFolder noteSubFolder = NoteSubFolder::fetch(note._noteSubFolderId);
    dbg.nospace() << "Note: <id>" << note._id << " <name>" << note._name << " <fileName>"
                  << note._fileName << " <noteSubFolderId>" << note._noteSubFolderId
                  << " <relativePath>" << noteSubFolder.relativePath() << " <hasDirtyData>"
                  << note._hasDirtyData;
    return dbg.space();
}

bool Note::operator==(const Note &note) const {
    return _id == note.getId() && _fileName == note.getFileName() &&
           _noteSubFolderId == note.getNoteSubFolderId();
}

QDebug operator<<(QDebug dbg, const LinkHit &hit) {
    dbg.nospace() << "LinkHit(markdown: " << hit.markdown << ", text: " << hit.text << ')';
    return dbg.space();
}
