#include "EyeDisplay.h"

#include <Loriini.h>
#include <esp_heap_caps.h>
#include <esp_lcd_io_spi.h>

#define STRIP_PIXELS (EYE_SIZE * EYE_STRIP_ROWS)
#define STRIP_BYTES  (STRIP_PIXELS * sizeof(uint16_t))

static_assert(EYE_SIZE % EYE_STRIP_ROWS == 0, "Strips have to fill the display");
static_assert(STRIP_PIXELS % 2 == 0, "sendStrip() swaps two pixels at a time");

#define CMD_NOP             0x00
#define CMD_SLEEP_OUT       0x11
#define CMD_INVERT_ON       0x21
#define CMD_DISPLAY_ON      0x29
#define CMD_COLUMNS         0x2A
#define CMD_ROWS            0x2B
#define CMD_WRITE           0x2C    // From the window's top left corner
#define CMD_WRITE_CONTINUE  0x3C    // From where the last write ended
#define CMD_ORIENTATION     0x36
#define CMD_PIXEL_FORMAT    0x3A

#define SLEEP_OUT_MS 120

// The panel maker's start-up values (voltages, gamma, timing), mostly undocumented. From GFX
// Library for Arduino's Arduino_GC9A01 driver (BSD license, THIRD_PARTY_LICENSES.md).
struct panel_command_t {
  uint8_t cmd;
  uint8_t size;
  uint8_t data[12];
};

static const panel_command_t PANEL_START[] = {
  { 0xEF, 0, {} },
  { 0xEB, 1, { 0x14 } },
  { 0xFE, 0, {} },
  { 0xEF, 0, {} },
  { 0xEB, 1, { 0x14 } },
  { 0x84, 1, { 0x40 } },
  { 0x85, 1, { 0xFF } },
  { 0x86, 1, { 0xFF } },
  { 0x87, 1, { 0xFF } },
  { 0x88, 1, { 0x0A } },
  { 0x89, 1, { 0x21 } },
  { 0x8A, 1, { 0x00 } },
  { 0x8B, 1, { 0x80 } },
  { 0x8C, 1, { 0x01 } },
  { 0x8D, 1, { 0x01 } },
  { 0x8E, 1, { 0xFF } },
  { 0x8F, 1, { 0xFF } },
  { 0xB6, 2, { 0x00, 0x20 } },
  { CMD_PIXEL_FORMAT, 1, { 0x05 } },    // 16 bits
  { 0x90, 4, { 0x08, 0x08, 0x08, 0x08 } },
  { 0xBD, 1, { 0x06 } },
  { 0xBC, 1, { 0x00 } },
  { 0xFF, 3, { 0x60, 0x01, 0x04 } },
  { 0xC3, 1, { 0x13 } },
  { 0xC4, 1, { 0x13 } },
  { 0xC9, 1, { 0x22 } },
  { 0xBE, 1, { 0x11 } },
  { 0xE1, 2, { 0x10, 0x0E } },
  { 0xDF, 3, { 0x21, 0x0C, 0x02 } },
  { 0xF0, 6, { 0x45, 0x09, 0x08, 0x08, 0x26, 0x2A } },
  { 0xF1, 6, { 0x43, 0x70, 0x72, 0x36, 0x37, 0x6F } },
  { 0xF2, 6, { 0x45, 0x09, 0x08, 0x08, 0x26, 0x2A } },
  { 0xF3, 6, { 0x43, 0x70, 0x72, 0x36, 0x37, 0x6F } },
  { 0xED, 2, { 0x1B, 0x0B } },
  { 0xAE, 1, { 0x77 } },
  { 0xCD, 1, { 0x63 } },
  { 0x70, 9, { 0x07, 0x07, 0x04, 0x0E, 0x0F, 0x09, 0x07, 0x08, 0x03 } },
  { 0xE8, 1, { 0x34 } },
  { 0x62, 12, { 0x18, 0x0D, 0x71, 0xED, 0x70, 0x70, 0x18, 0x0F, 0x71, 0xEF, 0x70, 0x70 } },
  { 0x63, 12, { 0x18, 0x11, 0x71, 0xF1, 0x70, 0x70, 0x18, 0x13, 0x71, 0xF3, 0x70, 0x70 } },
  { 0x64, 7, { 0x28, 0x29, 0xF1, 0x01, 0xF1, 0x00, 0x07 } },
  { 0x66, 10, { 0x3C, 0x00, 0xCD, 0x67, 0x45, 0x45, 0x10, 0x00, 0x00, 0x00 } },
  { 0x67, 10, { 0x00, 0x3C, 0x00, 0x00, 0x00, 0x01, 0x54, 0x10, 0x32, 0x98 } },
  { 0x74, 7, { 0x10, 0x85, 0x80, 0x00, 0x00, 0x4E, 0x00 } },
  { 0x98, 2, { 0x3E, 0x07 } },
  { 0x35, 0, {} },
  { CMD_INVERT_ON, 0, {} },             // These are IPS panels: without it, colors are negative
};

// Which way rows and columns run, for each quarter turn. All with the blue-green-red bit.
static const uint8_t ORIENTATIONS[] = { 0x08, 0x68, 0xC8, 0xA8 };

bool CEyeDisplay::begin(const eye_display_config_t &c) {
  config = c;

  for (uint16_t *&buffer : buffers) {
    buffer = (uint16_t*)heap_caps_malloc(STRIP_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!buffer) {
      Log.errorln("%s display: no memory for its buffers", config.name);
      end();
      return false;
    }
  }

  spi_bus_config_t bus = {};
  bus.sclk_io_num = config.sck;
  bus.mosi_io_num = config.mosi;
  bus.miso_io_num = -1;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = STRIP_BYTES;
  esp_err_t err = spi_bus_initialize(config.host, &bus, SPI_DMA_CH_AUTO);
  if (err != ESP_OK) {
    Log.errorln("%s display: no SPI bus (%s)", config.name, esp_err_to_name(err));
    end();
    return false;
  }

  esp_lcd_panel_io_spi_config_t panel = {};
  panel.cs_gpio_num = config.cs;
  panel.dc_gpio_num = config.dc;
  panel.spi_mode = 0;
  panel.pclk_hz = config.hz;
  panel.trans_queue_depth = 2;
  panel.lcd_cmd_bits = 8;
  panel.lcd_param_bits = 8;
  err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)config.host, &panel, &io);
  if (err != ESP_OK) {
    Log.errorln("%s display: not added to its SPI bus (%s)", config.name, esp_err_to_name(err));
    io = nullptr;
    spi_bus_free(config.host);
    end();
    return false;
  }

  if (!startPanel()) {
    Log.errorln("%s display: start-up commands not sent", config.name);
    esp_lcd_panel_io_del(io);
    io = nullptr;
    spi_bus_free(config.host);
    end();
    return false;
  }
  return true;
}

bool CEyeDisplay::startPanel() {
  for (const panel_command_t &c : PANEL_START) {
    if (!command(c.cmd, c.data, c.size)) return false;
  }
  if (!command(CMD_ORIENTATION, &ORIENTATIONS[config.rotation & 3], 1)) return false;

  // The window is always the whole display, so it's set only here
  const uint8_t range[] = { 0, 0, (EYE_SIZE - 1) >> 8, (EYE_SIZE - 1) & 0xFF };
  if (!command(CMD_COLUMNS, range, sizeof(range)) || !command(CMD_ROWS, range, sizeof(range))) return false;

  if (!command(CMD_SLEEP_OUT)) return false;
  delay(SLEEP_OUT_MS);
  return true;
}

void CEyeDisplay::end() {
  for (uint16_t *&buffer : buffers) {
    heap_caps_free(buffer);
    buffer = nullptr;
  }
}

bool CEyeDisplay::command(uint8_t cmd, const void *data, size_t size) {
  return esp_lcd_panel_io_tx_param(io, cmd, size ? data : nullptr, size) == ESP_OK;
}

bool CEyeDisplay::sendStrip() {
  if (!io) return false;

  // The panel takes the high byte first
  uint32_t *pixels = (uint32_t*)buffers[current];
  for (size_t i = 0; i < STRIP_PIXELS / 2; i++) {
    const uint32_t p = pixels[i];
    pixels[i] = ((p & 0x00FF00FF) << 8) | ((p >> 8) & 0x00FF00FF);
  }

  // With a command, this waits for the strip before it, then queues this one and returns
  const esp_err_t err = esp_lcd_panel_io_tx_color(io, row ? CMD_WRITE_CONTINUE : CMD_WRITE,
    buffers[current], STRIP_BYTES);
  current ^= 1;
  row = (row + EYE_STRIP_ROWS) % EYE_SIZE;
  return err == ESP_OK;
}

void CEyeDisplay::finish() {
  if (io) command(CMD_NOP);   // Commands wait for what is queued
}

void CEyeDisplay::show() {
  if (io) command(CMD_DISPLAY_ON);
}
