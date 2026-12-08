# Saved property views

The **Saved property views** panel shows reusable tables of notes from the
current note folder, including its indexed subfolders. You can choose which
[note properties](note-properties.md) to show as columns, filter by their values,
and set a sort order. Open it from **Window → Panels → Show Saved property views
panel**. It docks on the left by default unless your saved layout places it
elsewhere.

![Saved property views panel showing three draft notes sorted by priority, with status and review dates](/screenshots/panels/saved-property-views.webp)

To create the **Draft notes** view shown above, first add `status`, `priority`,
and `review-date` properties to a few notes using the Note properties panel.
Use `draft` for the status of the notes you want to include, and numbers for
priority so the view sorts them numerically.

1. Click **New** and enter `Draft notes` as the name.
2. Check the `status`, `priority`, and `review-date` columns. Drag them to change their order.
3. Sort by `priority` and leave **Descending** unchecked.
4. Click **Add filter** and set `status` to **Equals**, **Text**, `draft`.
5. Click **Save**.

Use the dropdown to switch views. Double-click a row or select it and press
**Enter** to open the note. **Edit** changes the selected view; **Delete** removes
the view without deleting any notes.

To change a value without opening the note, select its property cell and press
**F2**, click **Edit property**, or choose **Edit property** from the cell's context
menu. You can edit existing text, number, boolean, date, and list values. For
lists, you can add, edit, remove, and reorder individual items. Use the
[Note properties panel](note-properties.md) to add a missing property, rename
one, or change its type.

Saving changes the note's YAML front matter, not the view definition. The row
may move or disappear if the new value changes its sort position or no longer
matches the filters. Cancel leaves the note unchanged. Read-only notes and notes
with unsaved changes cannot be edited from a view.

All filters must match. Text equality is case-sensitive; **Contains** ignores
case. Numbers and dates are compared by value, and missing values sort last.
Encrypted notes are excluded, and unsupported front matter does not match
property filters.

View definitions are stored in the note folder's `notes.sqlite`, not in the
notes. If you sync that database and two copies disagree about a view, QOwnNotes
keeps the conflicted database copy rather than choosing a version. Update all
QOwnNotes desktop installations that sync the folder before relying on this
protection; older versions only merge tags.
