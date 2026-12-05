#pragma once

#include <QVector>

#include "notedragtreewidget.h"

class NoteSubFolder;
class Note;
class QMenu;

class NoteSubFolderTree : public NoteDragTreeWidget {
    Q_OBJECT

   public:
    NoteSubFolderTree(QWidget *parent = nullptr);

    void renameSubFolder(QTreeWidgetItem *item);

    /**
     * Populates the note sub folder tree recursively with its items
     */
    void buildTreeForParentItem(QTreeWidgetItem *parent = nullptr);

    void reload();

    static QMenu *contextMenu(NoteDragTreeWidget *parent, const QModelIndex &branch);
    static void removeSelectedNoteSubFolders(QTreeWidget *treeWidget);
    static void moveSelectedNoteSubFoldersToParent(QTreeWidget *treeWidget,
                                                   int destinationParentId);
    static void moveNoteSubFoldersToParent(QTreeWidget *treeWidget, int destinationParentId,
                                           const QVector<int> &folderIds);
    static void copyNoteSubFoldersToParent(QTreeWidget *treeWidget, int destinationParentId,
                                           const QVector<int> &folderIds);

   public Q_SLOTS:
    void onItemExpanded(QTreeWidgetItem *item);

   private Q_SLOTS:
    void onContextMenuRequested(QPoint pos);
    void onCurrentItemChanged(QTreeWidgetItem *current, QTreeWidgetItem *previous);
    void onItemChanged(QTreeWidgetItem *item, int column);
    void onItemSelectionChanged();

   Q_SIGNALS:
    void currentSubFolderChanged();
    void multipleSubfoldersSelected();

   private:
    void initConnections();
    QTreeWidgetItem *addNoteSubFolder(QTreeWidgetItem *parentItem,
                                      const NoteSubFolder &noteSubFolder);
    static QMenu *buildMoveDestinationMenuTree(QTreeWidget *treeWidget, QMenu *parentMenu,
                                               int parentNoteSubFolderId,
                                               const QVector<int> &forbiddenDestinationIds);

   protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
};
