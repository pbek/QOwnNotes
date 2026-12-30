# Instalar en macOS ™

Descargue la última **imagen de disco de macOS** desde los[lanzamientos de QOwnNotes en GitHub](https://github.com/pbek/QOwnNotes/releases). Ábrala y arrastre la aplicación **QOwnNotes** a su **carpeta de aplicaciones**.

La primera vez, debe hacer clic derecho en la aplicación y hacer clic en **Abrir** para abrir QOwnNotes.

El lanzamiento de GitHub `QOwnNotes.dmg` es un **binario universal**, creado con **Qt6**. Necesita al menos macOS 13 (Ventura) para ejecutar el binario universal.

La versión legado de Qt5 está disponible como `QOwnNotesQt5.dmg`. No puede usar el actualizador interno con esta versión, por lo que tendrá que descargar nuevas versiones manualmente.

::: warning
Si recibe un mensaje de error `QOwnNotes.app no se puede abrir porque no se puede verificar el desarrollador`, debe visitar su **Configuración de seguridad** de macOS y hacer clic en `Abrir de todos modos`.

Para sacar la aplicación de la cuarentena también puede ejecutar el siguiente comando en la terminal:

```bash
xattr -r -d com.apple.quarantine /Applications/QOwnNotes.app
```

:::

::: tip
La aplicación utiliza su **actualizador interno** para actualizarse. Puede ver la última versión en la parte inferior derecha de la aplicación.
:::

## Homebrew

Homebrew deshabilitó su [cask oficial de QOwnNotes](https://formulae.brew.sh/cask/qownnotes) el 1 de septiembre de 2026 porque no superó las comprobaciones de Gatekeeper. Para instalar la aplicación directamente, usa la imagen de disco de GitHub indicada arriba.

El [repositorio de terceros Open Tap](https://github.com/open-tap/homebrew-casks) ofrece un cask que descarga la imagen de disco de GitHub y elimina la cuarentena de macOS durante la instalación:

```bash
brew install --cask open-tap/casks/qownnotes
```

## Nix

También puede instalar QOwnNotes con el [gestor de paquetes de Nix](https://wiki.nixos.org/wiki/Nix_package_manager) en macOS de forma nativa en **x86 y Apple Silicon**. Consulte [Instalar mediante Nix](./nix.md).

::: tip
¡Lo mejor es utilizar el canal inestable de NixOS para obtener la última versión de QOwnNotes!
:::
