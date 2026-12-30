# Scripts de QOwnNotes

Un script de QOwnNotes es principalmente **JavaScript** en [ archivos Qt QML](https://doc.qt.io/qt-5/qtqml-index.html).

```js
import QtQml 2.0
import QOwnNotesTypes 1.0

Script {
    /**
     * Se ejecutará cuando se inicialice el motor de secuencias de órdenes.
     */
    function init() {
        script.log("¡Hola mundo!");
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
Eche un vistazo a los [scripts de ejemplo](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples) para iniciar rápidamente.
:::

## Repostorio de scripts

En la **Configuración de scripts** también puede instalar scripts directamente desde el [**Repositorio de scripts**](https://github.com/qownnotes/scripts). Existe una aplicación web alojada en la comunidad para buscar scripts en [beurt.github.io/QOwnNoteScriptsList](https://beurt.github.io/QOwnNoteScriptsList/).

Para problemas, preguntas o solicitudes de funciones para scripts del **Repositorio de scripts**, abra una incidencia en la [página de incidencias del repositorio de scripts de QOwnNotes](https://github.com/qownnotes/scripts/issues).

::: tip
Si desea proponer un script para el **Repositorio de scripts**, siga las instrucciones del [Repositorio de scripts de QOwnNotes](https://github.com/qownnotes/scripts).
:::

Si necesita acceder a una determinada funcionalidad en QOwnNotes o tiene preguntas o ideas, abra una incidencia en la [página de incidencias de QOwnNotes](https://github.com/pbek/QOwnNotes/issues).

::: tip
Para el registro, puede utilizar el comando `script.log()` para acceder al _Panel de registros_, que puede encender en el menú _Ventanas/Paneles_.
:::
