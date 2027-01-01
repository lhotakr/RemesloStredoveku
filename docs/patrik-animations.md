# Animace Karla Fischera

Hlavní postava používá sadu `patrik`, s nasazeným předmětem ve slotu zad
automaticky `patrik_s_batohem`. Přepnutí zachová směr i rozehraný snímek.
Výchozí vzhled v editoru postav je také `patrik`; jiné zvolené sady se nemění.
Při načtení staré pozice se původní hráčův vzhled `Character_2_char_05`
převede na stávající atlas Karla. NPC používající stejný starý atlas zůstávají beze změny.

Obě sady obsahují `idle`, `breathe`, `walk`, `run`, `wave`, `pickup`,
`interact`, `use`, `sit_down`, `sit_idle`, `lie_down`, `get_up` a `death`
ve směrech `right`, `left`, `up`, `down`.
V editoru NPC a postav je lze všechny přehrát a krokovat.

- Kampaň přepíná klid, chůzi a běh automaticky. Sady bez běhu používají chůzi.
- Sběr bylin, hub a vzorků spouští `pickup` ve směru hráče.
- Při nulovém zdraví se přehraje `death` a zůstane poslední snímek.
- Úvodní scéna používá Karla s batohem, sbírání motyky, po odložení batohu
  variantu bez něj, `interact` při přípravě hamaky a večerní `lie_down`.

Akce sekvence `set_actor_animation` přijímá úplné jméno, např. `wave_left`.
U hráče lze použít i samotnou činnost, např. `pickup`, která doplní aktuální
směr. `wave`, `pickup`, `interact`, `use` a `get_up` se u hráče po dokončení
vrátí do klidu. `sit_down`, `lie_down` a `death` podrží poslední snímek do
dalšího povelu. Pro klidové sezení navazuje `sit_idle`. Sezení i jednorázové
činnosti zastaví pohyb hráče. Hodnota `auto` nebo
prázdné jméno vrátí hráče k automatickému výběru; ten se obnoví také při
opětovném povolení ovládání hráče. Stav přehrávání se ukládá do pozice.
Filmové postavy drží poslední snímek jednorázové animace do dalšího povelu.

Herní atlasy používají kresby Karla v0.7.6 a Matěje v0.1.0 ze složky
`Plans/NewAnimation`. Snímky jsou přepočítané na herní měřítko a ukotvené
na chodidlech v poli 128 × 112. Karel používá starší kresby pro `wave`
a obecné `interact`. Ulehnutí, vstávání ze země a smrt používají u obou
postav boční pohled bez batohu, s levou variantou zrcadlenou.

Matěj používá ve hře a v úvodní scéně sadu `matej`. V editorech je dostupná
i varianta `matej_s_batohem`. Matějův balíček obsahuje `sit_idle`.
