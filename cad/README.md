# CAD

Fusion project: **Lovelamp**. Files here are exports. The Fusion cloud document is the source of truth.

## m5_core2_v1.3_bottom2 (electronics stack reference)

M5Stack Core2 v1.3 on an M5GO Bottom2. Each lamp contains one of these.

| File | Contents |
|---|---|
| `m5_core2_v1.3_bottom2.f3d` | Full Fusion archive: solids, keep-outs, sketches, and the reference meshes |
| `m5_core2_v1.3_bottom2.step` | All solids (no meshes) |
| `..__core2_v1.3.step` | Core2 front unit only |
| `..__m5go_bottom2.step` | Bottom2 only |
| `..__port_keepouts.step` | Keep-out volumes only |
| `reference/*.stl` | M5Stack's meshes, split and re-centred into the stack frame |

### Coordinate frame (mm)

- XY are centred on the 54 x 54 footprint (R5 corners).
- Z = 0 is the underside of the Bottom2, and +Z is toward the screen.
- The Bottom2 spans Z 0 to 8.0. The Core2 spans Z 8.0 to 23.5. **Stack: 54 x 54 x 23.5.**
- Screen orientation: up is +Y and right is +X.

### Features

| Side | Features |
|---|---|
| X- | Power button, USB-C, Grove Port A (on Core2); LED light bar (on Bottom2) |
| X+ | Speaker grille (on Core2); LED light bar (on Bottom2) |
| Y- | microSD slot (on Core2) |
| Y+ | Two HY2.0-4P ports, Port B/C (on Bottom2) |
| Underside | 4 x dia 3.2 on a 44 x 44 square; M3 at (0, 22); LEGO dia 5 holes at 8 mm pitch; pogo charge pads at Y = -20.6 |

Keep-outs are the opening plus 1 mm all round, extended 15 mm outward. Subtract them from an enclosure to cut its openings.

### Sources and caveats

- Sources: M5Stack's official drawings and the STL files in [m5stack/M5_Hardware](https://github.com/m5stack/M5_Hardware). Port positions were measured from the mesh and are good to within about 0.3 mm.
- M5Stack publishes no Bottom2 model. The Bottom2 shape comes from the Core2 for AWS v1.3 bottom. Its footprint, height, ports, LED slots and underside match the Bottom2 drawing.
- **The LCD active area (40.64 x 30.48) is approximate.** It is centred in X and offset +2.5 in Y. Neither mesh includes the screen, so measure a real unit before designing a tight window.
- Not modelled: a round opening and two small slots on Y- (possibly RST or an LED), and a recessed panel with a round feature on Y+. Check them on the real unit.
