# Propriétés de la note

Le panneau **Propriétés de la note** lit et modifie les métadonnées simples de l’en-tête YAML
au début de la note active. Utilisez le tableau pour ajouter, modifier ou supprimer des métadonnées telles qu’un état de brouillon,
une date de relecture ou une liste de sujets.

![Panneau Propriétés de la note avec des valeurs de type texte, nombre, booléen, date et liste](/screenshots/panels/note-properties.webp)

Pour ajouter ou renommer une propriété, saisissez un nouveau **Nom**. Pour reprendre un nom du dossier de notes actif,
commencez à le saisir pour le compléter automatiquement ou choisissez-le dans la liste déroulante.

Pour ajouter une entrée à une propriété de type **Liste**, utilisez **Ajouter un élément**. Sélectionnez une entrée pour modifier son type ou sa valeur,
la supprimer ou la déplacer vers le haut ou vers le bas. Les entrées de texte peuvent contenir des virgules et des guillemets
sans qu’il soit nécessaire de les échapper en YAML.

Contrairement aux [tags de la note](note-tags.md), ces propriétés sont stockées dans le fichier
Markdown lui-même. Le panneau ne permet pas de modifier les notes chiffrées ni les structures YAML
non prises en charge. Consultez la section [En-tête YAML](../getting-started/markdown.md#frontmatter)
pour connaître les types et la syntaxe pris en charge.
