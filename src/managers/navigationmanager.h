/*
 * Copyright (c) 2014-2026 Patrizio Bekerle -- <patrizio@bekerle.com>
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

#pragma once

#include <QObject>
#include <QTimer>

#include "entities/note.h"
#include "utils/unlinkedmentions.h"

class MainWindow;
class QOwnNotesMarkdownTextEdit;

namespace Ui {
class MainWindow;
}

class NavigationManager : public QObject {
    Q_OBJECT

   public:
    explicit NavigationManager(MainWindow *mainWindow, Ui::MainWindow *ui,
                               QObject *parent = nullptr);

    void startNavigationParser();
    void updateFileNavigationTab();
    void updateBacklinkNavigationTab();
    void selectNavigationItemAtPosition(int position);
    void setOptionalNavigationTabVisible(QWidget *tab, const QString &title, int preferredIndex,
                                         bool visible);
    void onNavigationWidgetPositionClicked(int position);
    void onFileNavigationWidgetPositionClicked(int position);
    void onNavigationWidgetHeadingRenamed(int position, const QString &oldText,
                                          const QString &newText);
    void updateBacklinksAfterHeadingRename(const QString &oldHeading, const QString &newHeading);
    void updateNoteTextStatistics();
    void noteEditCursorPositionChanged();
    void noteEditTextChanged();

   public slots:
    void on_navigationLineEdit_textChanged(const QString &arg1);
    void on_navigationTabWidget_currentChanged(int index);
    void on_actionJump_to_navigation_panel_triggered();

   private:
    QString backlinkNavigationCacheKey(const Note &note) const;
    void scanBacklinks();
    void showBacklinkResults();
    void activateMention(const UnlinkedMentions::Source &source, const UnlinkedMentions::Hit &hit,
                         quint64 targetToken, bool convert);
    void updateNoteTextStatistics(QOwnNotesMarkdownTextEdit *textEdit);

    MainWindow *_mainWindow;
    Ui::MainWindow *_ui;
    QTimer _backlinkScanTimer;
    QString _lastBacklinkNavigationCacheKey;
    QString _lastMentionCacheKey;
    QHash<Note, QSet<LinkHit>> _backlinks;
    QVector<UnlinkedMentions::Source> _mentions;
    Note _backlinkTarget;
    int _backlinkFolderId = 0;
    int _mentionSourceId = 0;
    quint64 _backlinkTargetToken = 0;
    bool _backlinkScanRunning = false;
    bool _backlinkScanPending = false;
    QOwnNotesMarkdownTextEdit *_lastStatisticsTextEdit = nullptr;
    int _lastStatisticsNoteId = 0;
    int _lastStatisticsRevision = -1;
    int _lastCharacterCount = 0;
    int _lastWordCount = 0;
    int _lastLineCount = 0;
};
