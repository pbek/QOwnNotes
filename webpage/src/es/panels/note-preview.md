# Vista previa de notas

**Vista previa de notas** muestra la versión renderizada de la nota Markdown activa.
Muestra los encabezados, las tablas, los enlaces y las imágenes con formato en lugar del marcado.

![Vista previa renderizada junto al código Markdown de la misma nota](/screenshots/panels/note-preview.webp)

Usa la vista previa para comprobar cómo se lee una nota antes de compartirla o colócala en el
centro de un espacio de trabajo para leer sin ver el editor. Para cambiar el código Markdown, usa
[Editar Nota](note-edit.md).

## Vista previa de una nota enlazada

En el editor o en la vista previa de Markdown, mantén pulsada la tecla **Ctrl** (**Cmd** en macOS) y
sitúa el puntero sobre un enlace a otra nota indexada. Tras un instante, aparece un cuadro emergente
con el título de la nota y un extracto con formato. Esta función está activada de forma predeterminada. Para desactivarla,
desmarca **Mostrar vistas previas de enlaces a notas** en **Ajustes → Vista previa**.

Con los enlaces de tipo wiki habilitados, al pasar el puntero sobre `[[Project#Next steps]]` se muestra
el encabezado **Next steps** y el principio de esa sección. Si no se encuentra el encabezado,
no se muestra ningún extracto. Los enlaces externos, los adjuntos y las notas cifradas
no tienen vista previa.

Suelta la tecla, retira el puntero del enlace, pulsa **Esc** o cambia de nota o pestaña
para cerrar el cuadro emergente. La vista previa no abre una pestaña ni carga contenido remoto.
Los enlaces siguen funcionando como siempre al hacer clic.
