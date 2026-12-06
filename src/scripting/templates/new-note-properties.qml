import QtQml 2.0
import QOwnNotesTypes 1.0

Script {
    // Set defaults before the new note is saved, without replacing existing properties.
    function onNewNote(note) {
        if (!note.noteProperty("status").key)
            note.setNoteProperty("status", "text", "draft");
        if (!note.noteProperty("created").key)
            note.setNoteProperty("created", "date", Qt.formatDate(new Date(), "yyyy-MM-dd"));
    }
}
