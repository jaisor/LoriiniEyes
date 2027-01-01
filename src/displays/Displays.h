#pragma once

#include <atomic>
#include <mutex>
#include <Loriini.h>
#include "Gc9a01.h"
#include "eyes/EyeMotion.h"
#include "eyes/EyeRenderer.h"
#include "eyes/EyeSet.h"

class Arduino_Canvas;

// The two displays, and the tasks that draw on them: the eyes. They start with the Jaisor logo for a moment, then
// the eyes, without waiting for WiFi. Once it's up the network and the device's address show for a moment; in
// setup mode, how to connect to it, for a while every minute. A test
// picture, to check the wiring with, is a setting, and what shows when there is no eye set to draw. The set
// comes from CEyeSets.
// Only the tasks touch the displays: everything else hands it a request.
class CDisplays : public CModule {

public:
  const char* getName() const override { return "Displays"; }

  void addSettings(CSettings &settings) override;
  void begin(CDevice &device) override;
  void loop() override;

  // From any task. false when it can't take more right now.
  bool ask(const eye_request_t &request);
  // From the microphones' task: a sound that stands out from the noise, as often as it's heard
  void hear(float db) { if (db > heard) heard = db; }
  bool isSteered() const { return steered; }   // The eyes look where they were asked to
  SleepStage getSleepStage() const { return sleepStage; }
  uint8_t getBrightness() const { return eyeBrightness; }
  // Draws this set from the next frame on, and owns it. nullptr: there is none to draw. From one task only.
  void showSet(CEyeSet *set);

  #ifdef LORIINI_WIFI
  void printStatusHtml(Print &out) override;
  void statusJson(JsonObject json) override;
  #endif

private:
  enum class Overlay : uint8_t { NONE, LOGO, NETWORK, SETUP };

  struct eye_t {
    explicit eye_t(bool mirrored) : renderer(mirrored) {}
    CGc9a01 display;
    CEyeRenderer renderer;
    uint16_t *picture = nullptr;                // Test picture, in PSRAM, colors as DISPLAY_COLOR()
    uint16_t *overlay = nullptr;                // What shows over the picture, likewise
    uint16_t *strips[2] = { nullptr, nullptr }; // One is sent while the other is filled, in internal RAM
    bool on = false;                            // Only once something is drawn: its memory starts as noise
  };

  CDevice *device = nullptr;
  bool started = false;
  // Settings, changed from the web server's task
  bool testPicture = false;
  uint8_t eyeGlare = 100;                       // Percent
  uint8_t eyeBrightness = 100;
  eye_habits_t habits;
  bool networkShown = false;                    // Once per boot
  DeviceState seenState = DeviceState::INITIALIZING;
  uint32_t tsSetup = 0;                         // When how to connect was last asked for

  // What to show over the picture, from loop() to the tasks
  std::mutex requestLock;
  Overlay requested = Overlay::NONE;
  network_info_t requestedNetwork = {};
  std::atomic<uint32_t> requestCount{0};
  QueueHandle_t asked = nullptr;                // eye_request_t
  std::atomic<float> heard{0};                  // The loudest since the last frame, dB
  std::atomic<CEyeSet*> nextSet{nullptr};
  std::atomic<bool> noSet{false};

  // The tasks': the left eye's leads, and hands each frame to the right one's
  TaskHandle_t leftTask = nullptr, rightTask = nullptr;
  struct {
    uint32_t now;
    bool configure;                             // Send the displays their settings again first
    bool overlay;
    bool eyes;
    bool dark;                                  // Asleep for long: black, and turned off
    uint8_t glare, brightness;
    bool full;                                  // All rows, not only those that move
  } frame = {};
  uint8_t shown = 0;                            // What the last frame was of
  uint8_t partial = 0;                          // Frames since a full one
  bool configureAgain = false;                  // After a power-on: CONFIGURE_AGAIN_MS
  uint32_t tsStarted = 0;                       // When the tasks began to draw
  uint32_t tsAwake = 0;                         // The last frame they weren't fast asleep in
  bool rightSent = false;
  eye_t left{true}, right{false};               // The art is the eye on the viewer's left: the device's right
  CEyeSet *eyeSet = nullptr;
  CEyeMotion motion;
  eye_pose_t leftPose, rightPose;               // Drawn, or being drawn
  std::atomic<bool> steered{false};
  std::atomic<SleepStage> sleepStage{SleepStage::AWAKE};
  std::atomic<bool> dark{false};
  Arduino_Canvas *canvas = nullptr;

  // Measured by the task, once a second
  std::atomic<uint16_t> fps10{0};               // Frames per second, in tenths
  std::atomic<uint16_t> slowestMs{0};           // Longest frame of that second

  void request(Overlay overlay);
  bool allocate();
  bool beginDisplay(eye_t &eye, spi_host_device_t host, const display_pins_t &pins, uint8_t core,
    uint8_t rotation, const char *name);
  void keepCanvas(uint16_t *picture);           // Copies what was drawn, in the display's byte order
  void run();
  void runRight();
  bool drawFrame(bool overlay, uint32_t now);
  void takeSet();
  bool drawEye(eye_t &eye, const eye_pose_t &pose);
  static void drawDot(uint16_t *strip, int16_t y, int16_t rows, uint32_t now);
};
