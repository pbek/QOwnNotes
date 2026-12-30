# Markdown Cheatsheet

This Markdown cheatsheet is intended as a quick reference and showcase of the Markdown syntax in QOwnNotes.

## Headings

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
A **Navigációs panel** mutatja a címsorok felépítését.
:::

Alternatively, for H1 and H2, you can also use Setext headings:

```markdown
Alt-H1
======

Alt-H2
------
```

::: tip
Alapértelmezés szerint a QOwnNotes létrehozza a jegyzet **fájlnevét** az **1 fejlécből** (h1).
:::

## Hangsúly

<!-- prettier-ignore -->
```markdown
Emphasis, aka italics, with *asterisks* or _underscores_.

Strong emphasis, aka bold, with **asterisks** or __underscores__.

Combined emphasis with **asterisks and _underscores_**.
```

::: tip
Használhatja a [parancsikont](./shortcuts.md) <kbd>Ctrl + B</kbd> a félkövér szöveg készítéséhez, és a <kbd>Ctrl + I</kbd> dőlt betűséhez.
:::

## Aláhúzás

There also is an optional setting to enable underline rendering in the _Preview settings_.

```markdown
_underline_
```

::: tip
A szöveg aláhúzásához használhatja a [parancsikont](./shortcuts.md) <kbd>Ctrl + U</kbd>.
:::

## Kihúz

```markdown
~~strike out~~
```

::: tip
Használhatja az [parancsikon](./shortcuts.md) <kbd>Alt + Shift + S</kbd> a szöveg törléséhez.
:::

## Listák

A listák létrehozásának számos módja van.

<!-- prettier-ignore -->
```markdown
1. Első rendezett listaelem
2. Another item

- Unordered sub-list.

1. Actual numbers don't matter, just that it's a number
1. És még egy elem.

* Unordered list can use asterisks

- Or minuses

+ Or pluses
```

::: tip
Ha megnyomja az <kbd>Enter</kbd> gombot a lista végén, akkor egy új listaelem jön létre.
:::

## Linkek

Two of the simpler uses for links are pointing to webpages or other notes. There are multiple ways each of these links can look.

### External links

```markdown
[I'm an inline-style link](https://www.google.com)

[I'm an inline-style link with title](https://www.google.com "Google's Homepage")

[You can use numbers for reference-style link definitions][1]

Plain URLs and URLs in angle brackets will automatically get turned into links in the preview.
http://www.example.com or <http://www.example.com>

[1]: https://www.qownnotes.org
```

### Internal links

You can link to other notes or attachments like this:

```markdown
[I link to the Journal.md note](Journal.md)

<Journal.md> works similarly.
```

::: tip
Használhatja a [parancsikont](./shortcuts.md) <kbd>Ctrl + L</kbd> **hozzon létre linkeket weboldalakra vagy egyéb jegyzetekre**.

A <kbd>Ctrl + Shift + X</kbd> használatával megjelenik egy párbeszédpanel, amely segít **csatolni a mellékleteket** a jegyzetbe.

Nyomja meg a <kbd>Ctrl + szóköz</kbd> billentyűt, miközben a kurzor a jegyzet szerkesztésében egy linken van, hogy kövesse a linket.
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

### Könyvjelzők

A [QOwnNotes Web Companion böngészőbővítmény](./browser-extension.md) által használt könyvjelzők hivatkozásokat használnak a listákban.

```markdown
- [Webpage name](https://www.example.com) #tag1 #tag2 some description and tags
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

## Képek

A képek beágyazhatók a QOwnNotes programba. Megjelennek az előnézetben.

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
Használhatja a [parancsikont](./shortcuts.md) <kbd>Ctrl + Shift + I</kbd> a kép beszúrásához egy jegyzetbe. A kép a vágólapon is lehet, a párbeszédpanel észleli és előnézetet mutat.

A vágólapról közvetlenül beilleszthet egy képet a jegyzetébe a <kbd>Ctrl + Shift + V</kbd> gombbal.
:::

::: warning
Info Image links with a title are not supported:

```markdown
![alt text](media/my-image.jpg "Title not supported")
```

:::

## Beépített kód és kódblokkok

```markdown
Inline `code` has `backticks around` it.
```

::: tip
Használhatja a [parancsikont](./shortcuts.md) <kbd>Ctrl + Shift + C</kbd> a kiválasztott szöveges szövegen vagy közvetlenül a szöveg belsejében, hogy létrehozzon egy inline kódblokkot.
:::

Blocks of code are either fenced by lines with three backticks, or are indented with four spaces.

### 4-Spaces fence

Tegyen négy szóközt a kód elé, hogy kódblokkként jelölje meg.

```markdown
    s = "Code with space indent"
    print s
```

### Backtick fence

Három backticket is használhat egy kódblokk létrehozásához.
````markdown
```
Code goes here
Code goes here
```
````

::: tip
You can use the [shortcut](./shortcuts.md) <kbd>Ctrl + Shift + C</kbd> on
multiple selected lines of text or in an empty line to create a code block.
:::

### Backtick fence with code highlighting

There also is some syntax highlighting with code blocks in QOwnNotes.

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

You can also use inline Markdown.

| Markdown | Less      | Pretty     |
| -------- | --------- | ---------- |
| _Still_  | `renders` | **nicely** |
| 1        | 2         | 3          |
````

::: tip
Nyomja meg az <kbd>Alt+Shift+T</kbd> billentyűkombinációt egy párbeszédpanel aktiválásához, amely segíthet a táblázatok létrehozásában. Akár CSV fájlokat is importálhat abban a párbeszédpanelen.

Use <kbd>Ctrl + Space</kbd> inside a Markdown table to automatically format it.
:::

## Idézetek

```markdown
> Blockquotes are very handy in email to emulate reply text.
> This line is part of the same quote.

Quote break.

> This is a very long line that will still be quoted properly when it wraps. Oh boy let's keep writing to make sure this is long enough to actually wrap for everyone. Oh, you can _put_ **Markdown** into a blockquote.
```

::: tip
You can tell QOwnNotes to fully highlight blockquotes or just the blockquote character in the _Editor settings_

Használhatja a [parancsikont](./shortcuts.md) <kbd>Ctrl + Shift + B</kbd> a szöveg blokk idézetként történő megjelölésére.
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

## Vízszintes vonal

Három módon lehet vízszintes szabályt kapni: kötőjel, csillag vagy aláhúzás.

<!-- prettier-ignore -->
```markdown
Three or more...

Hyphens

---

Asterisks

***

Underscores

___
```

## Sortörések

- Egy bekezdést több sorra is bonthat a könnyebb szerkesztés érdekében, de ezek továbbra is egyetlen bekezdésként jelennek meg törés nélkül.
- Kényszeríthet sortörést a bekezdésen belül, ha egy sort két szóközzel fejez be.
- Külön bekezdést készíthet úgy, hogy üres sorokkal határolja el.

::: tip
Két szóközt és egy újsort írhat be a <kbd>⇧ Shift</kbd> + <kbd>Return</kbd> billentyűkombinációval.
:::

```markdown
Here's a line for us to start with.

This line is separated from the one above by two newlines, so it will be a _separate paragraph_.

This line also begins a separate paragraph, but...  
This line is only separated by two trailing spaces and a single newline, so it's a separate line in the _same paragraph_.
```

::: tip
A szóközöket a szerkesztő alapértelmezés szerint kiemeli.
:::

## Hozzászólások

A jegyzet nem jelenik meg az előnézetben.

```markdown
[comment]: # "This comment will not appear in the preview"

<!-- HTML comments are also hidden -->
```

::: tip
A jegyzetek vezető html megjegyzésblokkja az automatikus jegyzetfájl-generálás során sem kerül figyelembe.
:::

## Jelölőnégyzet -listák

Létrehozhat egyszerű todo listákat jelölőnégyzet listákkal.

```markdown
- [x] done
- [ ] todo
```

::: tip
Press <kbd>Alt</kbd> + <kbd>L</kbd> in the note editor to insert a checkbox list item. You can check/un-check checkboxes in the preview.
:::

## Frontmatter

A QOwnNotes alkalmazásban frontmatterrel (pl. YAML) adhat további meta-információkat. **nem jelenik meg az előnézetben**, és **nem zavarja az automatikus jegyzetfájlnév előállítását**.

```markdown
---
title: Some name
description: Some description
---

# Note headline starts here

Some text
```

Ennek a példafájlnak a neve `Note headline starts here.md` lenne.

To edit simple YAML front matter, open **Window → Panels → Show Note properties panel**. Use **Add**, **Edit**, or **Remove** to change a property in the [Note properties panel](/panels/note-properties.html). The panel supports text, decimal numbers, booleans (`true` or `false`), dates (`YYYY-MM-DD`), and lists of these values. Choose **List** and use **Add item** to enter each value separately. Changes go into the Markdown source and can be undone in the note editor.

You can still edit the YAML directly in the note editor. If the panel encounters malformed YAML or other constructs, such as nested mappings, it leaves the front matter untouched.

To browse and filter multiple notes by their properties, see the [Saved property views panel](/panels/saved-property-views.html).
