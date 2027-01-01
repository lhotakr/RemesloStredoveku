# Vývojové nástroje

V hlavním menu rozbal **Vývojové nástroje** a zapni **DEV režim**.
DEV režim je při každém spuštění hry vypnutý a zpřístupňuje editory obsahu.
**Zahájit kampaň** a **Načíst hru** jsou dostupné přímo v hlavním menu.
Vývojové datum a čas začátku jsou ve výběru kampaně výslovně označeny jako
**DEV hodnoty** přepisující příběhový začátek.

Editor postavy používá o 18 % menší písmo. Nastavení se posouvají uvnitř
panelu; tlačítka pro uložení a návrat zůstávají dole dostupná.

## Editor předmětů

Editor upravuje stejné definice, které načítá kampaň:

- `data/items/Items.json` obsahuje doplňkové předměty.
- `assets/data/Items.json` obsahuje hlavní herní katalog. Shodné ID má přednost
  před definicí v doplňkovém katalogu; ostatní předměty zůstávají dostupné.
- `data/localization/cs/items.json` a `data/localization/en/items.json` obsahují
  překlady. Neprázdný překlad má ve hře přednost před výchozím textem.

Vyber katalog a předmět. **Přidat nový** vytvoří výchozí definici s volným ID.
**Přidat dle předlohy** zkopíruje vybraný předmět včetně doplňkových polí
a obou překladů; původní předmět zachová. ID nové kopie je unikátní.

Záložka **Vlastnosti** obsahuje všechna pole současného `ItemDef`: texty,
kategorii, ikonu s náhledem a výběrem obrázku, zvukovou poznámku, hmotnost,
objem, stohování, omezení inventáře, rychlé použití, vybavení, opasek,
kontejner, kapacity vody i kontejneru a herní hodnoty. **Texty CS / EN**
upravují překlady. **JSON** dovoluje upravit i doplňková pole celé definice.
Před přepnutím na jiný předmět úpravu JSON použij nebo zruš.

**Uložit vše** nebo **Ctrl+S** zkontroluje definice a zapíše změněné katalogy
i překlady. Změny se projeví při příštím načtení kampaně. Odchod a opětovné
načtení nabízejí uložení, zahození změn nebo návrat do editoru.
Editor odmítne přepsat soubor, který mezitím změnil jiný program.
Neznámá pole v definicích i metadatech souborů zůstávají zachovaná.

Při změně existujícího ID se zkopírují jeho překlady. Odkazy v úkolech,
inventářích a uložených pozicích se automaticky nepřejmenovávají.

## Editor NPC a postav

**Vývojové nástroje → DEV režim → Editor NPC a postav** upravuje NPC i hlavní
postavu (`player`). Používá stejné menší písmo jako editor předmětů.
Postavu lze vytvořit novou nebo zkopírovat podle předlohy. Změny zůstávají
v návrhu až do **Uložit vše / Ctrl+S**; editor při odchodu, zavření hry
i opětovném načtení nabízí uložení nebo zahození změn. Kontroluje rozsahy,
unikátní ID, hranice snímků v atlasu i souběžné úpravy souborů.

- **Identita:** jméno, věk, povolání, postavení, autorita, domácnost a role.
  U hráče je odkaz do existujícího editoru původu, statistik a výbavy;
  návrh NPC zůstává při návratu zachovaný.
- **Povaha a stavy:** společenskost, empatie, odvaha, agresivita, poctivost,
  trpělivost a další rysy. NPC mají zdraví, náladu, pohyblivost, možnost
  mluvit, rychlost, směr a dosahy vnímání, pozdravu a rozhovoru. Hráč má
  výchozí potřeby a zdravotní příznaky. Teplota používá herní stupnici
  0–100, kde 50 je neutrální.
- **Vztahy:** rodina, přátelé, důvěra, napětí a další pojmenované vazby;
  také směrové číselné stavy důvěry, respektu, náklonnosti, strachu a hněvu
  vůči jiné postavě včetně hráče.
- **Animace:** výběr vzhledu, nezávislá kopie sdílené sady, nové animace
  i kopie podle předlohy, FPS, smyčka, snímky a jejich pořadí a rozměry.
  Náhled lze přehrávat, zpomalovat, zvětšovat a krokovat; kliknutí do atlasu
  přesune vybraný snímek podle jeho rozměrů. Hra používá `idle_` a `walk_`
  pro směry `up`, `down`, `left`, `right`; hráč při sprintu používá `run_`,
  pokud jej sada obsahuje. Další názvy lze spouštět akcí `set_actor_animation`
  v sekvenci. Úprava sdílené sady ovlivní všechny její uživatele.
- **Chování a dialogy:** jazyky, styl řeči, tolerance chyb, přístup do domu,
  citlivost na reputaci, obvyklé zóny, dialogové a úkolové vazby.
- **Typy NPC, Výskyty na mapách, Denní rozvrhy:** výchozí hodnoty typů,
  vazba výskytu na definici, pozice a místní přepsání; sezónní, nedělní
  i sváteční rozvrhy po denních fázích. ID rozvrhu odpovídá ID výskytu.
- **JSON** zachovává a zpřístupňuje i další vlastní pole. Kontrola odkazů
  hlásí nedostupné vzhledy nebo nepropojené výskyty ve stávajících datech.

Zdroje jsou `data/npcs/NpcDefinitions.json` (včetně volitelného `player`),
`NpcTypes.json`, `schedules.json`, `data/maps/*.npcs.json` a
`assets/characters/*.json`. Neprázdné texty, vzhled a skript ve výskytu
mají přednost před definicí; definice má přednost před typem. Zdraví
a nálada ve výskytu přepisují výchozí stav definice. Mapový editor zachová
`npc_id` i doplňková pole výskytů při dalším uložení.

Hra načítá vzhled, jméno a počáteční stavy při zahájení kampaně. FPS a smyčky
platí i pro klidové animace hráče a NPC. Důvěra NPC k `player` se používá
pro rozhovor v domě; chybí-li, použije se dosavadní přijetí vesnicí.
Povahové rysy a ostatní stavy vztahů se načítají a ukládají do pozice,
ale zatím samy nepřidávají nové rozhodování AI. Uložená hra obnoví své
průběžné stavy nad výchozími hodnotami nové kampaně.

Přejmenování definice NPC aktualizuje vztahy v katalogu a `npc_id` ve
výskytech. Přejmenování samotného výskytu aktualizuje jeho rozvrh.
Libovolné reference uvnitř skriptů, úkolů a starých uložených
her je potřeba aktualizovat zvlášť.
