# iiyama monitor controls

[monitor-pip][repo] is an [MIT-licensed](LICENSE) command-line tool written in
[C](monitor-pip.c) for controlling Picture-in-Picture (PiP) and Picture-by-Picture
(PbP) on the [iiyama ProGraphic HB2701UHSNP-B1][model] (PL2701U) from a Mac
with Apple silicon.

The goal is to keep an eye on a second computer without leaving the Mac desktop.
Run `./monitor-pip pip` to show it in a corner, `./monitor-pip pbp` to see both
computers side by side, or `./monitor-pip off` to return to full screen.

**Choose the second input once with the joystick.** The monitor remembers it.
[Selecting it from the Mac is still an open question.](#secondary-input-and-swap)

First published on 30 December 2026. There are no numbered releases yet.
Build from [main][repo] and use the Git commit ID to identify your version.

## Getting started

You need a connection that carries monitor commands over the video cable.
On the monitor, open the on-screen display (OSD) and enable **OSD → DDC/CI**
(Display Data Channel/Command Interface). The tool runs locally and sends
no data over the network.

### Build and check the connection

If you don't already have Git and Clang, run this in Terminal and finish
[Apple's Command Line Tools installer][tools] before continuing.

```sh
xcode-select --install
```

Clone the repository, build the tool and list matching monitors. The `list`
command reads their settings without changing the picture.

```sh
git clone https://github.com/lukdz/iiyama-monitor-controls.git
cd iiyama-monitor-controls
clang -O2 -framework IOKit -framework CoreFoundation monitor-pip.c -o monitor-pip
./monitor-pip list
```

With two monitors connected, the output might look like this.

```text
1  PL2701U  mode off, size middle, position top-right
2  PL2701U  mode off, size middle, position top-right
```

Here, `off` means the main input fills the screen. The size and position are
saved for the next time you turn on PiP.

### Multiple monitors

With one matching monitor, use `./monitor-pip status`. With two or more,
put `--display N` before each command, using a number from `list`.

```console
$ ./monitor-pip --display 1 status
mode off, size middle, position top-right
```

If the settings look identical, move the PiP window on one monitor with the
joystick and run `list` again. Numbers can change after a display reconnects.

### Show a second computer

Suppose the Mac is on USB-C and the other computer is on DisplayPort. Turn on
PiP with `./monitor-pip pip`, then use the joystick to select
**PIP/PBP → Sub Source → DisplayPort**. If the window stays black, check that
the other computer is awake and the selected input matches its cable.

| What you want to see | Command for one monitor |
| --- | --- |
| Second computer in a window | `./monitor-pip pip` |
| A larger PiP window | `./monitor-pip size large` |
| PiP window in the bottom-left corner | `./monitor-pip position bottom-left` |
| Mac on the left, second computer on the right | `./monitor-pip pbp` |
| Mac full screen again | `./monitor-pip off` |

Use `./monitor-pip --help` for all sizes and positions. To see the second
computer full screen, turn off PiP or PbP and [switch the main input](#main-input).

See the [DDC/CI codes](#ddcci-codes) for the values behind each command,
[the test results](#test-coverage) for hardware coverage, or
[Participation](#participation) to report a problem.

### If the screen goes black during a layout change

Entering or leaving PbP can briefly disconnect the display. In our tests
macOS detected a 1920 × 2160 display in PbP. After a write, `monitor-pip`
checks the setting again on the same I/O Registry path. If it reports an
unconfirmed change, check the picture and run `./monitor-pip list` before
retrying. You can return to full screen with **PIP/PBP → Off** on the monitor.

## DDC/CI codes

A Virtual Control Panel (VCP) code identifies a monitor setting. Before
writing, `monitor-pip` checks the vendor (`0x26CD`) and product (`0x66BE`)
in the monitor's Extended Display Identification Data (EDID). It only writes
the two codes below.

| VCP code | Control | Values |
| --- | --- | --- |
| `0xE2` | Mode | `0` off, `1` PiP, `2` PbP left/right |
| `0x80` low byte | PiP size | `0` small, `1` middle, `2` large |
| `0x80` high byte | PiP position | `0` top-right, `1` bottom-right, `2` top-left, `3` bottom-left |

The monitor omitted `0x80` from its capabilities list. We found it by comparing
readings while changing one menu setting at a time. A large window in the
bottom-left corner reads as `0x0302`. The tool reads the current value first
so changing the size preserves the position and vice versa.

### Main input

For main input selection (`0x60`), [install m1ddc][m1ddc] separately.
You only need it for the commands in this section.

**Reading `15` means USB-C, but writing `15` selects DisplayPort.**
Use the decimal values in the Write column to switch inputs.

| Input | Write | Read back |
| --- | ---: | ---: |
| USB-C | 49 | 15 |
| DisplayPort | 15 | 1 |
| HDMI | 17 | 17 |

Run `m1ddc display list` first. The two tools number displays independently.
For example, to check display 1 and switch it to USB-C, run these commands.

```sh
m1ddc display 1 get input
m1ddc display 1 set input 49
```

With **Input Select → Auto**, an input without a signal can cause the monitor
to select a different live input. To switch back manually, close the menu,
tilt the joystick up and choose the input. The monitor also advertised
`0xFF` for `0x60`. Its meaning is unknown and we did not send it.

## Secondary input and Swap

**Can the Mac choose the second input or swap the two pictures?** We found
no working DDC/CI command for either action. Use **PIP/PBP → Sub Source**
for HDMI, DisplayPort or USB C, and **PIP/PBP → Swap** to exchange the pictures.

Changing Sub Source or Swap with the joystick produced no consistent change
in the readable VCP values. We then tested two possible encodings **in PiP**
with USB-C as the main input, an empty HDMI input selected as Sub Source
and a live computer on DisplayPort.

1. **Separate code.** We wrote `0x0F`, `0x11`, then `0x0F` to `0x7E`.
   The PiP window stayed black throughout.
2. **Both inputs in one value.** We wrote `0x0F31` to `0x60`, packing
   DisplayPort and USB-C together. The whole screen briefly went black.
   USB-C returned with the same black PiP window.
3. **Signal check.** We switched the main input to DisplayPort and back.
   The second computer appeared as the main picture, confirming a live signal.
   PiP stayed enabled and the secondary input did not switch.

We did not send the proposed Swap code `0x7F` or repeat the candidate writes
in PbP. Another encoding may work. If you can reproduce a working method,
please [share your findings](#participation).

## Other observations

| Setting | Observation |
| --- | --- |
| Brightness (`0x10`) | Range 0–100. ECO Mode 3 set brightness to 10. |
| ECO and i-Style Color | Picture settings changed. We found no code for the active preset. |
| Keyboard, video and mouse (KVM) switch | Changing the HDMI assignment left readings unchanged. |
| `0xF0` | Appeared to track Overdrive. We only read it. |
| `0xE1` | Reported a range of 0–6. Its purpose is unknown. |

Avoid writing undocumented values based on another monitor's code list.

## Test coverage

- **2026-12-29** — Tested the mode, size and position controls on one
  HB2701UHSNP-B1 and PiP on/off on a second unit. Confirmed all three main
  input pictures and repeated USB-C ↔ DisplayPort switching with m1ddc 1.3.4.
- **2026-12-30** — Built the public version from a fresh clone and checked
  display selection and status on both monitors. Tested writes and readback
  with simulated replies. Physical PbP reconnection with this version remains
  unverified.

The tool uses private macOS IOKit functions. Compatibility with other models
and macOS versions is unverified.

## Participation

Use [GitHub Issues][issues] for bug reports, questions and new findings.
Include the monitor model, macOS version, cables or dock, main and secondary
inputs, and what you saw. For a bug, include the command and the output of
`git rev-parse --short HEAD`. Leave out device identifiers and raw EDID dumps.

For code or documentation changes, [open a pull request][pulls] against
`main`. Describe what changed and how you checked it. For new monitor codes,
distinguish what the monitor reported from what appeared on screen.

## Authors

[@lukdz](https://github.com/lukdz) maintains this independent project.
Contact the maintainer through [GitHub Issues][issues].

[repo]: https://github.com/lukdz/iiyama-monitor-controls
[model]: https://iiyama.com/gl_en/products/prographic-hb2701uhsnp-b1/
[tools]: https://developer.apple.com/documentation/xcode/installing-the-command-line-tools/
[m1ddc]: https://github.com/waydabber/m1ddc#installation
[issues]: https://github.com/lukdz/iiyama-monitor-controls/issues
[pulls]: https://github.com/lukdz/iiyama-monitor-controls/pulls
