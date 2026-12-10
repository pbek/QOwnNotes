---
title: Embed whole notes or just the section you need
description: Build a weekly review from live notes and heading sections without copying their content, starting in QOwnNotes 26.12.6.
image: /screenshots/screenshot-note-embeds.webp
date: 2026-12-10
order: 20261210000000
---

# Embed whole notes or just the section you need

<BlogDate v-bind:fm="$frontmatter" />

A weekly review is more useful when it shows your priorities and next steps
right where you need them. Starting in **QOwnNotes 26.12.6**, you can bring
content from another note into the Markdown preview without copying it.

![A weekly review showing the Markdown for two embeds alongside the rendered whole note and Next steps section](/screenshots/screenshot-note-embeds.webp)

In this example, **Weekly review** pulls in the whole **Weekly priorities**
note, but only the **Next steps** section of **Website redesign**. The project’s
background and later work stay in the source note, out of the way of the review.

```markdown
![[Weekly priorities]]

![[Website redesign#Next steps]]
```

The `!` is what makes the difference. `[[Website redesign#Next steps]]` is a link
you follow; `![[Website redesign#Next steps]]` shows the section in the preview.
Use a separate line for each embed. The editor still shows only the markup,
and the preview reflects changes to the source. To edit the embedded text,
click the source link at the top of its card.

To try it, enable **wiki-style link support** under **Settings → Editor**,
then choose **Insert → Insert note embed…**. Pick a note, then choose **Entire
note** or a heading. For more examples, see the
[note embeds guide](/getting-started/markdown.md#note-embeds).
