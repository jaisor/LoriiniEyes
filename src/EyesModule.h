#pragma once

#include <Loriini.h>
#include "EyeDisplay.h"

// The eyes. So far: starts the left display and shows a still test image on it (docs/PLAN.md, milestone 1).
class CEyesModule : public CModule {

public:
  const char* getName() const override { return "Eyes"; }

  void addSettings(CSettings &settings) override;
  void begin(CDevice &device) override;
  void loop() override;

  std::vector<web_page_t> webPages() override;   // The Eyes page, /eyes
  void statusJson(JsonObject json) override;

private:
  CEyeDisplay left;
  bool leftShown = false;      // The test image went out; set before the web server starts
  uint32_t leftFrameUs = 0;    // What that took

  // Settings
  uint8_t brightness = 100;    // Percent. Changed from the web server's task, applied in loop()

  int litAt = -1;              // Brightness the backlight is at, -1 = not lit

  void resetDisplays();
  void startBacklight();       // Dark
  void setBacklight(uint8_t percent);
};
