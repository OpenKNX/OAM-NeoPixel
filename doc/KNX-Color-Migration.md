# KNX colour migration — Dev 3.14 / Release 1.12

For Dev 3.15 / Release 1.13, use the superseding [70-slot segment layout and KO mapping](Segment-KO-Layout.md). The combined legacy HSV objects and handlers are removed in Dev 3.15 / Release 1.13; individual H/S/V control remains. The 65-slot addresses below describe Dev 3.14 / Release 1.12.

Use matching firmware and ETS application, then perform a full application download. Recheck group-address links; remove and relink addresses where ETS retains an incompatible DPT. The replacement-version range remains available for ETS project migration; it does not make old telegram formats compatible. Actual ETS upgrade/download behaviour requires tester acceptance.

The 65-object stride and segment bases are unchanged: segment n starts at 600 + 65 × (n−1). LightManager and unrelated objects retain their addresses. Slots 60–64 now provide CCT percentage status, Hue status, Saturation status, Value status and absolute CCT percentage input. Segment 16 ends at 1639.

| Control | DPT | Meaning |
|---|---|---|
| Segmenthelligkeit / BriRel | 5.001 / 3.007 | Master level of all output components; colour and Kelvin stay fixed |
| H/S/V / HRel/SRel/VRel | 5.003, 5.001, 5.001 / 3.007 | RGB HSV components; V is independent of master brightness |
| HueState / SaturationState / ValueState | 5.003 / 5.001 / 5.001 | RGB HSV feedback, retaining hue/saturation through black |
| W / WRel | 5.010 / 3.007 | Combined native white level, retaining warm/cold ratio and Kelvin |
| WW/CW / WWRel/CWRel | 5.010 / 3.007 | Independent native channels; explicit Kelvin becomes unknown |
| CCT / CCTRel | 7.600 / 3.007 | Kelvin target / change of warm-to-cold position |
| CCTPercent / CCTPercentState | 5.001 | 0% warm, 100% cold, using the same range as Kelvin |
| RGBRel | 254.600 | Three independent DPT 3.007 octets |
| RGBWRel | 252.600 | Four DPT 3.007 octets, then validity mask |
| RGBW | 251.600 | Four component bytes, reserved zero byte, validity mask |

Do not reuse the old relative RGB/RGBW group addresses without updating sender DPTs and semantics. In Dev 3.14 / Release 1.12, the legacy combined HSV, HSVState and HSVRel objects were allocated but disabled and hidden. They are removed in Dev 3.15 / Release 1.13. Use separate H/S/V objects and combined RGB/RGBState. No proprietary HSV protocol is advertised as a standard colour DPT. Individual Hue uses the existing DPT 5.003 angle encoding; select the matching object in the actual MDT application (.01/.02), whose physical interoperability remains to be verified.

RGB relative payloads use the low nibble of each octet: bit 3 increases, low three bits select the step. Codes 0 and 8 stop; code 1 runs until stop/limit, codes 2–7 move by 1/2 through 1/64 of the range. Step codes do not change speed. RGBW mask bits 3/2/1/0 select R/G/B/W. Unselected fields and ramps continue. Nonzero reserved bits and wrong object sizes are rejected before takeover. The stack provides object-sized storage; it validates incoming telegram length before application dispatch.

Examples: `09 00 01` starts R up and B down and stops G. `09 00 01 00 0A` addresses only R/B. `00 00 00 00 08` stops R alone. Absolute `11 22 33 44 00 0F` writes all components; `00 00 00 00 00 08` writes valid red zero. A zero mask does nothing. Pure stops do not take over an effect manager, clear white, reset a scene, or wake output. Lock and OFF freeze ramps; timed colour commands are ignored under global suspension. Startup discards relative commands rather than replaying their timing.

The RGB/HSV white-clearing parameter covers accepted absolute and relative RGB-only controls. Clearing is applied once at ramp start, including a boundary command, and invalidates native Kelvin. Stops and invalid commands do not clear. RGBW obeys its explicit white mask instead. Studio RGB edits preserve native white and Kelvin independently of this KNX parameter; cues/scenes explicitly provide complete colours. Global/master brightness never triggers clearing.

Native CCT uses the intersection of mapped output ranges. Disjoint ranges use the first native output's range, with physical-output clipping. Malformed ranges fall back to 2700–6500 K; RGB simulation uses that same logical range. Independent WW/CW status represents their logical cold fraction, not measured optical temperature. Zero white retains an explicit Kelvin target where available. Without an explicit target or nonzero native mix, Kelvin status is 0 (invalid); percentage transmission is suppressed and its read buffer retains the last valid percentage. Consumers must treat the percentage as valid only with nonzero Kelvin. Never infer optical CCT from mixed RGB output. HCL feedback remains separate.

For 2700–6500 K, 4000 K encodes as raw 87/255, about 34.1%. Percentages retain full byte resolution. Dimming duration is configured per segment in seconds, clamped to 1–60, default 3; the lost-stop timeout is duration + 2 seconds. Byte 695 is reserved for duration, with generator protection; existing parameter locations remain fixed.

Native W supports a 0–255 nominal sum and preserves independent high-output mixes up to 510 without halving them. Zero-level transitions retain the mix; explicit Kelvin reconstructs the ratio after reboot. Native-white calibration remains per physical output when RGB is present. Flash keeps its existing versioned Kelvin extension and reads older formats. The legacy nine-byte sync carries WW/CW but no Kelvin: a receiver has a logical mix, without an explicit Kelvin target. No sync-format change is introduced.

Specification: [KNX Datapoint Types v02.02.01](https://support.knx.org/hc/en-us/article_attachments/15392631105682), sections 3.3, 6.18, 6.19 and 6.21.
