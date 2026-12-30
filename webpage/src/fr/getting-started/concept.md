# Concept

<style>
  /* Remove max-width for content so there is enough space for the Mermaid diagram */
  /* This targets the VuePress content container on this page only using :has() */
  body:has(.concept-page-marker) main.vp-page > div {
    max-width: none !important;
  }
</style>

<div class="concept-page-marker" style="display: none;"></div>

```mermaid desktop
graph TB
    subgraph Your computer
        qon((QOwnNotes))-->md{{"Markdown files"}}
        sync("Nextcloud Sync")-->md
        qon-comp("Browser extension")-->qon
        qc("Command-line snippet manager")-->qon
        tui("QOwnNotes TUI")-->md
        homepage("Homepage dashboard")-->qon
    end
    subgraph Your Nextcloud server
        qon-nc("QOwnNotes Nextcloud App")-->ncs[("Nextcloud server")]
        nc-deck-app("Nextcloud Deck")-->ncs
    end

    qon-mob("QOwnNotes Android")-->qon-nc
    qon-web-app("QOwnNotes web application")-->qon
    qon-->qon-nc
    qon-->ncs
    qon-->nc-deck-app
    sync-->ncs
    qon-.->lt("LanguageTool service")
    qon-.->harper("Harper service")
    qon-.->qon-web-api("api.qownnotes.org")
    qon-web-api-->github("GitHub")

    style qon fill:#d0d0ff,stroke:#333,stroke-width:4px,color:#1f1f1f
    click qon "/getting-started/concept.html#qownnotes" "QOwnNotes Desktop Application for managing your notes on your desktop computer"
    click md "/getting-started/concept.html#markdown-note-files" "Markdown, media and attachment files in your note folder"
    click qon-comp "/getting-started/concept.html#qownnotes-browser-extension" "QOwnNotes browser extension for managing bookmarks in markdown files and as web clipper"
    click qc "/getting-started/concept.html#qownnotes-command-line-snippet-manager" "QOwnNotes command-line snippet manager"
    click tui "/getting-started/concept.html#qownnotes-tui" "QOwnNotes TUI, a keyboard-first terminal browser and editor for your Markdown note folders"
    click homepage "/getting-started/concept.html#homepage-dashboard" "Homepage dashboard using QOwnNotes bookmark suggestions"
    click sync "/getting-started/concept.html#nextcloud-desktop-sync-client" "Nextcloud desktop sync client to sync your notes to your server"
    click ncs "/getting-started/concept.html#nextcloud-server" "Nextcloud server to host your notes and other files"
    click qon-nc "/getting-started/concept.html#qownnotes-nextcloud-app" "QOwnNotes Nextcloud App to edit your notes in the web and to provide the APIs for QOwnNotes Desktop and Android"
    click qon-mob "/getting-started/concept.html#qownnotes-android" "QOwnNotes Android, an offline-capable Markdown notes app for Android"
    click nc-deck-app "/getting-started/concept.html#nextcloud-deck-server-app" "Nextcloud Deck server app to manage reminders and todo lists in the web"
    click qon-web-app "/getting-started/concept.html#qownnotes-web-app" "QOwnNotes Web App to send photos from your mobile phone"
    click lt "/editor/languagetool.html" "Optional LanguageTool server for grammar and style checking"
    click harper "/editor/harper.html" "Optional Harper service for offline grammar and style checking"
    click qon-web-api "/getting-started/concept.html#api-qownnotes-org"
```

```mermaid mobile
---
title: Your computer
---
graph TB
    qon-comp("Browser<br>extension")-->qon
    qc("Command-line<br>snippet manager")-->qon
    homepage("Homepage<br>dashboard")-->qon
    qon((QOwnNotes))-->md{{"Markdown files"}}
    tui("QOwnNotes<br>TUI")-->md
    sync("Nextcloud<br>Sync")-->md
    qon ~~~ tui
    qon ~~~ sync

    style qon fill:#d0d0ff,stroke:#333,stroke-width:4px,color:#1f1f1f
    click qon "/getting-started/concept.html#qownnotes" "QOwnNotes Desktop Application for managing your notes on your desktop computer"
    click md "/getting-started/concept.html#markdown-note-files" "Markdown, media and attachment files in your note folder"
    click qon-comp "/getting-started/concept.html#qownnotes-browser-extension" "QOwnNotes browser extension for managing bookmarks in markdown files and as web clipper"
    click qc "/getting-started/concept.html#qownnotes-command-line-snippet-manager" "QOwnNotes command-line snippet manager"
    click tui "/getting-started/concept.html#qownnotes-tui" "QOwnNotes TUI, a keyboard-first terminal browser and editor for your Markdown note folders"
    click homepage "/getting-started/concept.html#homepage-dashboard" "Homepage dashboard using QOwnNotes bookmark suggestions"
    click sync "/getting-started/concept.html#nextcloud-desktop-sync-client" "Nextcloud desktop sync client to sync your notes to your server"
```

```mermaid mobile
graph LR
    qon((QOwnNotes))-->qon-nc
    qon-->nc-deck-app
    qon-->ncs
    qon-mob("QOwnNotes<br>Android")-->qon-nc
    sync("Nextcloud<br>Sync")-->ncs
    subgraph server [Your Nextcloud server]
        qon-nc("QOwnNotes<br>Nextcloud App")
        nc-deck-app("Nextcloud Deck")
        ncs[("Nextcloud server")]
    end

    style qon fill:#d0d0ff,stroke:#333,stroke-width:4px,color:#1f1f1f
    click qon "/getting-started/concept.html#qownnotes" "QOwnNotes Desktop Application for managing your notes on your desktop computer"
    click sync "/getting-started/concept.html#nextcloud-desktop-sync-client" "Nextcloud desktop sync client to sync your notes to your server"
    click ncs "/getting-started/concept.html#nextcloud-server" "Nextcloud server to host your notes and other files"
    click qon-nc "/getting-started/concept.html#qownnotes-nextcloud-app" "QOwnNotes Nextcloud App to edit your notes in the web and to provide the APIs for QOwnNotes Desktop and Android"
    click qon-mob "/getting-started/concept.html#qownnotes-android" "QOwnNotes Android, an offline-capable Markdown notes app for Android"
    click nc-deck-app "/getting-started/concept.html#nextcloud-deck-server-app" "Nextcloud Deck server app to manage reminders and todo lists in the web"
```

```mermaid mobile
---
title: Other services
---
graph TB
    qon-web-app("QOwnNotes<br>web application")-->qon
    qon((QOwnNotes))-.->lt("LanguageTool<br>service")
    qon-.->harper("Harper<br>service")
    qon-.->qon-web-api("api.qownnotes.org")
    qon-web-api-->github("GitHub")

    style qon fill:#d0d0ff,stroke:#333,stroke-width:4px,color:#1f1f1f
    click qon "/getting-started/concept.html#qownnotes" "QOwnNotes Desktop Application for managing your notes on your desktop computer"
    click qon-web-app "/getting-started/concept.html#qownnotes-web-app" "QOwnNotes Web App to send photos from your mobile phone"
    click lt "/editor/languagetool.html" "Optional LanguageTool server for grammar and style checking"
    click harper "/editor/harper.html" "Optional Harper service for offline grammar and style checking"
    click qon-web-api "/getting-started/concept.html#api-qownnotes-org"
```

## QOwnNotes

- QOwnNotes **stocke les notes** dans votre dossier de notes **sous forme de fichiers Markdown**
- Il peut parler à votre serveur Nextcloud / ownCloud **pour partager publiquement des notes** avec d'autres personnes
- Vous pouvez aussi **accéder à votre historique de notes et à votre corbeille** sur votre serveur Nextcloud / ownCloud via l’[Application Nextcloud QOwnNotes](#qownnotes-nextcloud-app)
- Les listes de tâches sur votre serveur Nextcloud / ownCloud sont accessibles depuis QOwnNotes
- **QOwnNotes ne synchronise pas vos notes** et vos fichiers multimédias / pièces jointes !
  - La synchronisation de fichiers est une entreprise complexe, il existe déjà d'excellentes solutions de synchronisation de fichiers (voir [Client de synchronisation de bureau Nextcloud](#nextcloud-desktop-sync-client))

## Fichiers de notes en Markdown

- Vous **possédez** toutes vos notes et fichiers multimédias / pièces jointes !
- Vos notes sont stockées sous forme de **fichiers Markdown en texte brut** sur votre ordinateur de bureau
- Vous pouvez utiliser n'importe quel éditeur de texte que vous aimez à côté de QOwnNotes pour afficher ou modifier vos fichiers de notes
- **Synchronisez vos notes** avec d'autres appareils (bureau et mobile) avec votre client de synchronisation [Nextcloud](https://nextcloud.com/) ou [ownCloud](https://owncloud.org/) sur votre serveur

### Symlinks to external notes and folders

By default, notes and subfolders linked to locations outside the note folder are hidden. Links whose targets stay inside the note folder continue to work.

To edit external Markdown files through symlinks, select the note folder in **Settings → Note folders** and enable **Allow external symlinks (unsafe)**. For linked directories, also enable **Use note subfolders**. The permission applies only to that note folder and takes effect after closing settings.

::: warning
Enable this only for trusted note folders. Editing or renaming a note inside a linked
directory modifies the external files. Links received through syncing or shared repositories
can point to sensitive files. Other path security checks remain enabled.
:::

Deleting a symlinked subfolder removes only the link, not the target directory. Broken links and recursive directory links are not shown.

## Extension de navigateur QOwnNotes

Vous pouvez gérer vos **signets de navigateur** avec QOwnNotes ou l'utiliser comme **web clipper**.

Le même système d’analyse et d’indexage des signets peut également être utilisé dans une API locale de suggestion pour [Homepage](https://github.com/gethomepage/homepage).

::: tip
Les extensions de navigateur fonctionnent **hors ligne**, aucune connexion Internet n'est nécessaire. Voir [extension de navigateur QOwnNotes Web Companion](browser-extension.md) pour plus d'informations.
:::

## Tableau de bord Homepage

QOwnNotes peut ouvrir un point d’accès local HTTP pour le support du `suggestionUrl` de [Homepage](https://github.com/gethomepage/homepage), utilisant le même système d’analyse et d’indexage des signets utilisé par le Web Companion.

- Activez-le dans les `Préférences -> Extension de navigateur / snippets de commandes`
- Cochez `Activer le serveur de socket`
- Dans `API de suggestion de signets`, cochez `Activer l’API de suggestion de signets compatible avec Homepage`
- Choisissez un port pour le point d’accès local
- Configurez optionnellement un jeton de sécurité si vous souhaitez que les requêtes Homepage soient authentifiées
- Le service est lié uniquement à `127.0.0.1`

Le point d’accès est disponible avec `GET /suggest?q=home` et supporte un paramètre optionnel `limit` (par défaut : `10`, maximum : `50`) et un paramètre optionnel `token`.

Si vous utilisez les ressources personnalisées de Homepage de `docs/homepage/custom.js`, `QON_TOKEN` doit être le même jeton de sécurité que celui que vous avez configuré dans QOwnNotes.

Exemple de configuration Homepage :

```yaml
search:
  provider: custom
  url: https://example.com/search?q=
  suggestionUrl: http://127.0.0.1:22224/suggest?q=
  showSearchSuggestions: true
```

::: tip
Visitez [API de suggestion Homepage](homepage-suggestion-api.md) pour plus d’informations, dont les fichiers de configuration à modifier et comment utiliser les ressources de `docs/homepage`.
:::

## Gestionnaire de snippets en ligne de commande de QOwnNotes

Vous pouvez gérer vos **snippets** avec QOwnNotes et les exécuter depuis la ligne de commande.

::: tip
Visitez [Gestionnaire de snippets en ligne de commande QOwnNotes](command-line-snippet-manager.md) pour plus d'informations.
:::

## TUI QOwnNotes

Vous pouvez **parcourir et modifier vos notes dans le terminal** avec la [TUI de QOwnNotes](https://github.com/qownnotes/qownnotes-tui) orientée-clavier. Elle fonctionne directement sur vos fichiers de note Markdown locaux et **utilise les dossiers de notes configurés dans QOwnNotes**, selon ses préférences en termes de tri de notes.

::: tip
Visitez [TUI QOwnNotes](qownnotes-tui.md) pour plus d’informations.
:::

## Service LanguageTool

QOwnNotes peut utiliser un service [LanguageTool](https://languagetool.org/) local ou distant pour une **vérification de la grammaire et du style** dans l’éditeur de notes.

- Il est **optionnel** et fonctionne avec le système de vérification orthographique existant
- Activez-le dans les `Préférences -> Éditeur`, puis configurez l’**URL du serveur**, la **langue**, une **clé d’API** optionnelle, et les catégories que vous souhaitez vérifier
- Vous pouvez aussi l’activer ou les désactiver rapidement dans le menu **Orthographe** avec l’option `Vérifier la grammaire avec LanguageTool`
- Des suggestions et actions sont disponibles dans le menu contextuel de l’éditeur pour les problèmes détectés

::: tip
Voir [LanguageTool](../editor/languagetool.md) pour plus d’informations.
:::

## Service Harper

QOwnNotes peut utiliser un service local [Harper](https://writewithharper.com/) pour une **vérification de la grammaire et du style** dans l’éditeur de notes.

- Il est **optionnel** et fonctionne avec le système de vérification orthographique existant
- Activez-le dans les `Préférences -> Éditeur -> Harper`, puis configurez la **couche de transport**, la commande `harper-ls` ou la cible TCP, le **dialecte** et les règles que vous souhaitez utiliser
- Vous pouvez aussi l’activer ou les désactiver rapidement dans le menu **Édition** avec l’option `Vérifier la grammaire avec Harper`
- Des suggestions de correction des problèmes détectés et des actions pour les ignorer sont disponibles dans le menu contextuel de l’éditeur

::: tip
Voir [Harper](../editor/harper.md) pour plus d’informations.
:::

## Client de synchronisation Nextcloud pour ordinateur de bureau

**Synchronisez vos notes** avec d'autres appareils (ordinateur de bureau & mobile), vers votre serveur grâce aux clients [Nextcloud](https://nextcloud.com/) ou [ownCloud](https://owncloud.org/).

::: tip
Bien sûr, d'autres solutions comme **Dropbox**, **Syncthing**, **Seafile** ou BitTorrent Sync peuvent également être utilisées pour synchroniser vos notes ou d'autres fichiers.

Vous pouvez également utiliser **git** pour synchroniser, par exemple avec [gitomatic](https://github.com/muesli/gitomatic/).
:::

## Serveur Nextcloud

Pour travailler en ligne avec vos notes vous pouvez utiliser des serveurs, tels que [Nextcloud](https://nextcloud.com/) ou [ownCloud](https://owncloud.org/).

Vous pouvez héberger votre propre serveur ou faire appel à une solution hébergée.

Il existe une [liste de fournisseurs Nextcloud gérée par la communauté](https://github.com/nextcloud/providers#providers), ainsi qu'une [liste d'appareils fonctionnant avec Nextcloud](https://nextcloud.com/devices/).

::: tip
Bien sûr, d'autres solutions comme **Dropbox**, **Syncthing**, **Seafile** ou BitTorrent Sync peuvent également être utilisées pour héberger vos notes ou d'autres fichiers.
:::

## Application Nextcloud QOwnNotes

[**QOwnNotes pour Nextcloud**](https://github.com/qownnotes/qownnotes-nextcloud) vous permet de **modifier vos notes depuis le Web**, y compris les **sous-dossiers de notes** et les **tags**, et fournit les API serveur pour les applications QOwnNotes pour bureau et pour Android.

- Les notes restent des **fichiers Markdown ordinaires** dans votre Nextcloud
- Les tags sont partagés avec les applications QOwnNotes pour bureau et pour Android à travers le `notes.sqlite` du dossier de notes
- Accès à vos **notes de la corbeille** et vos **versions de notes** côté-serveur

::: tip
Pour plus d’informations, visitez [Application Nextcloud QOwnNotes](qownnotes-nextcloud.md).
:::

<small>L’application Nextcloud QOwnNotes remplace l’ancienne application [QOwnNotesAPI](https://github.com/pbek/qownnotesapi) et, pour QOwnNotes Android, l’application serveur [Nextcloud Notes](https://github.com/nextcloud/notes). QOwnNotesAPI reste disponible pour les serveurs ownCloud.</small>

## Application serveur Nextcloud Deck

Vous pouvez utiliser QOwnNotes pour rapidement créer des **cartes** dans [**Nextcloud Deck**](https://github.com/nextcloud/deck).

## QOwnNotes Android

[QOwnNotes pour Android](https://github.com/qownnotes/qownnotes-android) est l’application recommandée pour accéder à vos notes Nextcloud / ownCloud depuis votre **appareil mobile**.

C’est une **application de notes Markdown pouvant fonctionner hors-ligne** pour Android qui se synchronise avec votre serveur Nextcloud à travers l’[application Nextcloud QOwnNotes](#qownnotes-nextcloud-app).

- Elle utilise **Room** comme source de vérité locale, les modifications étant immédiatement mises en cache et synchronisées dès que le serveur est atteignable
- Elle interagit avec l’**application Nextcloud QOwnNotes** sur votre serveur, vous donnant accès à votre **historique de versions de notes** et à la **corbeille distante**
- Elle supporte l’importation du **Single Sign-On** depuis l’application Android de Nextcloud Files
- Elle peut faire une prévisualisation des **Markdown CommonMark et GitHub Flavored**, des listes de cases à cocher à trois états (non fait, fait et partiel), les liens-wiki, les tableaux, le code délimité, et les images distantes
- Elle fournit un **éditeur Markdown** avec des actions de formattage, annuler/refaire, une préservation de curseur, et une persistance des brouillons locaux
- Elle permet d’enregistrer des **notes favorites** avec une possibilité de les voir hors-ligne et un tri avec les favoris en premier
- Elle peut créer des notes à partir du **texte partagé par d’autres applications Android**
- Elle offre des **thèmes clair et sombre** sur Android 9+

::: tip
Visitez [QOwnNotes Android](qownnotes-android.md) pour plus d’informations.
:::

### Autres applications Android

- [Nextcloud Notes for Android](https://play.google.com/store/apps/details?id=it.niedermann.owncloud.notes) (tiers)
- Vous pouvez aussi utiliser un outil de synchronisation comme _Synchronize Ultimate_ ou _FolderSync_ pour synchroniser vos fichiers de notes et utiliser des logiciels comme _neutriNotes_ ou [**Markor**](https://f-droid.org/packages/net.gsantner.markor/) pour modifier vos notes

### iOS

- [CloudNotes for iOS](https://itunes.apple.com/de/app/cloudnotes-owncloud-notes/id813973264?mt=8) (tiers)

::: tip
Vous pouvez aussi utiliser [Notebooks](https://itunes.apple.com/us/app/notebooks-write-and-organize/id780438662) et synchroniser vos notes via WebDAV, il y a un bon tutoriel sur [Taking Notes with Nextcloud, QOwnNotes, and Notebooks](https://lifemeetscode.com/blog/taking-notes-with-nextcloud-qownnotes-and-notebooks)
:::

## api.qownnotes.org

Il s'agit d'un service en ligne fourni par QOwnNotes pour vérifier si une nouvelle version de l'application est disponible.

Il communique avec GitHub et s'enquiert de la dernière version, récupère l'URL de téléchargement appropriée et compile – en HTML – le journal des modifications (changelog) par rapport à la version de QOwnNotes que vous utilisez actuellement. Il les affiche ensuite dans la boîte de dialogue de mise à jour.

Il fournit également le [Flux RSS « Release »](http://api.qownnotes.org/rss/app-releases) et une implémentation de l'ancienne API de vérification des mises à jour pour les anciennes versions de QOwnNotes.

::: tip
Vous pouvez voir le code source de [api.qownnotes.org](https://api.qownnotes.org) sur [GitHub](https://github.com/qownnotes/api).
:::

## Application Web QOwnNotes

Vous pouvez insérer des photos depuis votre téléphone mobile vers la note courante dans QOwnNotes sur l'application de bureau via l'**application Web** disponible sur [app.qownnotes.org](https://app.qownnotes.org/).

::: tip
Visitez [Application Web QOwnNotes](web-app.md) pour plus d’informations.
:::
