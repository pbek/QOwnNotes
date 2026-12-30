# Installer en tant qu'AppImage

Vous pouvez télécharger la dernière AppImage à partir de la [page des versions de QOwnNotes](https://github.com/pbek/QOwnNotes/releases). Elle devrait être nommée `QOwnNotes-x86_64.AppImage` sur cette page.

::: tip
Si vous avez [jq](https://stedolan.github.io/jq/) installé, vous pouvez aussi télécharger la dernière AppImage directement :

```bash
# récupérer la version Linux la plus récente depuis l'API QOwnNotes, analyser le JSON pour obtenir son URL et la télécharger
curl -L https://api.qownnotes.org/latest_releases/linux | jq .url | xargs curl -Lo QOwnNotes-x86_64.AppImage
```

:::

Vous pouvez ensuite modifier les autorisations d'exécution du fichier :

```bash
chmod a+x QOwnNotes-*.AppImage
```

Vous devriez ensuite être en mesure d'exécuter l'AppImage pour lancer QOwnNotes.

Les AppImages actuels de QOwnNotes incluent l’espace utilisateur FUSE requis et ne requièrent pas l’installation de `libfuse2` à part. Le système a tout de même besoin de la prise en charge de FUSE par le noyau. Les AppImages plus anciennes de QOwnNotes peuvent encore nécessiter `libfuse2`.

::: warning
Si vous souhaitez utiliser la **mise à jour automatique**, assurez-vous de placer votre AppImage à un endroit où votre compte utilisateur a un accès en écriture, par exemple quelque part dans votre répertoire personnel.
:::

::: tip
Si vous rencontrez des difficultés pour exécuter l'AppImage parce que votre version de glibc est trop ancienne vous pouvez essayer l'[AppImage d'OBS](https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/AppImage/QOwnNotes-latest-x86_64.AppImage), qui devrait avoir été constuite en utilisant glibc 2.16.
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

## Mode portable

Vous pouvez lancer l’AppImage en **mode portable** en passant l’argument `--portable` :

```bash
./QOwnNotes-x86_64.AppImage --portable
```

En mode portable, toutes les données de l’application sont sauvegardées dans un dossier `Data` à côté du fichier AppImage au lieu de votre répertoire home. Cela inclut :

- Les préférences (`Data/QOwnNotes.ini`)
- La base de données des notes (`Data/QOwnNotes.sqlite`)
- Vos notes (`Data/Notes/`)
- Les scripts, les dictionnaires de vérification orthographique, et d’autres données de l’application

Ainsi, il est très facile de transporter QOwnNotes avec toutes vos notes sur une clé USB ou n’importe quel autre périphérique amovible de stockage.

::: tip
Assurez-vous que le dossier contenant le fichier AppImage est accessible en écriture, afin que le dossier `Data` puisse être créé à côté.
:::

::: tip
Si QOwnNotes affiche `Could not write secret to keychain`, installez les paquets Secret Service manquants sur votre distribution Linux et redémarrez votre session de bureau.

Pour GNOME et les autres environnements reposant sur Secret Service, installez `gnome-keyring`, `libsecret` et `seahorse`.

Pour KDE Plasma, installez un support de KWallet tel que `kwalletmanager`.

QOwnNotes repassera sur le chiffrement obsolète si le porte-clés de l’environnement n’est pas disponible.
:::
