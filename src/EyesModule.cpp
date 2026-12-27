#include "EyesModule.h"

#include "TestImage.h"
#include "pins.h"

#define LCD_SPI_HZ 40000000   // 80MHz is the next step up; not tried yet

#define BACKLIGHT_HZ    20000   // Above what can be heard, for the microphones' sake
#define BACKLIGHT_BITS  10

static const eye_display_config_t LEFT_DISPLAY = {
  "Left", SPI2_HOST, PIN_LCD_LEFT_SCK, PIN_LCD_LEFT_MOSI, PIN_LCD_LEFT_CS, PIN_LCD_LEFT_DC, LCD_SPI_HZ, 0
};

void CEyesModule::addSettings(CSettings &settings) {
  settings.page("eyes");
  settings.group("Displays");
  settings.addInt("eyeBrightness", "Brightness", &brightness, 5, 100, 100,
    "needs display modules with a backlight pin").slider("%");
}

void CEyesModule::begin(CDevice &device) {
  startBacklight();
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
  setBacklight(brightness);
  leftShown = sent;
  leftFrameUs = took;
  if (sent) {
    Log.infoln("Left display: test image drawn and sent in %u us at %u MHz", (unsigned)took,
      (unsigned)(LCD_SPI_HZ / 1000000));
  } else {
    Log.errorln("Left display: test image not sent");
  }
}

void CEyesModule::loop() {
  const uint8_t wanted = brightness;
  if (litAt >= 0 && litAt != wanted) {
    setBacklight(wanted);
  }
}

// Runs on the web server's task, as statusJson() does: only reads
std::vector<web_page_t> CEyesModule::webPages() {
  return {
    { "eyes", "Eyes \xF0\x9F\x91\x80", [this](CWebPage &page) {
      page.print("<fieldset><legend><strong>Status</strong></legend><label>Left display <kbd>");
      if (leftShown) {
        page.printf("test image sent</kbd> in <kbd>%.1f ms</kbd> at <kbd>%u MHz</kbd></label>", leftFrameUs / 1000.0f,
          (unsigned)(LCD_SPI_HZ / 1000000));
      } else {
        page.print("not started</kbd> (see the log)</label>");
      }
      page.print("<br/><label>Right display <kbd>not in use yet</kbd></label></fieldset>\n");
    } },
  };
}

void CEyesModule::statusJson(JsonObject json) {
  JsonObject eyes = json["eyes"].to<JsonObject>();
  eyes["left_shown"] = leftShown;
  eyes["left_frame_us"] = leftFrameUs;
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

void CEyesModule::startBacklight() {
  #if PIN_LCD_BL != PIN_NONE
  if (!ledcAttach(PIN_LCD_BL, BACKLIGHT_HZ, BACKLIGHT_BITS)) {
    Log.errorln("Backlight: no PWM on pin %d", PIN_LCD_BL);
  }
  ledcWrite(PIN_LCD_BL, 0);
  #endif
}

void CEyesModule::setBacklight(uint8_t percent) {
  #if PIN_LCD_BL != PIN_NONE
  ledcWrite(PIN_LCD_BL, ((1 << BACKLIGHT_BITS) - 1) * percent / 100);
  #endif
  litAt = percent;
}
