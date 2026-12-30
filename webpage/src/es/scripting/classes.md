# Clases expuestas

## Nota

### Propiedades y métodos

```cpp
class NoteApi {
    Q_PROPERTY(int id)
    Q_PROPERTY(QString name)
    Q_PROPERTY(QString fileName)
    Q_PROPERTY(QString fullNoteFilePath)
    Q_PROPERTY(QString fullNoteFileDirPath)
    Q_PROPERTY(QString relativeNoteFileDirPath)
    Q_PROPERTY(int noteSubFolderId)
    Q_PROPERTY(QString noteText)
    Q_PROPERTY(QString decryptedNoteText)
    Q_PROPERTY(bool hasDirtyData)
    Q_PROPERTY(QQmlListProperty<TagApi> tags)
    Q_PROPERTY(QDateTime fileCreated)
    Q_PROPERTY(QDateTime fileLastModified)
    Q_INVOKABLE QStringList tagNames()
    Q_INVOKABLE bool addTag(QString tagName)
    Q_INVOKABLE bool removeTag(QString tagName)
    Q_INVOKABLE QVariantList noteProperties()
    Q_INVOKABLE QVariantMap noteProperty(QString key)
    Q_INVOKABLE bool setNoteProperty(QString key, QString type, QString value)
    Q_INVOKABLE bool removeNoteProperty(QString key)
    Q_INVOKABLE bool applyNotePropertiesToCurrentNote()
    Q_INVOKABLE bool renameNoteFile(QString newName)
    Q_INVOKABLE QString toMarkdownHtml(bool forExport = true)
    Q_INVOKABLE QString getFileURLFromFileName(QString localFileName)
    Q_INVOKABLE bool allowDifferentFileName()
    // Returns the Markdown note url for linking to the note with noteId
    Q_INVOKABLE QString getNoteUrlForLinkingToNoteId(int noteId)
};
```

You can use the methods from [Date](https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/Date) to work with `fileCreated` or `fileLastModified`. To format them you can use `Qt.formatDateTime`, see [Formatting dates and times](methods-and-objects.md#formatting-dates-and-times).

### Ejemplo

```js
script.log(note.fileCreated.toISOString());
script.log(note.fileLastModified.getFullYear());

// renombra una nota a "nuevo nombre.md"
note.renameNoteFile("nuevo nombre");

// verifica si está permitido tener un nombre de archivo de nota diferente al del título
script.log(note.allowDifferentFileName());
```

### Note front matter

`noteProperties()` lists the note's supported YAML properties. Each entry has `key`, `type`, and `value` string fields. `noteProperty(key)` returns a single entry, or an empty object when the key is missing or the YAML is unsupported.

`setNoteProperty(key, type, value)` adds a property or updates one with the same key. `removeNoteProperty(key)` removes it. These methods return `false` for unsupported YAML or invalid edits and leave the source unchanged. The supported type strings and example values are:

| Type      | Example value  |
| --------- | -------------- |
| `text`    | `in progress`  |
| `number`  | `12.5`         |
| `boolean` | `true`         |
| `date`    | `2026-12-06`   |
| `list`    | `[work, home]` |

These methods edit the `Note` object's `noteText`, not the file directly. Changes made in [`onNewNote`](hooks.md#onnewnote) are used automatically. For an existing note, call `applyNotePropertiesToCurrentNote()` to apply the front matter through the current editor (with undo and normal autosave). It returns `false` if the note is no longer current, is read-only or encrypted, or its text no longer matches the original snapshot.

```js
var note = script.currentNote();
if (note && note.setNoteProperty("reviewed", "boolean", "true"))
  note.applyNotePropertiesToCurrentNote();
```

## NoteSubFolder

### Propiedades y métodos

```cpp
class NoteSubFolderApi {
    Q_PROPERTY(int id)
    Q_PROPERTY(QString name)
    Q_PROPERTY(QQmlListProperty<NoteApi> notes)
    Q_INVOKABLE static NoteSubFolderApi *fetchNoteSubFolderById(int id);
    Q_INVOKABLE static NoteSubFolderApi *activeNoteSubFolder();
    Q_INVOKABLE static QList<QObject*> fetchNoteSubFoldersByParentId(int parentId);
    Q_INVOKABLE QString relativePath();
    Q_INVOKABLE QString fullPath();
};
```

### Ejemplo

```js
var noteSubFolderQmlObj = Qt.createQmlObject(
  "import QOwnNotesTypes 1.0; NoteSubFolder{}",
  mainWindow,
  "noteSubFolder",
);

// imprimir todos los nombres de las subcarpetas
noteSubFolderQmlObj
  .fetchNoteSubFoldersByParentId(parentId)
  .forEach(function (nsf) {
    script.log(nsf.name);
  });

// obtener la subcarpeta de la nota activa
var noteSubFolder = noteSubFolderQmlObj.activeNoteSubFolder();

// imprimir la ruta completa y relativa de la subcarpeta de la nota activa
script.log(noteSubFolder.fullPath());
script.log(noteSubFolder.relativePath());

script.log(noteSubFolder.id);
script.log(noteSubFolder.name);

// iterar a través de las notas en la subcarpeta de la nota
for (var idx in noteSubFolder.notes) {
  var nota = noteSubFolder.notes[idx];
}
```

## Etiqueta

### Propiedades y métodos

```cpp
class TagApi {
    Q_PROPERTY(int id)
    Q_PROPERTY(QString name)
    Q_PROPERTY(int parentId)
    Q_PROPERTY(QQmlListProperty<NoteApi> notes)
    Q_INVOKABLE TagApi fetchByName(const QString &name, int parentId = 0)
    Q_INVOKABLE QStringList getParentTagNames()
};
```

### Ejemplo

```js
// ¡No olvide usar “import QOwnNotesTypes 1.0” en la parte superior de su script!

// Obtener etiqueta "home"
var etiqueta = script.getTagByNameBreadcrumbList(["home"]);
// Obtener todas las notas etiquetadas con la etiqueta
var notas = etiqueta.notes;

// Iterar a través de las notas de la etiqueta
for (var idx in notas) {
  var nota = notas[idx];
  script.log(nota.name);
}
```

Puede encontrar mas ejemplos donde se usa TagApi en [note-tagging-by-object.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/note-tagging-by-object.qml).

## MainWindow

### Propiedades y métodos

```cpp
clase MainWindow {
    Q_INVOKABLE void reloadTagTree();
    Q_INVOKABLE void reloadNoteSubFolderTree();
    Q_INVOKABLE void buildNotesIndexAndLoadNoteDirectoryList(
        bool forceBuild = false, bool forceLoad = false);
    Q_INVOKABLE void focusNoteTextEdit();
    // Crea una nueva subcarpeta de notas en la subcarpeta actual
    Q_INVOKABLE bool createNewNoteSubFolder(QString folderName = "");
    // Inserta HTML en la nota actual como Markdown
    // Este método también descarga imágenes remotas y transforma las URL "data:image"
    // en imágenes locales almacenadas en el directorio de medios
    Q_INVOKABLE void insertHtmlAsMarkdownIntoCurrentNote(QString html);
    // Recarga la nota actual por su ID
    // Esto es útil cuando cambia la ruta o el nombre del archivo de la nota actual
    Q_INVOKABLE void reloadCurrentNoteByNoteId();
    // Devuelve la lista de UUIDs de diseño
    Q_INVOKABLE QStringList getLayoutUuidList();
    // Devuelve el UUID de un diseño, pasando el nombre del diseño
    Q_INVOKABLE QString getLayoutUuid(const QString &layoutName);
    // Establece el diseño actual por su UUID
    Q_INVOKABLE void setCurrentLayout(const QString &uuid);
    // Cierra una pestaña de nota en un índice específico (devuelve verdadero si se realiza correctamente)
    Q_INVOKABLE bool removeNoteTab(int index);
    // Devuelve una lista de los IDs de las notas abiertas en pestañas
    Q_INVOKABLE QList<int> getNoteTabNoteIdList();
    // Accede a una etiqueta en el árbol de etiquetas
    Q_INVOKABLE bool jumpToTag(int tagId);
};
```

### Ejemplo

```js
// Force a reload of the note list
mainWindow.buildNotesIndexAndLoadNoteDirectoryList(true, true);

// Creates a new note subfolder "My fancy folder" in the current subfolder
mainWindow.createNewNoteSubFolder("My fancy folder");

// Inserts html in the current note as markdown
mainWindow.insertHtmlAsMarkdownIntoCurrentNote("<h2>my headline</h2>some text");

// Set 'Edit' layout as current layout
mainWindow.setCurrentLayout(mainWindow.getLayoutUuid("Edit"));

// Jump to the tag "test" in the tag tree
// There is an example in https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/custom-actions.qml
var tag = script.getTagByNameBreadcrumbList(["test"]);
mainWindow.jumpToTag(tag.id);

// Get all notes that are opened in tabs
var noteIds = mainWindow.getNoteTabNoteIdList();
noteIds.forEach(function (noteId) {
  var note = script.fetchNoteById(noteId);

  // do something with the note
});
```
