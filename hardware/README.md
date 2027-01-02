# Loriini Eyes board

A carrier board for a small ESP32-S3 module, with a socket for each eye and each microphone instead of soldered wires.
KiCad 10 project: open [LoriiniEyes.kicad_pro](LoriiniEyes.kicad_pro). [schematic.pdf](schematic.pdf) is the schematic to
read without KiCad.

<p>
  <img src="board.png" width="420" alt="The front: the module's pads in the middle, an eye's socket on each side, the microphones' sockets below">
  <img src="board-bottom.png" width="420" alt="The back: no parts, the names of the sockets' pins">
</p>

37 x 28.5 mm. All parts are on the front, on the left; the back has the names of the sockets' pins, each behind its pin.

> **Status:** rev A, designed and checked in KiCad (no ERC or DRC errors). Not made or tried yet. The firmware's right display
> is on other pins, see [Firmware](#firmware).

## Module

[Seeed XIAO ESP32S3 Plus](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/): 16 MB flash and 8 MB PSRAM (N16R8).
**Only the Plus fits**: the plain XIAO ESP32S3 and the Sense have 8 MB flash, and lack the nine pads between the pins that
the displays need.

It is soldered flat on the board by the 23 pads on its edges, without pin headers. The pads on the board reach 0.7 mm past
the module, for a soldering iron. The pads under the module (battery, test points, heat) stay unconnected, and there is no copper
on the board's front below them. Attach the antenna that comes with the module.

## Sockets

Molex PicoBlade, 1.25 mm, lying on their side: the connector mostly sold as "JST 1.25" or "MX1.25". JST's own 1.25 mm
family, GH, looks similar and does **not** fit. Left and right are the device's own, as on a face.

| Pin | J1 left eye | J2 right eye | | Pin | J3 left microphone | J4 right microphone |
|---|---|---|---|---|---|---|
| 1 VCC | 3.3V | 3.3V | | 1 VDD | 3.3V | 3.3V |
| 2 GND | GND | GND | | 2 GND | GND | GND |
| 3 SCL (SCK) | GPIO 12 | **GPIO 38** | | 3 SCK | GPIO 4 | GPIO 4 |
| 4 SDA (MOSI) | GPIO 11 | **GPIO 39** | | 4 WS | GPIO 5 | GPIO 5 |
| 5 DC | GPIO 13 | **GPIO 40** | | 5 SD | GPIO 6 | GPIO 6 |
| 6 CS | GPIO 10 | **GPIO 41** | | 6 L/R | GND | 3.3V |
| 7 RST | **GPIO 42** | **GPIO 42** | | | | |

Bold: not what [Pins.h](../include/Pins.h) has. The eyes' order is the usual one of 7-pin GC9A01 modules. The names
are printed on the board's back, behind the pins; the corner line on the front marks pin 1. **Compare them with those on your
modules, and check that the cable doesn't swap its ends**: both kinds are sold, and
a swapped cable puts 3.3V on the wrong pins.

## Firmware

GPIO 14 to 18, the right display's pins and RST, aren't brought out on the XIAO. This board needs these in
[include/Pins.h](../include/Pins.h); everything else stays:

```cpp
#define PIN_RIGHT_SCK   38
#define PIN_RIGHT_MOSI  39
#define PIN_RIGHT_CS    41
#define PIN_RIGHT_DC    40
#define PIN_DISPLAY_RST 42
```

GPIO 8 and 9, Loriini Base's I2C bus, are free, and so are 1, 2, 3, 7, 43 and 44. They aren't wired to anything.

## Parts

| | | |
|---|---|---|
| U1 | Seeed XIAO ESP32S3 Plus | without headers |
| J1, J2 | Molex 53261-0771, 7 pins | or a compatible 1.25 mm socket, SMD, side entry |
| J3, J4 | Molex 53261-0671, 6 pins | the same |
| R1 to R6 | 33 Ω, 0603 | in the clock and data lines at the module's end, against ringing on the cables |
| C1, C3 | 10 µF, 10 V, X5R, 0805 | at each eye's socket |
| C2, C4, C5, C6 | 100 nF, X7R, 0603 | at each socket |

## Board

- 37 x 28.5 mm with 1 mm chamfered corners, 1.6 mm, two layers, 0.2 mm tracks and gaps, 0.3 mm holes: any manufacturer's
  standard. All parts are on the front: solder the small ones first and the module last.
- The eyes' cables leave at the sides, the microphones' at the edge across from the USB-C socket. The sockets stand 0.3 mm
  over the edge.
- Four holes for M2 screws, 32.5 x 24 mm apart, their centres 2.25 mm from the edges. Screw heads and posts can be 4 mm wide.
- It doesn't fit the strip board's posts in the [fit guide](../enclosure/LORIINI_EYES_FIT_GUIDE.md): a figure needs posts of its own
  for it.
- Power comes in through the module's own USB-C socket, which stands 1.5 mm over the board's edge. The figure's USB-C panel
  socket needs a cable that ends in a USB-C plug, as 5V has no connection on the board.
- The module's regulator feeds everything: 600 mA at 3.3V according to its schematic.

To order: in KiCad's board editor, File > Fabrication Outputs. After a change, run ERC and DRC with the schematic parity test.

The module's pad positions are from Seeed's
[OPL_Kicad_Library](https://github.com/Seeed-Studio/OPL_Kicad_Library), checked against the module's schematic and pinout.
