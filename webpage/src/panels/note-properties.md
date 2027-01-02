# Note properties

The **Note properties** panel reads and edits simple YAML front matter at the
top of the current note. Use the table to add, change, or remove metadata such as
a draft status, review date, or list of topics.

![Note properties panel showing text, number, boolean, date, and list values](/screenshots/panels/note-properties.webp)

When adding or renaming a property, type a new **Name**, start typing to
autocomplete a name used in the current note folder, or pick one from the dropdown.

For a **List** property, use **Add item** to create an entry. Select an entry to
change its type or value, remove it, or move it up or down. Text entries can
contain commas and quotes without any YAML escaping. The entries of a list named
`aliases` are suggested as other names of the note when you
[insert a wiki link](../getting-started/markdown.md#wiki-link-aliases).

Unlike [Note tags](note-tags.md), these properties are stored in the Markdown
file itself. The panel does not edit encrypted notes or unsupported YAML
structures. See [YAML front matter](../getting-started/markdown.md#frontmatter)
for the supported types and syntax.
