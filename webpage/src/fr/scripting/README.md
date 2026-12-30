# Scripts QOwnNotes

Un script QOwnNotes est principalement du **JavaScript** dans des [fichiers Qt QML](https://doc.qt.io/qt-5/qtqml-index.html).

```js
import QtQml 2.0
import QOwnNotesTypes 1.0

Script {
    /**
     * Sera exécuté lors de l’initialisation du moteur de scripts
     */
    function init() {
        script.log("Hello world!");
    }
}
```

## Create or edit a local script

Open **Settings → Scripting → Add script → New script…** to write a QML script without leaving QOwnNotes.

![Create a local script dialog showing the note-properties template in the syntax-highlighted QML editor](/screenshots/screenshot-local-script.webp)

1. Choose a **Template**. **Blank script** gives you a minimal starting point. **Add properties to new notes** sets `status` to `draft` and `created` to today's date when those properties are missing. **Change the name of new notes** prefixes new note headings with the current date.
2. Enter a **File name** and edit the code. The editor highlights QML syntax and shows line numbers. Click **Check syntax** to check your changes without running the script.
3. Click **Create script**. QOwnNotes adds `.qml`, saves the file in the `local-scripts` data folder shown under **Save to**, and adds the script to the list. New scripts start disabled. Check the box next to your script to enable it, then create a note to try either example.

Use **Add script → Open local scripts folder** to find the source file.

To use a QML file from somewhere else, choose **Add existing local script…**. Select a local script and click **Edit source…** to make changes. Saving an enabled script reloads the scripting engine. Scripts installed from the repository are managed separately and cannot be edited here.

To adapt the examples, see the [`onNewNote` hook](hooks.md#onnewnote) and the [`Note` property methods](classes.md#note-front-matter).

::: tip
Jetez un œil aux [exemples de scripts](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples) pour démarrer plus rapidement.
:::

## Dépôt de scripts

Dans les **Préférences de script**, vous pouvez aussi installer des scripts directement depuis leur [**dépôt**](https://github.com/qownnotes/scripts). Il existe un site hébergé par la communauté sur : [https://beurt.github.io/QOwnNoteScriptsList](https://beurt.github.io/QOwnNoteScriptsList/) pour chercher des scripts.

Pour les problèmes, questions ou demandes de fonctionnalités pour les scripts du **dépôt de scripts**, veuillez ouvrir un ticket sur la [page des issues du dépôt de scripts QOwnNotes](https://github.com/qownnotes/scripts/issues).

::: tip
Si vous souhaitez proposer un script pour le **dépôt de scripts**, veuillez suivre les instructions du [dépôt de scripts QOwnNotes](https://github.com/qownnotes/scripts).
:::

Si vous avez besoin d'accéder à une certaine fonctionnalité dans QOwnNotes ou si vous avez des questions ou des idées, veuillez ouvrir un ticket sur la [page des issues QOwnNotes](https://github.com/pbek/QOwnNotes/issues).

::: tip
Pour la journalisation, vous pouvez utiliser la commande `script.log()` pour enregistrer dans le _Panneau Journal_, que vous pouvez activer dans le menu _Fenêtre / Panneaux_.
:::
