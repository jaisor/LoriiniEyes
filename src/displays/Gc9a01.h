#pragma once

#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>

#define DISPLAY_SIZE 240          // Pixels, both ways
#define DISPLAY_STRIP_ROWS 20     // Rows sent at a time, at most

// Colors as the display takes them, RGB565 with the high byte first
#define DISPLAY_COLOR(rgb565) ((uint16_t)__builtin_bswap16(rgb565))

struct display_pins_t {
  int8_t sck, mosi, cs, dc;
};

// One GC9A01 round display on an SPI bus of its own, through ESP-IDF's esp_lcd: pixels go out by DMA while
// the caller prepares the next ones, so two displays can be sent to at once from one task.
// The displays can't be read back (no MISO), so one that is missing or wired wrong goes unnoticed here.
class CGc9a01 {

public:
  // Not listening until begin(): chip select high, the other pins driven. For every display before reset(), so
  // that one whose pins float doesn't take in what is sent to another (its bus, and crosstalk) as commands.
  static void deselect(const display_pins_t &pins);
  // The reset pin, shared by the displays: before begin() of any of them
  static void reset(int8_t pin);

  // core: the one sendStrip() will be called on. The bus's interrupts have to be on it too: with a task on the
  // other core, the SPI driver now and then missed the end of a transfer and waited for it forever.
  // rotation: quarter turns clockwise, 0-3. The display stays dark until turnOn().
  bool begin(spi_host_device_t host, const display_pins_t &pins, uint32_t clockHz, uint8_t core, uint8_t rotation = 0);
  // Its settings again, from a reset (begin() does this too): dark until turnOn(), and its picture is gone.
  // On the core given to begin(), between strips.
  bool configure();
  // Off, it shows nothing and keeps its settings and picture. The backlight stays on: the modules have no pin for
  // it. As sendStrip(), waits for the strip before, and has to be called on the same core.
  bool turnOn(bool on);

  // Sends rows of full width in the background. Waits for the strip sent before it to be out, so pixels
  // has to stay as it is until the next call returns. DMA capable memory; colors as DISPLAY_COLOR().
  bool sendStrip(uint16_t y, uint16_t rows, const uint16_t *pixels);


private:
  esp_lcd_panel_io_handle_t io = nullptr;
  uint8_t rotation = 0;

  bool command(uint8_t cmd, const uint8_t *data = nullptr, size_t size = 0);
};
