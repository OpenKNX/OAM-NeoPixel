# Segment KO layout — Dev 3.15 / Release 1.13

Each segment has **70 slots: 62 functional objects + eight disabled future slots**. Segment n starts at **600 + 70 × (n−1)**. Segment 1 occupies 600–669; segment 16 occupies 1650–1719. The three legacy combined HSV objects and their handlers have been removed. The 62 remaining object IDs, symbolic names, DPTs, flags and parameter locations remain unchanged; individual H/S/V control and feedback remain available.

| Slots | Segment 1 KOs | Function |
|---|---|---|
| 0–2 | 600–602 | Power and lock |
| 3–5 | 603–605 | Segment brightness |
| 6–14 | 606–614 | RGB colour |
| 15–17 | 615–617 | Combined RGBW |
| 18–23 | 618–623 | Native white |
| 24–29 | 624–629 | Colour temperature |
| 30–38 | 630–638 | RGB HSV components |
| 39–44 | 639–644 | Secondary colour |
| 45–46 | 645–646 | Scenes |
| 47–49 | 647–649 | Effects |
| 50–52 | 650–652 | Effect text |
| 53–60 | 653–660 | Effect manager |
| 61–61 | 661–661 | Synchronization |
| 62–69 | 662–669 | Eight disabled reserves |

Commands, relative controls and feedback are adjacent within each function. Secondary-colour controls follow primary colour, and effect text, effect-manager/cue controls and synchronization each form a group. Legacy combined HSV control/status/relative objects no longer exist; use the individual H/S/V objects.

| Following block | New range | Previous range |
|---|---|---|
| Free expansion gap | 1720–1999 | — |
| LightManager module allocation | 2000–2359 | 1640–1999 |
| Binary input allocation | 2400–2409 (objects 2400–2401) | 2000–2009 |
| Virtual buttons | 2410–2457 | 2010–2057 |

This is an ETS breaking change. Use matching Dev 3.15 / Release 1.13 firmware and application, perform a full application download and verify/relink group addresses for moved objects. Stable XML IDs assist ETS project migration, but do not guarantee that every existing link will migrate correctly. The replacement-version range stays available; physical ETS migration still needs acceptance.

The input-to-button link enumerations move with the binary-input objects. The InputTest application inherits the new layout from Dev. No LED output or KNX bus is programmed by this change.

[Complete old → new KO mapping](ko-migration-dev3.14-to3.15.csv) includes every segment object, future slot and moved following-module object. Segment offsets must be calculated using the new stride, even for otherwise unchanged functions. Entries marked “Removed legacy” have no new KO number; the old combined HSV group-address links must be removed or replaced with separate H/S/V controls.

## Verification (2026-11-29)

- Dev and Release ETS generation and 16-segment layout checks pass, including all eight disabled/unreferenced reserves, module boundaries, DPTs and flags.
- Production colour/EM classifier tests execute all 70 slots for segments 1, 2 and 16, plus following-module boundaries. Every remaining functional object's stable ID, DPT, flags, parameter definitions, references and visibility were compared with the preceding version and preserved.
- The colour regression suite, moved BI/BTN range integration check, InputTest generator inheritance, parameter-layout checks and effect-output freshness check pass.
- Release 1.13 firmware compilation/link checks cover UP1-GW-UART (RP2040), KNeoPix ESP32-S3 and QuinLED Dig-Quad ESP32/WROOM. The optional per-library size audit was bypassed for the final RP2040/ESP32 ELF checks because scanning old cached objects was unusually slow.
- Hardware/ETS download and migration were not performed. The earlier input-test parameter-count snapshot limitation remains separate from this layout change.

Unrelated pre-existing working-tree edits are excluded from the commit. Hardware fingerprints were generated from the committed product definitions in an isolated copy.
