# Film LUT data

Source: RawTherapee Film Simulation Collection, version 2015-09-20.
Authors credited by the collection: Pat David, Pavlov Dmitry, Michael Ezra.
License: **Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0)**.
License text: [LICENSE-CC-BY-SA-4.0.txt](LICENSE-CC-BY-SA-4.0.txt).

Collection documentation: https://rawpedia.pixls.us/film_simulation/
Pinned mirror: https://github.com/cedeber/hald-clut/tree/3b3180f82d4dcea1e6e8c5648473539a910d7f49/HaldCLUT/Film%20Simulation
The upstream collection's own license/credits are preserved in `UPSTREAM-README.txt`.
Only the eight files listed in `manifest.json` are used; that file records exact URLs and SHA-256 hashes.
The enclosing mirror also holds unrelated collections, which are not included here.

Adaptation by Pocket Camera contributors (2026): source Hald PNGs in sRGB, 8-bit RGB,
are sampled with trilinear interpolation onto a 17 × 17 × 17 RGB grid, rounded to
8-bit values, and emitted as `shared/film_luts.h`. The compact table data remains
CC BY-SA 4.0. Run `python tools/generate_film_luts.py` to reproduce it from the
included source PNGs. Their original data is unchanged. Conversion code is part of
the application's GPL-3.0-or-later source.

Input is display-referred sRGB-like camera JPEG RGB. These are creative colour
approximations; they do not reproduce film grain, halation, spectral response, or
Log-to-display transforms. Kodak names describe which film the upstream authors
approximate; neither upstream nor this project is affiliated with or endorsed by
Kodak. No proprietary Kodak LUTs are included.
