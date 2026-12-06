import QtQml 2.0
import QOwnNotesTypes 1.0

Script {
    // Change the Markdown headline of new notes. Returning "" keeps the default.
    function handleNewNoteHeadlineHook(headline) {
        var date = Qt.formatDate(new Date(), "yyyy-MM-dd");
        if (headline.indexOf(date + " ") === 0)
            return "";
        return "# " + date + " " + headline;
    }
}
