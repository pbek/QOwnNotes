# Propiedades de la nota

El panel **Propiedades de la nota** lee y edita los metadatos sencillos de la cabecera YAML
al comienzo de la nota actual. Usa la tabla para añadir, modificar o eliminar metadatos como el estado del borrador,
la fecha de revisión o una lista de temas.

![Panel Propiedades de la nota con valores de texto, números, booleanos, fechas y listas](/screenshots/panels/note-properties.webp)

Al añadir una propiedad o cambiarle el nombre, escribe un **Nombre** nuevo. Para usar uno que ya exista en la carpeta de notas activa,
empieza a escribirlo para autocompletarlo o selecciónalo en la lista desplegable.

Para añadir una entrada a una propiedad de tipo **Lista**, usa **Añadir elemento**. Selecciona una entrada para cambiar su tipo o valor,
eliminarla o moverla hacia arriba o hacia abajo. Las entradas de texto pueden
incluir comas y comillas sin necesidad de escaparlas en YAML.

A diferencia de las [etiquetas de notas](note-tags.md), estas propiedades se guardan en el propio
archivo Markdown. El panel no permite editar notas cifradas ni estructuras YAML
no compatibles. Consulta la [cabecera YAML](../getting-started/markdown.md#frontmatter)
para conocer los tipos y la sintaxis compatibles.
