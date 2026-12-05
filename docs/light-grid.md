# Wordclock 11 × 10 — Lichtgitter

Lichttrennendes Kammergitter für eine Wordclock mit WS2812B-Streifen (60 LEDs/m)
in einem IKEA-Rahmen mit 230 × 230 mm Innenmaß.

| Datei | Inhalt |
|---|---|
| `light-grid.scad` | parametrisches Modell (OpenSCAD), Quelle |
| `light-grid.stl` | gerendert, bereits in Druckorientierung |
| `images/light-grid-top-view.svg` | bemaßte Draufsicht |

---

## 1. Raster

Horizontal ist die Teilung durch den Streifen festgelegt, vertikal frei wählbar —
der Streifen wird ohnehin in 10 Stücke à 11 LEDs geschnitten.

| LED-Dichte | Pitch |
|---|---|
| 30 LEDs/m | 33,333 mm |
| **60 LEDs/m** | **16,667 mm** |

Die vertikale Teilung ist so gewählt, dass das Buchstabenfeld quadratisch wird:

```
horizontal : 11 × 16,6667 = 183,333 mm
vertikal   : 10 × 18,3333 = 183,333 mm
```

Mit 16,6 statt 16,6667 summiert sich der Fehler über 10 Teilungen auf 0,7 mm —
die äußerste LED säße dann sichtbar außerhalb ihrer Kammer. Im CAD daher
`500/30` bzw. `550/30` rechnen, nicht gerundet.

## 2. Maße

| | Wert |
|---|---|
| Außenmaß Platte | 229,4 × 229,4 mm (230 − 0,6 Fügespiel) |
| Bauhöhe | 16,5 mm |
| Buchstabenfeld | 183,333 × 183,333 mm |
| Achsmaß LEDs | 166,667 × 165,000 mm |
| Zellenlichte | 15,467 × 17,133 mm |
| Eckkammer lichte | 20,633 × 20,633 mm |
| Rand (Platte → Buchstabenfeld) | 23,033 mm allseitig |
| Wand innen / außen | 1,2 / 1,8 mm |
| Deckplatte | 1,5 mm |
| Volumen / Material | 131,7 cm³ ≈ 163 g PLA |

Höhenaufbau:

| Lage | mm |
|---|---|
| Freistich für den Streifen | 1,2 |
| Lichtkanal | 13,8 |
| Deckplatte vorne | 1,5 |
| **gesamt** | **16,5** |

## 3. Aufbau

Die äußeren Gitterlinien laufen bis zur Plattenkante durch. Daraus ergibt sich
eine 3 × 3-Teilung:

- **Buchstabenfeld** — 110 Kammern, vorne und hinten offen
- **4 Randkammern** — vorne geschlossen (`close_edges`), kein Lichtaustritt
- **4 Eckkammern** — je eine Minuten-LED, vorne offen, nach hinten offen

Die Minuten-LEDs sitzen frei in den Eckkammern; es kreuzt dort keine Wand,
also ist kein Freistich nötig. Ihre Zuleitung geht nach hinten heraus.

## 4. Lichtdichtheit

Per Voxel-Flood-Fill geprüft: **7 getrennte Hohlräume**, Buchstabenfeld ohne
Verbindung zu den Eckkammern.

Zwei Punkte, die dabei herauskamen:

**Kabeldurchlässe zu den Eckkammern sind nicht möglich.** Die Freistiche
verbinden je Zeile alle 11 Zellen mit den beiden Randkammern — das ist bei
Streifenaufbau unvermeidbar. Jeder Durchlass Randkammer → Eckkammer schließt
damit die Kette, und die Eckkammern sind vorne offen:

```
Buchstabenzelle → Randkammer (Freistich) → Eckkammer (Durchlass) → vorne offen
```

Die Position des Durchlasses ändert daran nichts. `cable_notches` steht deshalb
auf `false`; die Verdrahtung läuft hinten herum.

**Der Freistich darf flach sein.** Die senkrechten Wände kreuzen den Streifen
*zwischen* den LEDs — bei 16,67 mm Teilung und ca. 5 mm LED-Körper liegen dort
rund 11,7 mm frei. Maßgeblich ist also nur Platinendicke plus höchstes Bauteil
dazwischen (meist ein Kondensator, 0,4–0,6 mm), nicht die LED-Höhe. Daher 1,2 mm
statt der ursprünglich angesetzten 3,0 mm. Der flachere Freistich senkt zugleich
das Übersprechen zwischen benachbarten Buchstaben und verlängert den Lichtkanal.

## 5. Parameter

Alles in `light-grid.scad` oben:

| Parameter | Wert | Bemerkung |
|---|---|---|
| `cols` / `rows` | 11 / 10 | |
| `px` / `py` | 500/30 / 550/30 | horizontal fix, vertikal frei |
| `wall` / `wall_out` | 1,2 / 1,8 | auf 0,6er Düse abgestimmt |
| `face_t` | 1,5 | 5 Schichten à 0,3 |
| `h_total` | 16,5 | Gesamtdicke, Vorgabe |
| `strip_relief` | 1,2 | **nachmessen** |
| `strip_w` | 10,0 | **nachmessen** |
| `fit_clear` | 0,6 | 0 = exakt 230 |
| `cable_notches` | false | siehe Abschnitt 4 |

`h_cell` wird aus `h_total − strip_relief − face_t` berechnet, ist also kein
Eingabewert.

## 6. Druck

Ausgelegt für **0,6 mm Düse, 0,3 mm Schicht**. Alle Maße gehen glatt auf:

| | Rechnung |
|---|---|
| `wall` 1,2 | 2 × 0,6 |
| `wall_out` 1,8 | 3 × 0,6 |
| `face_t` 1,5 | 5 × 0,3 |
| `strip_relief` 1,2 | 4 × 0,3 |
| `h_cell` 13,8 | 46 × 0,3 |
| `h_total` 16,5 | 55 × 0,3 |

Kein Gap-Fill, keine angeschnittene Restschicht.

Für 0,4 mm Düse / 0,2 mm Schicht: `wall_out = 1.6`, `face_t = 1.6`,
`h_total = 16.6`. Eine 0,8er Düse ist ungeeignet — 1,2 / 0,8 = 1,5 Bahnen,
die Kammerwände müssten mit Gap-Fill zusammengestückelt werden.

**Einstellungen**

- Orientierung: Deckplatte aufs Bett. Das STL ist bereits so gedreht;
  aus der `.scad` heraus mit `rotate([180,0,0]) lichtgitter();`
- Keine Stützen — alle Wände stehen senkrecht, Freistiche zeigen nach oben
- Wandlinien ≥ 2 (bei 0,4er Düse 3), sonst füllt der Slicer die Wände
  teilweise mit Infill statt mit vollen Bahnen
- Infill praktisch irrelevant, das Teil ist reine Wand
- Brim 5 mm; erste Schicht ist mit ca. 21.700 mm² nahezu vollflächig
- Weißes oder naturelles Filament, damit die Kammerwände reflektieren
- PLA oder PETG; ABS wegen Verzug bei dem Format eher nicht

**Druckzeit** (Schätzung aus Extrusionsweg, Slicer rechnet genauer):

| Düse / Schicht | Schichten | Weg | Zeit |
|---|---|---|---|
| 0,6 / 0,30 | 55 | ~693 m | ~2–2,5 h |
| 0,4 / 0,28 | 60 | ~1154 m | ~3–4 h |
| 0,4 / 0,20 | 83 | ~1586 m | ~4–5 h |

Die Spanne ist breit, weil rund 74 % des Wegs in der Gitterzone liegen —
kurze Segmente von 15–17 mm zwischen Richtungswechseln, bei denen der Drucker
nie auf Nenngeschwindigkeit kommt.

**Bauraum**: 229,4 mm passen in ein 256 × 256-Bett (Bambu Lab A1) mit 13,3 mm
je Seite, mit Brim 239,4 mm.

Bei Bambu Lab A1 ist Düse + Heatsink eine Einheit ("Hotend"), magnetisch
gewechselt. Die Düsengröße wird nicht automatisch erkannt — im Drucker unter
Kalibrierung und im Slicer im Druckerprofil hinterlegen.

## 7. Offene Punkte

Zwei Werte stammen aus Annahmen und sollten vor dem Druck geprüft werden:

- **`strip_w = 10.0`** — tatsächliche Streifenbreite. Nackte 60/m-WS2812B sind
  meist 10 mm, mit Silikonschlauch 11–12 mm. Zu klein gewählt klemmen die
  waagrechten Wände den Streifen.
- **`strip_relief = 1.2`** — von der Seite flach auf den Streifen schauen, den
  höchsten Punkt *zwischen* zwei LEDs messen, 0,3 mm Luft addieren. Zu klein
  gewählt sitzt das Gitter auf den Bauteilen auf und liegt schief; dann drückt
  die Deckplatte nicht mehr plan gegen den Diffusor.

Nicht enthalten: Diffusor, Frontplatte mit Buchstaben, Rückplatte,
Controller-Halterung.

## 8. Änderungshistorie

| Änderung | Grund |
|---|---|
| Pitch 16,6 → 16,667 | Rundungsfehler 0,7 mm über 10 Teilungen |
| 11 × 11 → 11 × 10 Positionen | Layout hat 10 Zeilen, nicht 11 |
| Eck-LEDs: runde Tuben → Eckkammern | äußere Gitterlinien laufen durch |
| Eckkammer-Innenkante `+wall/2` → `−wall/2` | Non-Manifold: Kammer und erste Zelle berührten sich in einem Punkt |
| `cable_notches` → `false` | Lichtleck über Randkammer, unabhängig von der Position |
| `strip_relief` 3,0 → 1,2 | Wände kreuzen den Streifen zwischen den LEDs |
| `wall_out` 1,6 → 1,8, `face_t` 1,6 → 1,5, `h_total` 16,6 → 16,5 | Vielfache von 0,6 bzw. 0,3 für die 0,6er Düse |
