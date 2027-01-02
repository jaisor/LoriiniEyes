# Loriini Eyes board

A carrier board for a small ESP32-S3 module, with a socket for each eye and each microphone instead of soldered wires.
KiCad 10 project: open [LoriiniEyes.kicad_pro](LoriiniEyes.kicad_pro). [schematic.pdf](schematic.pdf) is the schematic to
read without KiCad.

<p>
  <img src="board.png" width="420" alt="The front: the module's pads in the middle, an eye's socket on each side, the microphones' sockets below">
  <img src="board-bottom.png" width="420" alt="The back: pads for wires with their names, the battery's two slots, the Jaisor logo and the notices">
</p>

37 x 28.5 mm. All parts are on the front, on the left. The back has a pad for a wire for each pin of the sockets.

> **Status:** rev A, designed and checked in KiCad (no ERC or DRC errors). Not made or tried yet. The firmware's right display
> is on other pins, see [Firmware](#firmware).

## Module

[Seeed XIAO ESP32S3 Plus](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/): 16 MB flash and 8 MB PSRAM (N16R8).
**Only the Plus fits**: the plain XIAO ESP32S3 and the Sense have 8 MB flash, and lack the nine pads between the pins that
the displays need.

It is soldered flat on the board by the 23 pads on its edges, without pin headers. The pads on the board reach 0.7 mm past
the module, for a soldering iron. Of the pads under the module, only the battery's are used,
see [Battery](#battery). The others (test points, heat) stay unconnected, and there is no copper on the board's front below them. Attach the antenna that comes with the module.

## Wiring

![Wiring diagram: the board from the front, with the XIAO ESP32S3 Plus in the middle, both displays at its sides and both microphones below](wiring.svg)

Seen from the front, with the module's pins and the sockets' in their real order. Left out: the 33 Ω resistors in the displays'
SCK and MOSI and the microphones' SCK and WS, and the capacitors. [schematic.pdf](schematic.pdf) has them.

## Sockets

Molex PicoBlade, 1.25 mm, lying on their side: the connector mostly sold as "JST 1.25" or "MX1.25". JST's own 1.25 mm
family, GH, looks similar and does **not** fit. Left and right are the device's own, as on a face.

| Pin | J1 left eye | J2 right eye | | Pin | J3 left microphone | J4 right microphone |
|---|---|---|---|---|---|---|
| 1 VCC | 3.3V | 3.3V | | 1 VDD | 3.3V | 3.3V |
| 2 GND | GND | GND | | 2 GND | GND | GND |
| 3 SCK | GPIO 12 | **GPIO 38** | | 3 SCK | GPIO 4 | GPIO 4 |
| 4 MOSI | GPIO 11 | **GPIO 39** | | 4 WS | GPIO 5 | GPIO 5 |
| 5 DC | GPIO 13 | **GPIO 40** | | 5 SD | GPIO 6 | GPIO 6 |
| 6 CS | GPIO 10 | **GPIO 41** | | 6 L/R | GND | 3.3V |
| 7 RST | **GPIO 42** | **GPIO 42** | | | | |

Bold: not what [Pins.h](../include/Pins.h) has. The eyes' order is the usual one of 7-pin GC9A01 modules.

The displays are SPI, and the microphones I2S. Many display modules print I2C's names on two pins: **SCL is SCK, and SDA is
MOSI**. There is no MISO, as the displays don't send anything back.

The names are printed next to the pads on the back; the corner line on the front marks pin 1. **Compare them with those on
your modules, and check that the cable doesn't swap its ends**: both kinds are sold, and a swapped cable puts 3.3V on the
wrong pins.

### Wires instead of sockets

On the back is a 1.4 x 2 mm pad for every pin, with its name, to solder a wire to: the eyes' 2.3 mm apart along the sides, the
microphones' 2.2 mm apart. They are the same connections as the sockets, after the resistors, so J1 to J4 can be left out.
Hold the wires in place with glue or tape: a pull on one can tear its pad off.

## Battery

Optional. There is no socket or switch for one on the board: two plated slots, **BAT+** and **BAT-** on the back, open onto the battery
pads under the module, and the battery's wires are soldered there. The module has the charger and switches between USB and the
battery by itself. Without a battery, ignore the slots.

- **Battery:** one 3.7V lithium cell (4.2V when full) **with a protection circuit**: the module has none against discharging it
  too far. 1000 mAh or more is best, and it has to be able to give 1 A.
- **Run time**, estimated from datasheets, not measured: the eyes draw about 210 mA from the battery, 350 mA at the worst, with
  short peaks of 500 to 550 mA. 1000 mAh lasts about 4 hours, 2.5 at the worst. It charges with about 110 mA: some 10 hours.
- **Soldering:** first the module's edge pads, then fill each slot with solder from the back, with the iron in the slot until the
  solder wets the pad below. Solder a lead to each, not the battery itself, and check with a meter that the two aren't connected to
  each other. Hold the leads in place with glue or tape.
- **Polarity:** nothing on the board or the module protects against a swapped battery, and batteries with plugs are sold with their
  wires either way round. Check with a meter before connecting one.
- **Switch:** put it in the lead to BAT+; any small one that carries 1 A. The battery only charges while it is on, and USB powers
  the eyes in either position.
- On battery there is nothing on the module's 5V pin; the board doesn't use it. The battery's level isn't measured. Seeed's pin
  table has "ADC_BAT" on GPIO 10, the left display's CS here, but in the module's schematic (V1.1) nothing connects it to the battery.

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
- Power, uploads and the log go through the module's own USB-C socket, which stands 1.5 mm over the board's edge. To bring it
  to the outside of a figure, use a USB-C extension lead with a panel socket that is fully wired, data and CC: USB-C chargers
  only turn on when they see the module's 5.1 kΩ resistors on CC, and sockets with 4 wires don't pass it on. Leave about 20 mm
  for the plug. The board has no pads for USB, and 5V has no connection on it.
- The module's regulator feeds everything: 600 mA at 3.3V according to its schematic.

The module's battery pads are where Seeed's footprint has them, and their polarity is from its picture of the Plus's back.

To order: in KiCad's board editor, File > Fabrication Outputs. After a change, run ERC and DRC with the schematic parity test, and keep
[wiring.svg](wiring.svg) and the tables above the same.

The module's pad positions are from Seeed's
[OPL_Kicad_Library](https://github.com/Seeed-Studio/OPL_Kicad_Library), checked against the module's schematic and pinout.

## Safety and warranty

The board is for hobbyists and experienced users. The design is experimental, and it hasn't been certified to any safety
standard (UL, CE or FCC). If you build it, checking the wiring and the supply before connecting the modules is up to you.

**No warranty:** the board is provided as is, and you use it at your own risk. Where the law allows a limit, liability for a
board you bought is limited to the price you paid for it. The design itself is covered by the disclaimer in the project's
[license](../LICENSE).

Licensed for production to Jaisor Gadgets LLC, [jaisorgadgets.com](https://jaisorgadgets.com).
