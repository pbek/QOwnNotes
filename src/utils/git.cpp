/*
 * Copyright (c) 2014-2027 Patrizio Bekerle -- <patrizio@bekerle.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; version 2 of the License.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License
 * for more details.
 *
 */

#include "git.h"

#include <entities/notefolder.h>

#include <QDebug>
#include <QProcess>
#include <QStandardPaths>

#include "gui.h"
#include "services/settingsservice.h"

#ifdef USE_LIBGIT2
#include <git2.h>

#include <QJSEngine>

#include "diff_match_patch.h"
#include "misc.h"
#endif

/**
 * Checks if the current note folder uses git
 *
 * @return
 */
bool Utils::Git::isCurrentNoteFolderUseGit() { return NoteFolder::currentNoteFolder().isUseGit(); }

/**
 * Commits changes from the current note folder to git
 */
void Utils::Git::commitCurrentNoteFolder() {
    // check if git is enabled for the current note folder
    if (!isCurrentNoteFolderUseGit()) {
        return;
    }

    const QString &localPath = NoteFolder::currentLocalPath();

#ifdef USE_LIBGIT2
    initRepository(localPath);
    commitAll(localPath, "QOwnNotes commit");
#else
    const auto git = gitCommand();

    auto *process = new QProcess();
    process->setWorkingDirectory(localPath);

    if (!executeGitCommand(git, QStringList{"init"}, process) ||
        !executeGitCommand(git, QStringList{"config", "commit.gpgsign", "false"}, process) ||
        !executeGitCommand(git, QStringList{"add", "-A"}, process) ||
        !executeGitCommand(git, QStringList{"commit", "-m", "QOwnNotes commit"}, process)) {
    }

    delete (process);
#endif
}

/**
 * Executes a command
 *
 * @param command
 * @param process
 * @return
 */
bool Utils::Git::executeCommand(const QString &command, const QStringList &arguments,
                                QProcess *process, bool withErrorDialog) {
    if (process == nullptr) {
        process = new QProcess();
    }

    process->start(command, arguments);

    if (!process->waitForFinished()) {
        qWarning() << "Command '" + command + "' (" << arguments << ") failed";

        if (withErrorDialog) {
            Utils::Gui::warning(
                nullptr, QObject::tr("Command failed!"),
                QObject::tr("The command <code>%1</code> with arguments <code>%2</code> failed!")
                    .arg(command, arguments.join(QStringLiteral(", "))),
                "command-failed");
        }

        return false;
    }

    //    QByteArray result = process->readAll();

    //    if (!result.isEmpty()) {
    //    qDebug() << "Result message by '" + command + "': " + result;
    //    }

    QByteArray errorMessage = process->readAllStandardError();

    if (!errorMessage.isEmpty()) {
        qWarning() << "Error message by '" + command + "' (" << arguments << "): " + errorMessage;
    }

    return true;
}

/**
 * Executes a git command
 *
 * @param arguments
 * @param process
 * @return
 */
bool Utils::Git::executeGitCommand(const QString &gitExe, const QStringList &arguments,
                                   QProcess *process, bool withErrorDialog) {
    return executeCommand(gitExe, arguments, process, withErrorDialog);
}

/**
 * Returns the git command
 *
 * @return
 */
QString Utils::Git::gitCommand() {
    SettingsService settings;
    QString path = settings.value("gitExecutablePath").toString();

    // ok, user defined path
    if (!path.isEmpty()) {
        return path;
    }

#ifdef Q_OS_WIN
    path = "git.exe";    // FIXME: is the ".exe" even needed? I don't think so
#else
    path = "git";
#endif

    // Ensure the "git" is from a standard path, and not a random exe named git
    auto fullGitPath = QStandardPaths::findExecutable(path);
    if (fullGitPath.isEmpty()) {
        return {};
    }

    return fullGitPath;
}

/**
 * Checks if a git log command is set
 *
 * @return
 */
bool Utils::Git::hasLogCommand() {
    SettingsService settings;
    return !settings.value("gitLogCommand").toString().isEmpty();
}

bool Utils::Git::hasNoteHistoryBackend() {
#ifdef USE_LIBGIT2
    return true;
#else
    return hasLogCommand();
#endif
}

/**
 * Prepares an external log process without interpreting the note path as command text
 */
bool Utils::Git::prepareLogProcess(QProcess &process, const QString &command,
                                   const QString &filePath) {
    if (command.contains(QChar::Null) || filePath.isEmpty() || filePath.contains(QChar::Null)) {
        return false;
    }

    // Parse only the trusted configuration, never the note path. Support quoted executable
    // paths and arguments on all supported Qt versions; backslashes remain literal for Windows.
    QStringList tokens;
    QString token;
    QChar quote;
    bool tokenStarted = false;
    for (const QChar character : command) {
        if (!quote.isNull()) {
            if (character == quote) {
                quote = QChar();
            } else {
                token += character;
            }
        } else if (character == QLatin1Char('"') || character == QLatin1Char('\'')) {
            quote = character;
            tokenStarted = true;
        } else if (character.isSpace()) {
            if (tokenStarted) {
                tokens << token;
                token.clear();
                tokenStarted = false;
            }
        } else {
            token += character;
            tokenStarted = true;
        }
    }

    if (!quote.isNull()) {
        return false;
    }
    if (tokenStarted) {
        tokens << token;
    }

    const QString placeholder = QStringLiteral("%notePath%");
    if (tokens.isEmpty() || tokens.first().isEmpty() || tokens.first().contains(placeholder)) {
        return false;
    }

    const QString program = tokens.takeFirst();
    // A relative filename beginning with '-' must not become an option to the log viewer.
    const QString path =
        filePath.startsWith(QLatin1Char('-')) ? QStringLiteral("./") + filePath : filePath;
    bool hasPlaceholder = false;
    for (QString &argument : tokens) {
        if (argument == placeholder) {
            argument = path;
            hasPlaceholder = true;
        } else if (argument.contains(placeholder)) {
            // In particular, do not insert filenames into an inline shell script argument.
            return false;
        }
    }
    if (!hasPlaceholder) {
        tokens << path;
    }

    process.setProgram(program);
    process.setArguments(tokens);
    return true;
}

/**
 * Shows a git log
 *
 * @param filePath
 */
void Utils::Git::showLog(const QString &filePath) {
    SettingsService settings;
    const QString gitLogCommand = settings.value("gitLogCommand").toString();

    if (gitLogCommand.isEmpty()) {
        return;
    }

    QProcess process;
    if (!prepareLogProcess(process, gitLogCommand, filePath)) {
        qWarning() << "Invalid external git log command configuration";
        return;
    }

    // Launch directly on every platform, including macOS (not via the generic 'open' helper).
    QProcess::startDetached(process.program(), process.arguments(), NoteFolder::currentLocalPath());
}

#ifdef USE_LIBGIT2
namespace {
void initLibGit2() {
    static const int initResult = [] {
        const int result = git_libgit2_init();
        const QByteArray snapUserData = qgetenv("SNAP_USER_DATA");
        if (result > 0 && !snapUserData.isEmpty()) {
            // libgit2's normal repository APIs do not honor GIT_CONFIG_GLOBAL.
            // Keep the .gitconfig lookup in private storage; XDG config is already Snap-local.
            git_libgit2_opts(GIT_OPT_SET_SEARCH_PATH, GIT_CONFIG_LEVEL_GLOBAL,
                             snapUserData.constData());
        }
        return result;
    }();
    Q_UNUSED(initResult);
}
}    // namespace

bool Utils::Git::initRepository(const QString &path) {
    initLibGit2();

    git_repository *repo = nullptr;
    // First, check if the directory is already a git repository
    if (git_repository_open(&repo, path.toUtf8().constData()) == 0) {
        // Already a git repo
        git_repository_free(repo);
        return true;
    }

    // Not a repo, so initialize
    int error = git_repository_init(&repo, path.toUtf8().constData(), 0);

    if (error != 0) {
        const git_error *e = git_error_last();
        qWarning() << "Failed to initialize git repo:" << (e ? e->message : "unknown");
        return false;
    }

    git_repository_free(repo);
    qDebug() << "Initialized repository at" << path;
    return true;
}

bool Utils::Git::commitAll(const QString &path, const QString &message) {
    initLibGit2();

    git_repository *repo = nullptr;
    if (git_repository_open(&repo, path.toUtf8().constData()) != 0) {
        qWarning() << "Failed to open git repository at" << path;
        return false;
    }

    git_index *index = nullptr;
    git_oid tree_oid, commit_oid;

    if (git_repository_index(&index, repo) != 0) {
        const git_error *e = git_error_last();
        qWarning() << "Failed to get git index:" << (e ? e->message : "unknown error");
        git_repository_free(repo);
        return false;
    }

    git_index_add_all(index, nullptr, 0, nullptr, nullptr);
    git_index_write(index);
    git_index_write_tree(&tree_oid, index);

    // Compare with HEAD tree OID
    git_oid head_tree_oid;
    bool hasChanges = true;
    git_reference *head_ref = nullptr;
    if (git_repository_head(&head_ref, repo) == 0) {
        git_commit *head_commit = nullptr;
        if (git_reference_peel(reinterpret_cast<git_object **>(&head_commit), head_ref,
                               GIT_OBJECT_COMMIT) == 0) {
            git_tree *head_tree = nullptr;
            if (git_commit_tree(&head_tree, head_commit) == 0) {
                git_oid_cpy(&head_tree_oid, git_tree_id(head_tree));
                if (git_oid_cmp(&tree_oid, &head_tree_oid) == 0) {
                    hasChanges = false;
                }
                git_tree_free(head_tree);
            }
            git_commit_free(head_commit);
        }
        git_reference_free(head_ref);
    }

    if (!hasChanges) {
        git_index_free(index);
        git_repository_free(repo);
        return true;    // No changes to commit
    }

    git_tree *tree = nullptr;
    git_tree_lookup(&tree, repo, &tree_oid);

    git_signature *sig = nullptr;
    git_signature_now(&sig, "QOwnNotes", "noreply@qownnotes.org");

    git_commit *parent = nullptr;
    git_reference *ref = nullptr;
    int parent_count = 0;
    if (git_repository_head(&ref, repo) == 0) {
        git_reference_peel(reinterpret_cast<git_object **>(&parent), ref, GIT_OBJECT_COMMIT);
        parent_count = parent ? 1 : 0;
    }

#if defined(Q_OS_WIN) && defined(Q_PROCESSOR_ARM_64)
    // MSVC miscompiles the variadic git_commit_create_v() for Windows ARM64, which then crashes
    const git_commit *parents[] = {parent};
    int error = git_commit_create(&commit_oid, repo, "HEAD", sig, sig, nullptr,
                                  message.toUtf8().constData(), tree, parent_count, parents);
#else
    int error = git_commit_create_v(&commit_oid, repo, "HEAD", sig, sig, nullptr,
                                    message.toUtf8().constData(), tree, parent_count, parent);
#endif

    git_signature_free(sig);
    git_tree_free(tree);
    git_index_free(index);
    git_commit_free(parent);
    git_reference_free(ref);
    git_repository_free(repo);

    if (error != 0) {
        const git_error *e = git_error_last();
        qWarning() << "Failed to create git commit:" << (e ? e->message : "unknown");
        return false;
    }

    qDebug() << "Created commit in" << path;
    return true;
}

/**
 * Gets the note versions from the Git repository
 *
 * We want to get something like this:
 * [
 *   {
 *     "timestamp": 1750925008,
 *     "humanReadableTimestamp": "2 minutes ago",
 *     "diffHtml": "Version test\n============\n\n- new<del>\n- new2</del>",
 *     "data": "Version test\n============\n\n- new"
 *   },
 *   {
 *     "timestamp": 1750924988,
 *     "humanReadableTimestamp": "2 minutes ago",
 *     "diffHtml": "Version test\n============\n\n<del>- new\n- new2</del>",
 *     "data": "Version test\n============\n\n"
 *   }
 * ]
 *
 * @param note
 * @param currentNoteText Text from the active editor
 * @param currentNoteTextIsDecrypted Whether the editor is showing the decrypted note
 * @return
 */
QJSValue Utils::Git::getNoteVersions(QJSEngine &engine, const Note &note,
                                     const QString &currentNoteText,
                                     bool currentNoteTextIsDecrypted, int limit,
                                     const std::function<bool(int)> &progressCallback) {
    QJSValue versions = engine.newArray();

    if (!note.exists()) {
        // Return an empty array if note does not exist
        return versions;
    }

    // Get the Git repository
    initLibGit2();
    git_repository *repo = nullptr;
    QString noteFolderPath = NoteFolder::currentLocalPath();
    if (git_repository_open(&repo, noteFolderPath.toUtf8().constData()) != 0) {
        return versions;
    }

    // Get the file path relative to the repository root
    QString relativePath = note.relativeNoteFilePath();

    // Create a diff match patch instance for showing differences
    diff_match_patch differ;

    // Get all commits that modified this file
    git_revwalk *walker;
    git_revwalk_new(&walker, repo);
    git_revwalk_push_head(walker);

    git_oid oid;
    bool isFirst = true;
    int versionIndex = 0;

    while (git_revwalk_next(&oid, walker) == 0 && versionIndex < limit) {
        if (progressCallback && !progressCallback(versionIndex)) {
            break;
        }

        git_commit *commit;
        if (git_commit_lookup(&commit, repo, &oid) == 0) {
            git_tree *tree;
            if (git_commit_tree(&tree, commit) == 0) {
                git_tree_entry *entry = nullptr;
                if (git_tree_entry_bypath(&entry, tree, relativePath.toUtf8().constData()) == 0) {
                    git_blob *blob = nullptr;
                    if (git_blob_lookup(&blob, repo, git_tree_entry_id(entry)) == 0) {
                        const char *content = (const char *)git_blob_rawcontent(blob);
                        const QString versionText = QString::fromUtf8(content);
                        // Compare in the same form as the editor, even if a password is cached
                        // while the editor is still showing encrypted text.
                        const QString versionDiffText = Utils::Misc::transformLineFeeds(
                            currentNoteTextIsDecrypted
                                ? note.getDecryptedNoteText(
                                      Note::parseEncryptedNoteText(versionText))
                                : versionText);

                        const bool matchesCurrent = isFirst && versionDiffText == currentNoteText;
                        isFirst = false;
                        if (matchesCurrent) {
                            // Skip the first version if it matches the current content
                            git_blob_free(blob);
                            git_tree_entry_free(entry);
                            git_tree_free(tree);
                            git_commit_free(commit);
                            continue;
                        }

                        QJSValue version = engine.newObject();

                        // Get commit timestamp
                        git_time_t timestamp = git_commit_time(commit);
                        QDateTime datetime = QDateTime::fromSecsSinceEpoch(timestamp);
                        version.setProperty("timestamp",
                                            engine.toScriptValue(static_cast<qint64>(timestamp)));
                        version.setProperty("humanReadableTimestamp",
                                            datetime.toString(QLocale::system().dateTimeFormat(
                                                QLocale::ShortFormat)));

                        // Store the content
                        version.setProperty("data", versionText);

                        // Generate diff HTML
                        QList<Diff> diffs = differ.diff_main(currentNoteText, versionDiffText);
                        differ.diff_cleanupSemantic(diffs);
                        QString diffHtml = differ.diff_prettyHtml(diffs);
                        version.setProperty("diffHtml", diffHtml);

                        versions.setProperty(versionIndex++, version);
                        git_blob_free(blob);
                    }
                    git_tree_entry_free(entry);
                }
                git_tree_free(tree);
            }
            git_commit_free(commit);
        }
    }

    git_revwalk_free(walker);
    git_repository_free(repo);

    return versions;
}
#endif
