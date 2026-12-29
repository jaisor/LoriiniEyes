#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <driver/i2s_std.h>
#include <Loriini.h>
#include "SoundAnalysis.h"

// The two INMP441 microphones, on one I2S bus as its left and right channels, and the task that listens to
// them. What they hear is only measured, never kept or passed on.
class CMicrophones : public CModule {

public:
  const char* getName() const override { return "Microphones"; }

  // Called in the microphones' task, for sounds that stand out, with reacting to sound on. Has to be quick.
  void onSound(std::function<void(const sound_t &sound)> f) { handler = f; }
  bool isReacting() const { return reacting; }

  void addSettings(CSettings &settings) override;
  void begin(CDevice &device) override;

  #ifdef LORIINI_WIFI
  void webSetup(AsyncWebServer &server) override;
  std::vector<web_page_t> webPages() override;
  void printStatusHtml(Print &out) override;
  void statusJson(JsonObject json) override;
  #endif

private:
  std::function<void(const sound_t&)> handler;
  i2s_chan_handle_t channel = nullptr;
  bool running = false;

  // Settings, changed from other tasks
  uint16_t sensitivity[2] = { 100, 100 };   // Percent, left and right
  bool reacting = true;
  uint16_t spacingMm = 100;

  // Only the task's
  int32_t samples[SOUND_BLOCK * 2];
  float left[SOUND_BLOCK], right[SOUND_BLOCK];
  CSoundAnalysis analysis;

  std::mutex lock;                          // For these
  struct {
    float level[2], average[2], floor[2];
    bool signal[2];
    sound_t sound;
    uint32_t sounds;                        // Since startup
    uint32_t tsSound;
  } heard = {};

  bool start();
  void run();
  void toJson(JsonObject json);
};
