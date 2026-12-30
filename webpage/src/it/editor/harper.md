# Harper

QOwnNotes can use [Harper](https://writewithharper.com/) for optional
**offline grammar and style checking** in the note editor.

Completa il [controllo ortografico](spellchecking.md) esistente senza sostituirlo.

![harper-demo](/img/editor/harper.webp)

## Caratteristiche

- Colored underlines for detected grammar, style, punctuation, and wording issues
- Suggerimenti di sostituzione nel menu contestuale
- `Ignore this rule` and `Ignore word` actions in the context menu
- A quick toggle in the **Edit** menu with `Check grammar with Harper`
- Local checking with the `harper-ls` language server over `Stdio` or `TCP`

## Configurazione

Open `Settings` and select `Editor -> Harper`.

- Turn on `Enable offline grammar and style checking with Harper`
- Choose the `Transport`
  - `Stdio (recommended)` starts a local `harper-ls` process directly
  - `TCP` connects to an already running `harper-ls` server
- For `Stdio`, set the `Command / binary path`
  - The default command is `harper-ls`
  - `Auto-detect` searches for it in your `PATH`
- For `TCP`, set the `Server address` and `Port`
  - The defaults are `127.0.0.1` and `4000`
- Choose the `Dialect`
  - `American`
  - `British`
  - `Australian`
  - `Canadian`
  - `Indian`
- Regola `Check delay` per stabilire quanto tempo QOwnNotes attende dopo la digitazione prima di inviare una richiesta
- Select which linters should be enabled
  - `Spell Check`
  - `Sentence Capitalization`
  - `Repeated Words`
  - `Long Sentences`
  - `An vs A`
  - `Unclosed Quotes`
  - `Correct Number Suffix`
  - `Spaces`
  - `Quote Spacing`
  - `No French Spaces`
  - `Wrong Apostrophe`
  - `Spelled Numbers`

Use `Test Connection` to verify that QOwnNotes can either start `harper-ls` in `Stdio` mode or
reach the configured server in `TCP` mode.

## Come funziona

- QOwnNotes controlla i blocchi visibili nell’editor invece di verificare tutto il documento in una volta sola
- Le righe vuote, le intestazioni e i blocchi di codice vengono ignorati
- Requests are debounced so Harper is not queried on every keystroke
- I risultati vengono mostrati nel testo dell’editor Markdown
- Harper and LanguageTool can be enabled at the same time

## Note

- Harper support is optional and depends on the feature being enabled in your build
- `Stdio` mode is the simplest setup for local offline checking
- If Harper cannot be reached, QOwnNotes shows a warning and stops checking until it is available again

## Argomenti correlati

- [Controllo ortografico](spellchecking.md)
- [LanguageTool](languagetool.md)
- [Concetto](../getting-started/concept.md)
