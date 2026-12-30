# Notizeigenschaften

Im Bedienfeld **Notizeigenschaften** können Sie einfaches YAML-Frontmatter am Anfang der aktuellen
Notiz lesen und bearbeiten. In der Tabelle können Sie Metadaten wie Entwurfsstatus, Prüfdatum oder Themenliste
hinzufügen, ändern oder entfernen.

![Bedienfeld Notizeigenschaften mit Text-, Zahlen-, Wahrheits-, Datums- und Listenwerten](/screenshots/panels/note-properties.webp)

Geben Sie beim Hinzufügen oder Umbenennen einer Eigenschaft einen neuen **Namen** ein. Für einen vorhandenen Namen im
aktuellen Notizordner können Sie die Autovervollständigung oder die Auswahlliste verwenden.

Über **Eintrag hinzufügen** fügen Sie einen Eintrag zu einer Eigenschaft vom Typ **Liste** hinzu. Wählen Sie einen Eintrag aus, um seinen Typ oder Wert zu ändern,
ihn zu entfernen oder ihn nach oben bzw. unten zu verschieben. Texteinträge können Kommas und Anführungszeichen enthalten,
ohne dass Sie diese in YAML maskieren müssen.

Anders als [zugeordnete Schlagwörter](note-tags.md) werden diese Eigenschaften in der Markdown-Datei
selbst gespeichert. Verschlüsselte Notizen und nicht unterstützte YAML-Strukturen können Sie in diesem Bedienfeld nicht
bearbeiten. Die unterstützten Typen und die Syntax sind unter
[YAML-Frontmatter](../getting-started/markdown.md#frontmatter) beschrieben.
