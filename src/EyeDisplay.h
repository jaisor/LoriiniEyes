#pragma once

#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>

#define EYE_SIZE        240    // Pixels, width and height
#define EYE_STRIP_ROWS  16     // Rows drawn and sent at a time; EYE_SIZE is a multiple of it

struct eye_display_config_t {
  const char *name;            // For the log
  spi_host_device_t host;      // A bus of its own
  int8_t sck, mosi, cs, dc;
  uint32_t hz;                 // 80MHz divided by a whole number
  uint8_t rotation;            // Quarter turns, 0 to 3
};

// One GC9A01 round display on its own SPI bus. A frame is sent in strips, top to bottom, through two
// buffers: one is drawn while the other is on its way.
//
//   for (int y = 0; y < EYE_SIZE; y += EYE_STRIP_ROWS) {
//     draw(display.strip(), y);   // EYE_SIZE x EYE_STRIP_ROWS pixels, RGB565
//     display.sendStrip();
//   }
//
// The display can't be read, so nothing here can tell whether one is connected. Not thread-safe: use
// it from one task.
class CEyeDisplay {

public:
  // Starts the bus and the panel, which stays dark until show(). Reset the panel first. False if the
  // bus or the buffers can't be had; the display then ignores what it's sent.
  bool begin(const eye_display_config_t &config);
  bool isStarted() const { return io != nullptr; }

  uint16_t* strip() { return buffers[current]; }   // What to draw in; its old contents are garbage
  // Queues the strip and moves on to the next one, going back to the top after the last. Waits for the
  // strip before it to be out, so strip() is always free to draw in. Changes the buffer (byte order).
  bool sendStrip();
  void finish();    // Waits until everything sent is out
  void show();      // Picture on, once the first frame is sent

private:
  eye_display_config_t config = {};
  esp_lcd_panel_io_handle_t io = nullptr;
  uint16_t *buffers[2] = {};
  uint8_t current = 0;
  uint16_t row = 0;            // Of the strip being drawn

  bool command(uint8_t cmd, const void *data = nullptr, size_t size = 0);
  bool startPanel();
  void end();
};
