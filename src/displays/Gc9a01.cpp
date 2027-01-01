#include "Gc9a01.h"

#include <ArduinoLog.h>

#define CMD_RESET       0x01
#define CMD_SLEEP_OUT   0x11
#define CMD_INVERT_ON   0x21
#define CMD_DISPLAY_OFF 0x28
#define CMD_DISPLAY_ON  0x29
#define CMD_COLUMNS     0x2A
#define CMD_ROWS        0x2B
#define CMD_WRITE       0x2C
#define CMD_ORIENTATION 0x36

#define SLEEP_OUT_MS 120
#define RESET_MS 120     // After a reset, before the next command

// The panel's power, timing and gamma settings: the manufacturer's sequence every GC9A01 driver uses, most
// of it not in the datasheet
struct init_command_t {
  uint8_t cmd;
  uint8_t size;
  uint8_t data[12];
};

static const init_command_t INIT_COMMANDS[] = {
  { 0xEF, 0, {} },
  { 0xEB, 1, { 0x14 } },
  { 0xFE, 0, {} },               // Unlocks the registers below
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
  { 0x3A, 1, { 0x05 } },         // 16 bits per pixel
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
  { 0xF0, 6, { 0x45, 0x09, 0x08, 0x08, 0x26, 0x2A } },   // Gamma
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
  { CMD_INVERT_ON, 0, {} },      // IPS panel: colors are the wrong way round without it
};

// Mirroring, axis swap and BGR order for each rotation
static const uint8_t ORIENTATION[] = { 0x08, 0x68, 0xC8, 0xA8 };

void CGc9a01::deselect(const display_pins_t &pins) {
  for (int8_t pin : { pins.cs, pins.dc, pins.sck, pins.mosi }) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, pin == pins.cs || pin == pins.dc);
  }
}

void CGc9a01::reset(int8_t pin) {
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delay(10);
  digitalWrite(pin, HIGH);
  delay(RESET_MS);
}

bool CGc9a01::begin(spi_host_device_t host, const display_pins_t &pins, uint32_t clockHz, uint8_t core,
    uint8_t rotation) {
  spi_bus_config_t bus = {};
  bus.sclk_io_num = pins.sck;
  bus.mosi_io_num = pins.mosi;
  bus.miso_io_num = -1;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = DISPLAY_SIZE * DISPLAY_STRIP_ROWS * sizeof(uint16_t);
  bus.isr_cpu_id = core ? ESP_INTR_CPU_AFFINITY_1 : ESP_INTR_CPU_AFFINITY_0;
  esp_err_t err = spi_bus_initialize(host, &bus, SPI_DMA_CH_AUTO);
  if (err != ESP_OK) {
    Log.errorln("Display SPI bus %i failed: %s", (int)host, esp_err_to_name(err));
    return false;
  }

  esp_lcd_panel_io_spi_config_t config = {};
  config.cs_gpio_num = pins.cs;
  config.dc_gpio_num = pins.dc;
  config.pclk_hz = clockHz;
  config.trans_queue_depth = 2;
  config.lcd_cmd_bits = 8;
  config.lcd_param_bits = 8;
  err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)host, &config, &io);
  if (err != ESP_OK) {
    Log.errorln("Display on SPI bus %i failed: %s", (int)host, esp_err_to_name(err));
    io = nullptr;
    return false;
  }

  this->rotation = rotation;
  return configure();
}

bool CGc9a01::configure() {
  // Again, this one alone, right before its settings: the shared reset came while the displays set up before it
  // were sent theirs, and it doesn't depend on the reset wire reaching this display
  if (!command(CMD_RESET)) return false;
  delay(RESET_MS);
  for (const init_command_t &c : INIT_COMMANDS) {
    if (!command(c.cmd, c.data, c.size)) return false;
  }
  if (!command(CMD_ORIENTATION, &ORIENTATION[rotation & 3], 1)) return false;
  if (!command(CMD_SLEEP_OUT)) return false;
  delay(SLEEP_OUT_MS);
  return true;
}

bool CGc9a01::turnOn(bool on) {
  return command(on ? CMD_DISPLAY_ON : CMD_DISPLAY_OFF);
}

bool CGc9a01::sendStrip(uint16_t y, uint16_t rows, const uint16_t *pixels) {
  // The window is set for every strip: a display that lost its place (a glitch on the wires) is right
  // again with the next one
  const uint16_t last = y + rows - 1;
  const uint8_t columns[] = { 0, 0, 0, DISPLAY_SIZE - 1 };
  const uint8_t window[] = { (uint8_t)(y >> 8), (uint8_t)y, (uint8_t)(last >> 8), (uint8_t)last };
  return command(CMD_COLUMNS, columns, sizeof(columns))   // Waits for the strip before
    && command(CMD_ROWS, window, sizeof(window))
    && esp_lcd_panel_io_tx_color(io, CMD_WRITE, pixels, DISPLAY_SIZE * rows * sizeof(uint16_t)) == ESP_OK;
}

bool CGc9a01::command(uint8_t cmd, const uint8_t *data, size_t size) {
  return io && esp_lcd_panel_io_tx_param(io, cmd, size ? data : nullptr, size) == ESP_OK;
}
