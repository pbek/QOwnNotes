# Installeer als AppImage

U kunt de nieuwste AppImage downloaden van de [QOwnNotes-releasepagina](https://github.com/pbek/QOwnNotes/releases). Het zou op die pagina de naam `QOwnNotes-x86_64.AppImage` moeten hebben.

::: tip
If you have [jq](https://stedolan.github.io/jq/) installed, you can also download the latest AppImage directly:

```bash
# query the latest Linux release from the QOwnNotes API, parse the JSON for the URL and download it
curl -L https://api.qownnotes.org/latest_releases/linux | jq .url | xargs curl -Lo QOwnNotes-x86_64.AppImage
```

:::

Vervolgens kunt u de uitvoeringsrechten voor het bestand wijzigen:

```bash
chmod a+x QOwnNotes-*.AppImage
```

Daarna zou u de AppImage moeten kunnen uitvoeren om QOwnNotes uit te voeren.

Current QOwnNotes AppImages include the required FUSE userspace library and do not require `libfuse2` to be installed separately. The system still needs kernel FUSE support. Older QOwnNotes AppImages may still require `libfuse2`.

::: warning
Als u de **automatische updater** wilt gebruiken, zorg er dan voor dat u uw AppImage op een plaats plaatst waar uw gebruikersaccount schrijftoegang heeft, bijvoorbeeld ergens in uw homedirectory.
:::

::: tip
Als u problemen heeft met het uitvoeren van de AppImage, omdat uw glibc-versie te oud is, kunt u de [AppImage gebouwd op OBS](https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/AppImage/QOwnNotes-latest-x86_64.AppImage) proberen, deze moet worden gebouwd met glibc 2.16.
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

## Portable modus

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

Installeer voor GNOME en andere bureaubladomgevingen met Secret Service de pakketten `gnome-keyring`, `libsecret` en `seahorse`.

Installeer voor KDE Plasma ondersteuning voor KWallet, bijvoorbeeld `kwalletmanager`.

QOwnNotes valt terug op de oudere versleutelingsmethode als de sleutelbos van de bureaubladomgeving niet beschikbaar is.
:::
