// =====================================================================
//  Word clock 11 x 10  -  light grid, outside 230 x 230
//  The outer grid lines run through to the plate's edge:
//  -> a 3x3 division: letter field + 4 edge chambers + 4 corner chambers
//  LED strip WS2812B 60/m  ->  pitch 16.66667 mm
//  All dimensions in mm.  z = 0 is the back (the LED side).
// =====================================================================

/* [Grid] */
cols         = 11;
rows         = 10;
px           = 500/30;     // 16.66667  horizontal = the strip's pitch (fixed)
py           = 550/30;     // 18.33333  vertical, chosen freely:
                           //           11*px == 10*py == 183.333 -> square

/* [Walls] */
// Matched to a 0.6 mm nozzle at 0.3 mm layers (see the notes below).
// For a 0.4 mm nozzle set wall_out = 1.6 and face_t = 1.6.
wall         = 1.2;        // chamber walls, inner     = 2 lines of 0.6
wall_out     = 1.8;        // the plate's outer wall   = 3 lines of 0.6
face_t       = 1.5;        // face plate, front        = 5 layers of 0.3

/* [Heights] */
h_total      = 16.5;       // the part's OVERALL thickness = 55 layers of 0.3
// Relief: the vertical walls cross the strip BETWEEN the LEDs (pitch
// 16.67 mm, LED body about 5 mm -> about 11.7 mm free). So ONLY the board
// thickness plus the tallest part between two LEDs counts, not the height
// of the LED itself. The FPC is mostly 0.3, a capacitor 0.4..0.6.
strip_relief = 1.2;        // <-- measure it on the strip
// -> the light channel is what remains:
h_cell       = h_total - strip_relief - face_t;   // 16.5 - 1.2 - 1.5 = 13.8

/* [LED strip] */
strip_w      = 10.0;       // the strip's actual width  <-- MEASURE IT
strip_clear  = 1.0;

/* [Outside] */
plate_nom    = 230.0;      // the frame's inside measurement
fit_clear    = 0.6;        // fitting clearance, 0 = exactly 230
plate        = plate_nom - fit_clear;

/* [Cables] */
// CAUTION: cable_notches = true inevitably leaks light. The reliefs
// connect the letter field with the edge chambers anyway; a passage from
// an edge chamber to a corner chamber closes the chain, and the corner
// chambers are open at the front. Hence off by default.
cable_notches = false;
cable_w       = 6.0;
cable_h       = 4.0;
close_edges   = true;      // edge chambers closed at the front (no light out)

$fn = 48;

// ---------------------------------------------------------------------
grid_w = cols * px;                  // 183.333
grid_h = rows * py;                  // 183.333
mx     = (plate - grid_w) / 2;       //  23.033  (23.333 at fit_clear = 0)
my     = (plate - grid_h) / 2;
h      = strip_relief + h_cell;      //  15.0  (+ face_t = h_total)
eps    = 0.01;

// The inner edges of the through walls.
// The wall's centre lies on mx and mx+grid_w -> the cavities end wall/2
// before it. gx*/gy* = the letter field's side, ix*/iy* = the side of the
// edge and corner chambers.
gx0 = mx + wall/2;            gx1 = mx + grid_w - wall/2;
gy0 = my + wall/2;            gy1 = my + grid_h - wall/2;
ix0 = mx - wall/2;            ix1 = mx + grid_w + wall/2;
iy0 = my - wall/2;            iy1 = my + grid_h + wall/2;
// The inner edges of the outer wall.
ox0 = wall_out;      ox1 = plate - wall_out;
oy0 = wall_out;      oy1 = plate - wall_out;

echo(str("Outside        : ", plate, " x ", plate));
echo(str("Letter field   : ", grid_w, " x ", grid_h));
echo(str("LED centres    : ", (cols-1)*px, " x ", (rows-1)*py));
echo(str("Cell, clear    : ", px-wall, " x ", py-wall));
echo(str("Corner chamber : ", mx-wall/2-wall_out));
echo(str("Light channel  : ", h_cell));
echo(str("Height         : ", h + face_t));

// ---------------------------------------------------------------------
// The 110 letter cells - open at the front and at the back.
module cell_cutouts() {
    for (r = [0:rows-1], c = [0:cols-1])
        translate([mx + c*px + wall/2, my + r*py + wall/2, -1])
            cube([px - wall, py - wall, h + face_t + 2]);
}

// The 4 corner chambers (minute LEDs) - open at the front.
module corner_pockets() {
    for (a = [[ox0, ix0 - ox0], [ix1, ox1 - ix1]],
         b = [[oy0, iy0 - oy0], [iy1, oy1 - iy1]])
        translate([a[0], b[0], -1])
            cube([a[1], b[1], h + face_t + 2]);
}

// The 4 edge chambers - only up to z=h, the face plate stays as their lid.
module edge_chambers() {
    zt = close_edges ? h + eps + 1 : h + face_t + 3;
    for (b = [[oy0, iy0 - oy0], [iy1, oy1 - iy1]])
        translate([gx0, b[0], -1]) cube([gx1 - gx0, b[1], zt]);
    for (a = [[ox0, ix0 - ox0], [ix1, ox1 - ix1]])
        translate([a[0], gy0, -1]) cube([a[1], gy1 - gy0, zt]);
}

// The relief for the strips: across each row, cutting the two through
// walls and leaving the outer wall standing.
module strip_reliefs() {
    for (r = [0:rows-1])
        translate([ox0 - eps, my + (r + 0.5)*py - (strip_w + strip_clear)/2, -eps])
            cube([ox1 - ox0 + 2*eps, strip_w + strip_clear, strip_relief + eps]);
}

// A cable notch between a corner chamber and an edge chamber (optional,
// see cable_notches). Deliberately NOT on the wall crossing but in the
// middle of the corner chamber, so that only the horizontal wall is cut
// and the letter field stays sealed.
module cable_notch_cuts() {
    if (cable_notches)
        for (xm = [(ox0 + ix0)/2, (ix1 + ox1)/2], y = [my, my + grid_h])
            translate([xm - cable_w/2, y - wall, -eps])
                cube([cable_w, 2*wall, cable_h]);
}

// ---------------------------------------------------------------------
module light_grid() {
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

light_grid();

// =====================================================================
//  NOTES
//  - Printing: rotate([180,0,0]) light_grid();  face plate on the bed,
//    then no supports and a smooth visible side.
//  - Designed for a 0.6 mm nozzle, 0.3 mm layers, 2 and 3 wall lines:
//      wall     1.2 = 2 x 0.6      face_t  1.5 = 5 x 0.3
//      wall_out 1.8 = 3 x 0.6      relief  1.2 = 4 x 0.3
//      h_total 16.5 = 55 x 0.3     h_cell 13.8 = 46 x 0.3
//    Everything comes out even, no gap fill and no partial layer.
//    For a 0.4 mm nozzle at 0.2 mm layers: wall_out = 1.6, face_t = 1.6,
//    h_total = 16.6 (then 3 wall lines of 0.4).
//  - A 0.8 mm nozzle does not suit: 1.2 / 0.8 = 1.5 lines, the slicer
//    would have to piece the chamber walls together with gap fill.
//  - Measure strip_w BEFORE printing (the strip's width). Too small = the
//    horizontal walls pinch the strip.
//  - fit_clear = 0 gives exactly 230; for a real frame 0.4..0.8 is
//    realistic, or it does not go in.
//  - The edge chambers are closed at the front (close_edges). There are
//    NO passages to the corner chambers - see cable_notches above.
//  - Corner chambers 20.63 x 20.63 clear -> one minute LED each. Closed
//    on every side, open at the back: the leads leave at the back. Only
//    so do they stay optically apart from the letter field.
//  - The reliefs connect all 11 cells of a row and the two edge chambers
//    below z = strip_relief. A strip cannot avoid that; so keep
//    strip_relief as small as possible - every tenth less lowers the
//    crosstalk between letters and lengthens the light channel.
//  - strip_relief = 1.2 is deliberately tight: the board plus the tallest
//    part between two LEDs. Look at the strip from the side, measure the
//    highest point between two LEDs, then add 0.3 of air. Too small = the
//    grid stands on the parts and sits askew.
// =====================================================================
