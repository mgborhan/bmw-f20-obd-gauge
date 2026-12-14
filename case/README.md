**English** | [Türkçe](README.tr.md)

# Case (v4)

STL files: **Releases → `kasa_v4_STL.zip`**
- `1_on_govde_v4.stl`: front shell (about 65 MB)
- `2_arka_kapak_usb_a_tek_parca_v4.stl`: back cover with the USB-A holder in one piece (about 52 MB)

Renders are in `images/`. **Printed and in use** in the author's car without problems (latch fit, button pin Ø4.0, USB-C slot height ±0.5 mm). This is one printer and one car: do a test fit with your own printer settings. The older v3 case (three parts) is in the repository history / earlier Release.

## Key dimensions
- Display pocket: Ø38.8 mm, front bezel opening Ø34.0 mm
- Snap-fit cover (no screws), the holder clips onto the cover
- Three rectangular vent slots on the top (6.4 × 2.2 mm)

## Print notes
- **Material:** PLA can soften in a hot car parked in the sun. PETG or ASA is the safer choice. The case is not rated for any specific temperature, fire retardancy or crash safety.
- Keep the vent slots open. Do not mount the finished device where it can block your view or controls or sit in an airbag zone.
- Provided without warranty, see the [main README](../README.md#disclaimer-and-limits).
- Printed with FDM (front face down on the bed). Suitable for resin printing as well, but not tested with resin.
- If you have the surface post-processed, **do not finish the display pocket, the front opening or the cover seating surfaces**, because dimensions change.
- Snap slots may print too narrow. Open them with a small file if needed.

## Source
The `source/` folder contains the Python code (SDF + marching tetrahedra) that generates the shell. `model_v3.py` defines the base shell, `model_usba.py` the cover and holder, `model_v4.py` the v4 changes. Rebuild with `python3 build_v4.py shell` and `python3 build_v4.py cover` (needs numpy). STL files are written to `out/`.
