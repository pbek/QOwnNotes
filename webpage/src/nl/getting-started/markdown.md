# Markdown Cheatsheet

This Markdown cheatsheet is intended as a quick reference and showcase of the Markdown syntax in QOwnNotes.

## Koppen

Use ATX headings to structure your texts.

```markdown
# H1

## H2

### H3

#### H4

##### H5

###### H6
```

::: tip
Het **Navigatiepaneel** toont de structuur van uw rubrieken.
:::

Alternatively, for H1 and H2, you can also use Setext headings:

```markdown
Alt-H1
======

Alt-H2
------
```

::: tip
Standaard creëert QOwnNotes de **bestandsnaam van een notitie** uit de **kop 1** (h1).
:::

## Nadruk

<!-- prettier-ignore -->
```markdown
Emphasis, aka italics, with *asterisks* or _underscores_.

Strong emphasis, aka bold, with **asterisks** or __underscores__.

Combined emphasis with **asterisks and _underscores_**.
```

::: tip
U kunt de [sneltoets](./shortcuts.md) <kbd>Ctrl + B</kbd> gebruiken om tekst vetgedrukt te maken en <kbd>Ctrl + I</kbd> om deze cursief te maken.
:::

## Onderstrepen

There also is an optional setting to enable underline rendering in the _Preview settings_.

```markdown
_underline_
```

::: tip
U kunt de [sneltoets](./shortcuts.md) <kbd>Ctrl + U</kbd> gebruiken om een tekst te onderstrepen.
:::

## Doorhalen

```markdown
~~strike out~~
```

::: tip
U kunt de [sneltoets](./shortcuts.md) <kbd>Alt + Shift + S</kbd> gebruiken om een tekst door te halen.
:::

## Lijsten

Er zijn veel manieren om lijsten te maken.

<!-- prettier-ignore -->
```markdown
1. Eerste geordende lijstitem
2. Another item

- Unordered sub-list.

1. Actual numbers don't matter, just that it's a number
1. En nog een item.

* Unordered list can use asterisks

- Or minuses

+ Or pluses
```

::: tip
Als u aan het einde van een lijst op <kbd>Enter</kbd> drukt, wordt een nieuw lijstitem aangemaakt.
:::

## Koppelingen

Twee van de eenvoudigere toepassingen voor koppelingen zijn het verwijzen naar webpagina's of andere notities. Er zijn meerdere manieren waarop elk van deze koppelingen eruit kan zien.

### Externe koppelingen

```markdown
[I'm an inline-style link](https://www.google.com)

[I'm an inline-style link with title](https://www.google.com "Google's Homepage")

[You can use numbers for reference-style link definitions][1]

Gewone URL's en URL's tussen hoekhaken worden automatisch omgezet tot koppelingen in de voorbeeldweergave.
http://www.example.com or <http://www.example.com>

[1]: https://www.qownnotes.org
```

### Interne koppelingen

You can link to other notes or attachments like this:

```markdown
[I link to the Journal.md note](Journal.md)

<Journal.md> werkt op dezelfde wijze.
```

::: tip
U kunt de [sneltoets](./shortcuts.md) <kbd>Ctrl + L</kbd> gebruiken om **links naar webpagina's of andere notities** te maken.

Als u <kbd>Ctrl + Shift + X</kbd> gebruikt, wordt een dialoogvenster geopend waarmee u **bijlagen** in uw notitie kunt invoegen.

U kunt op <kbd>Ctrl + spatiebalk</kbd> drukken terwijl de cursor op een koppeling in de notitiebewerking staat om deze te volgen.
:::

::: warning
Info Internal links with a title are not supported:

```markdown
[I link to the Journal.md note](Journal.md "Title not supported")
```

:::

### Note embeds

An embed shows another note’s content directly in the **Note preview**. Unlike a regular wiki link (`[[Weekly priorities]]`), it displays the content without making a copy.

Note embeds are enabled by default, even when regular wiki-style links are off. To disable them, uncheck **Enable note embeds ![[note name]] in the preview** in **Settings → Editor**.

1. Choose **Insert → Insert note embed…** and select a note. Choose **Entire note** or pick a heading to embed only that section.
2. Open the **Note preview** to see the result. Click the source link at the top of the embed to open the original note.

You can also type either form directly in the editor. Put each embed on its own line:

```markdown
![[Weekly priorities]]

![[Website redesign#Next steps]]
```

The second example shows **Next steps**, including any subheadings, and stops before the next heading of the same or higher level. Relative links and images are resolved from the source note’s location. When note embeds are enabled, the editor highlights them as links. <kbd>Ctrl</kbd>-click an embed to open the source note and jump to the embedded heading, if specified. The host note stores only the embed markup.

![Weekly review in QOwnNotes, with Markdown for a whole-note embed and a section embed on the left and both rendered on the right](/screenshots/screenshot-note-embeds.webp)

### Footnotes

You can add numeric or named footnotes to link to another position in the same note:

```markdown
Here is some text with a footnote.[^1]

[^1]: This is the footnote text.

This is a statement with a named footnote.[^source]

[^source]: The source or additional explanation.
```

Footnote references and definitions are shown as links. Hold <kbd>Ctrl</kbd> and click a footnote in the note editor to jump between its reference and definition. You can also click footnotes in the preview.

### Bladwijzers

De bladwijzers die worden gebruikt door de [QOwnNotes Web Companion-browserextensie](./browser-extension.md) gebruiken koppelingen in lijsten.

```markdown
- [Webpage name](https://www.example.com) #tag1 #tag2 een beschrijving en labels
```

## LaTeX math

![Highlighted LaTeX formulas in the QOwnNotes editor beside their rendered preview](/screenshots/screenshot-latex-math.webp)

LaTeX math renders in the note preview by default, without a script or an internet connection. Write `$E = mc^2$` for inline math. For display math, put `$$` on its own line before and after the formula:

```markdown
$$
\frac{1}{2} + \frac{1}{2} = 1
$$
```

The editor highlights LaTeX commands, numbers, and operators in formulas. Unsupported formulas are shown as source in the preview. To disable rendering, uncheck **Render LaTeX math in the preview** in **Settings → Preview**. This does not affect editor highlighting, the Markdown source, or standard note exports.

## Afbeeldingen

Afbeeldingen kunnen worden ingesloten in QOwnNotes. Ze worden getoond in de preview.

```markdown
![alt text](media/my-image.jpg)
```

### Image dimensions

You can optionally specify a `width` and/or `height` for an image using curly-brace attribute syntax right after the closing parenthesis:

```markdown
![alt text](media/my-image.jpg){ width=300 }

![alt text](media/my-image.jpg){ height=200 }

![alt text](media/my-image.jpg){ width=300 height=200 }
```

The dimension attributes are displayed with masked (grayed-out) syntax in the editor and are applied in the preview, where they take precedence over the automatic image width sizing.

::: tip
U kunt de [sneltoets](./shortcuts.md) <kbd>Ctrl + Shift + I</kbd> gebruiken om een afbeelding in een notitie in te voegen. De afbeelding kan ook op het klembord staan, het dialoogvenster zal het detecteren en een voorbeeld tonen.

U kunt ook rechtstreeks een afbeelding van het klembord in uw notitie plakken met <kbd>Ctrl + Shift + V</kbd>.
:::

::: warning
Info Image links with a title are not supported:

```markdown
![alt text](media/my-image.jpg "Title not supported")
```

:::

## Inline code en codeblokken

```markdown
Inline `code` is `omsloten door accents grave`.
```

::: tip
U kunt de [sneltoets](./shortcuts.md) <kbd>Ctrl + Shift + C</kbd> op geselecteerde inline-tekst of gewoon binnen tekst gebruiken om een inline-codeblok te maken.
:::

Codeblokken worden omsloten door regels met drie accents grave of zijn ingesprongen met vier spaties.

### 4-spatiebegrenzing

Voeg vier spaties toe vóór uw code om deze als codeblok te markeren.

```markdown
    s = "Code met inspringen door spaties"
    print s
```

### Backtick-begrenzing

U kunt ook drie tildetekens gebruiken om een ​​codeblok aan te maken.
````markdown
```
Hier komt code
Hier komt code
```
````

::: tip
U kunt de [shortcut] (./ shortcuts.md) <kbd> Ctrl + Shift + C </kbd> toepassen op meerdere geselecteerde tekstregels of in een lege regel om een codeblok aan te maken.
:::

### Backtick-begrenzing met code-markering

Er is ook enige syntaxisaccentuering met codeblokken in QOwnNotes.

````markdown
```bash
# I am a comment
cd Notes
````
````

Currently, supported languages (and code block identifiers) are:

- BASh scripting, `bash`
- C, `c`
- C++, `cpp`
- C++, `cxx`
- C++, `c++`
- C#, `c#`
- CMake, `cmake`
- C#, `csharp`
- Console, `console`
- CSS, `css`
- Forth, `forth`
- GDScript, `gdscript`
- Go, `go`
- HTML, `html`
- INI, `ini`
- Java, `java`
- JavaScript, `javascript`
- JavaScript, `js`
- JSON, `json`
- Makefile, `make`
- Markdown, `markdown` or `md` (highlights source such as headings, emphasis,
  lists, links, images, and inline code in the editor and preview)
- Nix, `nix`
- PHP, `php`
- Python, `py`
- Python, `python`
- QML, `qml`
- R, `r`
- Rust, `rust`
- Shell scripting, `sh`
- Shell session, `shell-session`
- SQL, `sql`
- SystemVerilog, `systemverilog`
- TaggerScript, `taggerscript`
- TOML, `toml`
- TypeScript, `ts`
- TypeScript, `typescript`
- V, `v`
- Vex, `vex`
- XML, `xml`
- YAML, `yml`
- YAML, `yaml`

The editor and Markdown preview also highlight React tags and attributes in
`jsx` and `react` code blocks, and in TypeScript blocks marked `tsx`.

## Tables

Tables aren't part of the core Markdown spec, but the QOwnNotes preview supports them.

```markdown
Colons can be used to align columns.

| Tables        |      Are      |  Cool |
| ------------- | :-----------: | ----: |
| col 3 is      | right-aligned | $1600 |
| col 2 is      |   centered    |   $12 |
| zebra stripes |   are neat    |    $1 |

There must be at least 3 dashes separating each header cell.

U kunt ook inline Markdown gebruiken.

| Markdown | Less      | Pretty     |
| -------- | --------- | ---------- |
| _Still_  | `renders` | **nicely** |
| 1        | 2         | 3          |
````

::: tip
Druk op <kbd>Alt + Shift + T</kbd> om een dialoogvenster te activeren waarmee u tabellen kunt maken. U kunt zelfs CSV-bestanden in dat dialoogvenster importeren.

Use <kbd>Ctrl + Space</kbd> inside a Markdown table to automatically format it.
:::

## Blokcitaten

```markdown
> Blokcitaten zijn erg handig in e-mail om antwoordtekst te emuleren.
> Deze regel maakt deel uit van hetzelfde citaat.

Citaatafbreking.

> Dit is een zeer lange zin die correct wordt geciteerd wanneer deze over meerdere regels wordt verdeeld. Oh jongen, laten we blijven schrijven om er zeker van te zijn dat dit lang genoeg is om voor iedereen omgeslagen te worden. Oh, you can _put_ **Markdown** into a blockquote.
```

::: tip
You can tell QOwnNotes to fully highlight blockquotes or just the blockquote character in the _Editor settings_

U kunt de [sneltoets](./shortcuts.md) <kbd>Ctrl + Shift + B</kbd> gebruiken om tekst als blokcitaat te markeren.
:::

## Callouts

A blockquote that starts with `[!NOTE]`, `[!TIP]` or `[!WARNING]` is shown as a callout in the note preview and in HTML and PDF exports.

```markdown
> [!NOTE]
> Without a custom title, the callout is titled **Note**, **Tip** or **Warning**.

> [!WARNING] Before upgrading
> Back up your note folder first.
>
> - The text can contain any other Markdown
```

The type isn't case-sensitive and has to be on the first line of the blockquote. A custom title is shown as plain text after the name of the type, like _Warning: Before upgrading_.

Use **Insert → Insert callout…** to add an empty callout, or select some lines first to wrap them in one. You can also run it with **Find action** or assign a shortcut to it in the _Shortcuts settings_.

The first line of a callout is also highlighted in the note editor. You can change the colors under **Callout (note)**, **Callout (tip)** and **Callout (warning)** in the _Editor fonts & colors settings_. The editor, the note preview and the exports use the same entries. If you use a dark color schema, exports use the default light colors.

If you want to see callouts as ordinary blockquotes in the note preview and in exports, turn off **Render Markdown callouts** in the _Preview settings_.

::: tip
Callouts are ordinary blockquotes in your note, so other Markdown applications can still show them. Other types and foldable callouts like `[!TIP]-` aren't supported yet and stay blockquotes in the preview.
:::

## Horizontale lijn

Er zijn drie manieren om een ​​horizontale regel te krijgen: koppeltekens, sterretjes of onderstrepingstekens.

<!-- prettier-ignore -->
```markdown
Drie of meer...

Hyphens

---

Asterisks

***

Underscores

___
```

## Nieuwe regel

- U kunt een alinea opsplitsen in meer dan een enkele regel voor eenvoudiger bewerken, ze worden nog steeds weergegeven als een enkele alinea zonder pauzes.
- U kunt een regeleinde binnen een alinea forceren door een regel met twee spaties te beëindigen.
- U kunt een aparte alinea maken door deze af te bakenen met lege regels.

::: tip
Je kunt twee spaties en een nieuwe regel invoeren met <kbd>⇧ Shift</kbd> + <kbd>Return</kbd>.
:::

```markdown
Hier is een regel om mee te beginnen.

This line is separated from the one above by two newlines, so it will be a _separate paragraph_.

This line also begins a separate paragraph, but...  
This line is only separated by two trailing spaces and a single newline, so it's a separate line in the _same paragraph_.
```

::: tip
Spaties aan het eind van de regel worden standaard gemarkeerd in de editor.
:::

## Opmerkingen

Opmerkingen worden niet weergegeven in het voorbeeld.

```markdown
[comment]: # "This comment will not appear in the preview"

<!-- HTML comments are also hidden -->
```

::: tip
Een leidend html-commentaarblok in een notitie wordt ook genegeerd bij het automatisch genereren van notitiebestandsnamen.
:::

## Checkbox-lijsten

U kunt eenvoudige takenlijsten maken met lijsten met selectievakjes.

```markdown
- [x] klaar
- [ ] te doen
```

::: tip
Press <kbd>Alt</kbd> + <kbd>L</kbd> in the note editor to insert a checkbox list item. You can check/un-check checkboxes in the preview.
:::

## Frontmatter

In QOwnNotes kun je een frontmatter (bijvoorbeeld YAML) gebruiken om wat extra meta-informatie toe te voegen. Het wordt **niet getoond in het voorbeeld** en zal **het automatisch genereren van de bestandsnaam van notities** niet verstoren.

```markdown
---
title: Een titel
description: Een beschrijving
---

# Notitie-koptekst begint hier

Wat tekst
```

De bestandsnaam van deze voorbeeldnotitie zou ` Notitiekop begint hier.md ` zijn.

To edit simple YAML front matter, open **Window → Panels → Show Note properties panel**. Use **Add**, **Edit**, or **Remove** to change a property in the [Note properties panel](/panels/note-properties.html). The panel supports text, decimal numbers, booleans (`true` or `false`), dates (`YYYY-MM-DD`), and lists of these values. Choose **List** and use **Add item** to enter each value separately. Changes go into the Markdown source and can be undone in the note editor.

You can still edit the YAML directly in the note editor. If the panel encounters malformed YAML or other constructs, such as nested mappings, it leaves the front matter untouched.

To browse and filter multiple notes by their properties, see the [Saved property views panel](/panels/saved-property-views.html).
