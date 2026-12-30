# Apuntes de Markdown

This Markdown cheatsheet is intended as a quick reference and showcase of the Markdown syntax in QOwnNotes.

## Encabezados

Use ATX headings to structure your texts.

```markdown
# Encabezado 1

## Encabezado 2

### Encabezado 3

#### Encabezado 4

##### Encabezado 5

###### Encabezado 6
```

::: tip
El **panel de navegación** muestra la estructura de sus encabezados.
:::

Alternatively, for H1 and H2, you can also use Setext headings:

```markdown
Alt-H1
======

Alt-H2
------
```

::: tip
Por defecto, QOwnNotes crea el **nombre de archivo de una nota** a partir del **encabezado 1** (h1).
:::

## Énfasis

<!-- prettier-ignore -->
```markdown
Aplique un estilo de énfasis, también conocido como cursiva, usando *asteriscos*.

Aplique un estilo fuerte de énfasis, también conocido como negrita, usando **asteriscos** o _guiones bajos_.

Aplique un estilo de énfasis combinado con **asteriscos y _guiones bajos_**.
```

::: tip
Puede usar el [atajo](./shortcuts.md) <kbd>Ctrl + B</kbd> para poner el texto en negrita y <kbd>Ctrl + I</kbd> para ponerlo en cursiva.
:::

## Subrayar

También existe una configuración opcional para habilitar la renderización del subrayado en la _Configuración de la vista previa_.

```markdown
_subrayado_
```

::: tip
Puede utilizar el [atajo](./shortcuts.md) <kbd>Ctrl + U</kbd> para subrayar un texto.
:::

## Tachar

```markdown
~~tachar~~
```

::: tip
Puedes usar el [atajo](./shortcuts.md) <kbd>Alt + Shift + S</kbd> para tachar un texto.
:::

## Listas

Hay muchas formas de crear listas.

<!-- prettier-ignore -->
```markdown
1. Primer elemento de lista ordenada
2. Otro articulo

- Sublista desordenada.

1. Los números reales no importan, solo que sean números
1. Otro elemento.

* Las listas sin ordenar pueden utilizar asteriscos

- O signos menos

+ O signos más
```

::: tip
Si presiona <kbd>Enter</kbd> al final de una lista, se creará un nuevo elemento de lista.
:::

## Enlaces

Dos de los usos más simples de los enlaces son apuntar a páginas web u otras notas. Existen múltiples formas en las que cada uno de estos enlaces puede verse.

### Enlaces externos

```markdown
[Soy un enlace en estilo de línea](https://www.google.com)

[Soy un enlace en estilo de línea con un título](https://www.google.com "Página de inicio de Google")

[Puede utilizar números para las definiciones de los enlaces en el estilo de referencia][1]

Las URL y URL entre paréntesis entre corchetes angulares se convertirán automáticamente en enlaces en la vista previa.
http://www.example.com o <http://www.example.com>

[1]: https://www.qownnotes.org
```

### Enlaces internos

Puede enlazar a otras notas o archivos adjuntos de esta forma:

```markdown
[Yo enlazo a la nota Diario.md](Diario.md)

<Journal.md> funciona de forma similar.
```

::: tip
Puede utilizar el [atajo](./shortcuts.md) <kbd>Ctrl + L</kbd> para **crear enlaces a páginas web u otras notas**.

<kbd>Ctrl + Shift + X</kbd> abrirá un diálogo que le ayudará a **inserta archivos adjuntos** en su nota.

Puede presionar <kbd>Ctrl + Espacio</kbd> mientras el cursor está en un enlace en la edición de notas para abrir el enlace.
:::

::: warning
Información No se admiten enlaces internos con un título:

```markdown
[Yo enlazo a la nota de Diario.md](Diario.md "Título no soportado")
```

:::

### Note embeds

An embed shows another note’s content directly in the **Note preview**. Unlike a regular wiki link (`[[Weekly priorities]]`), it displays the content without making a copy.

Note embeds are enabled by default, even when regular wiki-style links are off. To disable them, uncheck **Enable note embeds ![[note name]] in the preview** in **Settings → Editor**.

1. Choose **Insert → Insert note embed…** and select a note. Choose **Entire note** or pick a heading to embed only that section.
2. Open the **Note preview** to see the result. Click the source link at the top of the embed to open the original note.

You can also type either form directly in the editor. Put each embed on its own line:

```markdown
![[Weekly priorities]]

![[Website redesign#Next steps]]
```

The second example shows **Next steps**, including any subheadings, and stops before the next heading of the same or higher level. Relative links and images are resolved from the source note’s location. When note embeds are enabled, the editor highlights them as links. <kbd>Ctrl</kbd>-click an embed to open the source note and jump to the embedded heading, if specified. The host note stores only the embed markup.

![Weekly review in QOwnNotes, with Markdown for a whole-note embed and a section embed on the left and both rendered on the right](/screenshots/screenshot-note-embeds.webp)

### Footnotes

You can add numeric or named footnotes to link to another position in the same note:

```markdown
Here is some text with a footnote.[^1]

[^1]: This is the footnote text.

This is a statement with a named footnote.[^source]

[^source]: The source or additional explanation.
```

Footnote references and definitions are shown as links. Hold <kbd>Ctrl</kbd> and click a footnote in the note editor to jump between its reference and definition. You can also click footnotes in the preview.

### Marcadores

Los marcadores utilizados por la extensión de navegador [QOwnNotes Web Companion](./browser-extension.md) utilizan enlaces en listas.

```markdown
- [Nombre de la página web](https://www.ejemplo.com) #etiqueta1 #etiqueta2 alguna descripción y etiquetas
```

## LaTeX math

![Highlighted LaTeX formulas in the QOwnNotes editor beside their rendered preview](/screenshots/screenshot-latex-math.webp)

LaTeX math renders in the note preview by default, without a script or an internet connection. Write `$E = mc^2$` for inline math. For display math, put `$$` on its own line before and after the formula:

```markdown
$$
\frac{1}{2} + \frac{1}{2} = 1
$$
```

The editor highlights LaTeX commands, numbers, and operators in formulas. Unsupported formulas are shown as source in the preview. To disable rendering, uncheck **Render LaTeX math in the preview** in **Settings → Preview**. This does not affect editor highlighting, the Markdown source, or standard note exports.

## Imágenes

Las imágenes se pueden incrustar en QOwnNotes. Estas se mostrarán en la vista previa.

```markdown
![texto alternativo](media/mi-imagen.jpg)
```

### Dimensiones de imagen

Opcionalmente, puede especificar un ancho (`width`) y/o alto (`height`) para una imagen utilizando la sintaxis de atributos entre llaves justo después del paréntesis de cierre:

```markdown
![texto alternativo](multimedia/mi-imagen.jpg){ width=300 }

![texto alternativo](multimedia/mi-imagen.jpg){ height=200 }

![texto alternativo](multimedia/mi-imagen.jpg){ width=300 height=200 }
```

Los atributos de dimensión se muestran con sintaxis enmascarada (en gris) en el editor y se aplican en la vista previa, donde tienen prioridad sobre el ajuste automático del ancho de la imagen.

::: tip
Puede usar el [atajo](./shortcuts.md) <kbd>Ctrl + Shift + I</kbd> para insertar una imagen en una nota. La imagen también puede estar en el portapapeles, el diálogo la detectará y mostrará una vista previa.

También puede pegar directamente una imagen del portapapeles en su nota con <kbd>Ctrl + Shift + V</kbd>.
:::

::: warning
Info No se admiten enlaces de imágenes con un título:

```markdown
![texto alternativo](multimedia/mi-imagen.jpg "Título no soportado")
```

:::

## Código en línea y bloques de código

```markdown
El `código` en línea tiene `comillas invertidas` a su alrededor.
```

::: tip
Puede usar el [atajo](./shortcuts.md) <kbd>Ctrl + Shift + C</kbd> en texto en línea seleccionado o solo dentro del texto para crear un bloque de código en línea.
:::

Los bloques de código están delimitados por líneas con tres comillas invertidas o indentados con cuatro espacios.

### Valla de 4 espacios

Agregue cuatro espacios delante de su código para marcarlo como bloque de código.

```markdown
    s = "Código con identación de espacio"
    print s
```

### Valla de comillas invertidas

También puede utilizar tres comillas invertidas para crear un bloque de código.
````markdown
```
El código va aquí
El código va aquí
```
````

::: tip
Puede usar el [atajo] (./ shortcuts.md) <kbd>Ctrl + Shift + C</kbd> en
varias líneas de texto seleccionadas o en una línea vacía para crear un bloque de código.
:::

### Valla de comillas invertidas con resaltado de código

También hay algo de resaltado de sintaxis con bloques de código en QOwnNotes.

````markdown
```bash
# Soy un comentario
cd Notas
````
````

Currently, supported languages (and code block identifiers) are:

- BASh scripting, `bash`
- C, `c`
- C++, `cpp`
- C++, `cxx`
- C++, `c++`
- C#, `c#`
- CMake, `cmake`
- C#, `csharp`
- Console, `console`
- CSS, `css`
- Forth, `forth`
- GDScript, `gdscript`
- Go, `go`
- HTML, `html`
- INI, `ini`
- Java, `java`
- JavaScript, `javascript`
- JavaScript, `js`
- JSON, `json`
- Makefile, `make`
- Markdown, `markdown` or `md` (highlights source such as headings, emphasis,
  lists, links, images, and inline code in the editor and preview)
- Nix, `nix`
- PHP, `php`
- Python, `py`
- Python, `python`
- QML, `qml`
- R, `r`
- Rust, `rust`
- Shell scripting, `sh`
- Shell session, `shell-session`
- SQL, `sql`
- SystemVerilog, `systemverilog`
- TaggerScript, `taggerscript`
- TOML, `toml`
- TypeScript, `ts`
- TypeScript, `typescript`
- V, `v`
- Vex, `vex`
- XML, `xml`
- YAML, `yml`
- YAML, `yaml`

The editor and Markdown preview also highlight React tags and attributes in
`jsx` and `react` code blocks, and in TypeScript blocks marked `tsx`.

## Tables

Tables aren't part of the core Markdown spec, but the QOwnNotes preview supports them.

~~~markdown
Se pueden usar virguillas para alinear columnas.

| Las        |      Tablas      |  Molan |
| ------------- | :-----------: | ----: |
| la col 3 está      | alineada a la derecha | $1600 |
| la col 2 is      |   centrada    |   $12 |
| las plecas |   son elegantes    |    $1 |

Debe haber al menos 3 guiones separando cada celda de encabezado.

También puede utilizar Markdown en línea.

| Markdown | Menos      | Chulo     |
| -------- | --------- | ---------- |
| _Aun_  | `se renderiza` | **bellamente** |
| 1        | 2         | 3          |
````

::: tip
Presione <kbd>Alt + Shift + T</kbd> para activar un cuadro de diálogo que puede ayudarlo a crear tablas. Incluso puede importar archivos CSV en ese cuadro de diálogo.

Use <kbd>Ctrl + Espacio</kbd> dentro de una tabla Markdown para formatearla automáticamente.
:::

## Citas en bloque

```markdown
> Las citas en bloque son muy útiles en los correos electrónicos para emular el texto de respuesta.
> Esta línea es parte de la misma cita.

Salto de cita.

> Esta es una línea muy larga que aún se citará adecuadamente cuando la cita termine. Vaya, sigamos escribiendo para asegurarnos de que esto sea lo suficientemente largo como para envolver todo. Oh, puede _poner_ **Markdown** en una cita en bloque.
```

::: tip
Puede decirle a QOwnNotes que resalte completamente las citas en bloque o solo el carácter de la cita en bloque en la _Configuración del editor_

Puede usar el [atajo](./shortcuts.md) <kbd>Ctrl + Shift + B</kbd> para marcar texto como cita en bloque.
:::

## Callouts

A blockquote that starts with `[!NOTE]`, `[!TIP]` or `[!WARNING]` is shown as a callout in the note preview and in HTML and PDF exports.

```markdown
> [!NOTE]
> Without a custom title, the callout is titled **Note**, **Tip** or **Warning**.

> [!WARNING] Before upgrading
> Back up your note folder first.
>
> - The text can contain any other Markdown
```

The type isn't case-sensitive and has to be on the first line of the blockquote. A custom title is shown as plain text after the name of the type, like _Warning: Before upgrading_.

Use **Insert → Insert callout…** to add an empty callout, or select some lines first to wrap them in one. You can also run it with **Find action** or assign a shortcut to it in the _Shortcuts settings_.

The first line of a callout is also highlighted in the note editor. You can change the colors under **Callout (note)**, **Callout (tip)** and **Callout (warning)** in the _Editor fonts & colors settings_. The editor, the note preview and the exports use the same entries. If you use a dark color schema, exports use the default light colors.

If you want to see callouts as ordinary blockquotes in the note preview and in exports, turn off **Render Markdown callouts** in the _Preview settings_.

::: tip
Callouts are ordinary blockquotes in your note, so other Markdown applications can still show them. Other types and foldable callouts like `[!TIP]-` aren't supported yet and stay blockquotes in the preview.
:::

## Regla horizontal

Hay tres formas de crear una regla horizontal: guiones, asteriscos o guiones bajos.

<!-- prettier-ignore -->
```markdown
Tres o más...

Hyphens

---

Asterisks

***

Underscores

___
```

## Saltos de línea

- Puede dividir un párrafo en más de una sola línea para facilitar la edición. Las líneas aún se renderizan como un solo párrafo sin interrupciones.
- Puede forzar un salto de línea dentro de un párrafo terminando una línea con dos espacios.
- Puede hacer un párrafo separado delimitándolo con líneas vacías.

::: tip
Puede ingresar dos espacios y una nueva línea con <kbd>⇧ Shift</kbd> + <kbd>Return</kbd>.
:::

```markdown
Aquí hay una línea con la cual podemos comenzar.

Esta línea está separada de la anterior por dos líneas nuevas, por lo que será un _párrafo separado_.

Esta línea también marca el inicio de un párrafo separado, pero...  
Esta línea solo está separada por dos espacios finales y un salto de línea, por lo que es una línea aparte en el _mismo párrafo_.
```

::: tip
Los espacios finales están resaltados de forma predeterminada en el editor.
:::

## Comentarios

Los comentarios no se muestran en la vista previa.

```markdown
[comentario]: # "Este comentario no aparecerá en la vista previa"

<!-- Los comentarios de HTML también están ocultos -->
```

::: tip
Un bloque de comentario html inicial en una nota también se ignorará en la generación automática del nombre de archivo de la nota.
:::

## Listas de casillas de verificación

Puede crear listas de tareas pendientes simples con listas de casillas de verificación.

```markdown
- [x] hecho
- [ ] por hacer
```

::: tip
Press <kbd>Alt</kbd> + <kbd>L</kbd> in the note editor to insert a checkbox list item. You can check/un-check checkboxes in the preview.
:::

## Frontmatter

En QOwnNotes puede usar un frontmatter (por ejemplo, YAML) para agregar algo de metainformación adicional. **No se mostrará en la previsualización** ni **perturbará la generación automática de nombres de archivo para las notas**.

```markdown
---
title: Un título
description: Alguna descripción
---

# El titular de la nota comienza aquí

Algún texto
```

El nombre de archivo de esta nota de ejemplo sería `El título de la nota comienza aquí.md`.

To edit simple YAML front matter, open **Window → Panels → Show Note properties panel**. Use **Add**, **Edit**, or **Remove** to change a property in the [Note properties panel](/panels/note-properties.html). The panel supports text, decimal numbers, booleans (`true` or `false`), dates (`YYYY-MM-DD`), and lists of these values. Choose **List** and use **Add item** to enter each value separately. Changes go into the Markdown source and can be undone in the note editor.

You can still edit the YAML directly in the note editor. If the panel encounters malformed YAML or other constructs, such as nested mappings, it leaves the front matter untouched.

To browse and filter multiple notes by their properties, see the [Saved property views panel](/panels/saved-property-views.html).
