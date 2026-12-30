# Jegyzettulajdonságok

A **Jegyzettulajdonságok** panel az aktuális jegyzet elején található egyszerű YAML-fejléc olvasására
és szerkesztésére szolgál. A táblázatban metaadatokat adhat hozzá, módosíthat vagy törölhet, például a piszkozat állapotát,
az ellenőrzés dátumát vagy a témakörök listáját.

![A Jegyzettulajdonságok panel szöveges, szám-, logikai, dátum- és listaértékekkel](/screenshots/panels/note-properties.webp)

Új tulajdonság hozzáadásakor vagy átnevezésekor írjon be új **nevet**. Az aktuális jegyzetmappában már használt nevet
elkezdheti begépelni az automatikus kiegészítéshez, vagy kiválaszthatja a legördülő listából.

A **Lista** típusú tulajdonsághoz az **Elem hozzáadása** gombbal vehet fel bejegyzést. Válasszon ki egy bejegyzést a típusának vagy értékének módosításához,
a törléséhez, illetve a felfelé vagy lefelé mozgatásához. A szöveges bejegyzések vesszőket és idézőjeleket is tartalmazhatnak anélkül,
hogy ezeket YAML-ben escape-elni kellene.

A [jegyzetcímkéktől](note-tags.md) eltérően ezek a tulajdonságok magában a Markdown-fájlban
vannak tárolva. A panellel nem szerkeszthetők titkosított jegyzetek vagy nem támogatott YAML-
struktúrák. A támogatott típusokat és szintaxist a
[YAML-fejléc](../getting-started/markdown.md#frontmatter) rész ismerteti.
