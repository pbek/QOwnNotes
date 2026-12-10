# Desktop screenshots

Capture QOwnNotes using your current KDE Plasma desktop theme, fonts, icons,
and window decorations:

```bash
just screenshots
```

Requires Python 3, Spectacle, kdotool, `cwebp` (from libwebp), and a running
Plasma 6 session. Build the application first with `just nix-build`; the command
refuses to capture a binary whose version differs from `src/version.h` (override
with `--any-version`). No virtual desktop or artificial theme is used. Keep the
desktop unlocked and avoid typing or switching focus during capture.
The demo windows briefly take focus; the previously active window is restored
afterwards.

When started from a terminal without Plasma's session variables (for example a
terminal multiplexer, IDE, or SSH session on the same machine), the command reads
the missing display variables such as `KDE_SESSION_VERSION` and `WAYLAND_DISPLAY`
from the systemd user session that Plasma exports them to. Variables you have
already set are not changed.

Screenshots are saved as lossless WebP under `build-screenshots/<timestamp>/`,
with window decorations and transparent shadows but without the mouse pointer.
Existing images are not overwritten.
The requested window size is in logical desktop pixels; Plasma can constrain it
to the available screen area, and display scaling affects image dimensions.

```bash
just screenshots --presets minimal --width 1440 --height 960
just screenshots --presets full preview-only --output /tmp/opencode/demo-shots
just screenshots --binary /path/to/QOwnNotes --settle 8
just screenshots --presets subfolders darkmode
just screenshots --overview
just screenshots --panels
just screenshots --layout-previews
```

Available presets: `minimal`, `full`, `preview-only`, `full-vertical`, `1col`,
`subfolders`, `darkmode`, `note-relations`, `distraction-free`, `search-all-notes`,
`search-current-note`, `other-workspace`, `russian`, `diff`, `scripting`, `local-script`, `note-folders`,
`portable`, `encrypted`, `encrypted-unlocked`, `export-print`, `todo`, `trash`,
`versioning`, `nextcloud-deck`, `document-overview`, `backlinks`, `latex-math`,
`note-embeds`.
By default, `minimal`, `full`, `preview-only`, `subfolders`, and `darkmode` are
captured. The layouts come from the application's built-in layout presets, with
a larger preview so the rendered Markdown is readable: 560 logical pixels wide
in the `full`, `subfolders`, and `darkmode` screenshots and 400 pixels high above
the editor in `full-vertical`. The note relations scene replaces the preview with
a 640-pixel graph and linked demo notes. Full also includes a narrow document
overview minimap at its 80-pixel minimum between the editor and preview; it is hidden only for the graph
scene. The built-in Full preset includes it for newly selected layouts, without
changing existing saved workspaces. `preview-only` gets a 400-pixel-wide
left column with 60 pixels of height for the note tag buttons; both grow with
your Plasma font size (for example 560×84 with a 14 pt font), since larger fonts
make the buttons larger. The app's first-run limit that caps the note tags panel
at 40 pixels is skipped in every scene. `1col` is captured as a narrow window
(at most 640 pixels wide). Edit `scripts/screenshot-notes/` to curate the other
scenes. Preview sizes and tag colors are defined at the top of
`scripts/screenshots.py`.

All demo profiles have five colored tags with real note assignments, including
the `Workspace` sub-tag shown below the expanded `Projects` tag. Light mode uses
soft pastel rows behind dark text; dark mode uses separate, muted deep tones
behind light text. The subfolder and dark mode scenes
organize the notes under `Personal`, `Projects/Small adventures`, and
`Resources/Reading`, with the folder tree expanded. Dark mode uses the app's
built-in dark palette, editor scheme, and light icons for readability; it does
not switch your desktop's color scheme. Window decorations remain those of your
current Plasma desktop.

## Refreshing the website overview

`just screenshots --overview` captures **all twenty-seven scenes**
from the [overview carousel](https://www.qownnotes.org/getting-started/overview.html),
using website filenames in a new output directory. Capture and publishing do
not change the carousel component.
The overview capture also writes [panel screenshots](#refreshing-the-panel-documentation)
into `panels/` and all five built-in layout previews into
`layout-previews/`, using the actual presets rather than the carousel's adjusted
panel sizes. These app resources remain PNG for compatibility with Qt builds
without the WebP image plugin. Use `just screenshots --layout-previews` to capture
only these images; this mode does not require `cwebp`.

| Scene                                        | Preset                | Website filename                           |
| -------------------------------------------- | --------------------- | ------------------------------------------ |
| Colored tags, subfolders, editor and preview | `subfolders`          | `screenshot.webp`                          |
| Minimal layout                               | `minimal`             | `screenshot-minimal.webp`                  |
| Preview above the editor, colored tags       | `full-vertical`       | `screenshot-vertical.webp`                 |
| Linked notes and relations graph             | `note-relations`      | `screenshot-note-relations.webp`           |
| Long note and document overview minimap      | `document-overview`   | `screenshot-document-overview.webp`        |
| Incoming links in the Backlinks tab          | `backlinks`           | `screenshot-backlinks.webp`                |
| Narrow one-column layout                     | `1col`                | `screenshot-1col.webp`                     |
| Dark mode, colored tags and subfolders       | `darkmode`            | `screenshot-darkmode.webp`                 |
| Distraction-free editing                     | `distraction-free`    | `screenshot-distraction-free-mode.webp`    |
| Current desktop icon theme                   | `full`                | `screenshot-freedesktop-theme.webp`        |
| Second workspace, selected in the toolbar    | `other-workspace`     | `screenshot-other-workspace.webp`          |
| Script settings of a demo script             | `scripting`           | `screenshot-qml.webp`                      |
| Russian user interface, notes and tags       | `russian`             | `screenshot-russian.webp`                  |
| Search across all notes                      | `search-all-notes`    | `screenshot-search-in-all-notes.webp`      |
| Search in the current note                   | `search-current-note` | `screenshot-search-in-current-note.webp`   |
| Several note folders in the settings         | `note-folders`        | `screenshot-settings-note-folders.webp`    |
| Diff dialog after an external note change    | `diff`                | `screenshot-diff.webp`                     |
| Temporary portable installation              | `portable`            | `screenshot-portable-mode.webp`            |
| Encrypted note, locked                       | `encrypted`           | `screenshot-encrypted-note.webp`           |
| Editing an encrypted note                    | `encrypted-unlocked`  | `screenshot-encrypted-note-decrypted.webp` |
| PDF export preview                           | `export-print`        | `screenshot-export-print.webp`             |
| CalDAV tasks                                 | `todo`                | `screenshot-todo.webp`                     |
| Nextcloud trash                              | `trash`               | `screenshot-trash.webp`                    |
| Nextcloud note versions                      | `versioning`          | `screenshot-versioning.webp`               |
| Nextcloud Deck cards with tags and Markdown  | `nextcloud-deck`      | `screenshot-nextcloud-deck.webp`           |
| LaTeX highlighting and offline math preview  | `latex-math`          | `screenshot-latex-math.webp`               |
| Whole-note and heading-section embeds        | `note-embeds`         | `screenshot-note-embeds.webp`              |

How the newer scenes are set up, all inside the temporary profile:

- `latex-math` puts the editor and preview side by side with inline, single-line
  display, and multiline equations, as well as literal dollars and a formula
  that falls back to source. Use `just screenshots --presets latex-math` to
  capture it on its own.
- `note-embeds` shows the **Weekly review** Markdown and preview side by side,
  with a whole-note embed and a heading-section embed. Capture it on its own
  with `just screenshots --presets note-embeds`.
- `document-overview` creates a long, structured note and scrolls into its middle
  so the minimap highlights the visible portion. `backlinks` creates three notes
  linking to a heading in the selected note, then selects the populated Backlinks
  tab in Navigation. Both work in local and VM captures.
- `other-workspace` has two workspaces, `Reading` (the preview-only layout, active)
  and `Writing`, so the workspace selector in the toolbar shows a non-default
  workspace.
- `search-all-notes` and `search-current-note` install a small helper script that
  selects a word in the current note and triggers _Find note_ (`place`) or _Find
  in note_ (`idea`), which search for the selected text.
- `scripting` installs a copy of `scripts/screenshot-scripts/daily-journal.qml` and
  opens the script settings. `note-folders` adds the `Work` and `Journal` note
  folders and opens the note folder settings. Both capture the settings dialog at
  its own size; KWin draws no shadow around it, so its margin is transparent.
- `russian` uses the Russian interface translation with the notes from
  `scripts/screenshot-notes-ru/`, Russian tag names, and spell checking turned off.
- `diff` changes the copy of the selected note on disk while the app is active,
  with notifications for all external changes enabled, and captures the dialog.

The app's disk database (`QOwnNotes.sqlite`) is only created for scenes with demo
scripts, note folders or cloud connections; the app adds all other tables on startup.

The capture command does not modify website assets or remove any carousel entries.
`overview-coverage.json` lists every screenshot referenced by the carousel and
whether it is automated.

### Publishing reviewed screenshots

1. Capture: `just screenshots --overview`
2. Review the images in the new `build-screenshots/<timestamp>/` directory and
   delete any you don't want to publish. Deleted scenes keep their current
   website image.
3. Publish:

   ```bash
   just screenshots-publish                                    # latest overview capture
   just screenshots-publish build-screenshots/<timestamp>      # a specific capture
   ```

Publishing copies the known carousel filenames from the table above into
both `webpage/src/.vuepress/public/screenshots/` (website carousel) and
`screenshots/` (README and AppStream metadata), which are kept identical.
It copies panel screenshots into the `panels/` subdirectory of both trees; the
website build uses the tracked copies from `screenshots/panels/`. All
images are checked for the expected format (WebP for screenshots, PNG for
built-in layout previews) before anything is replaced, and unchanged images are
skipped. Review the result with `git diff --stat` and commit it.
Known images in `layout-previews/` are also copied into `src/images/layouts/`, for
the welcome screen and layout preset dialog. PNG alpha is preserved byte-for-byte;
no background color is added. To publish a previews-only capture, pass its directory
explicitly to `just screenshots-publish`. Older overview captures without this
subdirectory leave the built-in previews unchanged.

## Refreshing the local script dialog screenshot

```bash
just screenshots --presets local-script
just screenshots-publish build-screenshots/<timestamp>
```

The preset opens the real **Create a local script** dialog in a temporary
profile and selects **Add properties to new notes** without saving or enabling
a script. Review `screenshot-local-script.webp` before publishing. The scripting
guide and blog post share this image; it isn't part of the overview carousel.

## Portable, encryption, PDF and cloud fixtures

```bash
just screenshots --presets portable encrypted encrypted-unlocked export-print
just screenshots --presets todo trash versioning nextcloud-deck
```

- `portable` copies a native Linux ELF executable into a temporary installation,
  seeds its adjacent `Data/PBE/` settings and `Data/Demo notes/`, and runs it with `--portable`. For a Nix
  wrapper, its native `.<binary-name>-wrapped` payload is copied instead, preserving
  the wrapper's Qt plugin, QML import and desktop resource paths so icons still render. AppImages
  and shell launchers are not supported for this scene. The real binary's adjacent
  settings directory is never used. The scene shows the app with a portable-mode
  demo note rather than reproducing the old Windows Explorer image.
- `encrypted` and `encrypted-unlocked` invoke the real encryption action, fill
  its password dialog with a disposable demo password, and show either ciphertext
  or the decrypted editor. No personal password or encrypted note is used.
- `export-print` renders the demo note in Qt's print-preview dialog using only the
  PDF paint engine and a temporary output path. It does not open a native printer
  selection dialog or send anything to a printer.
- `todo`, `trash`, `versioning`, and `nextcloud-deck` start a read-only Python HTTP
  fixture server bound to `127.0.0.1` on a dynamically assigned port. It serves
  CalDAV VTODO data and Nextcloud API responses with three tasks, trashed notes,
  versions or Deck cards. Deck cards include colored tags and Markdown descriptions.
  The dialogs load these responses through the application's normal services;
  the first item is selected to showcase its description or preview.
- Cloud fixtures use a dummy `demo` account with an empty password, so no system
  credentials are needed. In every marked screenshot profile the app keeps generated
  service tokens in temporary settings instead of writing to the desktop keychain.
  Cloud settings overrides preserve the demo calendar selections through legacy
  database migrations. Their HTTP proxy points at the same local server,
  which rejects external origins and HTTPS tunnels and never forwards requests.
  Server writes are unsupported. The server is stopped when the scene exits.

These scenes require a build containing `src/services/screenshotscenario.cpp`.
The helper checks that both the settings and notes belong to the marked temporary
profile before automating anything. Capture waits for the helper's readiness file
instead of photographing a loading overlay; an older binary fails with a rebuild
message even if its release version is identical.

## Refreshing the panel documentation

The website's [Panels section](https://www.qownnotes.org/panels/) has a guide
and screenshot for every built-in dock panel, plus a separate capture for Note
tree mode. Capture just those images with:

```bash
just screenshots --panels
# Or refresh a single panel:
just screenshots --presets panel-saved-property-views
just screenshots-publish build-screenshots/<timestamp>
```

Review the captures before publishing. The images go into `panels/` under the
capture directory, with filenames matching the guide pages. The script reuses
the standard demo notes and builds on them with fixtures such as multiple note
folders, a graph of linked notes, front matter, and a script-provided dashboard.
The Saved property views capture seeds a `Draft notes` view in the demo
folder's `notes.sqlite`, using front matter to filter by status and sort by priority.
The app's guarded screenshot helper makes the target panel visible and gives it
a title while keeping the open note in view.

When adding a built-in panel, register its dock object name and fixture in
`PANELS` in `scripts/screenshots.py`, then add its guide and sidebar entry.

## Capturing in an isolated NixOS VM

On an x86_64 Linux host with Nix and read/write access to `/dev/kvm`:

```bash
just screenshots-vm
# Or use the same fixed Plasma theme to refresh just the panel images:
QON_SCREENSHOT_MODE=panels just screenshots-vm
# Or refresh selected panel images:
QON_SCREENSHOT_MODE="panel-subfolders panel-note-tree" just screenshots-vm
```

This boots a disposable QEMU VM with Plasma 6 Wayland, stock Breeze Light,
Noto Sans 10 pt, a 1920×1200 virtual screen at 1× scaling, and the application's
KDE build from the same pinned nixpkgs. It runs the existing overview capture
script inside the guest, then copies the carousel and panel WebPs, the five PNGs in
`layout-previews/`, and the coverage manifests
into a new `build-screenshots/<timestamp>-vm/` directory. `vm-info.json` records
the guest configuration. Review the images and publish with the usual recipe:

```bash
just screenshots-publish build-screenshots/<timestamp>-vm
```

No host desktop, display session, GPU passthrough, personal configuration or server
credentials are needed. KWin uses software OpenGL rendering with llvmpipe and legacy
virtio modesetting (QPainter did not produce Spectacle images in testing). The guest has 4 virtual CPUs
and 4 GiB RAM; its external network access is restricted, and cloud scenes use the
same guest-local demo API. Unlike desktop capture, the images use the VM's fixed
appearance rather than your host theme. The first build downloads the Plasma
closure and may build QOwnNotes; later runs reuse those dependencies.
With dependencies cached, the original 23-scene run took about ten minutes in testing.

The `just` recipe supplies a fresh run identifier so each invocation actually boots
the VM and captures new images, instead of returning a cached test result. It does
not overwrite the application's `result` link or publish any images automatically.
The capture log path is printed after a successful run. To keep failed Nix build
directories for diagnosis, use `just screenshots-vm --keep-failed`.

For interactive debugging:

```bash
just screenshots-vm-interactive
```

At the Python driver prompt, `start_all()` boots the guest and `test_script()` runs
the capture. The normal recipe is headless; the interactive driver opens a VM window.
The VM definition lives in `tests/vm/screenshots.nix` and is exposed as
`checks.x86_64-linux.screenshots` in `flake.nix`.

## Isolation and testing

Each capture uses temporary settings, data, cache, copies of the demo notes and
scripts, and a generated SQLite database containing only demo tags and their note
assignments, plus, where a scene needs them, demo scripts, note folders and cloud connections.
Only desktop appearance settings are copied from your configuration. Personal
QOwnNotes settings, credentials, and notes are not copied or modified. Tracking
and automatic update dialogs are disabled in the demo profile, and the demo app
uses an unreachable local proxy (or the non-forwarding demo proxy for cloud scenes),
so it cannot reach external servers. Temporary profiles
are removed when the command exits.

If the app does not match Plasma's theme, its Qt version may differ from the
desktop's and prevent the Plasma platform theme plugin from loading. The
`nix-build-system` recipe uses the running system's nixpkgs for that case.

Profile generation can be tested without a desktop:

```bash
python3 -m unittest discover -s scripts -p 'test_screenshots.py'
```
