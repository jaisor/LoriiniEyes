#include "Microphones.h"

#include <Update.h>
#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include "Pins.h"

// Above the displays' tasks (12): it needs little time, but in time. Below WiFi.
#define TASK_PRIORITY 13
#define TASK_CORE 1
#define TASK_STACK 4096
#define RESTART_DELAY_MS 1500   // The setting is still being saved, and the page answered
#define DMA_BLOCKS 4   // 40 ms, in internal memory: 4 KB each

void CMicrophones::addSettings(CSettings &settings) {
  settings.group("\xF0\x9F\x8E\xA4 Microphones");   // On the Device page
  settings.addBool("micsOn", "Microphones", &enabled, true,
    "Off, the eyes don't hear anything, and the Sound page is gone. Changing this restarts the device.");
  settings.page("sound");   // webPages()
  settings.group("Sensitivity");
  settings.addInt("micLeft", "Left microphone", &sensitivity[0], 10, 400, 100).slider("%");
  settings.addInt("micRight", "Right microphone", &sensitivity[1], 10, 400, 100,
    "Left and right are the device's own, as on a face").slider("%");
  settings.group("Reactions");
  settings.addBool("soundReact", "React to sound", &reacting, true,
    "The eyes turn towards a sound, and are startled by a loud one");
  settings.addInt("micSpacing", "Distance between the microphones", &spacingMm, 20, SOUND_SPACING_MAX, 100,
    "Tells how far to the side a sound is").unitLabel("mm");
}

void CMicrophones::begin(CDevice &device) {
  on = enabled;
  if (!on) {
    Log.infoln("Microphones: turned off");
    return;
  }
  running = start() && xTaskCreatePinnedToCore([](void *self) { ((CMicrophones*)self)->run(); }, "microphones",
    TASK_STACK, this, TASK_PRIORITY, nullptr, TASK_CORE) == pdPASS;
  if (running) {
    Log.infoln("Microphones: listening at %i Hz", SOUND_RATE);
  } else {
    Log.errorln("Microphones: starting failed");
  }
}

// The base asks for the pages, and so makes the menu, only once: a restart turns them on and off
void CMicrophones::loop() {
  if (enabled == on) {
    tsRestart = 0;
  } else if (!tsRestart) {
    tsRestart = millis() | 1;
  } else if (millis() - tsRestart > RESTART_DELAY_MS && !Update.isRunning()) {
    Log.noticeln("Microphones turned %s, restarting", enabled ? "on" : "off");
    ESP.restart();
  }
}

// Times the task came too late and sound was missed. Counted in an interrupt, so it can't be in the object,
// which is in PSRAM.
static DRAM_ATTR volatile uint32_t lost = 0;

static bool IRAM_ATTR onLost(i2s_chan_handle_t, i2s_event_data_t*, void*) {
  lost = lost + 1;
  return false;
}

bool CMicrophones::start() {
  i2s_chan_config_t config = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  config.dma_desc_num = DMA_BLOCKS;
  config.dma_frame_num = SOUND_BLOCK;
  if (i2s_new_channel(&config, nullptr, &channel) != ESP_OK) return false;

  i2s_std_config_t bus = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SOUND_RATE),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),   // 24 bits in 32
    .gpio_cfg = {
      .mclk = I2S_GPIO_UNUSED,
      .bclk = (gpio_num_t)PIN_MIC_SCK,
      .ws = (gpio_num_t)PIN_MIC_WS,
      .dout = I2S_GPIO_UNUSED,
      .din = (gpio_num_t)PIN_MIC_SD,
      .invert_flags = {},
    },
  };
  i2s_event_callbacks_t callbacks = {};
  callbacks.on_recv_q_ovf = onLost;
  if (i2s_channel_init_std_mode(channel, &bus) != ESP_OK
    || i2s_channel_register_event_callback(channel, &callbacks, nullptr) != ESP_OK) return false;
  gpio_pulldown_en((gpio_num_t)PIN_MIC_SD);   // Silence, not noise, where there is no microphone
  return i2s_channel_enable(channel) == ESP_OK;
}

void CMicrophones::run() {
  for (;;) {
    size_t bytes = 0;
    if (i2s_channel_read(channel, samples, sizeof(samples), &bytes, 1000) != ESP_OK || bytes != sizeof(samples)) {
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    bool signal[2] = {};   // A microphone that is there is never quite silent
    for (int i = 0; i < SOUND_BLOCK; i++) {
      left[i] = samples[2 * i] / 2147483648.0f;
      right[i] = samples[2 * i + 1] / 2147483648.0f;
      signal[0] = signal[0] || samples[2 * i] != samples[0];
      signal[1] = signal[1] || samples[2 * i + 1] != samples[1];
    }
    const float gain[2] = { sensitivity[0] / 100.0f, sensitivity[1] / 100.0f };
    sound_t sound;
    const bool found = analysis.process(left, right, gain, signal, spacingMm, sound);
    {
      std::lock_guard<std::mutex> guard(lock);
      for (uint8_t c = 0; c < 2; c++) {
        heard.level[c] = analysis.getLevel(c);
        heard.average[c] = analysis.getAverage(c);
        heard.floor[c] = analysis.getFloor(c);
        heard.signal[c] = signal[c];
      }
      if (found) {
        heard.sound = sound;
        heard.sounds++;
        heard.tsSound = millis();
      }
    }
    const float standingOut = analysis.getStandingOut();
    if (standingOut > 0 && levelHandler) levelHandler(standingOut);
    if (found && handler) handler(sound);
  }
}

#ifdef LORIINI_WIFI
#include <ESPAsyncWebServer.h>

void CMicrophones::toJson(JsonObject json) {
  json["enabled"] = on;
  if (!on) return;
  json["running"] = running;
  json["lost"] = (uint32_t)lost;
  json["threshold"] = SOUND_THRESHOLD_DB;
  std::lock_guard<std::mutex> guard(lock);
  for (uint8_t c = 0; c < 2; c++) {
    JsonObject o = json[c ? "right" : "left"].to<JsonObject>();
    o["signal"] = heard.signal[c];
    o["level"] = serialized(String(heard.level[c], 1));
    o["average"] = serialized(String(heard.average[c], 1));
    o["floor"] = serialized(String(heard.floor[c], 1));
    o["sensitivity"] = sensitivity[c];
  }
  json["sounds"] = heard.sounds;
  if (heard.sounds) {
    JsonObject o = json["last"].to<JsonObject>();
    o["ms_ago"] = millis() - heard.tsSound;
    o["level"] = serialized(String(heard.sound.level, 1));
    o["loud"] = heard.sound.loud;
    if (heard.sound.located) o["side"] = serialized(String(heard.sound.side, 2));   // 1 is the device's left
  }
}

void CMicrophones::webSetup(AsyncWebServer &server) {
  server.on(AsyncURIMatcher::exact("/api/sound"), HTTP_GET, [this](AsyncWebServerRequest *request) {
    JsonDocument json;
    toJson(json.to<JsonObject>());
    AsyncResponseStream *response = request->beginResponseStream("application/json; charset=UTF-8", 512);
    serializeJson(json, *response);
    request->send(response);
  });
}

// The level is shown as it would be with the sliders where they are, before saving them
static const char htmlSound[] PROGMEM = R"=====(
<fieldset>
  <legend><strong>Level now</strong></legend>
  <label>Left <kbd id="leftText">...</kbd><progress id="leftBar" value="0" max="120"></progress></label>
  <label>Right <kbd id="rightText">...</kbd><progress id="rightBar" value="0" max="120"></progress></label>
  <label>Difference <kbd id="difference">...</kbd> Last sound <kbd id="lastSound">none yet</kbd></label>
  <small>To calibrate: play something steady straight in front of the eyes, and move the sliders until the difference
  is about 0. Turn both up to react to quieter sounds, both down for only louder ones: the eyes react from
  <span id="threshold">60</span> dB on, when it stands out from the noise.</small>
</fieldset>
<script>
  document.addEventListener("DOMContentLoaded", function () {
    const $ = function (id) { return document.getElementById(id); };
    const average = {};
    function show(side, d) {
      const slider = document.querySelector("input[name=" + (side === "left" ? "micLeft" : "micRight") + "]");
      const more = 20 * Math.log10(slider.value / d.sensitivity);
      average[side] = d.signal ? d.average + more : null;
      $(side + "Text").textContent = d.signal ? (d.level + more).toFixed(0) + " dB, noise " + (d.floor + more).toFixed(0) + " dB"
        : "no signal, check the wiring";
      $(side + "Bar").value = d.signal ? Math.max(0, d.level + more) : 0;
    }
    async function update() {
      try {
        const s = await (await fetch("api/sound", { cache: "no-store" })).json();
        show("left", s.left);
        show("right", s.right);
        $("threshold").textContent = s.threshold;
        const d = average.left === null || average.right === null ? null : average.left - average.right;
        $("difference").textContent = d === null ? "-" : Math.abs(d) < 0.5 ? "0 dB" : Math.abs(d).toFixed(1) + " dB, " + (d > 0 ? "left" : "right") + " is louder";
        if (s.last) {
          const side = s.last.side;
          $("lastSound").textContent = s.last.level.toFixed(0) + " dB, " + (side === undefined ? "side unknown"
            : Math.abs(side) < 0.15 ? "in the middle" : Math.round(Math.abs(side) * 100) + "% " + (side > 0 ? "left" : "right"))
            + (s.last.loud ? ", loud" : "") + ", " + Math.round(s.last.ms_ago / 1000) + " s ago";
        }
      } catch (e) {}
      setTimeout(update, 200);
    }
    update();
  });
</script>
)=====";

std::vector<web_page_t> CMicrophones::webPages() {
  if (!on) return {};
  return {
    { "sound", "Sound \xF0\x9F\x8E\xA4", [](CWebPage &page) { page.printStatic(htmlSound); } },
  };
}

void CMicrophones::printStatusHtml(Print &out) {
  if (!on) return;
  std::lock_guard<std::mutex> guard(lock);
  out.print("<fieldset><legend><strong>&#x1F3A4; Microphones</strong></legend>");
  for (uint8_t c = 0; c < 2; c++) {
    out.printf("<label>%s <kbd>", c ? "Right" : "Left");
    if (running && heard.signal[c]) {
      out.printf("%.0f dB", heard.level[c]);
    } else {
      out.print(running ? "no signal" : "not running, see the log");
    }
    out.print("</kbd></label> ");
  }
  out.print("</fieldset>");
}

void CMicrophones::statusJson(JsonObject json) {
  toJson(json["sound"].to<JsonObject>());
}
#endif
