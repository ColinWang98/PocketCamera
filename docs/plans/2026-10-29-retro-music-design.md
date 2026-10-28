# Retro Music / cassette player

User selected a cassette Walkman design. Keep MP3 and PCM WAV support and existing page-exit audio cancellation. No camera changes, repartitioning, photo deletion, or new network dependencies.

- Cream shell, orange label, two animated reels, track filename, track count, mode, volume, and progress. Reels animate only while playing. Use existing canvas, at most 4 display updates/second.
- L toggles cassette/list. Enter, Space or Scroll click starts/pauses selected audio. In list view navigation selects without interrupting playback; Enter starts selection. Wheel changes volume; N/P previous/next, M cycles sequential/repeat-one/repeat-all/shuffle, X stops. Comma/slash direction keys navigate. Brackets seek by 5% (compressed-byte approximate for MP3, PCM-frame aligned for WAV); do not claim exact MP3 duration.
- Sequential ends at final track; repeat-one affects natural EOF only; repeat-all wraps; shuffle avoids immediate repeat with more than one track. Failed audio stops with a visible error, never an endless auto-skip loop. Keep playback identity stable while directory scanning inserts rows.
- Existing application slot has only 208 bytes spare. Measure size after implementation. If necessary, compact only the MP3 library compilation, retaining the same fixed-point algorithm and precision, without modifying downloaded dependencies. Verify slot fit before any installation.

Validation: policy/EOF/selection/seek boundary tests first; actual production input and audio lifecycle tests; host render screenshots of actual drawing function; full affected regressions; ADV build and application-slot gate. Device listening/controls remain separately marked until physically checked. Back up baseline cbf2587 and current two app binaries.
