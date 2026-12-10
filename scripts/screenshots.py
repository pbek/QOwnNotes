#!/usr/bin/env python3
"""Capture isolated QOwnNotes demo windows on the current KDE Plasma desktop."""

import argparse
from contextlib import closing, ExitStack
from datetime import datetime
import json
import os
from pathlib import Path
import re
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import time

from screenshot_server import CALENDAR, demo_server


ROOT = Path(__file__).resolve().parent.parent
PRESETS = ("minimal", "full", "preview-only", "full-vertical", "1col")
LAYOUT_PREVIEWS = {preset: f"layout-previews/{preset}.png" for preset in PRESETS}
# Each panel has its own capture, with shared fixtures where applicable.
# Entries map a scene slug to (dock object name, fixture scenario).
PANELS = {
    "subfolders": ("noteSubFolderDockWidget", "subfolders"),
    "tags": ("taggingDockWidget", "full"),
    "note-search": ("noteSearchDockWidget", "search-all-notes"),
    "note-folder": ("noteFolderDockWidget", "note-folders"),
    "note-list": ("noteListDockWidget", "full"),
    "navigation": ("noteNavigationDockWidget", "full"),
    "note-edit": ("noteEditDockWidget", "full"),
    "note-tags": ("noteTagDockWidget", "full"),
    "note-preview": ("notePreviewDockWidget", "full"),
    "note-relations": ("noteGraphicsViewDockWidget", "note-relations"),
    "document-overview": ("documentOverviewDockWidget", "document-overview"),
    "note-properties": ("notePropertiesDockWidget", "full"),
    "saved-property-views": ("savedPropertyViewsDockWidget", "saved-property-views"),
    "log": ("logDockWidget", "full"),
    "scripting": ("scriptingDockWidget", "full"),
}
# Note tree mode is another view of the Note list, not a separate dock.
PANEL_SCENES = {**PANELS, "note-tree": ("noteListDockWidget", "subfolders")}
PANEL_CAPTURES = {f"panel-{slug}": f"panels/{slug}.webp" for slug in PANEL_SCENES}
SCENARIOS = {
    **{preset: preset for preset in PRESETS},
    "subfolders": "full",
    "darkmode": "full",
    "note-relations": "full",
    "document-overview": "full",
    "backlinks": "full",
    "distraction-free": "minimal",
    "search-all-notes": "full",
    "search-current-note": "full",
    "other-workspace": "preview-only",
    "russian": "full",
    "diff": "full",
    "scripting": "full",
    "local-script": "minimal",
    "note-folders": "full",
    "portable": "full",
    "encrypted": "full",
    "encrypted-unlocked": "full",
    "export-print": "full",
    "todo": "full",
    "trash": "full",
    "versioning": "full",
    "nextcloud-deck": "full",
    "latex-math": "full",
    "note-embeds": "full",
    **{f"panel-{slug}": "full-vertical" if slug == "note-edit" else "full" for slug in PANEL_SCENES},
}
# Website filenames are explicit so captures can be reviewed before publishing.
OVERVIEW = {
    "subfolders": "screenshot.webp",
    "minimal": "screenshot-minimal.webp",
    "full-vertical": "screenshot-vertical.webp",
    "note-relations": "screenshot-note-relations.webp",
    "document-overview": "screenshot-document-overview.webp",
    "backlinks": "screenshot-backlinks.webp",
    "1col": "screenshot-1col.webp",
    "darkmode": "screenshot-darkmode.webp",
    "distraction-free": "screenshot-distraction-free-mode.webp",
    "full": "screenshot-freedesktop-theme.webp",
    "other-workspace": "screenshot-other-workspace.webp",
    "scripting": "screenshot-qml.webp",
    "russian": "screenshot-russian.webp",
    "search-all-notes": "screenshot-search-in-all-notes.webp",
    "search-current-note": "screenshot-search-in-current-note.webp",
    "note-folders": "screenshot-settings-note-folders.webp",
    "diff": "screenshot-diff.webp",
    "portable": "screenshot-portable-mode.webp",
    "encrypted": "screenshot-encrypted-note.webp",
    "encrypted-unlocked": "screenshot-encrypted-note-decrypted.webp",
    "export-print": "screenshot-export-print.webp",
    "todo": "screenshot-todo.webp",
    "trash": "screenshot-trash.webp",
    "versioning": "screenshot-versioning.webp",
    "nextcloud-deck": "screenshot-nextcloud-deck.webp",
    "latex-math": "screenshot-latex-math.webp",
    "note-embeds": "screenshot-note-embeds.webp",
}
STARTUP_ACTIONS = {
    "distraction-free": "actionToggle_distraction_free_mode",
    "scripting": "actionScript_settings",
    "note-folders": "actionSet_Cloud_Folder",
    "todo": "actionShow_Todo_List",
    "trash": "actionShow_trash",
    "nextcloud-deck": "actionManage_Nextcloud_Deck_cards",
}
GUIDE_CAPTURES = {"local-script": "screenshot-local-script.webp"}
# Scenes that capture a dialog instead of the main window: the dialog's title and its
# size in logical pixels at a 10 pt font, or None to keep the dialog's own size.
DIALOGS = {
    "scripting": ("Settings", None),
    "local-script": ("Create a local script", (960, 630)),
    "note-folders": ("Settings", None),
    "diff": ("modified externally", (960, 640)),
    "export-print": ("PDF export preview", (1100, 800)),
    "todo": ("Todo", (1200, 800)),
    "trash": ("Trashed notes", (1100, 760)),
    "versioning": ("Note versions", (1100, 760)),
    "nextcloud-deck": ("Manage Nextcloud Deck Cards", (1280, 850)),
}
CLOUD_SCENES = {"todo", "trash", "versioning", "nextcloud-deck"}
NATIVE_SCENES = CLOUD_SCENES | {"portable", "encrypted", "encrypted-unlocked", "export-print",
                                "document-overview", "backlinks", "local-script"}
# A helper script selects the word in the current note, then triggers the search action,
# which searches for the selected text.
SEARCHES = {
    "search-all-notes": ("place", "action_Find_note"),
    "search-current-note": ("idea", "action_Find_text_in_note"),
}
# The note that is selected on startup and expected in the main window title.
SELECTED_NOTES = {
    "note-relations": "Connected ideas",
    "document-overview": "A notebook for small adventures",
    "backlinks": "Connected ideas",
    "russian": "Немного места для идей",
    "portable": "Portable notes",
    "latex-math": "A little math",
    "note-embeds": "Weekly review",
}
DEFAULT_SELECTED_NOTE = "A little room for ideas"
RUSSIAN_TAG_NAMES = {1: "Идеи", 2: "Проекты", 3: "Личное", 4: "Чтение", 5: "Рабочее место"}
# Extra note folders shown in the note folder settings (name, directory, first note).
EXTRA_NOTE_FOLDERS = (
    ("Work", "Work notes", "Meeting notes"),
    ("Journal", "Journal", "Morning pages"),
)
# The external change shown in the diff dialog.
DIFF_CHANGES = (
    ("Your own space.", "Your own rules."),
    ("- [ ] Turn a good idea into a first draft",
     "- [x] Turn a good idea into a first draft"),
    ("Everything starts with a note.",
     "Everything starts with a note, and grows with the next one."),
)
# The website carousel and the README/AppStream metadata use identical copies.
PUBLISH_DIRECTORIES = (
    ROOT / "webpage/src/.vuepress/public/screenshots",
    ROOT / "screenshots",
)
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
# Desktop session variables needed to talk to KWin and to show Plasma-themed windows.
SESSION_VARIABLES = (
    "KDE_SESSION_VERSION", "KDE_FULL_SESSION", "KDE_SESSION_UID",
    "XDG_CURRENT_DESKTOP", "XDG_SESSION_DESKTOP", "XDG_SESSION_TYPE",
    "WAYLAND_DISPLAY", "DISPLAY", "XAUTHORITY", "QT_PLUGIN_PATH", "XCURSOR_PATH",
)
# Tag colors are row backgrounds behind regular text: soft pastels for light
# mode and muted, deep tones for dark mode keep the text readable.
TAGS = {
    # id: (name, parent id, light color, dark color)
    1: ("Ideas", 0, "#cfe4fa", "#24476b"),
    2: ("Projects", 0, "#e2d7f6", "#46386b"),
    3: ("Personal", 0, "#d3f0dd", "#2b5a40"),
    4: ("Reading", 0, "#fde2c6", "#6b4a26"),
    5: ("Workspace", 2, "#f8d8e4", "#683349"),
}
# Sizes below are logical pixels at Plasma's default 10 pt font. They all grow with
# the desktop font size (see font_scale()), so larger fonts give larger screenshots
# with the same proportions instead of cramped panels.
WINDOW_WIDTH = 1440
WINDOW_HEIGHT = 960
# Keep the featured panel readable when the screenshot is scaled to a documentation page.
PANEL_WINDOW_WIDTH = 1040
PANEL_WINDOW_HEIGHT = 620
# The preview pane, so rendered Markdown has room to breathe.
PREVIEW_WIDTH = 560
LATEX_PREVIEW_WIDTH = 640
DOCUMENT_OVERVIEW_WIDTH = 80
GRAPH_WIDTH = 640
VERTICAL_PREVIEW_HEIGHT = 400
# The preview-only layout stacks all panels, including the note tag buttons, on the left.
PREVIEW_ONLY_SIDEBAR_WIDTH = 400
# One row of tag buttons, like the built-in preset (59).
NOTE_TAGS_PANEL_HEIGHT = 60
# The one-column layout is meant to be shown as a narrow window.
WINDOW_WIDTHS = {"1col": 640}


def overview_coverage():
    carousel = ROOT / "webpage/src/.vuepress/components/ScreenshotCarousel.vue"
    filenames = re.findall(r'src="/screenshots/([^"/]+)"', carousel.read_text())
    return {filename: ("automated" if filename in OVERVIEW.values() else
                       "needs dedicated fixture") for filename in filenames}


def latest_overview_capture(base=ROOT / "build-screenshots"):
    captures = sorted(path.parent for path in base.glob("*/overview-coverage.json"))
    if not captures:
        raise RuntimeError("No overview capture found; run `just screenshots --overview` first.")
    return captures[-1]


def is_webp(image):
    with image.open("rb") as file:
        header = file.read(12)
    return header[:4] == b"RIFF" and header[8:12] == b"WEBP"


def publish(source, destinations=PUBLISH_DIRECTORIES, layout_destination=ROOT / "src/images/layouts"):
    """Publish reviewed website images and layout previews without flattening alpha."""
    source = source.absolute()
    if not source.is_dir():
        raise RuntimeError(f"Capture directory not found: {source}")
    images = [source / name for name in OVERVIEW.values() if (source / name).is_file()]
    guides = [source / name for name in GUIDE_CAPTURES.values() if (source / name).is_file()]
    panels = [source / name for name in PANEL_CAPTURES.values() if (source / name).is_file()]
    previews = [source / name for name in LAYOUT_PREVIEWS.values() if (source / name).is_file()]
    if not images and not guides and not panels and not previews:
        raise RuntimeError(f"No publishable screenshots or layout previews found in {source}.")
    # Validate everything first so a bad file never leaves a partial update behind.
    for image in images + guides + panels:
        if not is_webp(image):
            raise RuntimeError(f"Not a WebP image: {image}")
    for image in previews:
        with image.open("rb") as file:
            if file.read(len(PNG_SIGNATURE)) != PNG_SIGNATURE:
                raise RuntimeError(f"Not a PNG image: {image}")
    print(f"Publishing from {source}", flush=True)
    # The website build copies the repository's screenshots tree into public assets.
    files = [(image, destination / image.relative_to(source))
             for image in images + guides + panels for destination in destinations]
    files += [(image, layout_destination / image.name) for image in previews]
    for image, target in files:
        if target.is_file() and target.read_bytes() == image.read_bytes():
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(image, target)
        print(f"Replaced {target}")
    skipped = sorted(set(OVERVIEW.values()) - {image.name for image in images})
    if images and skipped:
        print("Kept existing: " + ", ".join(skipped))
    return images + guides + panels + previews


def fixture_scenario(scenario):
    panel = PANEL_SCENES.get(scenario.removeprefix("panel-")) if scenario in PANEL_CAPTURES else None
    return panel[1] if panel else scenario


def selected_note(scenario):
    return SELECTED_NOTES.get(fixture_scenario(scenario), DEFAULT_SELECTED_NOTE)


def seed_demo_tags(notes, tag_names=None):
    """Create a private version-12 note database; the app migrates it on startup."""
    tag_names = tag_names or {}
    with closing(sqlite3.connect(notes / "notes.sqlite")) as db:
        db.executescript("""
            CREATE TABLE appData (name VARCHAR(255) PRIMARY KEY, value VARCHAR(255));
            INSERT INTO appData VALUES ('database_version', '12');
            CREATE TABLE tag (
                id INTEGER PRIMARY KEY, name VARCHAR(255) COLLATE NOCASE,
                priority INTEGER DEFAULT 0, created DATETIME DEFAULT current_timestamp,
                parent_id INTEGER DEFAULT 0, color VARCHAR(20), dark_color VARCHAR(20),
                updated DATETIME DEFAULT current_timestamp);
            CREATE UNIQUE INDEX idxUniqueTag ON tag (name, parent_id);
            CREATE INDEX idxTagParent ON tag (parent_id);
            CREATE TABLE noteTagLink (
                id INTEGER PRIMARY KEY, tag_id INTEGER,
                note_file_name VARCHAR(255) DEFAULT '',
                note_sub_folder_path TEXT DEFAULT '',
                created DATETIME DEFAULT current_timestamp);
            CREATE UNIQUE INDEX idxUniqueTagNoteLink
                ON noteTagLink (tag_id, note_file_name, note_sub_folder_path);
        """)
        db.executemany(
            "INSERT INTO tag (id, name, parent_id, color, dark_color) VALUES (?, ?, ?, ?, ?)",
            [(tag_id, tag_names.get(tag_id, name), parent, light, dark)
             for tag_id, (name, parent, light, dark) in TAGS.items()])
        assignments = {
            "A little room for ideas.md": (1, 2),
            "Project field notes.md": (5,),
            "Reading journal.md": (4,),
            "Weekend possibilities.md": (3,),
            "Connected ideas.md": (1, 2),
            "Projects.md": (2,),
            "Reading.md": (4,),
            "Weekends.md": (3,),
            "Немного места для идей.md": (1, 2),
            "Заметки о проекте.md": (5,),
            "Дневник чтения.md": (4,),
            "Планы на выходные.md": (3,),
        }
        for note in notes.rglob("*.md"):
            for tag_id in assignments.get(note.name, (2,)):
                folder = note.parent.relative_to(notes).as_posix()
                db.execute(
                    "INSERT INTO noteTagLink (tag_id, note_file_name, "
                    "note_sub_folder_path) VALUES (?, ?, ?)",
                    (tag_id, note.stem, "" if folder == "." else folder))
        db.commit()


def seed_saved_property_views(notes):
    """Add front matter and a saved view to the disposable note folder."""
    for title, status, priority, date in (
            ("A little room for ideas", "draft", 1, "2026-03-15"),
            ("Project field notes", "draft", 2, "2026-03-21"),
            ("Reading journal", "ready", 1, "2026-03-18"),
            ("Weekend possibilities", "draft", 3, "2026-03-28")):
        note = notes / f"{title}.md"
        note.write_text(f"---\nstatus: {status}\npriority: {priority}\nreview-date: {date}\n"
                        f"---\n\n{note.read_text()}")

    definition = {
        "version": 1,
        "columns": ["status", "priority", "review-date"],
        # SavedPropertyView encodes Equals as 1 and Text as 0.
        "filters": [{"key": "status", "operator": 1, "type": 0, "value": "draft"}],
        "sort": "priority",
        "descending": False,
    }
    with closing(sqlite3.connect(notes / "notes.sqlite")) as db, db:
        db.execute("""CREATE TABLE savedPropertyView (
            id TEXT NOT NULL PRIMARY KEY, name TEXT NOT NULL, definition BLOB NOT NULL,
            deleted INTEGER NOT NULL DEFAULT 0)""")
        db.execute("INSERT INTO savedPropertyView (id, name, definition) VALUES (?, ?, ?)",
                   ("demo-draft-notes", "Draft notes", json.dumps(definition).encode("utf-8")))


def search_script(word, action):
    """A QML script that selects a word in the current note and triggers a search action."""
    return (
        "import QtQml 2.0\n"
        "import QOwnNotesTypes 1.0\n\n"
        "Script {\n"
        "    property QtObject timer: Timer {\n"
        "        interval: 1500\n"
        "        running: true\n"
        "        onTriggered: {\n"
        f"            var word = {json.dumps(word)};\n"
        "            var start = script.currentNote().noteText.indexOf(word);\n"
        "            script.noteTextEditSetSelection(start, start + word.length);\n"
        f"            script.triggerMenuAction({json.dumps(action)});\n"
        "        }\n"
        "    }\n"
        "}\n")


def seed_app_database(data, session, scripts=(), note_folders=(), cloud_url=None):
    """Create the app's disk database with demo scripts and note folders.

    Only the tables that are seeded are created, with their current columns. The app
    creates everything else on startup; its migrations use CREATE TABLE IF NOT EXISTS,
    and adding the already existing columns fails harmlessly.
    """
    for app in ("QOwnNotes", "QOwnNotesDebug"):
        directory = data / "PBE" / f"{app}-{session}"
        directory.mkdir(parents=True, exist_ok=True)
        with closing(sqlite3.connect(directory / "QOwnNotes.sqlite")) as db:
            db.executescript("""
                CREATE TABLE script (
                    id INTEGER PRIMARY KEY, name VARCHAR(255), script_path TEXT,
                    enabled BOOLEAN DEFAULT 1, priority INTEGER DEFAULT 0,
                    identifier VARCHAR(255), info_json TEXT, settings_variables_json TEXT);
                CREATE TABLE noteFolder (
                    id INTEGER PRIMARY KEY, name VARCHAR(255), local_path VARCHAR(255),
                    remote_path VARCHAR(255), priority INTEGER DEFAULT 0,
                    active_tag_id INTEGER, show_subfolders BOOLEAN DEFAULT 0,
                    active_note_sub_folder_data TEXT, use_git BOOLEAN DEFAULT 0,
                    cloud_connection_id INTEGER DEFAULT 1);
            """)
            db.executemany("INSERT INTO script (name, script_path, priority) VALUES (?, ?, ?)",
                           [(name, str(path), priority)
                            for priority, (name, path) in enumerate(scripts)])
            db.executemany(
                "INSERT INTO noteFolder (id, name, local_path, remote_path, priority) "
                "VALUES (?, ?, ?, ?, ?)",
                [(index + 1, name, str(path), remote, index)
                 for index, (name, path, remote) in enumerate(note_folders)])
            if cloud_url:
                # An empty password needs neither a real credential nor a keychain entry.
                # The read-only demo API accepts the dummy account without authentication.
                db.executescript("""
                    CREATE TABLE cloudConnection (
                        id INTEGER PRIMARY KEY, name VARCHAR(255), server_url VARCHAR(255),
                        username VARCHAR(255), password VARCHAR(255), priority INTEGER DEFAULT 0,
                        qownnotesapi_enabled BOOLEAN DEFAULT 1, account_id VARCHAR(255));
                """)
                db.execute("INSERT INTO cloudConnection VALUES (1, ?, ?, 'demo', '', 0, 1, 'demo')",
                           ("Nextcloud demo", cloud_url))
            db.commit()


def apply_diff_changes(note):
    text = note.read_text()
    for old, new in DIFF_CHANGES:
        if text.count(old) != 1:
            raise RuntimeError(f"The diff demo note no longer contains: {old}")
        text = text.replace(old, new)
    # Overwrite the file with a single write instead of truncating it first, so the
    # app's file watcher never sees an empty note. Replacing the file would lose the watch.
    with note.open("r+", encoding="utf-8") as file:
        file.write(text)
        file.truncate()


def source_version():
    match = re.search(r'#define VERSION "([^"]+)"', (ROOT / "src/version.h").read_text())
    return match.group(1) if match else None


def binary_version(binary):
    try:
        output = subprocess.run([str(binary), "--version"], capture_output=True,
                                text=True, timeout=30).stdout
    except (OSError, subprocess.SubprocessError):
        return None
    match = re.search(r"QOwnNotes (\S+)", output)
    return match.group(1) if match else None


def systemd_environment():
    try:
        output = subprocess.run(["systemctl", "--user", "show-environment"],
                                capture_output=True, text=True, timeout=10).stdout
    except (OSError, subprocess.SubprocessError):
        return {}
    return dict(line.split("=", 1) for line in output.splitlines() if "=" in line)


def import_desktop_session(env, session):
    """Fill in Plasma's display variables when started outside a desktop terminal.

    Terminals inside multiplexers, IDEs, or SSH sessions can lack the variables kdotool,
    Spectacle and Qt need, while Plasma still exports them to the systemd user manager.
    """
    if session.get("KDE_SESSION_VERSION") != "6":
        return []
    imported = []
    for key in SESSION_VARIABLES:
        value = session.get(key)
        missing = not env.get(key) or (key == "XDG_SESSION_TYPE" and
                                       env[key] not in ("wayland", "x11"))
        if value and missing:
            env[key] = value
            imported.append(key)
    return imported


def run(*args):
    return subprocess.check_output(args, text=True, timeout=30).strip()


def layout_settings(preset):
    # Keep Qt's serialized @ByteArray intact rather than interpreting INI escapes.
    section = False
    values = {}
    for line in (ROOT / "src/configurations/layouts.ini").read_text().splitlines():
        if line.startswith("["):
            section = line == f"[LayoutPreset-{preset}]"
        elif section and "=" in line:
            key, value = line.split("=", 1)
            values[key] = value
    return values


def decode_state(value):
    """Decode a QSettings @ByteArray(...) value, including its INI escapes."""
    value = value.strip('"')
    if not value.startswith("@ByteArray(") or not value.endswith(")"):
        raise RuntimeError("Unexpected window state format.")
    body = value[len("@ByteArray("):-1]
    escapes = {"a": 7, "b": 8, "t": 9, "n": 10, "v": 11, "f": 12, "r": 13,
               "\\": 92, '"': 34, "'": 39, "?": 63}
    data = bytearray()
    index = 0
    while index < len(body):
        char = body[index]
        if char != "\\":
            data.append(ord(char))
            index += 1
            continue
        escape = body[index + 1]
        # Like Qt, hex and octal escapes consume as many digits as follow.
        if escape == "x":
            digits = re.match(r"[0-9a-fA-F]+", body[index + 2:]).group()
            data.append(int(digits, 16))
            index += 2 + len(digits)
        elif escape in "01234567":
            digits = re.match(r"[0-7]+", body[index + 1:]).group()
            data.append(int(digits, 8))
            index += 1 + len(digits)
        else:
            data.append(escapes[escape])
            index += 2
    return data


def encode_state(data):
    # Escaping every byte keeps the value unambiguous for Qt's INI parser.
    return '"@ByteArray(' + "".join(f"\\x{byte:02x}" for byte in data) + ')"'


def dock_name(name):
    encoded = name.encode("utf-16-be")
    return len(encoded).to_bytes(4, "big") + encoded


def find_once(data, needle, description):
    if data.count(needle) != 1:
        raise RuntimeError(f"The layout's {description} has changed.")
    return data.index(needle)


def set_dock_geometry(data, name, position, size):
    # A dock item is stored as its name, a flags byte, then position and size.
    offset = find_once(data, dock_name(name), name) + len(dock_name(name)) + 1
    data[offset:offset + 8] = position.to_bytes(4, "big") + size.to_bytes(4, "big")


def dock_geometry(data, name):
    offset = find_once(data, dock_name(name), name) + len(dock_name(name)) + 1
    return (int.from_bytes(data[offset:offset + 4], "big"),
            int.from_bytes(data[offset + 4:offset + 8], "big"))


def resize_docks(data, order, sizes, donor):
    """Resize docks stacked in one dock area, keeping its total extent.

    The donor dock absorbs the difference; positions are recomputed in order with
    Qt's one-pixel separators between the docks.
    """
    current = {name: dock_geometry(data, name) for name in order}
    for name, (position, size) in current.items():
        if size <= 0:
            raise RuntimeError(f"The layout's {name} has no stored size.")
    new = {name: sizes.get(name, size) for name, (_, size) in current.items()}
    new[donor] -= sum(new.values()) - sum(size for _, size in current.values())
    if new[donor] < 100:
        raise RuntimeError(f"Not enough room left for the layout's {donor}.")
    position = current[order[0]][0]
    for name in order:
        set_dock_geometry(data, name, position, new[name])
        position += new[name] + 1


def set_dock_area_width(data, area, width):
    # A dock area starts with its index, its size and a sequence marker (0xfc).
    matches = [match.start() for match in re.finditer(
        re.escape(area.to_bytes(4, "big")) + rb".{8}\xfc", data, re.DOTALL)]
    if len(matches) != 1:
        raise RuntimeError("The layout's dock areas have changed.")
    offset = matches[0] + 4
    data[offset:offset + 4] = width.to_bytes(4, "big")


def rename_dock(data, old, new):
    find_once(data, dock_name(old), old)
    return data.replace(dock_name(old), dock_name(new))


def font_scale(desktop_config):
    """How much larger the desktop font is than Plasma's default 10 pt font.

    Panels that must fit a row of widgets are sized with this factor, because larger
    fonts make buttons taller and wider in logical pixels. Display scaling is not
    included; it does not change logical sizes.
    """
    try:
        text = (desktop_config / "kdeglobals").read_text(errors="replace")
    except OSError:
        return 1.0
    match = re.search(r"^font=[^,\n]*,(\d+(?:\.\d+)?)", text, re.MULTILINE)
    return max(1.0, float(match.group(1)) / 10) if match else 1.0


def screenshot_window_state(scenario, preset, value, scale=1.0):
    data = decode_state(value)
    if scenario in ("latex-math", "note-embeds"):
        # Give the Markdown editor and the preview the whole window.
        for name in ("noteSubFolderDockWidget", "taggingDockWidget", "noteSearchDockWidget",
                     "noteFolderDockWidget", "noteListDockWidget", "noteNavigationDockWidget",
                     "noteTagDockWidget", "documentOverviewDockWidget"):
            marker = dock_name(name)
            data[find_once(data, marker, name) + len(marker)] = 0
        preview_width = round(scale * LATEX_PREVIEW_WIDTH)
        set_dock_geometry(data, "notePreviewDockWidget", 0, preview_width)
        set_dock_area_width(data, 1, preview_width)
    elif preset == "full":
        # Keep the minimap narrow beside the readable preview in the Full preset.
        # Change only the screenshot profile, not the application's built-in preset.
        graph = scenario == "note-relations"
        preview_width = round(scale * (GRAPH_WIDTH if graph else PREVIEW_WIDTH))
        # The minimap contains no UI text, so keep its minimum width even with larger fonts.
        overview_width = DOCUMENT_OVERVIEW_WIDTH
        overview = "documentOverviewDockWidget"
        set_dock_geometry(data, overview, 0, overview_width)
        set_dock_geometry(data, "notePreviewDockWidget", overview_width + 6, preview_width)
        if graph:
            # The graph scene already fills the right side; hide the minimap in this scene.
            data[find_once(data, dock_name(overview), overview) + len(dock_name(overview))] = 0
        set_dock_area_width(data, 1, preview_width + (0 if graph else overview_width + 6))
    if scenario == "note-relations":
        # Reuse the generously sized preview dock for the graph, hiding the preview.
        data = rename_dock(data, "notePreviewDockWidget", "noteGraphicsViewDockWidget")
        data = rename_dock(data, "logDockWidget", "notePreviewDockWidget")
    if preset == "full-vertical":
        # Give the preview above the editor more height; the editor keeps the rest.
        resize_docks(data, ("notePreviewDockWidget", "noteEditDockWidget"),
                     {"notePreviewDockWidget": round(VERTICAL_PREVIEW_HEIGHT * scale)},
                     "noteEditDockWidget")
        # Without a central widget, both dock areas share the window width; store
        # widths that add up to the window so the extra width is not all given to
        # the panels on the left.
        sidebar = round(PREVIEW_ONLY_SIDEBAR_WIDTH * scale)
        set_dock_area_width(data, 0, sidebar)
        set_dock_area_width(data, 1, round(WINDOW_WIDTH * scale) - sidebar - 10)
    if preset == "preview-only":
        # Widen the left column and give the note tag buttons below it room for a
        # full row, taking the height from the short demo note list.
        set_dock_area_width(data, 0, round(PREVIEW_ONLY_SIDEBAR_WIDTH * scale))
        resize_docks(data, ("taggingDockWidget", "noteSearchDockWidget",
                            "noteFolderDockWidget", "noteListDockWidget",
                            "noteNavigationDockWidget", "noteTagDockWidget"),
                     {"noteTagDockWidget": round(NOTE_TAGS_PANEL_HEIGHT * scale)},
                     "noteListDockWidget")
    return encode_state(data)


def copy_demo_notes(source, target):
    shutil.copytree(source, target)
    # Nix store fixtures are read-only. Only the private copies need to be editable.
    for path in (target, *target.rglob("*")):
        path.chmod(path.stat().st_mode | 0o200)


def prepare_profile(base, preset, cloud_url=None, layout_preview=False):
    scenario = preset
    fixture_scene = fixture_scenario(scenario)
    panel = scenario.removeprefix("panel-") if scenario in PANEL_CAPTURES else None
    if cloud_url:
        url_port(cloud_url)
    preset = SCENARIOS[scenario]
    config = base / "config"
    (config / "PBE").mkdir(parents=True)
    notes = base / "Demo notes"
    fixture = {"russian": "screenshot-notes-ru", "latex-math": "screenshot-notes-latex",
               "note-embeds": "screenshot-notes-embeds"}
    copy_demo_notes(ROOT / "scripts" / fixture.get(scenario, "screenshot-notes"), notes)
    if scenario == "portable":
        (notes / "Portable notes.md").write_text(
            "# Portable notes\n\n## Your notebook, wherever you go\n\n"
            "This QOwnNotes window runs in **portable mode** from a disposable installation.\n\n"
            "```text\nPortable QOwnNotes/\n  QOwnNotes\n  Data/\n    PBE/\n      QOwnNotes-Demo.ini\n```\n\n"
            "Settings and application data stay beside the executable.\n\n"
            "- [x] Keep your notes together\n- [x] Take your workspace with you\n"
            "- [ ] Start your next small adventure\n")
    if fixture_scene == "document-overview":
        (notes / f"{selected_note(scenario)}.md").write_text(
            "# A notebook for small adventures\n\n"
            "A place to collect ideas, follow a thread, and make room for what matters.\n\n" +
            "\n".join(
                f"## {heading}\n\n{paragraph}\n\n"
                "- [x] Collect an idea worth keeping\n"
                "- [ ] Explore a connection\n- [ ] Make something small\n\n"
                "> Leave a little room for the unexpected.\n\n"
                "### Field notes\n\n"
                "Keep the details here and return to them when the next idea arrives.\n\n"
                for heading, paragraph in (
                    ("Make space", "Your notes. Your files. Your own space."),
                    ("Follow your curiosity", "A good question is the beginning of an adventure."),
                    ("Gather inspiration", "Collect thoughts from books, walks, and conversations."),
                    ("Connect the dots", "Link a new idea to something you already know."),
                    ("From inspiration to action", "Turn a good idea into a first draft."),
                    ("A simple daily rhythm", "Reflect, make something, and leave room to grow."),
                    ("Look back", "Small steps add up to something worth keeping."),
                    ("The next adventure", "Everything starts with a note."))))
    if fixture_scene in ("note-relations", "backlinks"):
        for old, new in (("A little room for ideas", "Connected ideas"),
                         ("Project field notes", "Projects"),
                         ("Reading journal", "Reading"),
                         ("Weekend possibilities", "Weekends")):
            (notes / f"{old}.md").rename(notes / f"{new}.md")
        (notes / "Connected ideas.md").write_text(
            "# Connected ideas\n\n"
            "Good ideas grow when you connect them.\n\n"
            "## Follow a thread\n\n"
            "- [Projects](Projects.md)\n"
            "- [Reading](Reading.md)\n"
            "- [Weekends](Weekends.md)\n\n"
            "## From inspiration to action\n\n"
            "Collect a thought, explore a connection, make something new.\n")
        if scenario == "backlinks":
            for name, context in (("Projects", "Turn connected ideas into a first draft."),
                                  ("Reading", "Keep a thread from your reading."),
                                  ("Weekends", "Make room for a small adventure.")):
                with (notes / f"{name}.md").open("a") as note:
                    note.write(f"\n## Follow a thread\n\n{context}\n\n"
                               "See [Connected ideas](Connected%20ideas.md#follow-a-thread).\n")
    if fixture_scene in ("subfolders", "darkmode"):
        for filename, folder in (
                ("Project field notes.md", "Projects/Small adventures"),
                ("Reading journal.md", "Resources/Reading"),
                ("Weekend possibilities.md", "Personal")):
            target = notes / folder
            target.mkdir(parents=True, exist_ok=True)
            (notes / filename).rename(target / filename)
    if panel == "note-properties":
        note = notes / f"{selected_note(scenario)}.md"
        note.write_text("---\nstatus: draft\npriority: 2\nreviewed: false\n"
                        "review-date: 2026-03-15\ntopics: [ideas, writing]\n---\n\n"
                        + note.read_text())
    if scenario not in ("latex-math", "note-embeds"):
        seed_demo_tags(notes, RUSSIAN_TAG_NAMES if scenario == "russian" else None)
    if fixture_scene == "saved-property-views":
        seed_saved_property_views(notes)
    # The most recently modified note is selected on a fresh profile.
    os.utime(notes / f"{selected_note(scenario)}.md", None)

    session = "Demo"
    scripts = []
    if fixture_scene in SEARCHES:
        script = base / "scripts/search.qml"
        script.parent.mkdir()
        script.write_text(search_script(*SEARCHES[fixture_scene]))
        scripts.append(("Search demo", script))
    if panel == "note-tree":
        # A fresh tree can select a folder rather than a note on startup.
        script = base / "scripts/select-demo-note.qml"
        script.parent.mkdir()
        filename = json.dumps(f"{selected_note(scenario)}.md")
        script.write_text(
            "import QtQml 2.0\nimport QOwnNotesTypes 1.0\n\n"
            "Script {\n    property QtObject timer: Timer {\n"
            "        interval: 1500\n        running: true\n"
            f"        onTriggered: script.setCurrentNote(script.fetchNoteByFileName({filename}, 0))\n"
            "    }\n}\n")
        scripts.append(("Select demo note", script))
    if panel == "scripting":
        script = base / "scripts/reading-dashboard.qml"
        script.parent.mkdir()
        shutil.copyfile(ROOT / "scripts/screenshot-scripts" / script.name, script)
        scripts.append(("Reading dashboard", script))
    if scenario == "scripting":
        # The settings show the script path, so it must not point into the user's home.
        script = base / "scripts/daily-journal.qml"
        script.parent.mkdir()
        shutil.copyfile(ROOT / "scripts/screenshot-scripts/daily-journal.qml", script)
        scripts.append(("Daily journal", script))
    note_folders = []
    if scenario in CLOUD_SCENES:
        if not cloud_url:
            raise RuntimeError(f"{scenario} requires a disposable demo server.")
        note_folders.append(("Everyday notes", notes, "Notes/"))
    if fixture_scene == "note-folders":
        note_folders.append(("Everyday notes", notes, "Notes"))
        for name, directory, note in EXTRA_NOTE_FOLDERS:
            (base / directory).mkdir()
            (base / directory / f"{note}.md").write_text(f"# {note}\n")
            note_folders.append((name, base / directory, f"Notes/{name}"))
    if scripts or note_folders:
        seed_app_database(base / "data", session, scripts, note_folders, cloud_url)

    # Copy only desktop appearance settings, never the user's application profile.
    desktop_config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
    for name in ("kdeglobals", "breezerc", "oxygenrc", "kdeglobals.d",
                 "qt5ct", "qt6ct", "Kvantum"):
        source = desktop_config / name
        if source.is_dir():
            shutil.copytree(source, config / name)
        elif source.is_file():
            shutil.copy2(source, config / name)

    # Workspaces as (id, name, scenario, preset); the first one is the current workspace.
    workspaces = [("screenshot", "Screenshot", scenario, preset)]
    if scenario == "other-workspace":
        workspaces = [("reading", "Reading", scenario, preset),
                      ("writing", "Writing", "full", "full")]
    layouts = {}
    for workspace, _, workspace_scenario, workspace_preset in workspaces:
        values = layout_settings(workspace_preset)
        if layout_preview:
            # Preserve the exact preset bytes while normalizing legacy INI escape spelling.
            values["windowState"] = encode_state(decode_state(values["windowState"]))
        else:
            values["windowState"] = screenshot_window_state(
                workspace_scenario, workspace_preset, values["windowState"],
                font_scale(desktop_config))
        layouts[workspace] = values
        if workspace_scenario in ("latex-math", "note-embeds"):
            values["noteSubFolderDockWidgetVisible"] = "false"
    layout = layouts[workspaces[0][0]]
    settings = (
        "[General]\n"
        f"notesPath={notes}\n"
        "demoNotesCreated=true\n"
        "disableAutomaticUpdateDialog=true\n"
        "ShowSystemTray=false\n"
        "showStatusBarNotePath=false\n"
        "enableSocketServer=false\n"
        f"systemIconTheme={'false' if scenario == 'darkmode' else 'true'}\n"
        f"currentLayout={workspaces[0][0]}\n"
        f"layouts={', '.join(sorted(layouts))}\n"
        f"centralWidget={layout['centralWidget']}\n"
        f"noteEditIsCentralWidget={layout['noteEditIsCentralWidget']}\n"
        # Skip the first-run dock limits, which cap the note tags panel at 40 logical
        # pixels (too short for its buttons with desktop scaling) while the layout loads.
        "dockWasInitializedOnce=true\n"
    )
    if fixture_scene in ("subfolders", "darkmode"):
        settings += (
            "showNoteSubFolders=true\n"
            "noteSubfoldersPanelDisplayAsFullTree=true\n"
            "noteSubfoldersPanelShowNotesRecursively=true\n"
        )
    if panel == "note-tree":
        settings += "enableNoteTree=true\n"
    if scenario == "russian":
        # An English spell checking dictionary would underline every Russian word.
        settings += "interfaceLanguage=ru\ncheckSpelling=false\n"
    if scenario in ("latex-math", "note-embeds"):
        settings += "checkSpelling=false\n"
    if scenario == "diff":
        # Ask about every external change, even when the note was not edited in the app.
        settings += "notifyAllExternalModifications=true\n"
    if note_folders:
        settings += "currentNoteFolderId=1\n"
    if panel == "log":
        settings += "\n[LogWidget]\nwarningLog=false\nstatusLog=false\ninfoLog=true\n"
    if scenario in CLOUD_SCENES:
        settings += (
            "\n[ownCloud]\nsupportEnabled=true\n"
            "todoCalendarCloudConnectionId=1\n"
            "todoCalendarEnabledList=Everyday\n"
            f"todoCalendarEnabledUrlList={cloud_url}{CALENDAR}\n"
            "\n[CloudConnection-1]\nnextcloudDeckEnabled=true\n"
            "nextcloudDeckBoardId=1\nnextcloudDeckStackId=10\n"
        )
    if scenario == "darkmode":
        settings += (
            "darkMode=true\n"
            "darkModeColors=true\n"
            "darkModeIconTheme=true\n"
            "internalIconTheme=true\n"
            "\n[Editor]\n"
            "CurrentSchemaKey=EditorColorSchema-cdbf28fc-1ddc-4d13-bb21-6a4043316a2f\n"
        )
    if scenario == "note-embeds":
        settings += "\n[Editor]\nwikiLinkSupport=true\n"
    math_preview_setting = "noteTextView.renderLatexMath=true\n" if scenario == "latex-math" else ""
    expanded_subfolders = ("Personal, Projects, Projects/Small adventures, Resources, Resources/Reading"
                           if panel == "note-tree" else "Projects, Resources")
    settings += (
        "\n[MessageBoxOverride]\n"
        "system-dark-mode=65536\n"
        "system-light-mode=65536\n"
        "linux-dark-mode=65536\n"
        "linux-light-mode=65536\n"
        "\n[MainWindow]\n"
        f"noteSubFolderTreeWidgetExpandState-1={expanded_subfolders}\n"
        # Show the Workspace tag below its expanded Projects parent tag.
        "tagTreeWidgetExpandState-1=2\n"
        f"{math_preview_setting}"
        # Keep the demo offline through an unreachable proxy (QNetworkProxy::HttpProxy),
        # so no update notice or other network state can appear in the screenshots.
        "\n[networking]\n"
        "proxyType=3\n"
        "proxyHostName=127.0.0.1\n"
        f"proxyPort={url_port(cloud_url) if cloud_url else 9}\n"
        "\n[appMetrics]\n"
        "notificationShown=true\n"
        "disableTracking=true\n"
        "disableAppHeartbeat=true\n"
        "\n[security]\nkeychainMigrationNoticeAcknowledged=true\n"
    )
    for workspace, name, _, _ in workspaces:
        settings += f"\n[layout-{workspace}]\nname={name}\n"
        for key in ("centralWidget", "noteEditIsCentralWidget", "windowState",
                    "noteSubFolderDockWidgetVisible"):
            settings += f"{key}={layouts[workspace][key]}\n"

    for app in ("QOwnNotes", "QOwnNotesDebug"):
        (config / "PBE" / f"{app}-{session}.conf").write_text(settings)
        if scenario in CLOUD_SCENES:
            # Legacy database migrations remove calendar selections and disable cloud
            # support when there is no password. Keep the intentional demo values pinned.
            (config / "PBE" / f"{app}-{session}.override.conf").write_text(
                "[ownCloud]\nsupportEnabled=true\n"
                "todoCalendarEnabledList=Everyday\n"
                f"todoCalendarEnabledUrlList={cloud_url}{CALENDAR}\n")
    (base / "screenshot-profile").write_text("Disposable screenshot profile\n")
    env = dict(os.environ)
    for key, directory in (("XDG_CONFIG_HOME", config),
                           ("XDG_DATA_HOME", base / "data"),
                           ("XDG_CACHE_HOME", base / "cache")):
        directory.mkdir(exist_ok=True)
        env[key] = str(directory)
    # User-installed icons, fonts and Qt plugins still come from the real desktop.
    original_data = os.environ.get("XDG_DATA_HOME", str(Path.home() / ".local/share"))
    env["XDG_DATA_DIRS"] = original_data + ":" + os.environ.get(
        "XDG_DATA_DIRS", "/usr/local/share:/usr/share")
    # Do not let inherited screenshot controls affect an unrelated demo scene.
    for key in ("QOWNNOTES_SCREENSHOT_SCENE", "QOWNNOTES_SCREENSHOT_ROOT"):
        env.pop(key, None)
    env["QOWNNOTES_SCREENSHOT_ROOT"] = str(base)
    if layout_preview:
        env["QOWNNOTES_SCREENSHOT_SCENE"] = "layout-preview"
    elif panel:
        env["QOWNNOTES_SCREENSHOT_SCENE"] = f"panel:{PANEL_SCENES[panel][0]}"
    elif scenario in NATIVE_SCENES:
        env["QOWNNOTES_SCREENSHOT_SCENE"] = scenario
    return env, session


def url_port(url):
    from urllib.parse import urlsplit
    parsed = urlsplit(url)
    if parsed.scheme != "http" or parsed.hostname != "127.0.0.1" or not parsed.port:
        raise RuntimeError("Screenshot fixtures must use a loopback HTTP server.")
    return parsed.port


def prepare_portable(base, binary, env, session):
    """Copy a native executable, never launch --portable beside the real binary."""
    installation = base / "Portable QOwnNotes"
    installation.mkdir()
    # Nix's wrapper embeds the original executable path. Copy its actual payload instead.
    payload = binary.parent / f".{binary.name}-wrapped"
    if payload.is_file():
        # Binary wrappers embed their makeCWrapper recipe. Recover only appearance/import
        # paths, never execute that recipe or inherit arbitrary wrapper environment changes.
        prefixes = re.findall(
            rb"--prefix '(QT_PLUGIN_PATH|XDG_DATA_DIRS|NIXPKGS_QT[56]_QML_IMPORT_PATH)' ':' '([^']+)'",
            binary.read_bytes())
        for key, value in prefixes:
            key, value = key.decode(), value.decode()
            if value.startswith("/nix/store/"):
                env[key] = value + (":" + env[key] if env.get(key) else "")
    else:
        payload = binary
    with payload.open("rb") as file:
        header = file.read(12)
        if header[:4] != b"\x7fELF" or header[8:11] in (b"AI\x01", b"AI\x02"):
            raise RuntimeError("Portable screenshots require a native Linux ELF binary, not an AppImage or script.")
    target = installation / "QOwnNotes"
    shutil.copy2(payload, target)
    target.chmod(0o755)
    settings = installation / "Data/PBE"
    settings.mkdir(parents=True)
    shutil.move(str(base / "Demo notes"), str(installation / "Data/Demo notes"))
    for app in ("QOwnNotes", "QOwnNotesDebug"):
        profile = (base / f"config/PBE/{app}-{session}.conf").read_text()
        # Portable mode always resolves notesPath relative to its Data directory.
        profile = profile.replace(f"notesPath={base / 'Demo notes'}\n", "notesPath=Demo notes\n")
        (settings / f"{app}-{session}.ini").write_text(profile)
    # APPIMAGE changes the early portable settings path, even for a native executable.
    env.pop("APPIMAGE", None)
    env.pop("APPDIR", None)
    return target


def find_window(process, title, timeout):
    """Return the first window of the process whose title matches, or an empty string."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline and process.poll() is None:
        # PID-only searches also match empty title patterns in kdotool 0.3.
        windows = run("kdotool", "search", "--all", "--pid", str(process.pid),
                      "--title", re.escape(title)).splitlines()
        if windows:
            return windows[0]
        time.sleep(0.25)
    return ""


def activate(window):
    # KWin can delay activation while a modal dialog or resized window is being mapped.
    for _ in range(5):
        run("kdotool", "windowactivate", window)
        time.sleep(1)
        if run("kdotool", "getactivewindow") == window:
            return
    raise RuntimeError("Could not activate the demo window; capture cancelled.")


def save_capture(image, output):
    if output.suffix == ".webp":
        # Encode in the temporary profile first so failures leave no review image behind.
        encoded = image.with_suffix(".webp")
        subprocess.run(["cwebp", "-quiet", "-lossless", "-exact", str(image), "-o", str(encoded)],
                       check=True, timeout=45)
        image = encoded
    shutil.copyfile(image, output)


def wait_for_scene(process, base, scene):
    deadline = time.monotonic() + 45
    while not (base / "scene-ready").is_file() and time.monotonic() < deadline:
        if process.poll() is not None:
            break
        time.sleep(0.2)
    if not (base / "scene-ready").is_file():
        raise RuntimeError(f"The {scene} fixture did not become ready; rebuild with `just nix-build`.")


def capture(args, preset, output, base, cloud_url=None):
    env, session = prepare_profile(base, preset, cloud_url,
                                   layout_preview=getattr(args, "layout_previews", False))
    binary = prepare_portable(base, args.binary, env, session) if preset == "portable" else args.binary
    command = [str(binary), "--session", session, "--allow-multiple-instances"]
    if preset == "portable":
        command.append("--portable")
    if preset in STARTUP_ACTIONS:
        command += ["--action", STARTUP_ACTIONS[preset]]
    with (base / "app.log").open("w+") as log:
        process = subprocess.Popen(
            command,
            env=env, stdout=log, stderr=log,
        )
        try:
            # The main window title contains the selected note; dialogs don't.
            window = find_window(process, selected_note(preset), 45)
            if not window:
                raise RuntimeError("The demo window did not appear.")
            time.sleep(args.settle)
            if preset in NATIVE_SCENES:
                wait_for_scene(process, base, preset)
            title = run("kdotool", "getwindowname", window)
            if (selected_note(preset) not in title or
                    run("kdotool", "getwindowpid", window) != str(process.pid)):
                raise RuntimeError(f"Unexpected demo window: {title}")
            dialog_title, dialog_size = DIALOGS.get(preset, (None, None))
            # Startup/helper dialogs may be modal, so do not activate their main window.
            # Only the diff scene needs an active, resized main window before opening its dialog.
            if not dialog_title or preset == "diff":
                run("kdotool", "windowstate", "--remove", "MAXIMIZED", window)
                width, height = args.width, args.height
                if preset in WINDOW_WIDTHS:
                    width = min(width, round(WINDOW_WIDTHS[preset] * args.scale))
                if preset in PANEL_CAPTURES:
                    width = min(width, round(PANEL_WINDOW_WIDTH * args.scale))
                    height = min(height, round(PANEL_WINDOW_HEIGHT * args.scale))
                run("kdotool", "windowsize", window, str(width), str(height))
                activate(window)
                if getattr(args, "layout_previews", False) or preset in PANEL_CAPTURES:
                    # Let the helper arrange the docks against the final window size.
                    (base / "scene-resized").touch()
                    wait_for_scene(process, base, preset)
            if preset == "diff":
                # Change the note behind the app's back while it is active, so it asks
                # about the change in a dialog instead of a desktop notification.
                apply_diff_changes(base / "Demo notes" / f"{selected_note(preset)}.md")
            if dialog_title:
                window = find_window(process, dialog_title, 20)
                if not window:
                    raise RuntimeError(f"The {dialog_title!r} dialog did not appear.")
                time.sleep(1)
                if dialog_size:
                    run("kdotool", "windowsize", window,
                        *(str(round(size * args.scale)) for size in dialog_size))
                    # Let KWin redraw the decoration shadow for the new size.
                    time.sleep(2)
                activate(window)
                title = run("kdotool", "getwindowname", window)
            print(f"Capturing: {title}", flush=True)
            # Let the client and compositor finish painting after activation and resizing.
            time.sleep(args.settle)
            # Capture to a temporary file and verify focus before publishing it.
            image = base / "capture.png"
            subprocess.run(
                ["spectacle", "--background", "--nonotify", "--activewindow", "--delay", "1000",
                 "--output", str(image)], check=True, timeout=45,
            )
            deadline = time.monotonic() + 15
            while not image.is_file() and time.monotonic() < deadline:
                time.sleep(0.1)
            if run("kdotool", "getactivewindow") != window:
                raise RuntimeError("Focus changed during capture; image discarded for privacy.")
            if not image.is_file() or image.stat().st_size == 0:
                raise RuntimeError("Spectacle did not create an image.")
            save_capture(image, output)
            print(output)
        except Exception:
            log.flush()
            log.seek(0)
            print(log.read()[-6000:], file=sys.stderr)
            raise
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=ROOT / "result/bin/QOwnNotes")
    parser.add_argument("--output", type=Path, default=ROOT / "build-screenshots" /
                        datetime.now().strftime("%Y%m%d-%H%M%S-%f"))
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--presets", nargs="+", choices=SCENARIOS,
                           default=None)
    selection.add_argument("--overview", action="store_true",
                           help="Capture the carousel, panel documentation, and built-in layout previews")
    selection.add_argument("--panels", action="store_true",
                           help="Capture all built-in panels for the website")
    selection.add_argument("--layout-previews", action="store_true",
                           help="Capture all five unmodified built-in layout presets with transparent margins")
    selection.add_argument("--publish", type=Path, nargs="?", metavar="CAPTURE_DIR",
                           const=False,
                           help="Replace website and repository screenshots with reviewed "
                                 "images from a capture (default: the latest overview capture)")
    parser.add_argument("--any-version", action="store_true",
                        help="Allow a binary whose version differs from src/version.h")
    parser.add_argument("--width", type=int,
                        help=f"Window width (default: {WINDOW_WIDTH}, scaled with the "
                             "desktop font size)")
    parser.add_argument("--height", type=int,
                        help=f"Window height (default: {WINDOW_HEIGHT}, scaled with the "
                             "desktop font size)")
    parser.add_argument("--settle", type=float, default=4,
                        help="Seconds to wait for startup/indexing and again for repainting "
                             "before capture (default: 4)")
    args = parser.parse_args()
    if args.publish is not None:
        publish(args.publish or latest_overview_capture())
        return
    if args.layout_previews:
        captures = LAYOUT_PREVIEWS
    elif args.overview:
        captures = {**OVERVIEW, **PANEL_CAPTURES}
    elif args.panels:
        captures = PANEL_CAPTURES
    else:
        named_captures = {**PANEL_CAPTURES, **GUIDE_CAPTURES}
        captures = {preset: named_captures.get(preset, f"qownnotes-{preset}.webp")
                    for preset in args.presets or ("minimal", "full", "preview-only", "subfolders", "darkmode")}
    args.scale = font_scale(Path(os.environ.get("XDG_CONFIG_HOME",
                                                Path.home() / ".config")))
    args.width = args.width or round(WINDOW_WIDTH * args.scale)
    args.height = args.height or round(WINDOW_HEIGHT * args.scale)
    if args.width < 640 or args.height < 480 or args.settle < 0:
        parser.error("Use dimensions of at least 640x480 and a nonnegative settle time.")
    for command in ("kdotool", "spectacle"):
        if not shutil.which(command):
            parser.error(f"{command} is required; run this from your KDE Plasma desktop.")
    if not args.layout_previews and not shutil.which("cwebp"):
        parser.error("cwebp (from libwebp) is required to save WebP screenshots.")
    imported = import_desktop_session(os.environ, systemd_environment())
    if imported:
        print("Using the Plasma session environment: " + ", ".join(imported), flush=True)
    if os.environ.get("KDE_SESSION_VERSION") != "6":
        parser.error("No running Plasma 6 session found; run this from your KDE Plasma desktop.")
    args.binary = args.binary.absolute()
    if not args.binary.is_file():
        parser.error("Application not found; run `just nix-build` or supply --binary.")
    expected, actual = source_version(), binary_version(args.binary)
    if actual != expected and not args.any_version:
        parser.error(f"{args.binary} is version {actual or 'unknown'}, but the source is "
                     f"{expected}; rebuild with `just nix-build` or pass --any-version.")
    args.output = args.output.absolute()
    targets = [args.output / name for name in captures.values()]
    if any(path.exists() for path in targets):
        parser.error("Output images already exist; choose a new --output directory.")
    if args.layout_previews or args.overview:
        preview_directory = args.output / "layout-previews"
        if preview_directory.exists() and any(preview_directory.iterdir()):
            parser.error("Layout preview images already exist; choose a new --output directory.")
        preview_directory.mkdir(parents=True, exist_ok=True)
    for path in targets:
        path.parent.mkdir(parents=True, exist_ok=True)
    if args.overview:
        coverage = overview_coverage()
        pending = sum(status != "automated" for status in coverage.values())
        print(f"Overview: capturing {len(OVERVIEW)} carousel scenes and {len(PANEL_CAPTURES)} panel scenes; "
              f"{pending} carousel scenes still need "
              "dedicated fixtures (see docs/screenshots.md).", flush=True)
    try:
        active = run("kdotool", "getactivewindow")
    except subprocess.CalledProcessError:
        # An unattended Plasma desktop can have no active window to restore.
        active = ""
    print(f"Window size: {args.width}x{args.height} logical pixels "
          f"(desktop font scale {args.scale:g})", flush=True)
    print("Capturing demo windows. Please avoid switching focus until finished.", flush=True)
    try:
        for preset, output in zip(captures, targets):
            temporary_root = "/tmp/opencode" if Path("/tmp/opencode").is_dir() else None
            with tempfile.TemporaryDirectory(prefix="qownnotes-screenshot-",
                                              dir=temporary_root) as directory:
                with ExitStack() as stack:
                    cloud_url = None
                    if preset in CLOUD_SCENES:
                        note = (ROOT / "scripts/screenshot-notes" /
                                f"{DEFAULT_SELECTED_NOTE}.md").read_text()
                        server = stack.enter_context(demo_server(note))
                        cloud_url = f"http://127.0.0.1:{server.server_port}"
                    capture(args, preset, output, Path(directory), cloud_url)
        if args.overview:
            args.layout_previews = True
            for preset, name in LAYOUT_PREVIEWS.items():
                temporary_root = "/tmp/opencode" if Path("/tmp/opencode").is_dir() else None
                with tempfile.TemporaryDirectory(prefix="qownnotes-layout-preview-",
                                                  dir=temporary_root) as directory:
                    capture(args, preset, args.output / name, Path(directory))
        if args.overview:
            (args.output / "overview-coverage.json").write_text(
                json.dumps(coverage, indent=2) + "\n")
        if args.overview or args.panels:
            (args.output / "panel-coverage.json").write_text(
                json.dumps(PANEL_CAPTURES, indent=2) + "\n")
    finally:
        if active:
            subprocess.run(["kdotool", "windowactivate", active], timeout=30, check=False)


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, OSError, subprocess.SubprocessError) as error:
        sys.exit(f"Screenshot failed: {error}")
