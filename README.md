# iiyama monitor controls

Control **Picture-in-Picture (PiP)** and **Picture-by-Picture (PbP)** on the
**iiyama ProGraphic HB2701UHSNP-B1** (PL2701U) from an Apple Silicon Mac.
[monitor-pip.c](monitor-pip.c) is a small DDC/CI command-line tool that switches
layouts and moves or resizes the PiP window.

**Choose the secondary input once with the monitor joystick** under
**PIP/PBP → Sub Source**. The monitor remembers it when PiP is off.
We [found no working DDC/CI command for Sub Source or Swap](#secondary-input-and-swap).

## Quick start

Enable **OSD → DDC/CI** on the monitor. Use a connection that passes DDC/CI
and install the Xcode Command Line Tools if you need Clang. Build from the
repository root.

```sh
clang -O2 -framework IOKit -framework CoreFoundation monitor-pip.c -o monitor-pip
./monitor-pip list
```

With a Mac on USB-C and a second computer on DisplayPort, set **Sub Source**
to **DisplayPort**. If the menu is greyed out, enable PiP first. Run one
command at a time.

```sh
./monitor-pip status                # Read the current mode and saved PiP layout
./monitor-pip pip                   # Show the second computer in a window
./monitor-pip size large
./monitor-pip position bottom-left
./monitor-pip pbp                   # Mac on the left, second computer on the right
./monitor-pip off                   # Return to the main input full screen
```

Size and position affect PiP only. If the window is black, check that the
second computer is awake and that **Sub Source** matches its cable.

### Multiple monitors

With more than one matching display, select a number from `./monitor-pip list`.
For example, use `./monitor-pip --display 2 status`. If both displays show
the same settings, change the PiP position on one with the joystick and run
`list` again to identify it. Numbers can change after reconnection.

PbP made macOS detect a 1920 × 2160 display with a different EDID. The screen
may briefly go black. After a write the tool checks the setting again on the
same I/O Registry path. If it reports an unconfirmed change, check the picture
and run `list` again before retrying. You can always return to full screen
from **PIP/PBP → Off** on the monitor.

## DDC/CI codes

These are observed VCP (Virtual Control Panel) values for the PL2701U.
The CLI only writes the two codes below. It checks the EDID vendor
(`0x26CD`) and product (`0x66BE`) before communicating with a display.

| VCP code | Control | Values |
| --- | --- | --- |
| `0xE2` | Mode | `0` off, `1` PiP, `2` PbP left/right |
| `0x80` low byte | PiP size | `0` small, `1` middle, `2` large |
| `0x80` high byte | PiP position | `0` top-right, `1` bottom-right, `2` top-left, `3` bottom-left |

The monitor omitted `0x80` from its capabilities list. We found it by comparing
readings while changing one menu setting at a time. For example, a large window
in the bottom-left corner reads as `0x0302`. The CLI reads the current value
first so changing the size preserves the position and vice versa.

### Main input

Use [m1ddc](https://github.com/waydabber/m1ddc) separately for the main input
(`0x60`). **The write and read values differ.** Reading `15` means USB-C,
but writing `15` selects DisplayPort. The numbers below are decimal.

| Input | Write | Read back |
| --- | ---: | ---: |
| USB-C | 49 | 15 |
| DisplayPort | 15 | 1 |
| HDMI | 17 | 17 |

Use m1ddc's own display list to choose the number in these examples. Each tool
numbers displays independently.

```sh
m1ddc display list
m1ddc display 1 get input
m1ddc display 1 set input 49
```

With **Input Select → Auto**, an input without a signal can cause the monitor
to select a different live input. To switch back manually, close the menu,
tilt the joystick up and choose the input. The monitor also advertised
`0xFF` for `0x60`. Its meaning is unknown and we did not send it.

## Secondary input and Swap

We found no reliable way to select the secondary input over DDC/CI in PiP
or PbP. Use **PIP/PBP → Sub Source** for HDMI, DisplayPort or USB C, and
**PIP/PBP → Swap** to exchange the pictures.

Changing Sub Source or Swap with the joystick produced no consistent change
in the readable VCP values. We then tested two possible encodings **in PiP**
with USB-C as the main input, an empty HDMI input selected as Sub Source
and a live computer on DisplayPort.

| Test | What happened |
| --- | --- |
| Wrote `0x0F`, `0x11`, then `0x0F` to `0x7E` | The PiP window stayed black throughout. |
| Wrote `0x0F31` to `0x60`, packing DisplayPort and USB-C together | The whole screen briefly went black. USB-C returned with the same black PiP window. |
| Switched the main input to DisplayPort and back | The second computer appeared as the main picture, confirming a live signal. PiP stayed enabled and the secondary input did not switch. |

We did not send the proposed Swap code `0x7F` or repeat the candidate writes
in PbP. These observations leave open the possibility of another encoding.
The CLI does not expose experimental writes. If you have a reproducible
result, please open an issue with the model, mode, input combination and
observed behavior. Omit identifying details and raw EDID dumps.

## Other observations

| Setting | Observation |
| --- | --- |
| Brightness (`0x10`) | Range 0–100. ECO Mode 3 set brightness to 10. |
| ECO and i-Style Color | We could read changes to picture settings, but found no selector for the active preset. |
| KVM | Changing the HDMI assignment in the menu produced no corresponding change in the readings. |
| `0xF0` | Appeared to track Overdrive. We only read it. |
| `0xE1` | Reported a range of 0–6. Its purpose is unknown. |

Avoid writing undocumented values based on another monitor's code list.

## Test coverage

- **2026-12-29** — Tested the mode, size and position controls on one
  HB2701UHSNP-B1 and PiP on/off on a second unit. Confirmed all three main
  input pictures and repeated USB-C ↔ DisplayPort switching with m1ddc 1.3.4.
- **2026-12-30** — Built this version and checked display selection and
  status on both monitors. Tested writes and readback with simulated replies.
  Physical PbP reconnection with this version remains unverified.

The tool uses private macOS IOKit functions. Compatibility with other models
and macOS versions is unverified.

[MIT license](LICENSE)
