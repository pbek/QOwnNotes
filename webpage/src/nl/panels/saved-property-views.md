# Opgeslagen eigenschapsweergaven

Het paneel **Opgeslagen eigenschapsweergaven** toont herbruikbare tabellen met notities uit de huidige notitiemap,
inclusief notities in de geïndexeerde submappen. U kiest welke
[notitie-eigenschappen](note-properties.md) als kolommen worden getoond, filtert op hun waarden
en stelt een sorteervolgorde in. Open het via **Venster → Panelen → Paneel Opgeslagen eigenschapsweergaven
tonen**. Het paneel staat standaard links vast, tenzij het in de opgeslagen indeling ergens anders
staat.

![Paneel Opgeslagen eigenschapsweergaven met drie conceptnotities gesorteerd op prioriteit, met status en revisiedatum](/screenshots/panels/saved-property-views.webp)

Om de weergave **Draft notes** hierboven te maken, voegt u eerst via het paneel Notitie-eigenschappen de eigenschappen `status`, `priority`
en `review-date` aan enkele notities toe.
Geef de gewenste notities de status `draft` en gebruik getallen voor de prioriteit,
zodat de weergave op getalswaarde sorteert.

1. Klik op **Nieuw** en voer `Draft notes` in als naam.
2. Vink de kolommen `status`, `priority` en `review-date` aan. Sleep de kolommen om de volgorde te wijzigen.
3. Sorteer op `priority` en laat **Aflopend** uitgevinkt.
4. Klik op **Filter toevoegen** en stel `status` in op **Is gelijk aan**, **Tekst** en `draft`.
5. Klik op **Opslaan**.

Gebruik de vervolgkeuzelijst om van weergave te wisselen. Dubbelklik op een rij of selecteer die en druk op
**Enter** om de notitie te openen. Met **Bewerken** wijzigt u de geselecteerde weergave. **Verwijderen** verwijdert
de weergave zonder notities te wissen.

Als u een waarde wilt wijzigen zonder de notitie te openen, kiest u de eigenschapscel en drukt u op
**F2**. U kunt ook op **Eigenschap bewerken** klikken of **Eigenschap bewerken** in het snelmenu
van de cel kiezen. U kunt bestaande tekstwaarden, getallen, booleaanse waarden, datums en lijsten bewerken. In lijsten kunt u afzonderlijke items toevoegen, bewerken, verwijderen
en herschikken. Via het [paneel Notitie-eigenschappen](note-properties.md) kunt u een ontbrekende eigenschap toevoegen,
een bestaande eigenschap hernoemen
of het type ervan wijzigen.

Opslaan wijzigt de YAML-koptekst van de notitie. De definitie van de weergave blijft ongewijzigd. De rij kan verschuiven of verdwijnen
als de nieuwe waarde de sorteerpositie verandert of niet meer aan
de filters voldoet. Als u annuleert, blijft de notitie ongewijzigd. Alleen-lezen notities en notities met niet-opgeslagen wijzigingen
kunnen niet vanuit een weergave worden bewerkt.

Aan alle filters moet zijn voldaan. Bij gelijkheid van tekst wordt onderscheid gemaakt tussen hoofdletters en kleine letters; **Bevat** maakt dat
onderscheid niet. Getallen en datums worden vergeleken op waarde. Ontbrekende waarden komen achteraan.
Versleutelde notities worden uitgesloten en niet-ondersteunde kopteksten voldoen niet
aan eigenschapsfilters.

Weergavedefinities worden opgeslagen in `notes.sqlite` in de notitiemap,
niet in de notities zelf. Als u die database synchroniseert en twee kopieën verschillen over een weergave, behoudt QOwnNotes
de conflictversie van de database in plaats van zelf een versie te kiezen. Werk alle QOwnNotes-installaties bij die de map synchroniseren,
voordat u op deze bescherming vertrouwt.
Oudere versies voegen alleen tags samen.
