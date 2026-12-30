# Markdown Cheatsheet

This Markdown cheatsheet is intended as a quick reference and showcase of the Markdown syntax in QOwnNotes.

## العناوين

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
**لوحة التنقل** تُظهر هيكل عناوينك.
:::

Alternatively, for H1 and H2, you can also use Setext headings:

```markdown
شكل بديل لعناوين المستوى الأول
==================================

شكل بديل لعناوين المستوى الثاني
------------------------------------
```

::: tip
بشكل افتراضي QOwnNotes ينشئ **اسم ملف الملاحظة** من **عنوان المستوى الأول** (h1).
:::

## التوكيد

<!-- prettier-ignore -->
```markdown
Emphasis, aka italics, with *asterisks* or _underscores_.

Strong emphasis, aka bold, with **asterisks** or __underscores__.

Combined emphasis with **asterisks and _underscores_**.
```

::: tip
يمكنك استخدام [الاختصار](./shortcuts.md) <kbd>Ctrl + B</kbd> لجعل النص عريضًا وأيضا <kbd>Ctrl + I</kbd> لجعله مائلًا.
:::

## التسطير

There also is an optional setting to enable underline rendering in the _Preview settings_.

```markdown
_مسطر_
```

::: tip
يمكنك استخدام [الاختصار](./shortcuts.md) <kbd>Ctrl + U</kbd> لتسطير نص.
:::

## الشطب

```markdown
~~مشطوب~~
```

::: tip
يمكنك استخدام [الاختصار](./shortcuts.md) <kbd>Alt + Shift + S</kbd> لشطب نص.
:::

## القوائم

توجد طرق عديدة لإنشاء قوائم.

<!-- prettier-ignore -->
```markdown
1. العنصر الأول في قائمة مرقمة
2. Another item

- Unordered sub-list.

1. Actual numbers don't matter, just that it's a number
1. وعنصر آخر.

* Unordered list can use asterisks

- Or minuses

+ Or pluses
```

::: tip
إذا ضغطت <kbd>Enter</kbd> في نهاية قائمة، سيتم إنشاء عنصر قائمة جديد.
:::

## الروابط

أكثر استخدام الروابط للإشارة إلى صفحات ويب أو إلى ملاحظات أخرى. وتُعرَّف الروابط بأكثر من طريقة.

### الروابط الخارجية

```markdown
[أنا رابط مُعرَّف في مكاني](https://www.google.com)

[أنا رابط مُعرَّف في مكاني ولي عنوان](https://www.google.com "الصفحة الرئيسية لـGoogle")

[يمكنك استخدام الأرقام لتعريف الروابط بأسلوب المراجع][1]

الروابط المجردة والروابط المحاطة بأقواس زاويّة ستُحوّل آليًا إلى روابط في المعاينة.
http://www.example.com أو <http://www.example.com>

[1]: https://www.qownnotes.org
```

### الروابط الداخلية

You can link to other notes or attachments like this:

```markdown
[هذا رابط لملف ملاحظة اسمه Journal.md](Journal.md)

<Journal.md> يعمل أيضا.
```

::: tip
يمكنك استخدام [الاختصار](./shortcuts.md) <kbd>Ctrl + L</kbd> **لإنشاء روابط إلى صفحات ويب أو إلى ملاحظات أخرى**.

اضغط <kbd>Ctrl + Shift + X</kbd> لإظهار حوار يساعدك في **إدراج مرفق** في الملاحظة.

يمكنك ضغط <kbd>Ctrl + Space</kbd> والمؤشر على رابط في محرر الملاحظات لفتحه.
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

### الإشارات المرجعية

الإشارات المرجعية المستخدمة في [إضافة المتصفح رفيقة ويب QOwnNotes](./browser-extension.md) تستخدم روابط في قوائم.

```markdown
- [اسم صفحة الوب](https://www.example.com) #وسم١ #وسم٢ شيء من الوصف والوسوم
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

## الصور

يمكن تضمين الصور في QOwnNotes. وستظهر في المعاينة.

```markdown
![نص بديل](media/my-image.jpg)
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
استخدم [الاختصار](./shortcuts.md) <kbd>Ctrl + Shift + I</kbd> لإدراج صورة في الملاحظة. يمكن أن تكون الصورة أيضا في الحافظة؛ سيكتشفها الحوار ويظهر معاينة لها.

يمكنك أيضا لصق الصورة من الحافظة مباشرةً في الملاحظة بالاختصار <kbd>Ctrl + Shift + V</kbd>.
:::

::: warning
Info Image links with a title are not supported:

```markdown
![alt text](media/my-image.jpg "Title not supported")
```

:::

## الأكواد المضمّنة وكتل الأكواد

```markdown
`الأكواد` المضمّنة في السطر حولها `فاصلة عُليا مائلة` (زر `ذ` في تخطيط لوحة المفاتيح الإنجليزي الشائع، أو `Shift + ع` في التخطيط العربي الشائع).
```

::: tip
يمكنك استخدام [الاختصار](./shortcuts.md) <kbd>Ctrl + Shift + C</kbd> على نص محدد، أو مجرد داخل نص، لجعله كود مضمّن.
:::

كتل الأكواد إما أن تكون مُسوّرة بسطرين كلٍ منهما به ثلاث فاصلات عُليا مائلة، وإما أن تكون سطورها مبدوءة بأربع مسافات.

### سور المسافات الأربعة

أضف أربع مسافات في بداية كل سطر من سطور كودك لتنسيقه ككتلة كود.

```markdown
    <div dir="ltr">s = "كود بمسافات بادئة"
    print s</div>
```

### سور الفاصلات العليا المائلة

يمكنك أيضا استخدام ثلاث فاصلات عليا مائلة لإنشاء كتلة كود.
````markdown
```
الكود يأتي هنا
الكود يأتي هنا
```
````

::: tip
يمكنك استخدام [الاختصار](./shortcuts.md) <kbd>Ctrl + Shift + C</kbd> على
عدد من السطور المحددة أو في سطر فارغ لإنشاء كتلة كود.
:::

### سور الفاصلات مع تلوين الأكواد

يوجد كذلك شيء من التلوين النحوي لكتل الأكواد في QOwnNotes.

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

يمكنك أيضا استخدام ماركداون داخل خلايا الجداول.

| Markdown | Less      | Pretty     |
| -------- | --------- | ---------- |
| _Still_  | `renders` | **nicely** |
| 1        | 2         | 3          |
````

::: tip
اضغط <kbd>Alt + Shift + T</kbd> لإظهار حوار يساعدك في إنشاء الجداول. يمكنك حتى استيراد ملفات CSV في ذلك الحوار.

Use <kbd>Ctrl + Space</kbd> inside a Markdown table to automatically format it.
:::

## كتل الاقتباس

```markdown
> كتل الاقتباس مفيدة جدا في رسائل البريد الإلكتروني لمحاكاة الرد على نص.
> هذا السطر جزء من نفس الاقتباس.

كسر الاقتباس.

> هذا سطر طويل جدا ولكنه سيُنسّق بشكل سليم كاقتباس عندما يلف إلى السطر التالي. ياه يا فتى، لنستمر في الكتابة حتى نضمن أن هذا بالطول الكافي لكي يلف فعلا عند الجميع. Oh, you can _put_ **Markdown** into a blockquote.
```

::: tip
You can tell QOwnNotes to fully highlight blockquotes or just the blockquote character in the _Editor settings_

يمكنك استخدام [الاختصار](./shortcuts.md) <kbd>Ctrl + Shift + B</kbd> لجعل النص المحدد كتلة اقتباس.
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

## مسطرة أفقية

توجد ثلاث طرق للحصول على مسطرة أفقية: الشَرطات، والشرطات السفلية، والنجوم.

<!-- prettier-ignore -->
```markdown
ثلاث أو أكثر...

Hyphens

---

Asterisks

***

Underscores

___
```

## فصل السطور

- يمكنك فصل فقرة إلى أكثر من سطر واحد لتسهيل التحرير، ستظل هذه السطور تُعرض في المعاينة كفقرة واحدة بلا فواصل.
- يمكن فرض سطر جديد داخل فقرة بإنهاء السطر بمسافتين.
- يمكنك إنشاء فقرة مستقلة بفصلها عما قبلها وبعدها بسطر فارغ.

::: tip
يمكنك إضافة مسافتين وسطر جديد بالاختصار <kbd>⇧ Shift</kbd> + <kbd>Enter</kbd>.
:::

```markdown
إليك سطر لنبدأ به.

This line is separated from the one above by two newlines, so it will be a _separate paragraph_.

This line also begins a separate paragraph, but...  
This line is only separated by two trailing spaces and a single newline, so it's a separate line in the _same paragraph_.
```

::: tip
يظلّل المحرر بشكل افتراضي المسافات التي في آخر السطر.
:::

## التعليقات

لا تظهر التعليقات في المعاينة.

```markdown
[comment]: # "This comment will not appear in the preview"

<!-- HTML comments are also hidden -->
```

::: tip
سيتم كذلك تجاهل أي تعليق HTML في بداية الملاحظة عند توليد اسم ملف الملاحظة آليًا.
:::

## قوائم مربعات الاختيار

يمكنك إنشاء قوائم مهام بسيطة باستخدام قوائم مربعات الاختيار.

```markdown
- [x] تم
- [ ] افعل
```

::: tip
Press <kbd>Alt</kbd> + <kbd>L</kbd> in the note editor to insert a checkbox list item. You can check/un-check checkboxes in the preview.
:::

## التمهيد (Frontmatter)

في QOwnNotes، يمكنك استخدام تمهيد (مثلا YAML) لإضافة بعض المعلومات الوصفية الإضافية. هذه المعلومات **لن تظهر في المعاينة** وكذلك **لن تعيق التوليد الآلي لاسم ملف الملاحظة**.

```markdown
---
title: اسمٌ ما
description: شيءٌ من الوصف
---

# العنوان الرئيسي للملاحظة يبدأ هنا

شيءٌ من النص
```

اسم ملف الملاحظة في هذا المثال سيكون `العنوان الرئيسي للملاحظة يبدأ هنا.md`.

To edit simple YAML front matter, open **Window → Panels → Show Note properties panel**. Use **Add**, **Edit**, or **Remove** to change a property in the [Note properties panel](/panels/note-properties.html). The panel supports text, decimal numbers, booleans (`true` or `false`), dates (`YYYY-MM-DD`), and lists of these values. Choose **List** and use **Add item** to enter each value separately. Changes go into the Markdown source and can be undone in the note editor.

You can still edit the YAML directly in the note editor. If the panel encounters malformed YAML or other constructs, such as nested mappings, it leaves the front matter untouched.

To browse and filter multiple notes by their properties, see the [Saved property views panel](/panels/saved-property-views.html).
