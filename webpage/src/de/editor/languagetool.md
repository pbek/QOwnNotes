# LanguageTool

QOwnNotes can use a local or remote [LanguageTool](https://languagetool.org/) service for
optional **grammar and style checking** in the note editor.

Es ergänzt die vorhandene [Rechtschreibprüfung](spellchecking.md), statt sie zu ersetzen.

## Funktionen

- Colored underlines for detected grammar, style, punctuation, and typography issues
- Ersetzungsvorschläge im Kontextmenü
- `More info...` links for rules that provide extra documentation
- `Ignore this rule` actions for rules you do not want to see again
- A quick toggle in the **Spelling** menu with `Check grammar with LanguageTool`

## Einrichtung

Open `Settings -> Editor` and configure the **LanguageTool** section.

- Turn on `Enable grammar and style checking with LanguageTool`
- Set the `Server URL`
  - Local servers can use something like `http://localhost:8081`
  - QOwnNotes automatically uses the `/v2/check` endpoint on that server
- Choose the `Language`
  - `Auto-detect` is available
  - You can also enter a custom language code if needed
- Add an optional `Username` and `API key` for [LanguageTool Premium](https://languagetool.org/premium)
  or another LanguageTool service that requires authentication
  - Set the `Server URL` to `https://api.languagetoolplus.com` to use the LanguageTool Premium service
  - Both fields are sent together; leave them empty for a local or free server that needs no credentials
- Mit `Check delay` stellen Sie ein, wie lange QOwnNotes nach der Eingabe mit dem Senden einer Anfrage wartet
- Select which categories should be checked
  - `Spelling`
  - `Grammar`
  - `Style`
  - `Punctuation`
  - `Typography`

Use `Test Connection` to verify that the configured service is reachable.

## Funktionsweise

- QOwnNotes prüft die sichtbaren Blöcke im Editor statt des gesamten Dokuments auf einmal
- Leerzeilen, Überschriften und Codeblöcke werden übersprungen
- Requests are debounced so the service is not queried on every keystroke
- Die Ergebnisse erscheinen direkt im Markdown-Editor

## Notizen

- LanguageTool support is optional and depends on the feature being enabled in your build
- If the service cannot be reached, QOwnNotes shows a warning and stops checking until it is available again
- You can use it with a local self-hosted LanguageTool server or another compatible LanguageTool endpoint

## Verwandte Themen

- [Rechtschreibprüfung](spellchecking.md)
- [Konzept](../getting-started/concept.md)
