# Hardware

All parts were modeled in SolidWorks and printed in PLA+ on a Prusa Core One. Part III of the build guide (`docs/guide`) explains how each part was designed and printed.

## CAD files (`cad/`)

| File | Part |
| --- | --- |
| `sphere_shell.SLDPRT` | 100 mm sphere with four microphone housings, split at the equator |
| `mic_housing.SLDPRT` | Current microphone housing, linked into the sphere |
| `mic_housing_cover.SLDPRT` | Cover that holds the board in the housing |
| `mic_housing_v1.SLDPRT` | First housing, kept because the fit-check assembly uses it |
| `PDM Mic with JST SH.SLDASM` | Fit-check assembly of the housing and the microphone board |
| `pdm_mic_board.SLDPRT` | Model of the microphone breakout board |
| `stand.SLDPRT` | Lattice stand |
| `box.SLDPRT` | Electronics enclosure |
| `bottom_plate.SLDPRT` | Bottom plate for the NUCLEO board and breadboard |

Keep all CAD files in one folder. The sphere and housing are linked, so renaming a file outside SolidWorks breaks the link. To rename, open the parent part and use Save As inside SolidWorks.

## Print files (`stl/`)

| File | Print time (Core One) |
| --- | --- |
| `stand.stl` | 10 h 6 min |
| `box.stl` | 7 h 55 min |
| `bottom_plate.stl` | 3 h 35 min |
| `mic_housing_test.stl` | 29 min |

The sphere STL files will be exported after the revised housing passes its test print. Sphere version 1 took 11 h 40 min.

## Fasteners

| Joint | Screws |
| --- | --- |
| Sphere to stand | 3 x M3 into heat-set inserts in the stand top ring |
| Stand to enclosure | 3 x M3 into inserts in the enclosure top |
| Bottom plate to enclosure | 4 x M3 into inserts in the enclosure corners |
| NUCLEO to bottom plate | 4 x M3 into inserts in the plate standoffs |
| Housing cover | 4 x M3 per housing |
| Sphere halves | 4 x M2.5 |
