# Áttekintés

<ScreenshotCarousel />

<v-divider />

**Q** a [Qt framework](https://www.qt.io/), amelyet használ  
**Own** mert birtokolja a jegyzeteit   
**Notes** az Ön jegyzetei végett, melyeket elkészít

<v-divider />

A [QOwnNotes](https://www.qownnotes.org/) a **nyílt forráskódú** (GPL) sima szövegű fájl **macOS** és **Windows**, amelyek (opcionálisan) együtt működnek a [Nextcloud](https://nextcloud.com/) és az [ownCloud](https://owncloud.org/) [**Notes alkalmazással**](https://github.com/nextcloud/notes).

::: tip
Csatlakozzon [Telegram-csoportunkhoz](https://t.me/QOwnNotes), ahol kérdezhet, tanulhat és kapcsolatba léphet a QOwnNotes közösségével.
:::

[Értse meg a QOwnNotes fogalmát](concept.md)

## Funkciók

- A **meglévő szöveg- vagy Markdown-fájlok** importálás nélkül használhatók.
- A QOwnNotes C++ nyelven íródott, és **alacsony erőforrás-fogyasztásra** van optimalizálva (nincs CPU és memóriaéhes Electron alkalmazás)
- **Evernote és Joplin import**
- **Kompatibilis** a [Notes](https://apps.nextcloud.com/apps/notes) alkalmazással **Nextcloud / ownCloud** környezetben, valamint a **mobilalkalmazásokkal** és a Nextcloud Texttel.
- **[Nextcloud Deck](https://apps.nextcloud.com/apps/deck)-kártyákat** hozhat létre, és hivatkozhat rájuk a jegyzeteiben.
- **Jegyzetek megosztása** az Ön **ownCloud**- vagy **Nextcloud**-kiszolgálóján.
- Kezelheti Nextcloud / ownCloud **teendőlistáit** (**Nextcloud Tasks** vagy **Tasks Plus** / **Calendar Plus**), vagy egy másik **CalDAV-kiszolgálóval** szinkronizálhatja a feladatait.
- A jegyzetek régebbi **verziói** **visszaállíthatók** a **Nextcloud / ownCloud** szerverről
- A **kukába helyezett jegyzetek** **visszaállíthatók** a **Nextcloud / ownCloud** kiszolgálóról.
  - A **helyi kuka** és a **rendszerkukát használó mód** is elérhető.
- A jegyzetfájlok **külső módosításait** az alkalmazás **figyeli**, és újra betölti a jegyzeteket vagy a jegyzetlistát.
- A jegyzetek **hierarchikus címkézése** és **jegyzetalmappák** használata.
  - Az almappák áthelyezhetők és átrendezhetők a hivatkozások frissítésével, és kiválasztható, mely almappák jelenjenek meg.
- Opcionális **wiki stílusú jegyzethivatkozások**, például `[[Note]]`, automatikus kiegészítéssel, címsorhorgonyokkal, álnevekkel, visszahivatkozásokkal és átszervezési lehetőségekkel.
- A [**beágyazott jegyzetek**](markdown.md#note-embeds), például `![[Note]]` és `![[Note#Heading]]`, a Markdown-előnézetben jelenítik meg a forrástartalmat, a wiki stílusú hivatkozások támogatásától függetlenül. Helyezze a beágyazást külön sorba, vagy a **Beszúrás → Jegyzet beágyazása…** paranccsal válasszon jegyzetet vagy címsort. A beágyazott tartalom szerkesztéséhez nyissa meg a forráshivatkozást.
- A jegyzetek **titkosítása** választható: használhatja a beépített AES-256-ot, vagy egyéni módszert, például a **[Keybase.io](https://keybase.io/)**-t ([encryption-keybase.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/encryption-keybase.qml)) vagy a **PGP**-t ([encryption-pgp.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/encryption-pgp.qml)).
- A **jegyzetmappa** **szabadon megválasztható**, és több mappa is használható.
- A jegyzetekben **szótöredékekre is kereshet**, a találatokat pedig az alkalmazás kiemeli.
- A [**böngészőbővítménnyel**](browser-extension.md) **jegyzetet készíthet a kijelölt szövegből**, **képernyőképet készíthet**, vagy **kezelheti könyvjelzőit**.
- [**Helyesírás-ellenőrzés**](../editor/spellchecking.md), valamint opcionális [**LanguageTool**](../editor/languagetool.md)-, [**Harper**](../editor/harper.md)- és [**Markdown LSP**](../editor/markdownlsp.md)-támogatás (például [Marksman](https://github.com/artempyanykh/marksman) kiegészítéshez és diagnosztikához, vagy [Rumdl](https://github.com/rvben/rumdl) a Markdown ellenőrzéséhez).
- **Hordozható mód** a QOwnNotes pendrive-ról történő használatához.
- **Szkriptkezelés** és online [**szkripttár**](https://github.com/qownnotes/scripts), ahonnan közvetlenül az alkalmazásban telepíthet szkripteket.
- Beépített **MI-támogatás** szkriptes integrációval olyan szolgáltatókhoz, mint az **OpenAI** és a **Groq**.
  - A beépített **MCP-kiszolgáló** lehetővé teszi, hogy külső MI-ügynökök biztonságosan keressenek és kérjenek le jegyzeteket.
- **Vim mód**
- A **[webalkalmazással](web-app.md)** **fotókat szúrhat be a mobiltelefonjáról** a QOwnNotes asztali alkalmazásban megnyitott jegyzetbe.

## Megjelenés

- A jegyzetek **jelölésének kiemelése** és egy **jelölés előnézeti mód**
  - **Szövegközi képelőnézetek**, **szakaszok összecsukása Markdown-címsorok szerint** és a Markdown-formázás jelöléseinek opcionális elrejtése.
- **Sötét téma** azonnali váltással és egyéni **színmódokkal**, amelyekhez külön **kiemelőszín** adható meg.
- **Témák** a **Markdown szintaxiskiemeléséhez**.
- A [panelek](/panels/) átrendezhetők, lebegővé tehetők vagy egymásra helyezhetők a munkaterületen.
- Támogatja a **freedesktop téma ikonokat**, használhatja a QOwnNotes programot a **natív asztali ikonokkal** és a kedvenc **sötét asztali témájával**
- **Figyelemelterelés mentes mód**, **teljes képernyős mód** és **Írógép mód**
- **Sorszám**
- **Blokkos kijelölés** és egyéb haladó szerkesztési lehetőségek.
- **Globális billentyűparancsok Wayland alatt**.
- Az aktuális jegyzet és a külsőleg módosított változat közötti **eltérések** párbeszédablakban **jelennek meg**.

## Nyelvek

- **Több mint 60 különböző nyelven érhető el**, mint például angol, német, francia, lengyel, kínai, japán, orosz, portugál, magyar, holland és spanyol
  - [Segítségét](../contributing/translation.md) nagyra értékelik ezen fordítások fejlesztése vagy a QOwnNotes több nyelvre történő lefordítása érdekében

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
