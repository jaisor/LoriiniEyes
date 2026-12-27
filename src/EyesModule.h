#pragma once

#include <Loriini.h>
#include "EyeDisplay.h"

// The eyes. So far: starts the left display and shows a still test image on it (docs/PLAN.md, milestone 1).
class CEyesModule : public CModule {

public:
  const char* getName() const override { return "Eyes"; }

  void begin(CDevice &device) override;

private:
  CEyeDisplay left;

  void resetDisplays();
  void setBacklight(bool on);
};
