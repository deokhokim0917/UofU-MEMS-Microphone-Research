# Firmware

`pdm_4ch_usb_debug` is the STM32CubeIDE project for the four-channel USB microphone. It was used for the Fall 2026 recordings. The `debug` in the name means it includes diagnostic counters, which are useful while the project is still being developed.

## What it does

- Reads four PDM microphones with DFSDM filters 0 to 3 (Sinc3, oversampling 64), all started on the same clock edge.
- Moves the samples with four circular DMA streams, removes DC, applies one common gain and converts to 16-bit PCM.
- Streams the four channels to the PC as a USB Audio Class 1.0 microphone ("H753 4ch Microphone R2") at 48 kHz. Windows uses its built-in driver.

## Settings

| Item | Value |
| --- | --- |
| Board | NUCLEO-H753ZI (STM32H753ZITx) |
| CPU clock | HSI 64 MHz, instruction cache on, data cache off |
| Audio clock | PLL2P 12.288 MHz |
| Microphone clock | PE9, 12.288 MHz / 4 = 3.072 MHz, shared by all four |
| Data pins | PE7, PE10, PE12, PB10 to DFSDM channels 2, 4, 5, 7 |
| Output | 48 kHz, 16-bit, 4 channels interleaved |
| USB | OTG_FS on CN13, HSI48 |
| Power and programming | CN1 (ST-LINK) |

## Build and run

1. In STM32CubeIDE, choose File > Import > Existing Projects into Workspace and select this folder.
2. Build the project and run it with the ST-LINK debugger (CN1).
3. Connect a second USB cable to CN13. Windows shows "H753 4ch Microphone R2".
4. In Audacity, choose the Windows WASAPI host, this microphone and 4 recording channels.

**Do not press Generate Code** in CubeMX on this project. The USB audio class is custom, and regenerating code would replace it with the default CDC class.

## LEDs and test mode

- Green blinks while the firmware runs.
- Yellow is on when the PC has configured the USB device.
- Red is on after any capture or USB error.
- Holding the blue user button during reset sends silence instead of microphone audio, to test USB on its own.

## Host tests

`tests/` contains tests that run on a PC with GCC (no board needed). They check the audio buffering, channel order and USB enumeration:

```
make -f build.mk host-test
```

The full step-by-step explanation is in Part II of the build guide in `docs/guide`.
