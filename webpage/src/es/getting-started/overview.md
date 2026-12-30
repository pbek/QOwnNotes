# Descripción general

<ScreenshotCarousel />

<v-divider />

**Q** es por el [framework Qt](https://www.qt.io/) que se utiliza  
**Own** es debido a que es dueño de sus propias notas  
**Notes** es por las notas que redacta

<v-divider />

[QOwnNotes](https://www.qownnotes.org/) es la aplicación de **bloc de notas en formato Markdown** en archivos de texto plano de **código abierto** (GPL) para **GNU/Linux**, **macOS** y **Windows**, que (opcionalmente) funciona junto a las [**aplicaciones de notas**](https://github.com/nextcloud/notes) de [Nextcloud](https://nextcloud.com/) y [ownCloud](https://owncloud.org/).

::: tip
Únase a nuestro [grupo de Telegram](https://t.me/QOwnNotes) para discutir, aprender y conectarse con la comunidad de QOwnNotes.
:::

[Comprender el concepto de QOwnNotes](concept.md)

## Características

- Puede usar sus **archivos de texto o markdown existentes**, sin necesidad de importarlos
- QOwnNotes está escrito en C ++ y optimizado para **bajo consumo de recursos** (sin CPU y aplicación de Electron que consume mucha memoria)
- **Importación de Evernote y Joplin**
- **Compatible** con la aplicación de [notas](https://apps.nextcloud.com/apps/notes) de **Nextcloud / ownCloud**, las versiones **móviles** y Nextcloud Text
- Cree **tarjetas de [Nextcloud Deck](https://apps.nextcloud.com/apps/deck)** y enlácelas a sus notas
- Soporte para **compartir notas** en su servidor de **ownCloud** / **Nextcloud**
- Administre sus **listas de elementos pendientes** de Nextcloud / ownCloud (**Nextcloud tasks** o **Tasks Plus** / **Calendar Plus**) o use otro servidor de **CalDAV** con el cual sincronizar sus tareas
- Las versiones **antiguas** de sus notas pueden ser **restauradas** desde su servidor de **Nextcloud / ownCloud**
- **Las notas en la papelera** pueden **restauradas** desde su servidor de **Nextcloud/ownCloud**
  - También existen modos de **papelera local** y **papelera del sistema**
- **Los cambios externos** de los archivos de notas son **supervisados** (las notas o la lista de notas se vuelven a cargar)
- Soporte para **etiquetado jerárquico de notas** y **subcarpetas de notas**
  - Incluye la posibilidad de mover y reorganizar subcarpetas con actualizaciones de enlaces y visibilidad selectiva de las mismas
- Enlaces **opcionales al estilo de wiki** para notas, como `[[Note]]`. Completado automático, anclajes de encabezado, alias, enlaces entrantes y soporte para refactorización
- Las [**incrustaciones de notas**](markdown.md#note-embeds), como `![[Note]]` y `![[Note#Heading]]`, muestran el contenido de origen en la vista previa de Markdown, independientemente de que estén habilitados los enlaces de estilo wiki. Coloca la incrustación en una línea aparte o usa **Insertar → Incrustar nota…** para elegir una nota o un encabezado. Sigue el enlace al origen para editar el contenido incrustado.
- **Cifrado** opcional de notas, AES-256 está integrado, o puede utilizar métodos de cifrado personalizados como **[Keybase.io](https://keybase.io/)** ([encryption-keybase.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/encryption-keybase.qml)) o **PGP** ([encryption-pgp.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/encryption-pgp.qml))
- La **carpeta de notas** se puede **elegir libremente** (se pueden utilizar múltiples carpetas de notas)
- Es posible **buscar partes de palabras** en las notas. Los resultados de la búsqueda se resaltan en las notas
- [**Extensión del navegador**](browser-extension.md) para **agregar notas a partir del texto seleccionado**, **hacer capturas de pantalla** o **administrar sus marcadores**
- Compatibilidad con [**corrector ortográfico**](../editor/spellchecking.md), [**LanguageTool**](../editor/languagetool.md) opcional, [**Harper**](../editor/harper.md) opcional, y [**Markdown LSP**](../editor/markdownlsp.md) opcional (por ejemplo, [Marksman](https://github.com/artempyanykh/marksman) para completado y diagnósticos, o [Rumdl](https://github.com/rvben/rumdl) para linting)
- **Modo portátil** para llevar consigo QOwnNotes en memorias USB
- **Soporte de secuencias de órdenes** y un [**repositorio de scripts**](https://github.com/qownnotes/scripts) en línea desde el que puede instalar scripts dentro de la aplicación
- Soporte de **IA** integrado con integración de scripts para proveedores como **OpenAI** y **Groq**
  - Incluye un servidor **MCP** integrado para que los agentes de IA externos puedan buscar y recuperar notas de forma segura
- **Modo Vim**
- **[Aplicación web](web-app.md)** para **insertar fotos desde su teléfono móvil** en la nota actual en QOwnNotes en su escritorio

## Apariencia

- **Resaltado de Markdown** de notas y un **modo de vista previa de Markdown**
  - Incluye **vistas previas de imágenes en línea**, **plegado de encabezados de Markdown** y ocultación opcional de la sintaxis de formato Markdown
- Compatibilidad con **el tema oscuro** con cambio inmediato y **modos de color** personalizados con su propio **color de énfasis**.
- **Soporte de temas** para el **resaltador de sintáxis de Markdown**
- Puedes reorganizar, desacoplar o apilar los [paneles](/panels/) para adaptar tu espacio de trabajo.
- Soporte para **iconos de tema de escritorio gratuito**, puede usar QOwnNotes con sus **iconos de escritorio nativos** y con su **tema de escritorio oscuro favorito**
- **Modo sin distracciones**, **Modo de pantalla completa** y **Modo de máquina de escribir**
- **Números de línea**
- **Selección de bloque** y otros flujos de trabajo de editor para usuarios avanzados
- Compatibilidad con **atajos de teclado globales en Wayland**
- **Las diferencias** entre la nota actual y la nota modificada externamente se **se muestran** en un diálogo

## Idioma

- **Disponible en más de 60 idiomas diferentes** como inglés, alemán, francés, polaco, chino, japonés, ruso, portugués, húngaro, holandés y español
  - [Su ayuda](../contributing/translation.md) es muy apreciada para mejorar estas traducciones o para traducir QOwnNotes en más idiomas.

<style>
.v-divider {
  margin: 20px;
}

.sheet {
  position: absolute;
  bottom: 50px;
  background-color: rgba(0,0,0, 0.5);
  color: white;
  text-align: center;
  display: flex;
  align-items:center;
  justify-content:center;
  height: 50px;
  width: 100%;
}

.v-window__next {
  right: 0;
}

@media (max-width: 500px) {
  .v-carousel {
    height: 400px!important;
  }
}

@media (max-width: 350px) {
  .v-carousel {
    height: 250px!important;
  }
}

@media (max-width: 200px) {
  .v-carousel {
    height: 150px!important;
  }
}
</style>
