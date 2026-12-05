---
title: Note properties and saved property views
description: Edit YAML front matter in QOwnNotes and turn note properties into reusable tables with your own columns, filters, and sorting.
image: /screenshots/panels/saved-property-views.webp
date: 2026-12-05
order: 20261205000000
---

# Note properties and saved property views

<BlogDate v-bind:fm="$frontmatter" />

Which drafts are ready for review? What should you read next? If you already
keep a status, date, or priority in your notes, QOwnNotes can now use those
details to answer questions like these. **Note properties**, introduced in
**26.12.3**, lets you edit those values without writing YAML by hand. **Saved
property views**, added in **26.12.4**, turns them into tables you can come back
to as your notes change.

## Edit properties without touching the note body

Open **Window → Panels → Show Note properties panel** to see the current note's
YAML front matter in a table. You can add, rename, edit, or remove text,
numbers, booleans, dates, and simple lists. Pick a review date from the calendar
or set a yes/no flag from a dropdown instead of looking up YAML syntax.

![Note properties panel showing text, number, boolean, date, and list values](/screenshots/panels/note-properties.webp)

Opening the panel doesn't rewrite anything. When you save or remove a
property, QOwnNotes leaves the note body and unrelated YAML alone, and you can
undo the change in the note editor. If the front matter is malformed or uses
unsupported YAML, the panel leaves it untouched so you can edit the source
directly.

## Turn those properties into a draft queue

Open **Window → Panels → Show Saved property views panel** to create a named
table for the current note folder, including its indexed subfolders. Choose
which properties appear as columns, filter the rows by their values, and pick
a sort order. Double-click a row or press **Enter** to open the note.

![Saved property views panel showing three draft notes sorted by priority, with status and review dates](/screenshots/panels/saved-property-views.webp)

To build the **Draft notes** view shown here, give a few notes a `status` of
`draft`, a numeric `priority`, and a `review-date`. Create a view with those
three columns, filter for `status` equal to `draft`, and sort by `priority`.
When you change a note's status, it no longer matches the view. The same idea
works for a reading list: filter for `status` equal to `unread` and sort by
`author`.

The properties stay in your Markdown files. Only the view definitions are
stored in the note folder's `notes.sqlite`, so deleting a view doesn't delete
any notes or properties.

For more details, see the [Note properties guide](/panels/note-properties.md)
and the [Saved property views guide](/panels/saved-property-views.md). Both
panels grew out of [issue #3869](https://github.com/pbek/QOwnNotes/issues/3869).
