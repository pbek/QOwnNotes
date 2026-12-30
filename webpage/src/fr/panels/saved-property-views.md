# Vues de propriétés enregistrées

Le panneau **Vues de propriétés enregistrées** affiche des tableaux réutilisables de notes du dossier de notes actif,
y compris celles de ses sous-dossiers indexés. Vous pouvez choisir les
[propriétés de la note](note-properties.md) à afficher en colonnes, filtrer les notes selon leurs valeurs
et définir un ordre de tri. Ouvrez-le depuis **Fenêtre → Panneaux → Afficher le panneau Vues de propriétés
enregistrées**. Le panneau s’ancre à gauche par défaut, sauf si la disposition enregistrée le place
ailleurs.

![Vues de propriétés enregistrées avec trois brouillons triés par priorité, leur état et leur date de relecture](/screenshots/panels/saved-property-views.webp)

Pour créer la vue **Draft notes** ci-dessus, ajoutez d’abord les propriétés `status`, `priority`
et `review-date` à quelques notes dans le panneau Propriétés de la note.
Utilisez `draft` comme état des notes à inclure et des nombres comme priorités,
afin de trier les notes par ordre numérique.

1. Cliquez sur **Nouveau** et saisissez `Draft notes` comme nom.
2. Cochez les colonnes `status`, `priority` et `review-date`. Faites glisser les colonnes pour les réordonner.
3. Triez par `priority` et laissez **Décroissant** décoché.
4. Cliquez sur **Ajouter un filtre** et configurez le filtre `status` avec **Égal à**, **Texte** et `draft`.
5. Cliquez sur **Enregistrer**.

Utilisez la liste déroulante pour changer de vue. Pour ouvrir une note, double-cliquez sur sa ligne ou sélectionnez celle-ci et appuyez sur
**Entrée**. **Modifier** permet de changer la vue sélectionnée. **Supprimer** retire la vue
sans effacer les notes.

Pour changer une valeur sans ouvrir la note, sélectionnez la cellule de la propriété et appuyez sur
**F2**, cliquez sur **Modifier la propriété** ou choisissez **Modifier la propriété** dans le menu contextuel
de la cellule. Vous pouvez modifier les valeurs existantes de type texte, nombre, booléen, date ou liste. Dans une liste, vous pouvez ajouter, modifier, supprimer ou réordonner
les éléments un par un. Utilisez le
[panneau Propriétés de la note](note-properties.md) pour ajouter une propriété manquante,
renommer une propriété ou changer son type.

L’enregistrement modifie l’en-tête YAML de la note. La définition de la vue reste inchangée. La ligne peut se déplacer ou disparaître
si la nouvelle valeur change sa place dans l’ordre de tri ou ne satisfait plus
les filtres. L’annulation laisse la note inchangée. Les notes en lecture seule et les notes dont les modifications n’ont pas été enregistrées
ne peuvent pas être modifiées depuis une vue.

Tous les filtres doivent avoir une correspondance. L’égalité du texte est sensible à la casse ; **Contient** ne tient pas compte
de la casse. Les nombres et les dates sont comparés selon leur valeur, et les valeurs manquantes sont placées à la fin.
Les notes chiffrées sont exclues et les en-têtes non pris en charge ne correspondent pas
aux filtres de propriétés.

Les définitions des vues sont enregistrées dans `notes.sqlite`, dans le dossier de notes,
et non dans les notes elles-mêmes. Si vous synchronisez cette base de données et que deux copies contiennent des définitions différentes d’une vue,
QOwnNotes conserve la copie de la base en conflit sans choisir une version. Mettez à jour toutes les installations de bureau de QOwnNotes qui synchronisent le dossier
avant de compter sur cette protection.
Les anciennes versions ne fusionnent que les tags.
