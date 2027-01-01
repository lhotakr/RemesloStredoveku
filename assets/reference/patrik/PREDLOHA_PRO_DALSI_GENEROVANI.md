# Schválená výtvarná předloha – Patrik Němec

Tento adresář je **zdrojem pravdy pro další výtvarnou práci** na Patrikovi, ne místem pro přímo načítané JSONy.

## Původní obrázky
- `zdroj_bez_batohu.png` – poslední vygenerovaná podoba bez batohu, 1254 × 1254.
- `zdroj_s_batohem.png` – poslední vygenerovaná podoba s batohem, 1254 × 1254.
- `koncepcni_prehled.png` – přehled zamýšlených činností pro lidskou vizuální kontrolu; **není** herní atlas.

## Neměnné rysy
Mladý dospělý český muž Patrik Němec; krátké hnědé vlasy, přirozeně proporční a **užší obličej zepředu**, červená moderní bunda/mikina se světlým tričkem, modré džíny, nízké **bílé sportovní tenisky inspirované Air Max 90** (ne bílé holínky), v druhé verzi tmavě hnědý batoh **přímo na zádech**. Zachovat stejnou výšku, tělesné proporce, oblečení, vlasy a konzistentní tón pixelartu napříč všemi směry i fázemi.

## Požadované činnosti (bez skoku)
Ve všech směrech doprava, doleva, nahoru a dolů:
1. klidové stání (nenápadné dýchání),
2. chůze – střídání nohou bez zastavování;
3. běh – delší krok, viditelný zdvih chodidel;
4. pozdrav,
5. sebrání předmětu ze země,
6. interakce s předmětem / nástrojem,
7. ulehnutí,
8. pád bez života na zem.

Pro každou činnost osm skutečných odlišných snímků; pro dlouhou klidovou animaci lze později vytvořit více.

## Kvalitativní požadavky
- Výstupem musí být **skutečný průhledný PNG atlas**, ne infografika s popisky, nikoli obrázek JSONu.
- Snímky pravidelně uspořádané do buněk 128 × 128 px, každý celý uvnitř své buňky.
- Nohy stojí na stejné základně v chůzi a běhu; nesmí se lepit ani cukat; při pohybu nahoru viditelně zvedat kolena i nohy.
- Teniska sleduje úhel nohy, nemá zbytky hnědé boty. Nezaměňovat levou a pravou nohu.
- V oblasti rozkroku a po obvodu obličeje a vlasů bez zbytků barevného pozadí, bílého lemu a volných pixelů.
- Batoh ve všech směrech skutečně sedí za trupem, neplave vedle postavy.
- Druhá varianta má mít stejnou posloupnost pohybů a pouze změnu přítomnosti batohu.
- Při ulehnutí a pádu nesmí postava opustit buňku.
- Středověký oděv je **až navazující samostatná verze**, nyní zachovat současné oblečení.

## Budoucí export
Zdrojový podklad je zatím mřížka 16 × 16, kterou skript `tools/build_patrik_atlases.py` přeuspořádá na dvě herní mapy 8 × 32, s oddělenými JSONy.

**Nepředstírat, že ve zdrojových snímcích je pohyb, který ve skutečnosti není.** Nejprve výtvarná kontrola, pak herní export, pak GIF a test ve hře.
