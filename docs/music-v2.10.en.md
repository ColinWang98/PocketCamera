# Music cassette player (ADV V2.10.0-rc2)

A cream-and-orange cassette UI with animated reels, filename, track index, playback mode, volume and progress. L switches between tape and playlist. Rendering reuses the existing canvas, updates at most four times per second during playback, and stops the reels while paused.

## Controls

| Key / control | Action |
| --- | --- |
| Enter / Space / Scroll click | Play / pause; play the highlighted track when it differs from the active track |
| Scroll rotation / −, = | Volume down / up |
| L | Tape / playlist |
| M | Sequential / repeat one / repeat all / shuffle |
| N / P | Next / previous; N chooses a different random track in shuffle, P follows list order |
| Direction keys (; , . /) | Select a track; playlist browsing does not interrupt playback until Enter; tape view switches immediately during playback |
| [ / ] | Seek backward / forward by approximately 5% |
| X | Stop |
| ` | Return Home and stop audio |

Sequential is the default and stops at the final track. Repeat-one applies to natural EOF, not explicit track changes. Repeat-all wraps. Shuffle avoids an immediate repeat when multiple tracks exist and repeats a sole track. The mode lasts until reboot; it is not repeatedly written to flash.

Playback waits for the SCANNING phase to finish. Up to 200 MP3/WAV tracks are loaded in path order. A > marks the active track in the list. Open failures, no valid PCM, output failures and fatal MP3 decode errors stop with a visible error instead of automatically looping the failed file.

WAV seeks align to PCM frames within the data chunk, retaining existing mono/stereo 8/16-bit PCM support. MP3 seeks use approximate compressed-byte position (~); VBR percentages are not time percentages and reservoir priming introduces positioning tolerance. No exact MP3 duration is claimed. Seeking preserves pause. FLAC still requires conversion to WAV.

## Build and validation

Only ADV changes; the camera remains V2.10.0-rc1. build.ps1 rejects an ADV binary larger than the current 0x130000-byte application slot. A build-local copy of libmad layer3.c uses Os rather than O3 for code size. Codec algorithms, precision, tables and licenses are unchanged; downloaded dependencies are untouched. No repartitioning is required.

Tests cover playback policies, non-repeating shuffle, EOF/error cases, paused/failed seeks, the actual WAV decoder, and actual CBR mono/stereo and VBR MP3 decoding at 0/5/50/95% offsets. Host O3/Os outputs match on these fixtures; target load and listening remain separate checks. See the validation record for build, regression and installation results.

![Tape UI — production drawing function, approximate host font](previews/music-tape.png)
![Playlist — production drawing function, approximate host font](previews/music-list.png)

The existing Font0 is retained. Chinese filenames may not fully render without a Chinese font; Unicode paths remain readable and filenames are not changed.
