# Compact street presets

User preference: Fuji / Ricoh street photography, community simulations are acceptable,
small scope, no new adjustment parameters. Keep existing presets and their numeric IDs.

Append four choices: F-Sup400, F-Acros, G-Pos2, G-Neg2. The Fuji entries reuse the
CC BY-SA 4.0 RawTherapee Hald collection already used for Kodak, at the same pinned
commit. The GR-inspired pair are original PocketCamera recipes: positive (moderate
S curve, selective colour) and negative (lifted shadows, warm highlights). They are
not Ricoh's proprietary algorithms, nor calibrated matches to a GR camera.

References checked:
- https://github.com/cedeber/hald-clut — selected Film Simulation subcollection only.
- https://github.com/bastibe/Darktable-Film-Simulation-Panel — offers Fuji / Ricoh
  looks, but no explicit repository license found during review; do not copy its data.
- https://github.com/bonyback1/sony-pmca-ricoh-mod — Apache code, named third-party
  GR LUTs whose individual provenance is not established here; do not copy them.
- https://github.com/pyrocat101/Fujifilm-LUTs — official-source transforms for other
  colour spaces, unsuitable for direct application to the current camera JPEGs.
- https://www.ricoh-imaging.co.jp/english/support/man-pdf/gr-3.pdf
- https://www.ricoh-imaging.co.jp/japan/products/gr-3/firmup/

Use the existing 17^3 RGB table, LUT download, local preview and background encoding
paths. One active LUT at a time; no extra per-frame pass or allocated frame copy.
Four tables add 58,956 raw bytes to the camera image; ADV stores downloaded active
LUT data in its existing arena. Verify actual image sizes against current slots.

Alternatives: importing a large preset pack adds mostly overlapping choices and
provenance work; introducing adjustable grain/halation increases runtime processing
and UI complexity. Both are outside this request.

Validation: preserve old LUT bytes and IDs, distinct new colour output, grayscale
Acros, independent interpolation reference, preview/expanded LUT equivalence,
background job parameter round-trip, both builds and current ADV slot capacity.
Device aesthetics/FPS and preview recovery remain hardware checks, not host claims.

## Validation and candidate artifacts (2026-10-22)

- Both PlatformIO targets built successfully. Existing camera narrowing-conversion
  warnings remain; they are unrelated to the added tables.
- Compared against Wi-Fi fix commit `e7cf8d3`: all eight old table payloads and all
  25 old style names/IDs are byte-for-byte unchanged.
- All 16,777,216 RGB values across 12 tables produce identical compact/expanded
  lookup results. All RGB565 inputs across all LUT presets pass the preview check.
- 5,664 test colours match the independent interpolation reference. Sampled error
  against full source/recipe: mean absolute 0.54/255, maximum 22/255; this measures
  compact-table approximation, not similarity to a real Fujifilm or Ricoh camera.
- All 29 styles pass the host real-JPEG background pipeline, crop/zoom, length/CRC
  and cancellation checks. New IDs round-trip through SD queue codec and upload
  parsing; old invalid-style test boundaries updated. Core, Game Boy and mode-card
  regressions pass.
- App-only candidates are in `dist/street4-candidate/`, with SHA-256 manifest:
  ADV 1,233,168 bytes (80 bytes above the installed Wi-Fi fix), CamS3 1,003,936
  bytes (58,960 bytes above the previous camera image). ADV fits the 0x130000 slot
  with 12,016 bytes spare; no partition change.
- Candidate version strings remain 2.9.1; identify the street4 candidate by filename
  and manifest hash. Both devices need this candidate to use the appended IDs.
- Not installed. No device-level appearance or FPS improvement is claimed.
