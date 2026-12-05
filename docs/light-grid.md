# Light grid for the 11 × 10 word clock

The chamber grid that keeps the light of one letter from the next, for a word
clock on a WS2812B strip (60 LEDs/m) in an IKEA frame with a 230 × 230 mm
inside measurement.

| File | What it is |
|---|---|
| `light-grid.scad` | the parametric model (OpenSCAD), the source |
| `light-grid.stl` | rendered from it, already in print orientation |
| `images/light-grid-top-view.svg` | the dimensioned top view |

![The light grid from the front: the letter field, the four closed edge chambers and the four corner chambers with their minute LEDs](images/light-grid-top-view.svg)

---

## 1. Pitch

Horizontally the strip fixes the pitch; vertically it is free, as the strip is
cut into 10 pieces of 11 LEDs anyway.

| LED density | Pitch |
|---|---|
| 30 LEDs/m | 33.333 mm |
| **60 LEDs/m** | **16.667 mm** |

The vertical pitch is chosen so that the letter field comes out square:

```
horizontal : 11 × 16.6667 = 183.333 mm
vertical   : 10 × 18.3333 = 183.333 mm
```

With 16.6 instead of 16.6667 the error adds up to 0.7 mm over 10 pitches, and
the outermost LED would sit visibly outside its chamber. So the CAD computes
`500/30` and `550/30` rather than taking a rounded value.

## 2. Dimensions

| | Value |
|---|---|
| Plate, outside | 229.4 × 229.4 mm (230 − 0.6 fitting clearance) |
| Height | 16.5 mm |
| Letter field | 183.333 × 183.333 mm |
| LED centres, outermost to outermost | 166.667 × 165.000 mm |
| Cell, clear | 15.467 × 17.133 mm |
| Corner chamber, clear | 20.633 × 20.633 mm |
| Margin (plate edge to letter field) | 23.033 mm on every side |
| Wall, inner / outer | 1.2 / 1.8 mm |
| Face plate | 1.5 mm |
| Volume / material | 131.7 cm³ ≈ 163 g PLA |

The height, layer by layer:

| Layer | mm |
|---|---|
| Relief for the strip | 1.2 |
| Light channel | 13.8 |
| Face plate, front | 1.5 |
| **total** | **16.5** |

## 3. Structure

The outer grid lines run through to the plate's edge, which divides the plate
3 × 3:

- **The letter field** — 110 chambers, open at the front and at the back
- **4 edge chambers** — closed at the front (`close_edges`), no light gets out
- **4 corner chambers** — one minute LED each, open at the front and at the back

The minute LEDs sit free in their corner chambers; no wall crosses them there,
so they need no relief. Their leads leave at the back.

## 4. Light tightness

Checked by a voxel flood fill: **7 separate cavities**, the letter field with no
connection to the corner chambers.

Two things came out of that:

**Cable notches to the corner chambers are not possible.** The reliefs connect
all 11 cells of a row with the two edge chambers, which a strip cannot avoid.
Every passage from an edge chamber to a corner chamber then closes the chain,
and the corner chambers are open at the front:

```
letter cell → edge chamber (relief) → corner chamber (notch) → open at the front
```

Where the notch sits changes nothing about that. `cable_notches` is therefore
`false`; the wiring goes round the back.

**The relief may be shallow.** The vertical walls cross the strip *between* the
LEDs: at a 16.67 mm pitch and an LED body of about 5 mm there are some 11.7 mm
free there. What counts is the board thickness plus the tallest part between two
LEDs, usually a capacitor at 0.4 to 0.6 mm, not the height of the LED. Hence
1.2 mm instead of the 3.0 mm first assumed. The shallower relief also lowers the
crosstalk between neighbouring letters and lengthens the light channel.

## 5. Parameters

All at the top of `light-grid.scad`:

| Parameter | Value | Note |
|---|---|---|
| `cols` / `rows` | 11 / 10 | |
| `px` / `py` | 500/30 / 550/30 | horizontal fixed, vertical free |
| `wall` / `wall_out` | 1.2 / 1.8 | matched to a 0.6 mm nozzle |
| `face_t` | 1.5 | 5 layers of 0.3 |
| `h_total` | 16.5 | the overall thickness, given |
| `strip_relief` | 1.2 | **measure it** |
| `strip_w` | 10.0 | **measure it** |
| `fit_clear` | 0.6 | 0 = exactly 230 |
| `cable_notches` | false | see section 4 |

`h_cell` is computed as `h_total − strip_relief − face_t` and is not an input.

## 6. Printing

Designed for a **0.6 mm nozzle at 0.3 mm layers**. Every dimension comes out
even:

| | Arithmetic |
|---|---|
| `wall` 1.2 | 2 × 0.6 |
| `wall_out` 1.8 | 3 × 0.6 |
| `face_t` 1.5 | 5 × 0.3 |
| `strip_relief` 1.2 | 4 × 0.3 |
| `h_cell` 13.8 | 46 × 0.3 |
| `h_total` 16.5 | 55 × 0.3 |

No gap fill, no partial last layer.

For a 0.4 mm nozzle at 0.2 mm layers: `wall_out = 1.6`, `face_t = 1.6`,
`h_total = 16.6`. A 0.8 mm nozzle does not suit: 1.2 / 0.8 = 1.5 lines, so the
slicer would have to piece the chamber walls together with gap fill.

**Settings**

- Orientation: face plate on the bed. The STL is already turned that way; from
  the `.scad`, `rotate([180,0,0]) light_grid();`
- No supports: every wall stands vertical, the reliefs face up
- Wall lines ≥ 2 (3 with a 0.4 mm nozzle), or the slicer fills part of the walls
  with infill instead of full lines
- Infill hardly matters, the part is all wall
- Brim 5 mm; the first layer is nearly solid at about 21 700 mm²
- White or natural filament, so the chamber walls reflect
- PLA or PETG; ABS warps at this size

**Print time** (estimated from the extrusion path; the slicer knows better):

| Nozzle / layer | Layers | Path | Time |
|---|---|---|---|
| 0.6 / 0.30 | 55 | ~693 m | ~2–2.5 h |
| 0.4 / 0.28 | 60 | ~1154 m | ~3–4 h |
| 0.4 / 0.20 | 83 | ~1586 m | ~4–5 h |

The range is wide because some 74 % of the path lies in the grid: short
segments of 15 to 17 mm between changes of direction, on which the printer
never reaches its nominal speed.

**Build volume**: 229.4 mm fits a 256 × 256 mm bed (Bambu Lab A1) with 13.3 mm
to spare on each side, 239.4 mm with the brim.

On the Bambu Lab A1 the nozzle and the heatsink are one unit, the "hotend",
swapped magnetically. The nozzle size is not detected: enter it on the printer
under calibration and in the slicer's printer profile.

## 7. Open points

Two values are assumptions and should be checked before printing:

- **`strip_w = 10.0`**, the actual width of the strip. Bare 60/m WS2812B strips
  are mostly 10 mm, 11 to 12 mm in a silicone sleeve. Too small, and the
  horizontal walls pinch the strip.
- **`strip_relief = 1.2`**: look at the strip flat from the side, measure the
  highest point *between* two LEDs, add 0.3 mm of air. Too small, and the grid
  stands on the parts and sits askew; then the face plate no longer presses flat
  against the diffuser.

Not included: the diffuser, the front plate with the letters, the back plate,
the mount for the controller.

## 8. History of changes

| Change | Reason |
|---|---|
| Pitch 16.6 → 16.667 | rounding error of 0.7 mm over 10 pitches |
| 11 × 11 → 11 × 10 positions | the layout has 10 rows, not 11 |
| Corner LEDs: round tubes → corner chambers | the outer grid lines run through |
| Corner chamber's inner edge `+wall/2` → `−wall/2` | non-manifold: the chamber and the first cell touched in a point |
| `cable_notches` → `false` | light leak through the edge chamber, wherever the notch sits |
| `strip_relief` 3.0 → 1.2 | the walls cross the strip between the LEDs |
| `wall_out` 1.6 → 1.8, `face_t` 1.6 → 1.5, `h_total` 16.6 → 16.5 | multiples of 0.6 and of 0.3 for the 0.6 mm nozzle |
