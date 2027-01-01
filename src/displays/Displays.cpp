#include "Displays.h"

#include <Arduino_GFX_Library.h>
#include <Update.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include "Pictures.h"
#include "Pins.h"

// 23ms for a frame. The displays also take 80 MHz, which needs short, clean wires.
#define DISPLAY_CLOCK_HZ (40 * 1000 * 1000)

// Quarter turns clockwise, for a display that is built in turned
#define LEFT_ROTATION  0
#define RIGHT_ROTATION 0

// The eyes don't wait for WiFi: joining a network that isn't there takes up to a minute, and in setup mode with one
// configured the base restarts after a minute without anyone joining its access point, to try the network again
#define LOGO_SHOWN_MS 2000
#define NETWORK_SHOWN_MS 2000
#define SETUP_SHOWN_MS 15000    // How to connect, in setup mode
#define SETUP_EVERY_MS 60000    // From one showing to the next, for as long as setup mode lasts

// A task for each eye, on a core each. Above the loop and the web server's task (AsyncTCP, 10), which would
// hold up frames while serving pages, and below WiFi and TCP/IP (18 and up). They leave the others the time
// they wait for the displays.
#define LEFT_CORE 1        // This one leads
#define RIGHT_CORE 0
#define TASK_PRIORITY 12
#define TASK_STACK 6144

#define FRAME_MS 30             // 33 a second: drawing nonstop, the web server and updates hardly get any time
#define FULL_FRAME_EVERY 100   // Frames of the eyes: the others are only the rows that move

// After a power-on a display now and then stayed dark, though it was sent its settings, while a reboot (with it
// powered) always brought it back. So after a power-on both are sent them again, as a reboot would, this long into
// the logo, by their own tasks. Waiting longer before the first time (2 seconds from power-on) didn't help.
#define CONFIGURE_AGAIN_MS 1000

#define DARK_AFTER_MS (5 * 60 * 1000)   // Of sleep, eyes shut: then the displays go off until they wake up

#define DOT_RADIUS 9
#define DOT_ORBIT 104      // From the center, on the rim the test picture leaves free
#define DOT_TURN_MS 3000   // Once around

#define PICTURE_BYTES (DISPLAY_SIZE * DISPLAY_SIZE * sizeof(uint16_t))
#define STRIP_BYTES   (DISPLAY_SIZE * DISPLAY_STRIP_ROWS * sizeof(uint16_t))

void CDisplays::addSettings(CSettings &settings) {
  settings.page("eyes");   // CControl::webPages()
  settings.group("Look");
  settings.addInt("eyeGlare", "Glare on the eyes", &eyeGlare, 0, 100, 100,
    "The light's reflection. Turn it down or off when there is a lens in front of the displays, which has its own.")
    .slider("%");
  settings.addInt("eyeBright", "Brightness", &eyeBrightness, 5, 100, 100).slider("%");
  settings.group("Behavior");
  settings.addInt("eyeLively", "Liveliness", &habits.liveliness, 0, 100, 50, "How often they look somewhere else").slider("%");
  settings.addInt("eyeBlinkSec", "Time between blinks", &habits.blinkSec, 2, 30, 6, "On average").slider(" seconds");
  settings.addBool("eyeWinks", "Wink now and then", &habits.winks, true);
  settings.group("Sleep");
  settings.addBool("sleepOn", "Fall asleep", &habits.sleep.enabled, false,
    "After some time awake the eyes get heavy, and close in about a minute");
  settings.addInt("sleepMin", "After", &habits.sleep.minutes, 1, 720, 10, "Steering them or having them blink or wink starts this over")
    .unitLabel("minutes");
  // The Eyes page (CControl) shows what the number means
  settings.addInt("sleepQuietness", "Only when it's quiet", &habits.sleep.quiet, 0, 100, 60,
    "All the way to the left is off: sounds don't keep them awake. Further right, it has to be quieter. Steady noise doesn't count.")
    .slider();
  settings.addBool("sleepWake", "Wake up from a sound", &habits.sleep.wakeBySound, true,
    "Without this, only from the home page, the API or Home Assistant");
  settings.addInt("sleepWakeDb", "How loud it has to be to wake them", &habits.sleep.wakeDb, 60, 110, 75,
    "A voice close by is about 65, a clap 85 or more. The Sound page shows what the microphones hear.").slider(" dB");
  settings.group("Displays");
  settings.addBool("testPicture", "Test picture", &testPicture, false,
    "Instead of the eyes: which display it is, which way is up, and the colors");
}

void CDisplays::begin(CDevice &device) {
  this->device = &device;
  if (!allocate()) {
    Log.errorln("Displays: not enough memory");
    return;
  }

  const display_pins_t leftPins = { PIN_LEFT_SCK, PIN_LEFT_MOSI, PIN_LEFT_CS, PIN_LEFT_DC };
  const display_pins_t rightPins = { PIN_RIGHT_SCK, PIN_RIGHT_MOSI, PIN_RIGHT_CS, PIN_RIGHT_DC };
  // The right one's pins floated while the left one was set up, and it now and then didn't come up from a cold start
  CGc9a01::deselect(leftPins);
  CGc9a01::deselect(rightPins);
  CGc9a01::reset(PIN_DISPLAY_RST);
  const bool ok =
    beginDisplay(left, SPI2_HOST, leftPins, LEFT_CORE, LEFT_ROTATION, "LEFT") &&
    beginDisplay(right, SPI3_HOST, rightPins, RIGHT_CORE, RIGHT_ROTATION, "RIGHT");
  if (!ok) return;

  const esp_reset_reason_t reason = esp_reset_reason();
  configureAgain = reason == ESP_RST_POWERON || reason == ESP_RST_BROWNOUT;
  started = xTaskCreatePinnedToCore([](void *self) { ((CDisplays*)self)->runRight(); }, "display_right", TASK_STACK,
      this, TASK_PRIORITY, &rightTask, RIGHT_CORE) == pdPASS
    && xTaskCreatePinnedToCore([](void *self) { ((CDisplays*)self)->run(); }, "displays", TASK_STACK,
      this, TASK_PRIORITY, &leftTask, LEFT_CORE) == pdPASS;
  if (started) {
    Log.infoln("Displays: two at %i MHz", DISPLAY_CLOCK_HZ / 1000000);
    request(Overlay::NONE);   // The logo for its time, then the eyes, unless loop() has asked for more by then
  } else {
    Log.errorln("Displays: starting the task failed");
  }
}

bool CDisplays::allocate() {
  asked = xQueueCreate(8, sizeof(eye_request_t));
  if (!asked) return false;
  canvas = new Arduino_Canvas(DISPLAY_SIZE, DISPLAY_SIZE, nullptr);
  if (!canvas->begin(GFX_SKIP_OUTPUT_BEGIN)) return false;
  for (eye_t *eye : { &left, &right }) {
    eye->picture = (uint16_t*)heap_caps_malloc(PICTURE_BYTES, MALLOC_CAP_SPIRAM);
    eye->overlay = (uint16_t*)heap_caps_malloc(PICTURE_BYTES, MALLOC_CAP_SPIRAM);
    if (!eye->picture || !eye->overlay) return false;
    for (uint16_t *&strip : eye->strips) {
      strip = (uint16_t*)heap_caps_malloc(STRIP_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
      if (!strip) return false;
    }
  }
  return true;
}

bool CDisplays::beginDisplay(eye_t &eye, spi_host_device_t host, const display_pins_t &pins, uint8_t core,
    uint8_t rotation, const char *name) {
  PICTURE_drawTest(*canvas, name);
  keepCanvas(eye.picture);
  PICTURE_drawLogo(*canvas, &eye == &right);   // The right eye is on the viewer's left: the logo starts there
  keepCanvas(eye.overlay);
  return eye.display.begin(host, pins, DISPLAY_CLOCK_HZ, core, rotation);
}

void CDisplays::keepCanvas(uint16_t *picture) {
  const uint16_t *drawn = canvas->getFramebuffer();
  for (uint32_t i = 0; i < DISPLAY_SIZE * DISPLAY_SIZE; i++) {
    picture[i] = DISPLAY_COLOR(drawn[i]);
  }
}

// The WiFi manager sets the network details and the state in this same loop, so they are read here and
// passed on as a copy
void CDisplays::loop() {
  if (!started) return;
  const DeviceState state = device->getState();
  if (state == seenState) {
    if (state == DeviceState::WIFI_AP_CREATED && millis() - tsSetup >= SETUP_EVERY_MS) {
      tsSetup = millis();
      request(Overlay::SETUP);
    }
    return;
  }
  const bool wasSetup = seenState == DeviceState::WIFI_AP_CREATED;
  seenState = state;

  if (state == DeviceState::WIFI_AP_CREATED) {
    tsSetup = millis();
    request(Overlay::SETUP);
  } else if (state == DeviceState::WIFI_CONNECTED && !networkShown) {
    networkShown = true;   // Not again after a reconnect
    request(Overlay::NETWORK);
  } else if (wasSetup) {
    request(Overlay::NONE);
  }
}

void CDisplays::request(Overlay overlay) {
  std::lock_guard<std::mutex> lock(requestLock);
  requested = overlay;
  requestedNetwork = device->getNetworkInfo();
  requestCount++;
  Log.infoln("Displays: showing %s", overlay == Overlay::SETUP ? "how to connect"
    : overlay == Overlay::NETWORK ? "the network" : "the picture");
}

bool CDisplays::ask(const eye_request_t &request) {
  return started && xQueueSend(asked, &request, 0) == pdTRUE;
}

void CDisplays::showSet(CEyeSet *set) {
  noSet = !set;
  delete nextSet.exchange(started ? set : nullptr);   // One that the task didn't get to
  if (!started) delete set;
}

// Between frames, when the right eye's task is waiting too
void CDisplays::takeSet() {
  CEyeSet *next = nextSet.exchange(nullptr);
  if (!next) return;
  if (!left.renderer.begin(*next) || !right.renderer.begin(*next)) {   // Only the first can fail
    Log.errorln("Displays: not enough memory for the eyes");
    delete next;
    noSet = true;
    return;
  }
  delete eyeSet;
  eyeSet = next;
  motion.setLimits(eyeSet->info());
  shown = 0xFF;   // All of it is new
}

void CDisplays::run() {
  Overlay overlay = Overlay::LOGO;   // Drawn by beginDisplay(); begin() has already asked for what comes next
  uint32_t seenRequest = 0;
  uint32_t tsOverlay = millis();
  tsStarted = tsOverlay;

  uint32_t tsMeasure = millis();
  uint16_t frames = 0;
  uint16_t slowest = 0;

  motion.begin(millis());

  TickType_t tick = xTaskGetTickCount();
  for (;;) {
    // To the next frame's time, or, when this one took longer, on from here
    if (!xTaskDelayUntil(&tick, pdMS_TO_TICKS(FRAME_MS))) tick = xTaskGetTickCount();
    if (Update.isRunning()) continue;   // A firmware update gets all the time there is; the picture stays

    if (requestCount != seenRequest && (overlay != Overlay::LOGO || millis() - tsOverlay >= LOGO_SHOWN_MS)) {
      network_info_t network;
      {
        std::lock_guard<std::mutex> lock(requestLock);
        seenRequest = requestCount;
        overlay = requested;
        network = requestedNetwork;
      }
      if (overlay != Overlay::NONE) {
        PICTURE_drawNetwork(*canvas, network, overlay == Overlay::SETUP);
        keepCanvas(left.overlay);
        keepCanvas(right.overlay);
      }
      tsOverlay = millis();
    }
    if ((overlay == Overlay::NETWORK && millis() - tsOverlay >= NETWORK_SHOWN_MS)
      || (overlay == Overlay::SETUP && millis() - tsOverlay >= SETUP_SHOWN_MS)) {
      overlay = Overlay::NONE;
    }

    takeSet();
    // The displays stay off until there is something to show
    if (overlay == Overlay::NONE && !eyeSet && !noSet && !testPicture) continue;

    const uint32_t start = millis();
    if (!drawFrame(overlay != Overlay::NONE, start)) {
      vTaskDelay(pdMS_TO_TICKS(100));   // Don't take all of the core's time failing
      continue;
    }

    const uint32_t now = millis();
    frames++;
    slowest = max<uint32_t>(slowest, now - start);
    if (now - tsMeasure >= 1000) {
      fps10 = frames * 10000UL / (now - tsMeasure);
      slowestMs = slowest;
      tsMeasure = now;
      frames = 0;
      slowest = 0;
    }
  }
}

bool CDisplays::drawFrame(bool overlay, uint32_t now) {
  frame.now = now;
  frame.configure = configureAgain && now - tsStarted >= CONFIGURE_AGAIN_MS;
  if (frame.configure) {
    configureAgain = false;
    shown = 0xFF;   // All of it, after
    Log.infoln("Displays: sending their settings again, after the power-on");
  }
  frame.overlay = overlay;
  frame.eyes = eyeSet && !testPicture && !overlay;
  const float db = heard.exchange(0);   // First: what wakes the eyes may also ask them to look there
  if (db > 0) motion.hear(db, habits, now);
  eye_request_t request;
  while (xQueueReceive(asked, &request, 0)) motion.request(request, now);
  if (frame.eyes) {
    motion.update(habits, now);
    steered = motion.isSteered();
    sleepStage = motion.getSleepStage();
  }
  if (!frame.eyes || sleepStage != SleepStage::ASLEEP) tsAwake = now;
  dark = frame.dark = now - tsAwake >= DARK_AFTER_MS;
  if (frame.dark && shown == 3) return true;
  if (frame.eyes && !frame.dark) {
    const uint8_t brightness = eyeBrightness, glare = eyeGlare;
    // Nothing moved: the displays keep their picture
    if (shown == 1 && motion.pose(true) == leftPose && motion.pose(false) == rightPose && glare == frame.glare
      && brightness == frame.brightness && ++partial < FULL_FRAME_EVERY) return true;
    leftPose = motion.pose(true);
    rightPose = motion.pose(false);
    if (brightness != frame.brightness) shown = 0xFF;   // Also of the rows that don't move
    frame.glare = glare;
    frame.brightness = brightness;
  }
  // Everything when something else was showing, and now and then, in case a glitch on the wires left a mark
  const uint8_t shows = overlay ? 0 : frame.dark ? 3 : frame.eyes ? 1 : 2;
  frame.full = !frame.eyes || shows != shown || ++partial >= FULL_FRAME_EVERY;
  if (frame.full) partial = 0;
  shown = shows;

  // The right eye's task draws the same frame at the same time; neither starts the next one alone
  xTaskNotifyGive(rightTask);
  const bool leftSent = drawEye(left, leftPose);
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
  if (leftSent && rightSent) return true;
  shown = 0xFF;   // All of it again
  return false;
}

void CDisplays::runRight() {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    rightSent = drawEye(right, rightPose);
    xTaskNotifyGive(leftTask);
  }
}

// Strip by strip: one is sent while the next is filled
bool CDisplays::drawEye(eye_t &eye, const eye_pose_t &pose) {
  if (frame.configure) {
    if (!eye.display.configure()) return false;
    eye.on = false;   // Dark from its reset: on again after this picture
  }
  int16_t first = 0, end = DISPLAY_SIZE;
  if (frame.eyes && !frame.dark) {
    eye.renderer.setPose(pose);
    eye.renderer.setGlare(frame.glare);
    eye.renderer.setBrightness(frame.brightness);
    if (!frame.full) {
      first = eye.renderer.getFirstRow();
      end = eye.renderer.getEndRow();
    }
  }
  uint8_t buffer = 0;
  for (int16_t y = first; y < end; y += DISPLAY_STRIP_ROWS, buffer ^= 1) {
    const int16_t rows = min<int16_t>(DISPLAY_STRIP_ROWS, end - y);
    uint16_t *strip = eye.strips[buffer];
    if (frame.dark) {
      memset(strip, 0, rows * DISPLAY_SIZE * sizeof(uint16_t));
    } else if (frame.eyes) {
      eye.renderer.drawRows(y, rows, strip);
    } else {
      memcpy(strip, (frame.overlay ? eye.overlay : eye.picture) + y * DISPLAY_SIZE, rows * DISPLAY_SIZE * sizeof(uint16_t));
      if (!frame.overlay) drawDot(strip, y, rows, frame.now);
    }
    if (!eye.display.sendStrip(y, rows, strip)) return false;
  }
  if (eye.on == frame.dark) {   // After the picture: on with what it should show, off once it's black
    if (!eye.display.turnOn(!frame.dark)) return false;
    eye.on = !frame.dark;
  }
  return true;
}

// The test picture's moving part, on a strip that starts at row y
void CDisplays::drawDot(uint16_t *strip, int16_t y, int16_t rows, uint32_t now) {
  const float angle = (now % DOT_TURN_MS) * (float)TWO_PI / DOT_TURN_MS;
  const int16_t dotX = DISPLAY_SIZE / 2 + lroundf(DOT_ORBIT * sinf(angle));
  const int16_t dotY = DISPLAY_SIZE / 2 - lroundf(DOT_ORBIT * cosf(angle));
  for (int16_t row = max<int16_t>(y, dotY - DOT_RADIUS); row <= min<int16_t>(y + rows - 1, dotY + DOT_RADIUS); row++) {
    const int16_t dy = row - dotY;
    const int16_t half = sqrtf(DOT_RADIUS * DOT_RADIUS - dy * dy);
    std::fill_n(strip + (row - y) * DISPLAY_SIZE + dotX - half, 2 * half + 1, DISPLAY_COLOR(0xFFE0));
  }
}

#ifdef LORIINI_WIFI
// These run on the web server's task, and only read
void CDisplays::printStatusHtml(Print &out) {
  if (!started) {
    out.print("<fieldset><legend><strong>&#x1F440; Displays</strong></legend><label>Not running, see the log</label></fieldset>");
    return;
  }
  const uint16_t fps = fps10;
  out.printf(R"=====(
      <fieldset>
        <legend><strong>&#x1F440; Displays</strong></legend>
        <label>Frames <kbd>%u.%u</kbd> per second, slowest <kbd>%u ms</kbd></label>
      </fieldset>
)=====", fps / 10, fps % 10, (unsigned)slowestMs);
}

void CDisplays::statusJson(JsonObject json) {
  JsonObject displays = json["displays"].to<JsonObject>();
  displays["running"] = started;
  displays["dark"] = dark.load();   // Turned off: asleep for long
  displays["fps"] = fps10 / 10.0;
  displays["slowest_ms"] = slowestMs.load();
}
#endif
