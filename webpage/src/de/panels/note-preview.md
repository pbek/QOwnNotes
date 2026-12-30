# Notizvorschau

Die **Notizvorschau** zeigt die gerenderte Fassung der aktiven Markdown-Notiz.
Statt der Auszeichnungssyntax sehen Sie formatierte Überschriften, Tabellen, Links und Bilder.

![Gerenderte Notizvorschau neben dem Markdown-Quelltext derselben Notiz](/screenshots/panels/note-preview.webp)

Prüfen Sie in der Vorschau, wie sich eine Notiz liest, bevor Sie sie teilen. Zum Lesen ohne Editor
können Sie die Vorschau auch in der Mitte des Arbeitsbereichs platzieren. Den Markdown-Quelltext ändern Sie im
[Notizeditor](note-edit.md).

## Vorschau einer verlinkten Notiz

Halten Sie im Editor oder in der Markdown-Vorschau **Strg** (**Cmd** unter macOS) gedrückt und
zeigen Sie auf einen Link zu einer anderen indexierten Notiz. Nach einer kurzen Verzögerung zeigt ein Pop-up den Titel der Notiz
und einen formatierten Auszug an. Diese Funktion ist standardmäßig aktiviert. Zum Ausschalten deaktivieren Sie
**Vorschauen für Notizlinks anzeigen** unter **Einstellungen → Vorschau**.

Bei aktivierten Wiki-Links erscheinen beim Zeigen auf `[[Project#Next steps]]`
die Überschrift **Next steps** und der Anfang dieses Abschnitts. Wird die Überschrift nicht gefunden,
erscheint kein Auszug. Für externe Links, Anhänge und verschlüsselte Notizen
gibt es keine Vorschau.

Lassen Sie die Taste los, bewegen Sie den Zeiger vom Link weg, drücken Sie **Esc** oder wechseln Sie
die Notiz oder den Tab, um das Pop-up zu schließen. Die Vorschau öffnet keinen Tab und lädt keine entfernten Inhalte.
Links lassen sich weiterhin wie gewohnt anklicken.
