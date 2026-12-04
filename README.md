# Four-Channel PDM MEMS Microphone

A low-cost four-channel digital MEMS microphone array built on an STM32 NUCLEO-H753ZI. Four PDM microphones are sampled in sync by the STM32's DFSDM peripheral and streamed to a computer as a standard USB microphone (48 kHz, 16-bit, four channels). The microphones sit in a 3D-printed 100 mm sphere in a tetrahedral arrangement, on a printed stand and electronics enclosure.

<p align="center">
  <img src="media/photos/assembly_front.jpg" width="38%" alt="Printed prototype on its stand">
  <img src="media/photos/electronics_and_open_sphere.jpg" width="56%" alt="Electronics and open sphere">
</p>

**Author:** Deokho Kim
**Advisor:** Dr. Samuel D. Bellows
Department of Electrical and Computer Engineering, University of Utah Asia Campus
Started as ECE 3970 Undergraduate Research, Fall 2026. The project continues in 2027.

## Status

| Part | Status |
| --- | --- |
| One-channel DFSDM capture | Verified on hardware (September 2026) |
| Four-channel USB audio | Recorded in Audacity, 48 kHz, 16-bit, 4 tracks |
| Stand, enclosure, bottom plate | Designed and printed |
| Sphere | Version 1 printed |
| Microphone housing | Revised; test print pending |
| Calibration | Not started |
| Acoustic evaluation | Not started |

## Repository layout

```
firmware/    STM32CubeIDE project for the four-channel USB microphone
hardware/    SolidWorks models (cad/) and print files (stl/)
docs/        Semester report (IEEE format) and the step-by-step build guide
media/       Photos, renders and the Audacity recording screenshot
```

## Getting started

1. **Read the build guide:** [`docs/guide/Four_Channel_MEMS_Microphone_Guide.pdf`](docs/guide/Four_Channel_MEMS_Microphone_Guide.pdf). Part I brings up one microphone, Part II covers the four-channel USB firmware, and Part III covers the SolidWorks design, printing and assembly.
2. **Firmware:** import `firmware/pdm_4ch_usb_debug` into STM32CubeIDE and build it. See [`firmware/README.md`](firmware/README.md).
3. **Hardware:** open the models in `hardware/cad`, or print the files in `hardware/stl`. See [`hardware/README.md`](hardware/README.md).

## Hardware used

- STM32 NUCLEO-H753ZI
- 4 x Adafruit PDM MEMS microphone breakout (product 3492, MP34DT01-M)
- Half-size breadboard and jumper wires
- PLA+ filament, Prusa Core One printer
- M3 and M2.5 screws and M3 heat-set inserts

## Roadmap

- [ ] Test-print the revised microphone housing and reprint the sphere
- [ ] Mount the four microphones and wire them through the stand
- [ ] Calibration: acoustic center, sensitivity, phase and timing of each channel
- [ ] Acoustic tests with and without the sphere
- [ ] Simple direction-of-arrival estimates from the four channels
- [ ] Long-recording and reliability tests of the firmware

## Versions

- `v0.1-fall2026`: state of the project at the end of Fall 2026 (see [CHANGELOG.md](CHANGELOG.md)).

## License

Original code, models and documentation are released under the MIT License (see [LICENSE](LICENSE)). The STMicroelectronics HAL, CMSIS and USB device library files in `firmware/` keep their own licenses.
