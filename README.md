# iiyama monitor controls

[monitor-pip][repo] is an [MIT-licensed](LICENSE) command-line tool written in
[C](monitor-pip.c) for controlling Picture-in-Picture (PiP) and Picture-by-Picture
(PbP) on the [iiyama ProGraphic HB2701UHSNP-B1][model] (PL2701U) from a Mac
with Apple silicon.

The goal is to keep an eye on a second computer without leaving the Mac desktop.
Run `./monitor-pip pip` to show it in a corner, `./monitor-pip pbp` to see both
computers side by side, or `./monitor-pip off` to return to full screen.

**Choose the second input once with the joystick.** The monitor remembers it.
We found [no working command for Sub Source or Swap](#secondary-input-and-swap)
in either mode.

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
joystick to identify it in `./monitor-pip list`. **Check the numbers again
after switching to or from PbP.** They can change when a display reconnects.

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

**Use the joystick for both actions.** Choose **PIP/PBP → Sub Source** to
select HDMI, DisplayPort or USB C. Choose **PIP/PBP → Swap** to exchange the
pictures. None of the DDC/CI commands we tested performed either action in
PiP or PbP on the HB2701UHSNP-B1. Even with **Sub Source** highlighted,
[sending an input command over USB](#usb-control-in-pbp) changed the main
picture.

### What appeared on screen

The Mac was on USB-C, a second computer was awake on DisplayPort, and HDMI
had no signal. We used separate test programs for these experimental
writes. The published `monitor-pip` tool does not send them.

| Test | PiP | PbP |
| --- | --- | --- |
| Select DisplayPort or HDMI via `0x7E` | Window stayed black | Right half stayed on the same input |
| Pack both inputs into `0x60 = 0x0F31` | Brief blackout, no switch | Brief blackout, no switch |
| Swap via `0x7F = 0x01` | Second computer stayed in the corner | Mac stayed on the left |

- **Sub Source (`0x7E`).** In PiP we started on HDMI and sent DisplayPort
  (`0x0F`), HDMI (`0x11`), then DisplayPort again. Switching the *main* input
  to DisplayPort and back confirmed the second computer had a live signal.
  In PbP we requested HDMI while the second computer was visible, then
  requested DisplayPort after selecting HDMI with the joystick. Neither
  request changed the right half.
- **Combined inputs (`0x60`).** With HDMI selected as Sub Source, we packed
  DisplayPort (`0x0F`) into the high byte and USB-C (`0x31`) into the low
  byte. In both modes the whole screen went black briefly, then the Mac
  returned with the secondary picture still black.
- **Swap (`0x7F`).** We selected DisplayPort with the joystick and confirmed
  both pictures were visible before sending `0x01` once in each mode.
  Neither picture moved.

### Can the Mac read the secondary input?

In PiP, changing Sub Source or using Swap with the joystick produced no
consistent change in the readable settings.

In PbP we changed **Sub Source** with the joystick and scanned VCP codes
`0x01` through `0xFF` after each change. The same 83 codes returned valid
replies in all three scans.

| Sub Source | Right half | Comparison with USB-C |
| --- | --- | --- |
| USB-C | Mac on both halves | Baseline |
| HDMI | Black | All 83 replies matched |
| DisplayPort | Second computer | Only brightness (`0x10`) changed, from 64 to 65 |

**Reads of `0x7E` and `0x7F` echoed the preceding value.** With the same
pictures on screen, we read a known setting, then `0x7E`, then `0x7F`.
The values below are decimal.

| First setting read | Its value | Next read of `0x7E` | Next read of `0x7F` |
| --- | ---: | ---: | ---: |
| Mode (`0xE2`) | 2 | 2 | 2 |
| Main input (`0x60`) | 15 | 15 | 15 |
| Layout (`0x80`) | 1 | 1 | 1 |
| Mode (`0xE2`) again | 2 | 2 | 2 |

A reply of `15` from `0x7E` could therefore look like an input selection
even when it simply repeated the main input reading. We found no reliable
way to identify the secondary input from these replies. If you find a
working method, please [share your findings](#participation).

### USB control in PbP

On 2026-12-30 we tested one HB2701UHSNP-B1 with a separate macOS utility.
The monitor's VIA Labs USB Billboard Device (`2109:8884`) carried DDC/CI
commands. The published `monitor-pip` uses the video connection.

**Can USB identify Sub Source?** We scanned `0x01` through `0xFF` over USB
with DisplayPort, HDMI, USB-C and then DisplayPort again as Sub Source.
Each scan returned 83 valid readings and 171 unsupported responses.
`0xFE` returned no valid reply. Only brightness varied, from 77 to 73.
All 83 readings matched across the last three scans, even though the
right half showed black, the Mac and the second computer in turn.

**Does the highlighted menu item direct the command?** We read `0x60`,
`0xE2`, `0x80`, `0x52`, `0xA5` and `0x60` again. The replies were identical
with the menu closed, the PIP/PBP row highlighted, the Sub Source row
highlighted and the DisplayPort value highlighted for editing.

We then requested the empty HDMI port (`0x60 = 0x11`) once with the
**Sub Source** row highlighted and once with **DisplayPort (DP)** highlighted.
Each test started with the Mac on the left and the PC on the right.
**Both halves ended up showing the PC.** PbP stayed on and the main input
changed from USB-C to DisplayPort (readback `0x000F` to `0x0001`). We
couldn't tell whether the monitor briefly selected HDMI first.

**Recovery.** The USB device disappeared from the Mac during both tests.
DDC/CI over the video cable still worked. Selecting USB-C as the
[main input](#main-input) (`0x60 = 0x31`, decimal 49) brought the Mac
picture and USB device back. Identify the device again after reconnection.

**USB protocol.** We followed [evnia-control's implementation][usb].
Both monitors exposed the same USB device ID, so we matched the device
to the intended monitor by its hub branch. We used these control transfers
with `wValue = 0` for both.

| Transfer | `bmRequestType` | `bRequest` | `wIndex` | Data |
| --- | --- | --- | --- | --- |
| Send | `0x40` | `0xB2` | `0` | DDC/CI packet including address and checksum |
| Receive | `0xC0` | `0xA3` | `0x6F` | 32 bytes |

Brightness, main input, mode and layout matched the video connection.
The capabilities string was empty over USB and populated over the video
connection.

## Uniformity and brightness

**A one-step brightness change from 100 to 99 switched Uniformity off** on
the HB2701UHSNP-B1. To check the actual state, open **Picture Adjust →
Uniformity** with the joystick. The selected option has **white text on a
blue background**. If OFF has the blue background, Uniformity is off.

Automatic brightness sync can undo a manual Uniformity setting. If you
prefer synchronized brightness, keep sync enabled and expect Uniformity to
switch off when brightness drops. If the menu closes while you reach for
the joystick, try pausing brightness adjustments while you use the menu.

### What the monitor reported

On 2026-12-30 we compared the menu with 83 readable VCP codes. Enabling
Uniformity with the joystick on each of two monitors set brightness to 100
and changed `0xE1` from 0 to 1. We then tested one monitor with a separate
DDC/CI utility. The values in the two numeric columns are decimal.

| Action | Brightness (`0x10`) | `0xE1` | Uniformity in menu |
| --- | ---: | ---: | --- |
| Enable with joystick | 100 | 1 | ON |
| Write 0 to `0xE1` | 69 | 0 | OFF |
| Write 1 to `0xE1` | 69 | 1 | OFF |
| Set brightness to 100 with `0xE1` at 1 | 100 | 1 | OFF |
| Enable again with joystick | 100 | 1 | ON |
| Lower brightness from 100 to 69 | 69 | 1 | OFF |
| Enable again, then lower brightness to 99 | 99 | 1 | OFF |

Writing 1 to `0xE1` also restored three readings we saw when first enabling
Uniformity with the joystick. Code `0x0C` went from 28 to 35, `0x14` from
5 to 11 and `0x5F` from 2 to 3. The menu still showed OFF.

**All 83 readings were identical** immediately before and after we used the
joystick to switch Uniformity from OFF to ON at brightness 100. We cannot
reliably read Uniformity from these codes. The exact purpose of `0xE1`
remains unknown.

Brightness 100 is a control setting. We did not measure whether Uniformity
reduces peak luminance.

### Isolating brightness sync

During the first 100-to-99 test, [MonitorControl][monitorcontrol] 4.4.0
had brightness sync enabled and both displays changed brightness. We
repeated the test with the app closed. The test display held at 99 and
the other stayed at 72. Only `0x10` changed on the test display. The menu
showed OFF. Reopening the app brought both displays to 76.

The menu also stayed open when we reached for the joystick with the app
closed. Shading the laptop's ambient light sensor during that reach may
have triggered a brightness update with sync enabled. We did not confirm
the cause of the menu closing.

## Other observations

| Setting | Observation |
| --- | --- |
| Brightness (`0x10`) | Range 0–100. ECO Mode 3 set brightness to 10. |
| ECO and i-Style Color | Picture settings changed. We found no code for the active preset. |
| Keyboard, video and mouse (KVM) switch | Changing the HDMI assignment left readings unchanged. |
| `0xF0` | Appeared to track Overdrive. We only read it. |
| `0xE1` | Reports a range of 0–6. Can read 1 with [Uniformity](#uniformity-and-brightness) either on or off. |

Avoid writing undocumented values based on another monitor's code list.

## Test coverage

- **2026-12-29** — Tested the mode, size and position controls on one
  HB2701UHSNP-B1 and PiP on/off on a second unit. Confirmed all three main
  input pictures and repeated USB-C ↔ DisplayPort switching with m1ddc 1.3.4.
  Tested both candidate secondary input commands in PiP.
- **2026-12-30** — Repeated the secondary input tests in PbP, compared
  all three Sub Source settings and tested Swap in both modes on one unit.
  Also tested [USB control in PbP](#usb-control-in-pbp).

  Tested writes and readback with simulated replies. Built the public
  version from a fresh clone and checked display selection and status
  on both monitors. The public tool's `off` command confirmed
  the change after the display reconnected. macOS reported 3840 × 2160
  at 60 Hz. Automatic readback when entering PbP with the public tool
  remains unverified.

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
[usb]: https://github.com/rndmgizmo/evnia-control/blob/8d389c32fd8fe15f2f7650807d9a5c7179ea2487/Sources/Monitor.swift#L47-L107
[monitorcontrol]: https://github.com/MonitorControl/MonitorControl
[issues]: https://github.com/lukdz/iiyama-monitor-controls/issues
[pulls]: https://github.com/lukdz/iiyama-monitor-controls/pulls
