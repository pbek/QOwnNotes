# Mentett tulajdonságnézetek

A **Mentett tulajdonságnézetek** panel újrahasználható táblázatokban jeleníti meg az aktuális jegyzetmappa
és annak indexelt almappái jegyzeteit. Kiválaszthatja, mely
[jegyzettulajdonságok](note-properties.md) jelenjenek meg oszlopként, szűrhet az értékük alapján,
és megadhatja a rendezési sorrendet. Az **Ablak → Panelek → Mentett tulajdonságnézetek panel
megjelenítése** menüponttal nyithatja meg. A panel alapértelmezés szerint balra dokkolódik, kivéve, ha a mentett elrendezésben máshová
helyezte.

![A Mentett tulajdonságnézetek panel három, prioritás szerint rendezett piszkozattal, állapotokkal és ellenőrzési dátumokkal](/screenshots/panels/saved-property-views.webp)

A fenti **Draft notes** nézet elkészítéséhez először vegye fel a `status`, `priority` és `review-date`
tulajdonságokat néhány jegyzethez a Jegyzettulajdonságok panelen.
A megjelenítendő jegyzetek állapota legyen `draft`. A prioritáshoz számokat használjon,
hogy a nézet számérték szerint rendezzen.

1. Kattintson az **Új** gombra, és adja meg a `Draft notes` nevet.
2. Jelölje be a `status`, `priority` és `review-date` oszlopokat. Húzással módosíthatja az oszlopok sorrendjét.
3. Rendezzen `priority` szerint, és hagyja üresen a **Csökkenő** jelölőnégyzetet.
4. Kattintson a **Szűrő hozzáadása** gombra, és állítsa be a `status` szűrőjét így: **Egyenlő**, **Szöveg**, `draft`.
5. Kattintson a **Mentés** gombra.

A legördülő listában válthat a nézetek között. A jegyzet megnyitásához kattintson duplán a sorra, vagy jelölje ki, és nyomja meg az
**Enter** billentyűt. A **Szerkesztés** a kijelölt nézetet módosítja; a **Törlés** eltávolítja
a nézetet anélkül, hogy jegyzetet törölne.

Ha a jegyzet megnyitása nélkül módosítana egy értéket, válassza ki a cellát, és nyomja meg az
**F2** billentyűt. Kattinthat a **Tulajdonság szerkesztése** gombra, vagy kiválaszthatja a cella helyi menüjében
a **Tulajdonság szerkesztése** parancsot. A meglévő szöveges, szám-, logikai, dátum- és listaértékek szerkeszthetők. Listák esetén az egyes elemeket hozzáadhatja, szerkesztheti,
törölheti és átrendezheti. Hiányzó tulajdonság hozzáadásához, illetve egy tulajdonság nevének vagy típusának módosításához
használja a
[Jegyzettulajdonságok panelt](note-properties.md).

Mentéskor a jegyzet YAML-fejléce módosul, a nézet meghatározása nem. A sor elmozdulhat vagy eltűnhet,
ha az új érték megváltoztatja a rendezési helyét, vagy már nem felel meg
a szűrőknek. Megszakításkor a jegyzet változatlan marad. Az írásvédett és a nem mentett módosításokat tartalmazó jegyzetek
nem szerkeszthetők a nézetből.

Minden szűrőfeltételnek teljesülnie kell. A szöveges egyenlőség megkülönbözteti a kis- és nagybetűt, a **Tartalmazza**
feltétel nem. A számok és dátumok összehasonlítása érték szerint történik. A hiányzó értékek a lista végére kerülnek.
A titkosított jegyzetek kimaradnak; a nem támogatott YAML-fejléc nem felel meg
a tulajdonságszűrőknek.

A nézetek meghatározásai a jegyzetmappa `notes.sqlite` fájljában vannak,
nem a jegyzetekben. Ha szinkronizálja ezt az adatbázist, és ugyanaz a nézet két példányban eltér, a QOwnNotes
megőrzi az ütköző adatbázispéldányt, ahelyett hogy kiválasztaná valamelyik verziót. Frissítse a mappát szinkronizáló összes asztali QOwnNotes-telepítést,
mielőtt erre a védelemre hagyatkozna.
A régebbi verziók csak a címkéket egyesítik.
