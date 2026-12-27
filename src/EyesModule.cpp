#include "EyesModule.h"

#include "TestImage.h"
#include "pins.h"

#define LCD_SPI_HZ 40000000   // 80MHz is the next step up; not tried yet

static const eye_display_config_t LEFT_DISPLAY = {
  "Left", SPI2_HOST, PIN_LCD_LEFT_SCK, PIN_LCD_LEFT_MOSI, PIN_LCD_LEFT_CS, PIN_LCD_LEFT_DC, LCD_SPI_HZ, 0
};

void CEyesModule::begin(CDevice &device) {
  setBacklight(false);
  resetDisplays();

  // Without a display the rest of the gadget still runs, so it can be reached and updated
  if (!left.begin(LEFT_DISPLAY)) return;

  const unsigned long start = micros();
  bool sent = true;
  for (int y = 0; y < EYE_SIZE; y += EYE_STRIP_ROWS) {
    TEST_drawStill(left.strip(), y, EYE_STRIP_ROWS, true);
    sent = left.sendStrip() && sent;
  }
  left.finish();
  const unsigned long took = micros() - start;

  left.show();
  setBacklight(true);
  if (sent) {
    Log.infoln("Left display: test image drawn and sent in %u us at %u MHz", (unsigned)took,
      (unsigned)(LCD_SPI_HZ / 1000000));
  } else {
    Log.errorln("Left display: test image not sent");
  }
}

// Both displays share the reset pin, so it's done once, before either starts
void CEyesModule::resetDisplays() {
  pinMode(PIN_LCD_RST, OUTPUT);
  digitalWrite(PIN_LCD_RST, HIGH);
  delay(10);
  digitalWrite(PIN_LCD_RST, LOW);
  delay(10);
  digitalWrite(PIN_LCD_RST, HIGH);
  delay(120);
}

void CEyesModule::setBacklight(bool on) {
  #if PIN_LCD_BL != PIN_NONE
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, on ? HIGH : LOW);
  #endif
}
