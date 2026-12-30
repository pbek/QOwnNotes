# Gespeicherte Eigenschaftsansichten

Das Bedienfeld **Gespeicherte Eigenschaftsansichten** zeigt wiederverwendbare Tabellen mit Notizen aus dem aktuellen
Notizordner und seinen indexierten Unterordnern. Sie können auswählen, welche
[Notizeigenschaften](note-properties.md) als Spalten erscheinen, nach ihren Werten filtern und
eine Sortierreihenfolge festlegen. Öffnen Sie es über **Fenster → Bedienfelder → Bedienfeld „Gespeicherte Eigenschaftsansichten“
anzeigen**. Standardmäßig wird das Bedienfeld links angedockt, sofern es im gespeicherten Layout nicht an einer anderen Stelle
platziert ist.

![Gespeicherte Eigenschaftsansichten mit drei nach Priorität sortierten Entwürfen samt Status und Prüfdatum](/screenshots/panels/saved-property-views.webp)

Für die oben gezeigte Ansicht **Draft notes** fügen Sie zunächst im Bedienfeld „Notizeigenschaften“ einigen Notizen die Eigenschaften `status`, `priority`
und `review-date` hinzu.
Verwenden Sie `draft` als Status für die gewünschten Notizen und Zahlen für die Priorität,
damit die Ansicht numerisch sortiert.

1. Klicken Sie auf **Neu** und geben Sie als Namen `Draft notes` ein.
2. Aktivieren Sie die Spalten `status`, `priority` und `review-date`. Ziehen Sie die Spalten, um ihre Reihenfolge zu ändern.
3. Sortieren Sie nach `priority` und lassen Sie **Absteigend** deaktiviert.
4. Klicken Sie auf **Filter hinzufügen** und legen Sie für `status` den Filter **Ist gleich**, **Text**, `draft` fest.
5. Klicken Sie auf **Speichern**.

Wechseln Sie über die Auswahlliste zwischen den Ansichten. Doppelklicken Sie auf eine Zeile oder wählen Sie sie aus und drücken Sie die
**Eingabetaste**, um die Notiz zu öffnen. **Bearbeiten** ändert die ausgewählte Ansicht; **Löschen** entfernt
nur die Ansicht. Die Notizen bleiben erhalten.

Um einen Wert zu ändern, ohne die Notiz zu öffnen, wählen Sie die entsprechende Zelle und drücken **F2**.
Sie können auch auf **Eigenschaft bearbeiten** klicken oder im Kontextmenü der Zelle
**Eigenschaft bearbeiten** wählen. Vorhandene Text-, Zahlen-, Wahrheits-, Datums- und Listenwerte können bearbeitet werden. In Listen lassen sich einzelne Einträge
hinzufügen, bearbeiten, entfernen und umsortieren. Im [Bedienfeld Notizeigenschaften](note-properties.md) können Sie fehlende Eigenschaften hinzufügen,
vorhandene Eigenschaften umbenennen
oder ihren Typ ändern.

Beim Speichern wird das YAML-Frontmatter der Notiz geändert. Die Definition der Ansicht bleibt unverändert. Die Zeile kann ihre Position ändern oder verschwinden,
wenn der neue Wert die Sortierreihenfolge ändert oder
nicht mehr zu den Filtern passt. Beim Abbrechen bleibt die Notiz unverändert. Schreibgeschützte Notizen sowie Notizen mit nicht gespeicherten Änderungen können
in einer Ansicht nicht bearbeitet werden.

Alle Filterbedingungen müssen erfüllt sein. Beim Textvergleich wird die Groß- und Kleinschreibung beachtet, bei **Enthält**
jedoch nicht. Zahlen und Datumsangaben werden nach ihrem Wert verglichen. Fehlende Werte stehen zuletzt.
Verschlüsselte Notizen sind ausgeschlossen; nicht unterstütztes Frontmatter erfüllt
keine Eigenschaftsfilter.

Die Ansichtsdefinitionen werden in `notes.sqlite` im Notizordner gespeichert,
nicht in den Notizen. Wenn Sie diese Datenbank synchronisieren und eine Ansicht in zwei Kopien unterschiedlich ist,
behält QOwnNotes die Konfliktkopie der Datenbank, statt sich für eine Version zu entscheiden. Aktualisieren Sie alle Desktop-Installationen von QOwnNotes, die den Ordner synchronisieren,
bevor Sie sich auf diesen Schutz verlassen.
Ältere Versionen führen nur Schlagwörter zusammen.
