# Note preview

**Note preview** displays the rendered version of the active Markdown note.
It shows formatted headings, tables, links, and images instead of the markup.

![Rendered Note preview beside the same note's Markdown source](/screenshots/panels/note-preview.webp)

Use the preview to check how a note reads before sharing it, or put it in the
center of a workspace to read without showing the editor. To change the Markdown
source, use [Note edit](note-edit.md).

## Previewing a linked note

In the editor or the Markdown preview, hold **Ctrl** (**Cmd** on macOS) and
point at a link to another indexed note. After a short delay, a popup shows
the note title and a formatted excerpt. This is on by default. To turn it off,
uncheck **Show note link previews** in **Settings → Preview**.

With wiki-style links enabled, hovering over `[[Project#Next steps]]` shows
the **Next steps** heading and the start of that section. If the heading can't
be found, no excerpt is shown. External links, attachments, and encrypted
notes aren't previewed.

Release the key, move off the link, press **Esc**, or switch notes or tabs to
dismiss the popup. The preview doesn't open a tab or load remote content.
Clicking links still works as usual.
