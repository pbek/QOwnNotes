# Vistas de propiedades guardadas

El panel **Vistas de propiedades guardadas** muestra tablas reutilizables con notas de la carpeta de notas actual,
incluidas las de sus subcarpetas indexadas. Puedes elegir qué
[propiedades de la nota](note-properties.md) mostrar como columnas, filtrar por sus valores
y establecer un orden. Ábrelo desde **Ventana → Paneles → Mostrar panel de vistas de propiedades
guardadas**. Se acopla a la izquierda de forma predeterminada, salvo que el diseño guardado lo sitúe
en otro lugar.

![Panel de vistas de propiedades guardadas que muestra tres borradores ordenados por prioridad con sus estados y fechas de revisión](/screenshots/panels/saved-property-views.webp)

Para crear la vista **Draft notes** del ejemplo, añade primero las propiedades `status`, `priority`
y `review-date` a unas cuantas notas mediante el panel de propiedades de la nota.
Usa `draft` como estado de las notas que quieres incluir y números para la prioridad,
de modo que la vista las ordene numéricamente.

1. Haz clic en **Nuevo** y escribe `Draft notes` como nombre.
2. Marca las columnas `status`, `priority` y `review-date`. Arrastra las columnas para cambiar su orden.
3. Ordena por `priority` y deja **Descendente** sin marcar.
4. Haz clic en **Añadir filtro** y configura `status` como **Igual a**, **Texto**, `draft`.
5. Haz clic en **Guardar**.

Usa la lista desplegable para cambiar de vista. Haz doble clic en una fila o selecciónala y pulsa
**Intro** para abrir la nota. **Editar** modifica la vista seleccionada y **Eliminar** la quita
sin borrar ninguna nota.

Para cambiar un valor sin abrir la nota, selecciona la celda de la propiedad y pulsa
**F2**, haz clic en **Editar propiedad** o elige **Editar propiedad** en el menú contextual
de la celda. Puedes editar valores existentes de texto, número, booleano, fecha y lista. En las listas puedes añadir, editar, eliminar y reordenar
los elementos individualmente. Usa el
[panel de propiedades de la nota](note-properties.md) para añadir una propiedad que falte,
cambiarle el nombre o cambiar su tipo.

Al guardar se modifica la cabecera YAML de la nota. La definición de la vista no cambia. La fila puede cambiar de posición o desaparecer
si el nuevo valor altera el orden o deja de cumplir
los filtros. Si cancelas, la nota no cambia. Las notas de solo lectura y las que tienen cambios sin guardar
no se pueden editar desde una vista.

Deben cumplirse todos los filtros. La igualdad de texto distingue entre mayúsculas y minúsculas; **Contiene** no las
distingue. Los números y las fechas se comparan por su valor, y los valores que faltan aparecen al final.
Se excluyen las notas cifradas. Las cabeceras no compatibles no coinciden con
los filtros de propiedades.

Las definiciones de las vistas se guardan en `notes.sqlite` en la carpeta de notas,
no en las propias notas. Si sincronizas esa base de datos y dos copias discrepan sobre una vista, QOwnNotes
conserva la copia en conflicto de la base de datos en lugar de elegir una versión. Actualiza todas las instalaciones de escritorio de QOwnNotes que sincronicen la carpeta
antes de confiar en esta protección.
Las versiones anteriores solo combinan etiquetas.
