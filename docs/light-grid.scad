// =====================================================================
//  Wordclock 11 x 10  -  Lichtgitter, Aussenmass 230 x 230
//  Aeussere Gitterlinien laufen bis zur Plattenkante durch:
//  -> 3x3-Teilung: Buchstabenfeld + 4 Randkammern + 4 Eckkammern
//  LED-Streifen WS2812B 60/m  ->  Teilung 16,66667 mm
//  Alle Masse in mm.  z = 0 ist die Rueckseite (LED-Seite).
// =====================================================================

/* [Raster] */
cols         = 11;
rows         = 10;
px           = 500/30;     // 16,66667  horizontal = Streifenteilung (fix)
py           = 550/30;     // 18,33333  vertikal, frei gewaehlt:
                           //           11*px == 10*py == 183,333 -> quadratisch

/* [Wandstaerken] */
// Auf 0,6er Duese / 0,3 mm Schicht abgestimmt (siehe Hinweise unten).
// Fuer 0,4er Duese: wall_out = 1.6 und face_t = 1.6 setzen.
wall         = 1.2;        // Kammerwaende innen   = 2 Bahnen a 0,6
wall_out     = 1.8;        // Aussenwand der Platte = 3 Bahnen a 0,6
face_t       = 1.5;        // Deckplatte vorne      = 5 Schichten a 0,3

/* [Hoehen] */
h_total      = 16.5;       // GESAMTDICKE des Teils = 55 Schichten a 0,3
// Freistich: die senkrechten Waende kreuzen den Streifen ZWISCHEN den LEDs
// (Teilung 16,67 mm, LED-Koerper ca. 5 mm -> ca. 11,7 mm frei). Es zaehlt
// daher NUR Platinendicke + hoechstes Bauteil zwischen zwei LEDs, nicht
// die LED-Hoehe selbst. FPC ist meist 0,3, Kondensator 0,4..0,6.
strip_relief = 1.2;        // <-- am Streifen nachmessen
// -> Lichtkanal ergibt sich aus dem Rest:
h_cell       = h_total - strip_relief - face_t;   // 16,5 - 1,2 - 1,5 = 13,8

/* [LED-Streifen] */
strip_w      = 10.0;       // tatsaechliche Streifenbreite  <-- NACHMESSEN
strip_clear  = 1.0;

/* [Aussenmass] */
plate_nom    = 230.0;      // Rahmen-Innenmass
fit_clear    = 0.6;        // Fuegespiel, 0 = exakt 230
plate        = plate_nom - fit_clear;

/* [Kabel] */
// ACHTUNG: cable_notches = true erzeugt zwingend ein Lichtleck.
// Die Freistiche verbinden das Buchstabenfeld ohnehin mit den Randkammern;
// ein Durchlass Randkammer -> Eckkammer schliesst die Kette, und die
// Eckkammern sind vorne offen. Deshalb standardmaessig aus.
cable_notches = false;
cable_w       = 6.0;
cable_h       = 4.0;
close_edges   = true;      // Randkammern vorne zu (kein Lichtaustritt)

$fn = 48;

// ---------------------------------------------------------------------
grid_w = cols * px;                  // 183,333
grid_h = rows * py;                  // 183,333
mx     = (plate - grid_w) / 2;       //  23,033  (23,333 bei fit_clear = 0)
my     = (plate - grid_h) / 2;
h      = strip_relief + h_cell;      //  15,0  (+ face_t = h_total)
eps    = 0.01;

// Innenkanten der durchlaufenden Trennwaende
// Wandmitte liegt auf mx bzw. mx+grid_w -> Kavitaeten enden wall/2 davor.
// gx*/gy* = Seite Buchstabenfeld, ix*/iy* = Seite Rand-/Eckkammern
gx0 = mx + wall/2;            gx1 = mx + grid_w - wall/2;
gy0 = my + wall/2;            gy1 = my + grid_h - wall/2;
ix0 = mx - wall/2;            ix1 = mx + grid_w + wall/2;
iy0 = my - wall/2;            iy1 = my + grid_h + wall/2;
// Innenkanten der Aussenwand
ox0 = wall_out;      ox1 = plate - wall_out;
oy0 = wall_out;      oy1 = plate - wall_out;

echo(str("Aussenmass     : ", plate, " x ", plate));
echo(str("Buchstabenfeld : ", grid_w, " x ", grid_h));
echo(str("Achsmass LEDs  : ", (cols-1)*px, " x ", (rows-1)*py));
echo(str("Zellenlichte   : ", px-wall, " x ", py-wall));
echo(str("Eckkammer      : ", mx-wall/2-wall_out));
echo(str("Lichtkanal     : ", h_cell));
echo(str("Bauhoehe       : ", h + face_t));

// ---------------------------------------------------------------------
// 110 Buchstabenzellen - offen nach vorne und hinten
module cell_cutouts() {
    for (r = [0:rows-1], c = [0:cols-1])
        translate([mx + c*px + wall/2, my + r*py + wall/2, -1])
            cube([px - wall, py - wall, h + face_t + 2]);
}

// 4 Eckkammern (Minuten-LEDs) - offen nach vorne
module corner_pockets() {
    for (a = [[ox0, ix0 - ox0], [ix1, ox1 - ix1]],
         b = [[oy0, iy0 - oy0], [iy1, oy1 - iy1]])
        translate([a[0], b[0], -1])
            cube([a[1], b[1], h + face_t + 2]);
}

// 4 Randkammern - nur bis z=h, Deckplatte bleibt als Deckel stehen
module edge_chambers() {
    zt = close_edges ? h + eps + 1 : h + face_t + 3;
    for (b = [[oy0, iy0 - oy0], [iy1, oy1 - iy1]])
        translate([gx0, b[0], -1]) cube([gx1 - gx0, b[1], zt]);
    for (a = [[ox0, ix0 - ox0], [ix1, ox1 - ix1]])
        translate([a[0], gy0, -1]) cube([a[1], gy1 - gy0, zt]);
}

// Freistich fuer die Streifen: je Zeile quer durch, schneidet die beiden
// durchlaufenden Trennwaende an, laesst die Aussenwand stehen
module strip_reliefs() {
    for (r = [0:rows-1])
        translate([ox0 - eps, my + (r + 0.5)*py - (strip_w + strip_clear)/2, -eps])
            cube([ox1 - ox0 + 2*eps, strip_w + strip_clear, strip_relief + eps]);
}

// Kabeldurchlass Eckkammer <-> Randkammer (optional, s. cable_notches)
// WICHTIG: liegt bewusst NICHT auf der Wandkreuzung, sondern mittig in der
// Eckkammer. So wird nur die waagrechte Trennwand durchbrochen; das
// Buchstabenfeld bleibt lichtdicht abgeschlossen.
module cable_notch_cuts() {
    if (cable_notches)
        for (xm = [(ox0 + ix0)/2, (ix1 + ox1)/2], y = [my, my + grid_h])
            translate([xm - cable_w/2, y - wall, -eps])
                cube([cable_w, 2*wall, cable_h]);
}

// ---------------------------------------------------------------------
module lichtgitter() {
    difference() {
        union() {
            cube([plate, plate, h]);
            translate([0, 0, h]) cube([plate, plate, face_t]);
        }
        cell_cutouts();
        corner_pockets();
        edge_chambers();
        strip_reliefs();
        cable_notch_cuts();
    }
}

lichtgitter();

// =====================================================================
//  HINWEISE
//  - Druck: rotate([180,0,0]) lichtgitter();  Deckplatte aufs Bett,
//    dann keine Stuetzen und glatte Sichtseite.
//  - Ausgelegt fuer 0,6 mm Duese, 0,3 mm Schicht, 2 bzw. 3 Wandlinien:
//      wall     1,2 = 2 x 0,6      face_t  1,5 = 5 x 0,3
//      wall_out 1,8 = 3 x 0,6      relief  1,2 = 4 x 0,3
//      h_total 16,5 = 55 x 0,3     h_cell 13,8 = 46 x 0,3
//    Alles geht glatt auf, kein Gap-Fill und keine Restschicht.
//    Fuer 0,4 mm Duese / 0,2 mm Schicht: wall_out = 1.6, face_t = 1.6,
//    h_total = 16.6 (dann 3 Wandlinien a 0,4).
//  - 0,8 mm Duese ist hier ungeeignet: 1,2 / 0,8 = 1,5 Bahnen, der Slicer
//    muesste die Kammerwaende mit Gap-Fill zusammenstueckeln.
//  - strip_w VOR dem Druck nachmessen (Streifenbreite). Zu klein = die
//    waagrechten Waende klemmen den Streifen.
//  - fit_clear = 0 ergibt exakt 230; fuer echte Rahmen sind 0,4..0,8
//    realistisch, sonst geht es nicht hinein.
//  - Randkammern sind vorne geschlossen (close_edges). Es gibt KEINE
//    Durchlaesse zu den Eckkammern - siehe cable_notches oben.
//  - Eckkammern 20,83 x 20,83 lichte -> je eine Minuten-LED. Allseitig
//    geschlossen, nach hinten offen: Zuleitung geht hinten heraus. Nur so
//    bleiben sie optisch vom Buchstabenfeld getrennt.
//  - Die Freistiche verbinden je Zeile alle 11 Zellen und die beiden
//    Randkammern unterhalb z = strip_relief. Bei Streifenaufbau ist das
//    unvermeidbar; deshalb strip_relief so klein wie moeglich halten -
//    jedes Zehntel weniger senkt das Uebersprechen zwischen Buchstaben
//    und verlaengert zugleich den Lichtkanal.
//  - strip_relief = 1,2 ist bewusst knapp: Platine plus hoechstes Bauteil
//    zwischen zwei LEDs. Von der Seite auf den Streifen schauen und den
//    hoechsten Punkt zwischen zwei LEDs messen, dann 0,3 Luft addieren.
//    Zu klein = das Gitter steht auf den Bauteilen auf und liegt schief.
// =====================================================================
