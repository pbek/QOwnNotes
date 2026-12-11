#include <QDir>
#include <QTextDocument>

#include "entities/notefolder.h"
#include "helpers/markdownsyntaxhighlighter.h"
#include "urlhandler.h"
#include "utils/notefrontmatter.h"
#include "widgets/navigationwidget.h"

QString UrlHandler::expandRelativeFileUrl(QString url) {
    static const QRegularExpression relativeFile(QStringLiteral("^file:[\\/]{2}([^\\/].+)$"));
    const auto match = relativeFile.match(url);
    if (match.hasMatch()) {
        const QString root = QUrl::fromLocalFile(NoteFolder::currentLocalPath()).toEncoded();
        return root + (root.endsWith(QLatin1Char('/')) ? QString() : QStringLiteral("/")) +
               match.captured(1);
    }
    return url;
}

QString UrlHandler::wikiLinkTarget(const QString &url) {
    // Decode the target without going through QUrl::host(), which lowercases names.
    static const QString prefix = QStringLiteral("wikilink:");
    return QUrl::fromPercentEncoding(
        (url.startsWith(prefix) ? url.mid(prefix.size()) : url).toUtf8());
}

UrlHandler::NoteLink UrlHandler::resolveNoteLink(const QString &link, const Note &source) {
    if (link.startsWith(QLatin1String("wikilink:"))) {
        const QString target = wikiLinkTarget(link);
        const int hash = target.indexOf(QLatin1Char('#'));
        const int alias = target.indexOf(QLatin1Char('|'));
        const QString heading =
            hash >= 0 && (alias < 0 || hash < alias)
                ? target.mid(hash + 1, alias < 0 ? -1 : alias - hash - 1).trimmed()
                : QString();
        return {Note::resolveWikiLink(target, source.getNoteSubFolderId()), heading};
    }

    static const QRegularExpression noteId(QStringLiteral(R"(^noteid://(\d+)$)"));
    const auto id = noteId.match(link);
    if (id.hasMatch()) {
        return {Note::fetch(id.captured(1).toInt()), {}};
    }

    const QString expanded = expandRelativeFileUrl(link);
    QUrl url(expanded);
    if (url.scheme() == QLatin1String("note")) {
        return {Note::fetchByUrlString(expanded), url.fragment()};
    }

    QString heading = url.fragment();
    if (url.isRelative()) {
        if (url.path().isEmpty() || !url.authority().isEmpty()) {
            return {};
        }
        heading = Note::getURLFragmentFromFileName(link);
        url = QUrl(source.getFileURLFromFileName(link, true));
    }
    if (!Note::fileUrlIsNoteInCurrentNoteFolder(url)) {
        return {};
    }
    // Check the normalized path, not just the unnormalized URL prefix.
    const QDir root(NoteFolder::currentLocalPath());
    const QString relative = root.relativeFilePath(QDir::cleanPath(url.toLocalFile()));
    if (QDir::isAbsolutePath(relative) || relative.startsWith(QLatin1String("../"))) {
        return {};
    }
    return {Note::fetchByRelativeFilePath(relative), heading};
}

QString UrlHandler::NoteLink::previewHtml() const {
    if (!note.isFetched() || note.hasEncryptedNoteText()) {
        return {};
    }
    const auto folders = note.relativeNoteSubFolderPath().split(QLatin1Char('/'));
    if (folders.contains(QStringLiteral("attachments")) ||
        folders.contains(QStringLiteral("media"))) {
        return {};
    }

    const QString text = note.getNoteText();
    qsizetype start = Utils::NoteFrontMatter::bodyStart(text);
    qsizetype end = text.size();
    if (!heading.isEmpty()) {
        // Resolve the same heading as clicking, but never decrypt or invoke editor hooks.
        if (text.size() > 256 * 1024) {
            return {};
        }
        QTextDocument document;
        document.setPlainText(text);
        const auto highlighter = MarkdownSyntaxHighlighter::createScratchHighlighter(document);
        highlighter->rehighlight();
        const auto nodes = NavigationWidget::parseDocument(&document);
        const int index = NavigationWidget::linkedHeadingIndex(nodes, heading);
        if (index < 0 || nodes.at(index).pos < start) {
            return {};
        }
        start = nodes.at(index).pos;
        for (int i = index + 1; i < nodes.size(); ++i) {
            if (nodes.at(i).elementType <= nodes.at(index).elementType) {
                end = nodes.at(i).pos;
                break;
            }
        }
    }

    return QStringLiteral("<p><b>%1</b></p>%2")
        .arg(note.getName().left(200).toHtmlEscaped(),
             Note::renderLinkPreviewExcerpt(text.mid(start, qMin<qsizetype>(end - start, 1200))));
}
