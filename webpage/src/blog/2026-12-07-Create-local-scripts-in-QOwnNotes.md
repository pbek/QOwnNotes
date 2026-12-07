---
title: Create local scripts in QOwnNotes
description: Write, check, and edit QML scripts without leaving QOwnNotes. Start with an example that adds note properties or changes new note titles.
image: /screenshots/screenshot-local-script.webp
date: 2026-12-07
order: 20261207000000
---

# Create local scripts in QOwnNotes

<BlogDate v-bind:fm="$frontmatter" />

Do you set the same properties every time you start a draft? In QOwnNotes
**26.12.5**, you can automate that from the app itself. Go to **Settings →
Scripting → Add script → New script…** to open the new QML editor.

![The New Script dialog with the Add properties to new notes example selected](/screenshots/screenshot-local-script.webp)

## Start with a working example

Choose **Add properties to new notes** to give every new note a `status` of
`draft` and a `created` date, without overwriting either property if it already
exists. If you use a [saved property view](/panels/saved-property-views.md)
filtered to `status: draft`, new notes can now show up in your draft queue
without any extra typing.

There’s also an example that puts the current date in new note headings. Or
choose **Blank script** if you already have an idea of your own.

## Check it before you enable it

The editor has syntax highlighting and line numbers, and **Check syntax**
validates the source without running it. When you click **Create script**,
QOwnNotes saves it in your `local-scripts` folder and leaves it disabled.
Check its box in Scripting settings when you're ready, then create a note
to see what it does. You can return to **Edit source…** whenever you want
to make a change.

See the [scripting guide](/scripting/README.md#create-or-edit-a-local-script)
for the full workflow, or look up the
[note property methods](/scripting/classes.md#note-front-matter) to make the
example your own. The editor was introduced in
[#3882](https://github.com/pbek/QOwnNotes/issues/3882), and the property API
builds on [#3869](https://github.com/pbek/QOwnNotes/issues/3869).
