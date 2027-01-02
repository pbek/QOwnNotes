#ifndef NOTE_H
#define NOTE_H

#include <utils/misc.h>
#include <utils/notefrontmatter.h>

#include <QDateTime>
#include <QSet>

class Bookmark;
class CommandSnippet;
class NoteSubFolder;
struct StartupTiming;
class QRegularExpression;
class QRegularExpressionMatch;
class QFile;
class QUrl;
class QSqlQuery;

struct LinkHit {
    explicit LinkHit(QString markdown = "", QString text = "") noexcept
        : markdown(std::move(markdown)), text(std::move(text)) {}

    bool isEmpty() const noexcept { return markdown.isEmpty() && text.isEmpty(); }

    // Add operator== for comparison
    bool operator==(const LinkHit &other) const {
        return markdown == other.markdown && text == other.text;
    }

    friend QDebug operator<<(QDebug dbg, const LinkHit &hit);

    QString markdown;
    QString text;
};

struct WikiLinkCompletion {
    // Text of the suggestion in the popup
    QString label;
    // Link target that leads to the note
    QString target;
    // Display text of the link, only set if an alias was matched
    QString alias;
};

struct NoteSearchTerm {
    QString text;
    QString namePrefix;
    QString wordPrefix;
    bool nameOnly = false;
    bool wholeWord = false;
    // Ignore accents of Latin characters in the searched text (see #3128)
    bool accentInsensitive = false;
};

// Add hash function for LinkHit
inline uint qHash(const LinkHit &hit, uint seed = 0) {
    return qHash(hit.markdown, seed) ^ qHash(hit.text, seed);
}

#define NOTE_TEXT_ENCRYPTION_PRE_STRING "<!-- BEGIN ENCRYPTED TEXT --"
#define NOTE_TEXT_ENCRYPTION_POST_STRING "-- END ENCRYPTED TEXT -->"
#define NOTE_TEXT_ENCRYPTION_WARNING_COMMENT                                              \
    "<!-- This note is encrypted. Do not edit the text between the BEGIN ENCRYPTED TEXT " \
    "and END ENCRYPTED TEXT markers manually, or the note will not be decryptable anymore. -->"
#define BOTAN_SALT "Gj3%36/SmPoe12$snNAs-A-_.),?faQ1@!f32"

class Note {
   public:
    Note();

    int getId() const;

    QString getName() const;

    QString getLeadingEmoji() const;

    QString getNameWithoutLeadingEmoji() const;

    static QString extractLeadingEmoji(const QString &text);

    bool isConflictedCopy() const;

    static QString conflictedCopyEmoji();

    QString getFileName() const;

    QString getNoteText() const;

    bool getHasDirtyData() const;

    void setHasDirtyData(const bool hasDirtyData);

    void setName(QString text);

    void setNoteText(QString text);

    qint64 getCryptoKey() const;

    QString getCryptoPassword() const;

    QString getFileChecksum() const;

    void setCryptoKey(const qint64 cryptoKey);

    void setFileChecksum(const QString &checksum);

    static bool addNote(const QString &name, const QString &fileName, const QString &text);

    static Note fetch(int id, const QString &connectionName = QStringLiteral("memory"));

    static Note fetchByName(const QRegularExpression &regExp, int noteSubFolderId = -1);

    static Note fetchByFileName(const QString &fileName, int noteSubFolderId = -1,
                                int excludeNoteId = -1);

    static Note fetchByFileName(const QString &fileName, const QString &noteSubFolderPathData);

    static Note fetchByName(const QString &name, int noteSubFolderId = -1);

    static QVector<Note> fetchAllByName(const QString &name,
                                        const QString &connectionName = QStringLiteral("memory"));

    static bool isWikiLinkSupportEnabled();
    static bool isNoteEmbedSupportEnabled();

    static Note resolveWikiLink(const QString &target, int currentNoteSubFolderId = -1,
                                const QString &connectionName = QStringLiteral("memory"));
    static Note resolveNoteEmbed(const QString &target, int currentNoteSubFolderId);
    static QRegularExpressionMatch matchNoteEmbedLine(const QString &line);
    static QVector<WikiLinkCompletion> wikiLinkCompletions(const QString &filterText,
                                                           int currentNoteSubFolderId,
                                                           const QString &heading = QString());
    QString wikiEmbedTarget(const Note &source) const;
    QStringList wikiEmbedHeadings();
    static QString wikiHeadingLabel(const QString &markdown);
    static QString renderLinkPreviewExcerpt(const QString &markdown);
    bool previewHasNoteEmbeds() const { return _noteHtmlHasEmbeds; }

    static Note fetchByName(const QString &name, const QString &noteSubFolderPathData,
                            const QString &pathDataSeparator = QStringLiteral("\n"));

    static int fetchNoteIdByName(const QString &name, int noteSubFolderId = -1);

    static QVector<Note> fetchAll(int limit = -1,
                                  const QString &connectionName = QStringLiteral("memory"));

    struct FileEntry {
        int id;
        int subfolderId;
        QString name;
        QString fileName;
    };
    static QVector<FileEntry> fetchFileEntries();

    static QVector<int> fetchAllNotTaggedIds();

    static int countAllNotTagged(int activeNoteSubFolderId = -1);

    static QVector<Note> search(const QString &text);

    static QVector<QString> searchAsNameListInCurrentNoteSubFolder(const QString &text,
                                                                   bool searchInNameOnly = false);

    static QVector<QString> searchAsNameList(const QString &text, bool searchInNameOnly = false);

    static QStringList fetchNoteNamesInCurrentNoteSubFolder();

    static QStringList fetchNoteNames();

    static QStringList fetchNoteFileNames();

    static Note noteFromQuery(const QSqlQuery &query);

    bool store();

    bool storeNewText(QString text);

    bool storeNoteTextFileToDisk(bool &currentNoteTextChanged,
                                 bool *wasCancelledDueToExternalModification = nullptr);
    bool storeNoteTextFileToDisk();

    static QString defaultNoteFileExtension();

    static QStringList noteFileExtensionList(const QString &prefix = QString());

    static QString getFullFilePathForFile(const QString &fileName);

    QString getFilePathRelativeToNote(const Note &note,
                                      const QString &connectionName = QStringLiteral("memory"),
                                      bool resolveFileSystemPaths = true) const;

    static int storeDirtyNotesToDisk(Note &currentNote, bool *currentNoteChanged = nullptr,
                                     bool *noteWasRenamed = nullptr,
                                     bool *currentNoteTextChanged = nullptr,
                                     bool skipCurrentNote = false);

    static bool hasDirtyNotes();

    bool updateNoteTextFromDisk();
    enum class PropertySaveResult {
        Saved,
        Unchanged,
        Conflict,
        Unavailable,
        WriteFailed,
        IndexFailed
    };
    QString readPropertyEditSource() const;
    PropertySaveResult savePropertyValue(const QString &source,
                                         const Utils::NoteFrontMatter::Property &property);

    friend QDebug operator<<(QDebug dbg, const Note &note);

    bool operator==(const Note &note) const;

    void createFromFile(QFile &file, int noteSubFolderId = 0, bool withNoteNameHook = false,
                        StartupTiming *startupTiming = nullptr);

    static bool deleteAll();

    bool fileExists() const;

    bool fileWriteable() const;

    bool exists() const;

    static bool noteIdExists(int id);

    bool refetch();

    Note fillFromQuery(const QSqlQuery &query);

    bool fillByFileName(const QString &fileName, int noteSubFolderId = -1, int excludeNoteId = -1);

    bool removeNoteFile();

    bool remove(bool withFile = false);

    QString toMarkdownHtml(const QString &notesPath, int maxImageWidth = 980,
                           bool forExport = false, bool decrypt = true, bool base64Images = false);

    bool isFetched() const;

    bool copyToPath(const QString &destinationPath, QString noteFolderPath = QString());
    bool copyToPath(const QString &destinationPath, QString noteFolderPath,
                    QString *copiedFilePath);

    bool exportToPath(const QString &destinationPath, bool withAttachedFiles = false);

    bool moveToPath(const QString &destinationPath, const QString &noteFolderPath = QString());

    static QString generateTextForLink(QString text);

    static qint64 qint64Hash(const QString &str);

    static QString calculateChecksum(const QString &text);

    static void getChecksumStats(qint64 &totalTime, int &callCount);

    static void resetChecksumStats();

    QString encryptNoteText(bool persist = true);

    QString fetchDecryptedNoteText() const;

    QString getDecryptedNoteText() const;

    bool hasEncryptedNoteText() const;

    void setCryptoPassword(const QString &password);

    bool canDecryptNoteText() const;

    static bool expireCryptoKeys(int unlockedNoteId = -1);

    QUrl fullNoteFileUrl() const;

    QString fullNoteFilePath(const QString &connectionName = QStringLiteral("memory")) const;

    QString fullNoteFileDirPath() const;

    static QString encodeCssFont(const QFont &refFont);

    void setDecryptedNoteText(QString text);

    bool storeNewDecryptedText(QString text, bool persistDecryptedText = true);

    bool storeDirtyStateOnly();

    void setDecryptedText(QString text);

    QDateTime getFileLastModified() const;

    QDateTime getFileCreated() const;

    QDateTime getModified() const;

    static int countAll();

    static bool allowDifferentFileName();

    bool renameNoteFile(QString newName);

    QString fileNameSuffix() const;

    bool modifyNoteTextFileNameFromQMLHook();

    static QVector<int> searchInNotes(QString query, bool ignoreNoteSubFolder = false,
                                      int noteSubFolderId = -1,
                                      const QString &connectionName = QStringLiteral("memory"),
                                      bool ignoreAccents = false);

    int countSearchTextInNote(const QString &search) const;
    int countSearchTextInNote(const NoteSearchTerm &searchTerm) const;

    static QVector<NoteSearchTerm> buildSearchTermList(QString searchString,
                                                       bool ignoreAccents = false);
    static QString searchTermRegularExpression(const NoteSearchTerm &searchTerm);
    static bool textMatchesSearchTerm(const QString &text, const NoteSearchTerm &searchTerm);

    static QStringList buildQueryStringList(QString searchString,
                                            bool escapeForRegularExpression = false,
                                            bool removeSearchPrefix = false);

    QString fileBaseName(bool withFullName = false);

    NoteSubFolder getNoteSubFolder(const QString &connectionName = QStringLiteral("memory")) const;

    void setNoteSubFolder(const NoteSubFolder &noteSubFolder);

    void setNoteSubFolderId(int id);

    static QVector<Note> fetchAllByNoteSubFolderId(
        int noteSubFolderId, const QString &connectionName = QStringLiteral("memory"));

    static QVector<int> fetchAllIdsByNoteSubFolderId(int noteSubFolderId);

    static QVector<int> noteIdListFromNoteList(const QVector<Note> &noteList);

    static int countByNoteSubFolderId(int noteSubFolderId = 0, bool recursive = false);

    int getNoteSubFolderId() const;

    bool isInCurrentNoteSubFolder() const;

    QString relativeNoteFilePath(QString separator = QString(),
                                 const QString &connectionName = QStringLiteral("memory")) const;

    QString relativeNoteSubFolderPath() const;

    QString noteSubFolderPathData() const;

    bool isSameFile(const Note &note) const;

    QString getShareUrl() const;

    void setShareUrl(QString url);

    int getShareId() const;

    void setShareId(int id);

    unsigned int getSharePermissions() const;

    bool isShareEditAllowed() const;

    void setSharePermissions(unsigned int permissions);

    bool isShared() const;

    static Note fetchByShareId(int shareId);

    int getFileSize() const;

    static Note updateOrCreateFromFile(QFile &file, const NoteSubFolder &noteSubFolder,
                                       bool withNoteNameHook = false, bool *wasUpdated = nullptr,
                                       bool forceRead = false,
                                       StartupTiming *startupTiming = nullptr);

    static QVector<int> fetchAllIds(int limit = -1, int offset = -1);

    QVector<int> findBacklinkedNoteIds(
        const QString &connectionName = QStringLiteral("memory")) const;

    static QVector<int> findNotesWithWikiLinkTo(
        const QString &noteName, const QString &connectionName = QStringLiteral("memory"));

    bool handleNoteMoving(Note oldNote);

    static QString createNoteHeader(const QString &name);

    QString getInsertMediaMarkdown(QFile *file, bool addNewLine = true, bool returnUrlOnly = false,
                                   QString title = QString()) const;

    QString getInsertAttachmentMarkdown(QFile *file, QString title = QString(),
                                        bool returnUrlOnly = false,
                                        QString fileName = QString()) const;

    static bool scaleDownImageFileIfNeeded(QFile &file);

    QString downloadUrlToMedia(const QUrl &url, bool returnUrlOnly = false);

    QString importMediaFromBase64(QString &data, QString imageSuffix = QString(),
                                  bool returnUrlOnly = false) const;

    QString importMediaFromDataUrl(const QString &dataUrl, bool returnUrlOnly = false);

    QString importRemoteImagesInMarkdown(
        const QString &markdown,
        const std::function<void(const QString &url)> &downloadStartedCallback = nullptr);

    bool canWriteToNoteFile();

    static QString generateNoteFileNameFromName(const QString &name);

    void generateFileNameFromName();

    QString textToMarkdownHtml(QString str, const QString &notesPath, int maxImageWidth = 980,
                               bool forExport = false, bool base64Images = false);

    QStringList getMediaFileList() const;

    bool hasMediaFiles();

    static Note fetchByUrlString(const QString &urlString);

    static QVector<int> fetchAllIdsByNoteTextPart(const QString &textPart,
                                                  bool ignoreAccents = false);

    QStringList getAttachmentsFileList() const;

    bool hasAttachments();

    QString getNotePreviewText(bool asHtml = false, int lines = 3) const;

    static QString generateMultipleNotesPreviewText(const QVector<Note> &notes);

    bool handleNoteTextFileName();

    QString getNoteIdURL() const;

    static QString cleanupFileName(QString name);

    static QString extendedCleanupFileName(QString name);

    QVector<Bookmark> getParsedBookmarks() const;

    QVector<CommandSnippet> getParsedCommandSnippets() const;

    QString getParsedBookmarksWebServiceJsonText() const;

    void resetNoteTextHtmlConversionHash();

    QString getFileURLFromFileName(QString fileName, bool urlDecodeFileName = false,
                                   bool withFragment = false) const;

    static QString getURLFragmentFromFileName(const QString &fileName);

    static bool fileUrlIsNoteInCurrentNoteFolder(const QUrl &url);

    static bool fileUrlIsExistingNoteInCurrentNoteFolder(const QUrl &url);

    static QString fileUrlInCurrentNoteFolderToRelativePath(const QUrl &url);

    QString relativeFilePath(const QString &path) const;

    static Note fetchByFileUrl(const QUrl &url);

    static Note fetchByRelativeFilePath(const QString &relativePath);

    QString getNoteUrlForLinkingTo(const Note &note, bool forceLegacy = false) const;

    QString mediaUrlStringForFileName(const QString &fileName) const;

    QString attachmentUrlStringForFileName(const QString &fileName) const;

    Note fetchByRelativeFileName(const QString &fileName) const;

    bool updateRelativeMediaFileLinks(const QString &oldNotePath);

    bool updateRelativeAttachmentFileLinks(const QString &oldNotePath);

    static Utils::Misc::ExternalImageHash *externalImageHash();

    static QString urlEncodeNoteUrl(const QString &url, bool escapeSlashes = false);

    static QString urlDecodeNoteUrl(QString url);

    static bool updateQualifiedWikiLinksForSubfolderRename(const QString &oldRelativePath,
                                                           const QString &newRelativePath);

    static bool updateRelativeMarkdownLinksForSubfolderRename(const QString &oldRelativePath,
                                                              const QString &newRelativePath);

    QStringList getNoteTextLines() const;

    bool stripTrailingSpaces(int skipLine = -1);

    bool ensureEmptyLastLine();

    static bool ensureEmptyLastLine(QString &text);

    QString detectNewlineCharacters();

    static bool isNameSearch(const QString &searchTerm);

    static QString removeNameSearchPrefix(QString searchTerm);

    static bool applyIgnoredNotesSetting(QStringList &fileNames);

    QSet<Note> findBacklinks() const;

    QHash<Note, QSet<LinkHit>> findLinkedNotes(
        QVector<Note> noteList = QVector<Note>(),
        const QString &connectionName = QStringLiteral("memory"));

    QHash<Note, QSet<LinkHit>> findReverseLinkNotes(
        const QString &connectionName = QStringLiteral("memory"));

    [[nodiscard]] QString getDecryptedNoteText(const QString &encryptedNoteText) const;
    [[nodiscard]] QString decryptEncryptedNoteText(const QString &encryptedNoteText) const;

    static QString parseEncryptedNoteText(const QString &noteText);
    static bool isEncryptedTextBegin(const QString &text);
    static bool isEncryptedTextEnd(const QString &text);

    QString getNextcloudFileLink() const;

    QString getNextcloudNotesLink() const;

    bool isFavorite() const;

    bool toggleFavorite();

    static QStringList getFavoriteNoteIdentifiers();

    QString getFavoriteIdentifier() const;

    void migrateFavoriteIdentifier(const QString &oldIdentifier);

    static void cleanupFavoriteNotes();

   protected:
    int _id;
    int _noteSubFolderId;
    QString _name;
    QString _fileName;
    QString _noteTextHtml;
    QString _noteTextHtmlConversionHash;
    quint64 _noteHtmlIndexRevision = 0;
    bool _noteHtmlHasEmbeds = false;
    QString _noteText;
    QString _decryptedNoteText;
    QString _cryptoPassword;
    QString _shareUrl;
    QString _fileChecksum;
    QDateTime _fileCreated;
    QDateTime _fileLastModified;
    QDateTime _created;
    QDateTime _modified;
    qint64 _cryptoKey;
    int _fileSize;
    int _shareId;
    unsigned int _sharePermissions;
    bool _hasDirtyData;
    QHash<Note, QSet<LinkHit>> _backlinkNoteHash;
    QHash<Note, QSet<LinkHit>> _linkedNoteHash;

    static QRegularExpression getEncryptedNoteTextRegularExpression();
    QString getEncryptedNoteText() const;

    static QString getNoteURL(const QString &baseName);

    static const QString getNoteURLFromFileName(const QString &fileName);

    void restoreCreatedDate();

    static LinkHit findAndReturnLinkHit(const QString &text, const QString &pattern);
    static QSet<LinkHit> findAndReturnLinkHits(const QString &text,
                                               const QRegularExpression &regex);

    void addTextToBacklinkNoteHashIfFound(const Note &note, const QString &pattern);
    void addTextToLinkedNoteHashIfFound(const Note &note, const QString &noteText,
                                        const QString &pattern);
    void addTextToBacklinkNoteHashIfFound(const Note &note, const QRegularExpression &pattern);
    void addTextToLinkedNoteHashIfFound(const Note &note, const QString &noteText,
                                        const QRegularExpression &pattern);
    bool handleLinkedNotesAfterMoving(const QHash<Note, QSet<LinkHit>> &linkedNoteHits);
    bool handleBacklinkedNotesAfterMoving(const Note &oldNote, const QVector<int> &noteIdList);

   private:
    struct MarkdownBody {
        QString html;
        QString embedMarker;
        QStringList embedTargets;
    };
    class NoteEmbedRenderer;
    static Note resolveNoteLinkTarget(const QString &target, int currentNoteSubFolderId,
                                      const QString &connectionName = QStringLiteral("memory"));
    MarkdownBody renderMarkdownBody(QString str, const QString &notesPath, bool forExport,
                                    bool embedded, bool wikiLinks, bool noteEmbeds);
    QString renderMarkdownHtml(QString str, const QString &notesPath, int maxImageWidth,
                               bool forExport, bool base64Images, bool wikiLinks, bool noteEmbeds,
                               bool &hasEmbeds);
};

inline uint qHash(const Note &note, uint seed) { return qHash(note.getId(), seed); }

Q_DECLARE_TYPEINFO(Note, Q_MOVABLE_TYPE);

#endif    // NOTE_H
