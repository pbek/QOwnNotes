# Als AppImage installieren

Sie können das neueste AppImage von der Seite [QOwnNotes-Versionen](https://github.com/pbek/QOwnNotes/releases) herunterladen. Es sollte auf dieser Seite in etwa `QOwnNotes-x86_64.AppImage` heißen.

::: tip
If you have [jq](https://stedolan.github.io/jq/) installed, you can also download the latest AppImage directly:

```bash
# fragen Sie die neueste Linux-Version von der QOwnNotes-API ab, parsen Sie die JSON nach der URL und laden Sie sie runter
curl -L https://api.qownnotes.org/latest_releases/linux | jq .url | xargs curl -Lo QOwnNotes-x86_64.AppImage
```

:::

Danach können Sie die Ausführungsberechtigungen für die Datei ändern:

```bash
chmod a+x QOwnNotes-*.AppImage
```

Nachher sollten Sie das AppImage ausführen können, um QOwnNotes zu starten.

Current QOwnNotes AppImages include the required FUSE userspace library and do not require `libfuse2` to be installed separately. The system still needs kernel FUSE support. Older QOwnNotes AppImages may still require `libfuse2`.

::: warning
Wenn Sie den **automatischen Updater** verwenden möchten, stellen Sie bitte sicher, dass Sie Ihr AppImage an einem Ort ablegen, auf den Ihr Benutzerkonto Schreibzugriff hat, z.B. irgendwo in Ihrem Home-Verzeichnis.
:::

::: tip
Falls Sie Problem beim Starten des AppImages haben, weil Ihre glibc-Version zu alt ist, können Sie das [AppImage basierend auf OBS](https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/AppImage/QOwnNotes-latest-x86_64.AppImage) ausprobieren, das mit glibc 2.16 erstellt worden sein müsste.
:::

## Fcitx input on KDE Plasma Wayland

If Chinese or other input through Fcitx 5 does not work in the AppImage on **KDE Plasma with native Wayland**, a global `QT_IM_MODULE=fcitx` setting may be the cause. The AppImage bundles its own Qt but currently does not include the Fcitx Qt input-method plugin. Explicitly requesting that plugin prevents Qt from using native Wayland input.

Fully quit QOwnNotes first, including any instance in the system tray, then try:

```bash
env -u QT_IM_MODULE ./QOwnNotes-x86_64.AppImage
```

If you also have `QT_IM_MODULES` configured, unset both variables for this launch:

```bash
env -u QT_IM_MODULE -u QT_IM_MODULES ./QOwnNotes-x86_64.AppImage
```

Select **Fcitx 5** in Plasma's **System Settings → Virtual Keyboard** so that Plasma starts it with the required Wayland connection. See [Fcitx's Plasma/Wayland guidance](https://fcitx-im.org/wiki/Using_Fcitx_5_on_Wayland#KDE_Plasma).

These commands only change the environment for this launch. If this resolves the problem, use the same environment override in an application-specific launcher rather than changing your global input-method settings.

::: warning
This workaround is for native Wayland input on KDE Plasma, not X11/XWayland.
Do not unset input-method variables globally: other applications may need them.
If you need direct Fcitx Qt integration, consider the native QOwnNotes package
from your distribution instead.
:::

For the investigation and confirmed workaround, see [issue #3849](https://github.com/pbek/QOwnNotes/issues/3849).

## Portabler Modus

You can run the AppImage in **portable mode** by passing the `--portable` argument:

```bash
./QOwnNotes-x86_64.AppImage --portable
```

In portable mode all application data is stored in a `Data` folder next to the AppImage file instead of in your home directory. This includes:

- Settings (`Data/QOwnNotes.ini`)
- The notes database (`Data/QOwnNotes.sqlite`)
- Your notes (`Data/Notes/`)
- Scripts, spell-check dictionaries, and other application data

This makes it easy to carry QOwnNotes together with all your notes on a USB drive or any other portable storage device.

::: tip
Make sure the directory containing the AppImage file is writable, so that the `Data` folder can be created next to it.
:::

::: tip
If QOwnNotes logs `Could not write secret to keychain`, install the missing Secret Service packages on your Linux distribution and restart your desktop session.

Installieren Sie für GNOME und andere Desktopumgebungen mit Secret Service die Pakete `gnome-keyring`, `libsecret` und `seahorse`.

Installieren Sie für KDE Plasma KWallet-Unterstützung, beispielsweise `kwalletmanager`.

Ist der Schlüsselbund der Desktopumgebung nicht verfügbar, verwendet QOwnNotes das ältere Verschlüsselungsverfahren.
:::
