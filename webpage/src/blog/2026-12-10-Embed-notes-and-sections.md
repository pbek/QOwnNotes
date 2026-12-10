---
title: Embed whole notes or just the section you need
description: Build a weekly review from live notes and heading sections. In QOwnNotes 26.12.7, note embeds work by default without enabling wiki-style links.
image: /screenshots/screenshot-note-embeds.webp
date: 2026-12-10
order: 20261210000000
---

# Embed whole notes or just the section you need

<BlogDate v-bind:fm="$frontmatter" />

A weekly review is more useful when it shows your priorities and next steps
right where you need them. Note embeds bring content from another note into the
Markdown preview without copying it.

**New in QOwnNotes 26.12.7:** Note embeds are now enabled by default. They were
introduced in 26.12.6 and previously required wiki-style link support. You can
now use embeds without enabling regular wiki-style links, whose setting is
unchanged.

![A weekly review showing the Markdown for two embeds alongside the rendered whole note and Next steps section](/screenshots/screenshot-note-embeds.webp)

In this example, **Weekly review** pulls in the whole **Weekly priorities**
note, but only the **Next steps** section of **Website redesign**. The project’s
background and later work stay in the source note, out of the way of the review.

```markdown
![[Weekly priorities]]

![[Website redesign#Next steps]]
```

The `!` is what makes the difference. With wiki-style links enabled,
`[[Website redesign#Next steps]]` is a link you follow.
`![[Website redesign#Next steps]]` shows the section in the preview instead.
Use a separate line for each embed. The editor still shows only the markup,
and the preview reflects changes to the source. To edit the embedded text,
click the source link at the top of its card.

To try it, choose **Insert → Insert note embed…**. Pick a note, then choose
**Entire note** or a heading. To turn embeds off, uncheck
**Enable note embeds ![[note name]] in the preview** under **Settings → Editor**.
For more examples, see the
[note embeds guide](/getting-started/markdown.md#note-embeds).
