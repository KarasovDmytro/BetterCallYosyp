# Audio Credits

The sound effects in the first table were generated with **ElevenLabs Sound Effects** (model `eleven_text_to_sound_v3`, 2026-12-17)
and converted to 16-bit 44.1 kHz mono PCM, with leading/trailing silence trimmed and peaks normalized to about -1 dBFS.

Sound effects generated with ElevenLabs (https://elevenlabs.io). Generated on the free plan: attribution required, non-commercial use only.
Before any commercial release, regenerate on a paid plan or replace these files.

`scripts/fetch_cc0_audio.py` downloads the CC0 / Public Domain set and would overwrite the ElevenLabs files and the club song — do not run it unless you want the old sounds back.

| Asset | Prompt |
| --- | --- |
| `SFX_PunchSwing.wav` | Fast whoosh of a fist swinging through the air, short and punchy, close-up, cartoonish game sound effect |
| `SFX_PunchHit.wav` | Meaty fist punch hitting a person's body through a thick jacket, cartoon brawl impact |
| `SFX_Cash.wav` | Crumpled paper banknotes counted into a hand and a few coins clinking |
| `SFX_BottleFill.wav` | Clear liquor glugging from a small tap into a glass bottle, rising pitch, then a cork pushed in with a squeaky pop |
| `SFX_FermentStart.wav` | Pouring a sack of sugar and water into a wooden barrel, a splash, then a heavy wooden lid placed on top |
| `SFX_Repair.wav` | Fixing a rusty metal still with a wrench: a few clanks, a ratchet turn and a final metal tap |
| `SFX_EquipmentPlace.wav` | Heavy wooden and metal equipment set down on a wooden floor, a solid thud with a small rattle |
| `SFX_Error.wav` | Short low two-note buzzer error sound for a retro game menu |

## CC0 / Public Domain (kept from the previous set)

Footsteps, police, market and the fermenter / still / village ambience stayed from the CC0 set fetched by `scripts/fetch_cc0_audio.py`.

| Asset | Source File | License | Origin |
| --- | --- | --- | --- |
| `SFX_Footstep.wav` | footstep_concrete_000.ogg | CC0 1.0 (Kenney Impact Sounds) | https://kenney.nl/assets/impact-sounds |
| `SFX_Footstep2.wav` | footstep_concrete_001.ogg | CC0 1.0 (Kenney Impact Sounds) | https://kenney.nl/assets/impact-sounds |
| `SFX_Footstep3.wav` | footstep_concrete_002.ogg | CC0 1.0 (Kenney Impact Sounds) | https://kenney.nl/assets/impact-sounds |
| `SFX_Footstep4.wav` | footstep_concrete_003.ogg | CC0 1.0 (Kenney Impact Sounds) | https://kenney.nl/assets/impact-sounds |
| `SFX_PoliceWhistle.wav` | 218318_splicesound_referee-whistle-blow-gymnasium.wav | CC0 1.0 (splicesound via Wikimedia Commons) | https://commons.wikimedia.org/wiki/File:218318_splicesound_referee-whistle-blow-gymnasium.wav |
| `SFX_PoliceStun.wav` | bong1.wav | CC0 1.0 (Metal Impact Sounds - OpenGameArt) | https://opengameart.org/content/metal-impact-sounds |
| `AMB_PoliceSirenLoop.wav` | American_police_siren_i.ogg | Public Domain (Wikimedia Commons) | https://commons.wikimedia.org/wiki/File:American_police_siren_i.ogg |
| `AMB_MarketLoop.wav` | crowded_pub_2025_1.ogg 10s excerpt | CC0 1.0 (Crowded Pub - OpenGameArt) | https://opengameart.org/content/crowded-pub |
| `AMB_FermenterLoop.wav` | Procedural mash bubbling loop (scripts/generate_audio.py) | Project original (CC0) | scripts/generate_audio.py |
| `AMB_StillLoop.wav` | cooking_with_cover_01.ogg | CC0 1.0 (Boiling Water Loops - OpenGameArt) | https://opengameart.org/content/boiling-water-loops |
| `AMB_VillageLoop.wav` | Breeze_birds_and_geese.ogg 12s excerpt | Public Domain (Wikimedia Commons) | https://commons.wikimedia.org/wiki/File:Breeze_birds_and_geese.ogg |

## Radio music (club and market)

The radio (`AYosypRadio`) plays the `MUS_Club_*` songs at the club and the `MUS_Market_*` songs at the market, in turn
(stations and playlists in `Config/DefaultGame.ini`, Yosyp Audio → RadioStations).
The songs were converted from mp3 provided by the team to 16-bit 44.1 kHz mono WAV and loudness-matched to the old club track.

**All radio songs are copyrighted commercial recordings, not licensed for redistribution.** They are used only in this private
university build (course project defence). Do not publish the game, a build or a video with them; replace them before any public release.

| Asset | Song | Length | License |
| --- | --- | --- | --- |
| `MUS_Club_Oleni.wav` | «Олені» — гурт ТІК | 170 s | Copyrighted, not licensed for redistribution |
| `MUS_Club_Alkoholizm.wav` | «Алкоголізм» — гурт ТІК | 167 s | Copyrighted, not licensed for redistribution |
| `MUS_Market_Lisaped.wav` | «Лісапед» — Лісапетний батальйон | 223 s | Copyrighted, not licensed for redistribution |
| `MUS_Market_SamaFaina.wav` | «Сама файна» — Лісапетний батальйон | 161 s | Copyrighted, not licensed for redistribution |
| `AMB_ClubLoop.wav` | «Олені» — гурт ТІК (old looping version) | 170 s | Copyrighted, not licensed for redistribution. Still referenced by the `District_Audio_Club` sound on the map; the radio silences it at runtime. |

`AMB_MarketLoop` (the generated market crowd) stays on the map as `District_Audio_Market`; the market radio takes its
place, volume and attenuation and silences it at runtime.

## Voice lines

The prologue intro cards are voiced (`VO_Prologue_Card0..3`, played by `UYosypPrologueSubsystem` in the Voice volume channel).
Generated with ElevenLabs text-to-speech (model `eleven_v4`, free plan) from the card texts, then trimmed, loudness-matched
and converted to 16-bit 44.1 kHz mono WAV. The narration was generated as one take and split between cards 2 and 3.

**ElevenLabs free-plan output is for non-commercial use only and must credit ElevenLabs.** Fine for this private university
build (course project defence); credit "Voices: ElevenLabs" in any showing, and regenerate on a paid plan before any commercial release.

| Asset | Line | Speaker (ElevenLabs voice) |
| --- | --- | --- |
| `VO_Prologue_Card0.wav` | «Йосипе, тобі двадцять п'ять…» | Мама — "Yosyp Mama – Village Mother 60" (designed with ElevenLabs Voice Design for this game, saved in the team's ElevenLabs library) |
| `VO_Prologue_Card1.wav` | «Досить. Ось тобі цукор, ось подушка…» | Тато — CHERNENKO |
| `VO_Prologue_Card2.wav` | «А куди ж я піду?..» + «Двері зачиняються…» | Йосип — Vladyslav; narrator — Oleg (Warm Science Storyteller) |
| `VO_Prologue_Card3.wav` | «За городами стоїть стара халупа…» | Narrator — Oleg (Warm Science Storyteller) |
