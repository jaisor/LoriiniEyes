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

  // Both are called in the microphones' task, and have to be quick. For sounds that stand out, whether to react
  // to them or not (isReacting()):
  void onSound(std::function<void(const sound_t &sound)> f) { handler = f; }
  // And for every 10 ms of them, with the level in dB: also what gets louder later on
  void onLevel(std::function<void(float db)> f) { levelHandler = f; }
  bool isReacting() const { return reacting; }
  // Turned on in the device settings when it started. Off, nothing listens, and the Sound page isn't there.
  bool isOn() const { return on; }

  void addSettings(CSettings &settings) override;
  void begin(CDevice &device) override;
  void loop() override;

  #ifdef LORIINI_WIFI
  void webSetup(AsyncWebServer &server) override;
  std::vector<web_page_t> webPages() override;
  void printStatusHtml(Print &out) override;
  void statusJson(JsonObject json) override;
  #endif

private:
  std::function<void(const sound_t&)> handler;
  std::function<void(float)> levelHandler;
  i2s_chan_handle_t channel = nullptr;
  bool on = false;                          // The enabled setting, as it was at startup
  bool running = false;
  uint32_t tsRestart = 0;

  // Settings, changed from other tasks
  bool enabled = true;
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
