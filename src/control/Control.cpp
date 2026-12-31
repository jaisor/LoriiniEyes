#include "Control.h"

#include <esp_heap_caps.h>
#include <esp_random.h>

#define LOOK_MS_MAX (60 * 60 * 1000)

// Places to look at by name, as seen by the device: its left is the viewer's right
static const struct { const char *name; float x, y; } PLACES[] = {
  { "Around", 0, 0 }, { "Ahead", 0, 0 }, { "Left", 1, 0 }, { "Right", -1, 0 }, { "Up", 0, -1 }, { "Down", 0, 1 },
};
#define PLACE_COUNT (sizeof(PLACES) / sizeof(PLACES[0]))

CControl::CControl(CDisplays &displays, CEyeSets &sets, CMicrophones &microphones)
    : displays(displays), sets(sets), microphones(microphones) {
  microphones.onSound([this](const sound_t &sound) { react(sound); });
  microphones.onLevel([this](float db) { this->displays.hear(db); });
}

static float randomIn(float lo, float hi) { return lo + (esp_random() >> 8) / 16777216.0f * (hi - lo); }

// In the microphones' task
void CControl::react(const sound_t &sound) {
  if (!microphones.isReacting()) return;
  eye_request_t r = { sound.loud ? EyeAction::STARTLE : EyeAction::GLANCE };
  r.x = sound.located ? sound.side : 0;
  r.y = randomIn(-0.15f, 0.15f);
  r.ms = sound.loud ? 1600 : (uint32_t)randomIn(900, 2200);
  r.sound = true;
  displays.ask(r);
}

void CControl::lookAt(uint8_t index) {
  eye_request_t r = { index ? EyeAction::LOOK : EyeAction::IDLE, PLACES[index].x, PLACES[index].y };
  if (!displays.ask(r)) return;
  tsPlace = millis();
  place = index;
}

// Something else may have taken over since. The displays need a moment to take a request.
uint8_t CControl::getPlace() const {
  return displays.isSteered() || millis() - tsPlace < 500 ? place.load() : 0;
}

static const char* sleepName(SleepStage stage) {
  switch (stage) {
    case SleepStage::DROWSY: return "falling asleep";
    case SleepStage::ASLEEP: return "asleep";
    case SleepStage::WAKING: return "waking up";
    default: return "awake";
  }
}

bool CControl::isSleeping() const {
  const SleepStage stage = displays.getSleepStage();
  return stage == SleepStage::DROWSY || stage == SleepStage::ASLEEP;
}

// Numbers from outside: NaN isn't one
static bool isPosition(float v) { return v >= -1 && v <= 1; }

// Web --------------------------------------------------------------------------------------------------
#ifdef LORIINI_WIFI
#include <ESPAsyncWebServer.h>

static void answer(AsyncWebServerRequest *request, const char *problem) {
  request->send(problem ? 400 : 200, "text/plain; charset=UTF-8", problem ? problem : "OK");
}

static void answerJson(AsyncWebServerRequest *request, const JsonDocument &json) {
  CWebPage page;   // In pieces: the catalog can be long
  serializeJson(json, page);
  page.send(request, "application/json; charset=UTF-8", 200, false);
}

// What the Eyes page packs an uploaded zip with, from tools/eye-preview/. In flash, with a zero at the end.
extern const char EYE_JS[] asm("_binary_tools_eye_preview_eye_js_start");
extern const char PACK_JS[] asm("_binary_tools_eye_preview_pack_js_start");

static void sendScript(AsyncWebServerRequest *request, const char *script) {
  AsyncWebServerResponse *response = request->beginResponse(200, "text/javascript; charset=UTF-8", (const uint8_t*)script,
    strlen(script));
  response->addHeader("Cache-Control", "no-cache");   // The two belong together, also after an update
  request->send(response);
}

static bool readNumber(AsyncWebServerRequest *request, const char *name, float &value) {
  if (!request->hasArg(name)) return false;
  const String text = request->arg(name);
  char *end;
  value = strtof(text.c_str(), &end);
  return text.length() && !*end;
}

void CControl::webSetup(AsyncWebServer &server) {
  auto on = [&server](const char *path, WebRequestMethodComposite method, ArRequestHandlerFunction f) {
    server.on(AsyncURIMatcher::exact(path), method, f);
  };
  auto ask = [this](AsyncWebServerRequest *request, const eye_request_t &r) {
    answer(request, displays.ask(r) ? nullptr : "busy, or the displays aren't running");
  };

  on("/api/eyes/look", HTTP_POST, [this, ask](AsyncWebServerRequest *request) {
    eye_request_t r = { EyeAction::LOOK };
    float ms = 5000;
    if (!readNumber(request, "x", r.x) || !readNumber(request, "y", r.y) || !isPosition(r.x) || !isPosition(r.y)
      || (request->hasArg("near") && (!readNumber(request, "near", r.near) || !(r.near >= 0 && r.near <= 1)))
      || (request->hasArg("ms") && (!readNumber(request, "ms", ms) || !(ms >= 0 && ms <= LOOK_MS_MAX)))) {
      answer(request, "x and y are needed, from -1 to 1; near is from 0 to 1, and ms up to an hour");
      return;
    }
    r.ms = ms;
    place = 0;
    ask(request, r);
  });
  on("/api/eyes/idle", HTTP_POST, [this](AsyncWebServerRequest *request) {
    lookAt(0);
    answer(request, nullptr);
  });
  on("/api/eyes/blink", HTTP_POST, [ask](AsyncWebServerRequest *request) {
    eye_request_t r = { EyeAction::BLINK };
    r.slow = request->arg("slow") == "1";
    ask(request, r);
  });
  on("/api/eyes/wink", HTTP_POST, [ask](AsyncWebServerRequest *request) {
    const String eye = request->arg("eye");
    if (eye != "left" && eye != "right") {
      answer(request, "eye is needed: left or right, the device's own");
      return;
    }
    ask(request, { eye == "left" ? EyeAction::WINK_LEFT : EyeAction::WINK_RIGHT });
  });
  on("/api/eyes/startle", HTTP_POST, [ask](AsyncWebServerRequest *request) {
    eye_request_t r = { EyeAction::STARTLE };
    r.ms = 1600;
    ask(request, r);
  });
  on("/api/eyes/sleep", HTTP_POST, [ask](AsyncWebServerRequest *request) { ask(request, { EyeAction::SLEEP }); });
  on("/api/eyes/wake", HTTP_POST, [ask](AsyncWebServerRequest *request) { ask(request, { EyeAction::WAKE }); });

  // Eye sets
  on("/api/eyes/sets/select", HTTP_POST, [this](AsyncWebServerRequest *request) {
    answer(request, sets.select(request->arg("id").c_str()));
  });
  on("/api/eyes/sets/delete", HTTP_POST, [this](AsyncWebServerRequest *request) {
    answer(request, sets.remove(request->arg("id").c_str()));
  });
  on("/api/eyes/sets", HTTP_GET, [this](AsyncWebServerRequest *request) {
    JsonDocument json;
    sets.setsJson(json.to<JsonObject>());
    answerJson(request, json);
  });
  // The file is the body. It's kept in PSRAM until it's complete and checked; the request frees it otherwise.
  server.on(AsyncURIMatcher::exact("/api/eyes/sets"), HTTP_POST, [this](AsyncWebServerRequest *request) {
    uint8_t *file = (uint8_t*)request->_tempObject;
    if (!file) {
      answer(request, request->contentLength() > EYE_FILE_MAX ? "too large for an eye set" : "no file, or no memory for it");
      return;
    }
    request->_tempObject = nullptr;
    answer(request, sets.add(request->arg("id").c_str(), file, request->contentLength()));
  }, nullptr, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
    if (!index && !request->_tempObject && total <= EYE_FILE_MAX) {
      request->_tempObject = heap_caps_malloc(total, MALLOC_CAP_SPIRAM);
    }
    if (request->_tempObject && index + len <= total) memcpy((uint8_t*)request->_tempObject + index, data, len);
  });

  on("/api/eyes/eye.js", HTTP_GET, [](AsyncWebServerRequest *request) { sendScript(request, EYE_JS); });
  on("/api/eyes/pack.js", HTTP_GET, [](AsyncWebServerRequest *request) { sendScript(request, PACK_JS); });

  on("/api/eyes/catalog/install", HTTP_POST, [this](AsyncWebServerRequest *request) {
    answer(request, sets.install(request->arg("id").c_str()));
  });
  on("/api/eyes/catalog", HTTP_POST, [this](AsyncWebServerRequest *request) { answer(request, sets.fetchCatalog()); });
  on("/api/eyes/catalog", HTTP_GET, [this](AsyncWebServerRequest *request) {
    JsonDocument json;
    sets.catalogJson(json.to<JsonObject>());
    answerJson(request, json);
  });
}

void CControl::statusJson(JsonObject json) {
  JsonObject eyes = json["eyes"].to<JsonObject>();
  eyes["set"] = sets.getActive();
  eyes["steered"] = displays.isSteered();
  eyes["look"] = PLACES[getPlace()].name;
  eyes["sleep"] = sleepName(displays.getSleepStage());
}

// Two eyes to point at. The buttons are where the viewer sees the eyes: the device's left is on the right.
static const char htmlDashboard[] PROGMEM = R"=====(
      <h3>Eyes</h3>
      <style>
        #pad { display: flex; justify-content: center; gap: 4%; padding: 1rem; touch-action: none; cursor: crosshair; user-select: none; }
        #pad div { position: relative; width: 38%; max-width: 11rem; aspect-ratio: 1; border-radius: 50%; background: #dfe6ea; overflow: hidden; }
        #pad i { position: absolute; width: 36%; height: 36%; left: 32%; top: 32%; border-radius: 50%; background: #0b1a2b; border: .5rem solid #3f8fc4; box-sizing: border-box; }
      </style>
      <fieldset>
        <div id="pad"><div><i></i></div><div><i></i></div></div>
        <div role="group">
          <button type="button" data-ask="wink?eye=right">Wink right</button>
          <button type="button" data-ask="blink">Blink</button>
          <button type="button" data-ask="wink?eye=left">Wink left</button>
        </div>
        <div role="group">
          <button type="button" class="secondary" data-ask="sleep">Fall asleep</button>
          <button type="button" class="secondary" data-ask="wake">Wake up</button>
        </div>
        <small>Point at where the eyes should look; they go back to looking around after a few seconds. Left and right
        are the device's own.</small>
      </fieldset>
      <script>
        document.addEventListener("DOMContentLoaded", function () {
          const pad = document.getElementById("pad"), pupils = pad.querySelectorAll("i");
          const ask = function (what) { return fetch("api/eyes/" + what, { method: "POST" }).catch(function () {}); };
          document.querySelectorAll("[data-ask]").forEach(function (b) { b.onclick = function () { ask(b.dataset.ask); }; });
          let want = null, sending = false, back = 0;
          async function send() {   // One at a time, and only the latest
            if (sending) return;
            sending = true;
            while (want) {
              const w = want;
              want = null;
              await ask("look?x=" + w.x.toFixed(2) + "&y=" + w.y.toFixed(2) + "&ms=5000");
              await new Promise(function (done) { setTimeout(done, 80); });
            }
            sending = false;
          }
          function show(x, y) {
            pupils.forEach(function (p) { p.style.left = 32 + x * 22 + "%"; p.style.top = 32 + y * 22 + "%"; });
          }
          function point(e) {
            const box = pad.getBoundingClientRect(), limit = function (v) { return Math.max(-1, Math.min(1, v)); };
            want = { x: limit(((e.clientX - box.left) / box.width * 2 - 1) * 1.2), y: limit(((e.clientY - box.top) / box.height * 2 - 1) * 1.2) };
            show(want.x, want.y);
            clearTimeout(back);
            back = setTimeout(function () { show(0, 0); }, 5000);
            send();
          }
          pad.onpointerdown = function (e) { pad.setPointerCapture(e.pointerId); point(e); };
          pad.onpointermove = function (e) { if (e.buttons) point(e); };
        });
      </script>
)=====";

void CControl::printDashboardHtml(Print &out) {
  out.print(htmlDashboard);
}

// Names come from files and from the catalog: they only go in as text
static const char htmlEyes[] PROGMEM = R"=====(
<fieldset>
  <legend><strong>Eye set</strong></legend>
  <select id="set" aria-label="Eye set"></select>
  <p><small id="setsState"></small></p>
  <div role="group">
    <button type="button" class="secondary" id="delete" hidden>Delete this set</button>
    <button type="button" class="secondary" id="upload">Upload a set</button>
    <button type="button" class="secondary" id="more">Get more eye sets</button>
  </div>
  <small>Upload a zip with a set's artwork and its eye.json: it becomes the <b>custom</b> set, in place of the one before.
  A packed .eye file is added under its own name.</small>
  <input type="file" id="file" accept=".zip,.eye" hidden>
  <div id="catalog"></div>
</fieldset>
<script>
  document.addEventListener("DOMContentLoaded", function () {
    const $ = function (id) { return document.getElementById(id); };
    const make = function (tag, parent, text) {
      const e = document.createElement(tag);
      if (text) e.textContent = text;
      parent.appendChild(e);
      return e;
    };
    let ids = [], catalog = false, timer = 0;

    async function post(path, body) {
      const r = await fetch("api/eyes/" + path, { method: "POST", body: body, headers: body ? { "Content-Type": "application/octet-stream" } : {} });
      if (!r.ok) alert(await r.text());
      update();
      return r.ok;
    }
    function button(parent, text, action, more) {
      const b = make("button", parent, text);
      b.type = "button";
      b.style.cssText = "width:auto;margin:0 0 0 .5rem;padding:.25rem .75rem;" + (more || "");
      b.onclick = action;
      return b;
    }
    function row(parent, title, detail) {
      const r = make("div", parent);
      r.style.cssText = "display:flex;align-items:center;margin-bottom:.75rem";
      const t = make("div", r);
      t.style.flex = "1";
      make("b", t, title);
      make("br", t);
      make("small", t, detail);
      return r;
    }
    const size = function (s) { return s ? Math.round(s / 1024) + " KB" : ""; };
    const join = function (parts) { return parts.filter(Boolean).join(", "); };

    async function update() {
      clearTimeout(timer);
      let s;
      try { s = await (await fetch("api/eyes/sets", { cache: "no-store" })).json(); } catch (e) { timer = setTimeout(update, 2000); return; }
      ids = s.sets.map(function (x) { return x.id; });
      $("set").replaceChildren();
      s.sets.forEach(function (x) {
        make("option", $("set"), x.built_in ? x.name : join([x.name, x.id])).value = x.id;
      });
      $("set").value = ids.includes(s.selected) ? s.selected : s.active;
      $("delete").hidden = !s.sets.some(function (x) { return x.id === $("set").value && !x.built_in; });
      $("setsState").textContent = s.busy ? s.busy + (s.progress ? " " + s.progress + "%" : "") + " ..."
        : join([s.problem, Math.floor(s.free_kb / 1024 * 10) / 10 + " MB free"]);
      if (s.busy || (s.selected !== s.active && !s.problem)) timer = setTimeout(update, 600);
      else if (catalog && !s.problem) showCatalog();
    }
    async function showCatalog() {
      const c = await (await fetch("api/eyes/catalog", { cache: "no-store" })).json();
      $("catalog").replaceChildren();
      if (!c.base) return;
      make("hr", $("catalog"));
      if (!c.sets.length) make("p", $("catalog"), "The catalog is empty");
      c.sets.forEach(function (x) {
        const r = row($("catalog"), x.name || x.id, join([x.author, x.license, size(x.size)]));
        if (x.preview) {
          const p = document.createElement("img");
          p.src = c.base + x.preview;
          p.alt = "";
          p.style.cssText = "width:4.5rem;margin-right:1rem";
          r.prepend(p);
        }
        if (x.format > c.format) make("small", r, "needs a newer firmware");
        else button(r, ids.includes(x.id) ? "Install again" : "Install", function () { post("catalog/install?id=" + x.id); });
      });
    }
    $("set").onchange = function () { post("sets/select?id=" + this.value); };
    $("delete").onclick = function () {
      const o = $("set").selectedOptions[0];
      if (confirm("Delete " + o.text + "?")) post("sets/delete?id=" + o.value);
    };
    $("more").onclick = function () { catalog = true; post("catalog"); };
    $("upload").onclick = function () { $("file").click(); };
    $("file").onchange = async function () {
      const f = this.files[0];
      if (!f) return;
      let id = f.name.replace(/\.eye$/i, "").toLowerCase().replace(/[^a-z0-9_-]+/g, "-").slice(0, 31), body = f;
      $("setsState").textContent = "Uploading " + f.name + " ...";
      try {
        if (/\.zip$/i.test(f.name)) {   // Artwork: packed here, as the device can't read pictures
          const pack = await import("./api/eyes/pack.js");
          body = await pack.zipToEye(new Uint8Array(await f.arrayBuffer()));
          id = "custom";
        }
        await post("sets?id=" + encodeURIComponent(id), body);
      } catch (e) {
        alert("Can't use " + f.name + ": " + e.message);
        update();
      }
      this.value = "";
    };
    update();

    const quiet = document.querySelector("input[name=sleepQuietness]");
    function showQuiet() {   // As sleep_habits_t::isTooLoud()
      $("sleepQuietness_value").textContent = +quiet.value ? "Sounds from " + Math.ceil(90 - quiet.value / 2) + " dB keep them awake" : "Off";
    }
    quiet.addEventListener("input", showQuiet);
    showQuiet();
  });
</script>
)=====";

// The settings that need them. Hidden rather than left out: the form still sends them, and a switch that's missing
// would count as off.
static const char htmlNoMicrophones[] PROGMEM = R"=====(
<style>
  label:has([name=sleepQuietness]), label:has([name=sleepWakeDb]),
  label:has([name=sleepWake]), label:has([name=sleepWake]) + small { display: none; }
</style>
)=====";

std::vector<web_page_t> CControl::webPages() {
  return {
    { "eyes", "Eyes \xF0\x9F\x91\x80", [this](CWebPage &page) {
      page.printStatic(htmlEyes);
      if (!microphones.isOn()) page.printStatic(htmlNoMicrophones);
    } },
  };
}
#endif

// MQTT -------------------------------------------------------------------------------------------------
// <base>/eyes is the state. Settings are changed through the base's <base>/config, the rest is a command.
#ifdef LORIINI_MQTT

void CControl::mqttPublish(CMqtt &mqtt, bool due, bool force) {
  if (sets.getRevision() != announcedRevision) announce(mqtt);   // The list of sets is part of it
  JsonDocument json;
  json["look"] = PLACES[getPlace()].name;
  json["eye_set"] = sets.getActive();
  json["sleep"] = isSleeping() ? "ON" : "OFF";
  json["brightness"] = displays.getBrightness();
  if (microphones.isOn()) json["react_to_sound"] = microphones.isReacting() ? "ON" : "OFF";
  String state;
  serializeJson(json, state);
  if (!force && state == published) return;
  if (mqtt.publish(mqtt.topic("eyes"), state.c_str())) published = state;
}

void CControl::mqttCommand(CMqtt &mqtt, const char *command, const char *payload) {
  eye_request_t r = {};
  if (!strcmp(command, "blink")) {
    r.action = EyeAction::BLINK;
    r.slow = !strcmp(payload, "slow");
  } else if (!strcmp(command, "wink") && (!strcmp(payload, "left") || !strcmp(payload, "right"))) {
    r.action = !strcmp(payload, "left") ? EyeAction::WINK_LEFT : EyeAction::WINK_RIGHT;
  } else if (!strcmp(command, "sleep") && (!strcmp(payload, "ON") || !strcmp(payload, "OFF"))) {
    r.action = !strcmp(payload, "ON") ? EyeAction::SLEEP : EyeAction::WAKE;
  } else if (!strcmp(command, "look")) {
    for (uint8_t i = 0; i < PLACE_COUNT; i++) {
      if (!strcasecmp(payload, PLACES[i].name)) {
        lookAt(i);
        return;
      }
    }
    JsonDocument json;
    if (deserializeJson(json, payload) || !json["x"].is<float>() || !json["y"].is<float>()) {
      Log.warningln("Command look: neither a place nor JSON with x and y");
      return;
    }
    r.action = EyeAction::LOOK;
    r.x = json["x"];
    r.y = json["y"];
    r.near = json["near"] | 0.0f;
    r.ms = min<uint32_t>(json["ms"] | 5000u, LOOK_MS_MAX);
    if (!isPosition(r.x) || !isPosition(r.y)) {
      Log.warningln("Command look: x and y are from -1 to 1");
      return;
    }
    place = 0;
  } else {
    Log.warningln("Unknown command '%s'", command);
    return;
  }
  displays.ask(r);
}

void CControl::mqttEntities(std::function<void(const char *objectId)> f) {
  for (const char *id : { "button/blink", "button/wink_left", "button/wink_right", "select/look", "switch/sleep",
      "select/eye_set", "number/brightness" }) f(id);
  if (microphones.isOn()) f("switch/react_to_sound");
}

void CControl::announce(CMqtt &mqtt) {
  announcedRevision = sets.getRevision();
  if (!mqtt.discoveryEnabled()) return;
  const String state = mqtt.topic("eyes"), config = mqtt.topic("config");

  auto button = [&](const char *id, const char *name, const char *command, const char *payload, const char *icon) {
    JsonDocument doc;
    doc["command_topic"] = mqtt.topic("command/") + command;
    doc["payload_press"] = payload;
    doc["icon"] = icon;
    mqtt.publishDiscovery("button", id, name, doc);
  };
  button("blink", "Blink", "blink", "normal", "mdi:eye-off-outline");
  button("wink_left", "Wink left", "wink", "left", "mdi:emoticon-wink-outline");
  button("wink_right", "Wink right", "wink", "right", "mdi:emoticon-wink-outline");

  {
    JsonDocument doc;
    doc["command_topic"] = mqtt.topic("command/look");
    doc["state_topic"] = state;
    doc["value_template"] = "{{ value_json.look }}";
    for (const auto &p : PLACES) doc["options"].add(p.name);
    doc["icon"] = "mdi:eye-arrow-right-outline";
    mqtt.publishDiscovery("select", "look", "Look", doc);
  }
  {
    JsonDocument doc;
    doc["command_topic"] = mqtt.topic("command/sleep");
    doc["state_topic"] = state;
    doc["value_template"] = "{{ value_json.sleep }}";
    doc["icon"] = "mdi:sleep";
    mqtt.publishDiscovery("switch", "sleep", "Sleep", doc);
  }
  {
    JsonDocument doc;
    doc["command_topic"] = config;
    doc["command_template"] = "{{ {'eyeSet': value} | tojson }}";
    doc["state_topic"] = state;
    doc["value_template"] = "{{ value_json.eye_set }}";
    for (const String &id : sets.getIds()) doc["options"].add(id);
    doc["icon"] = "mdi:eye-settings-outline";
    doc["entity_category"] = "config";
    mqtt.publishDiscovery("select", "eye_set", "Eye set", doc);
  }
  {
    JsonDocument doc;
    doc["command_topic"] = config;
    doc["command_template"] = "{{ {'eyeBright': value | int} | tojson }}";
    doc["state_topic"] = state;
    doc["value_template"] = "{{ value_json.brightness }}";
    doc["min"] = 5;
    doc["max"] = 100;
    doc["unit_of_measurement"] = "%";
    doc["icon"] = "mdi:brightness-6";
    doc["entity_category"] = "config";
    mqtt.publishDiscovery("number", "brightness", "Brightness", doc);
  }
  if (microphones.isOn()) {
    JsonDocument doc;
    doc["command_topic"] = config;
    doc["payload_on"] = "{\"soundReact\":true}";
    doc["payload_off"] = "{\"soundReact\":false}";
    doc["state_topic"] = state;
    doc["value_template"] = "{{ value_json.react_to_sound }}";
    doc["state_on"] = "ON";
    doc["state_off"] = "OFF";
    doc["icon"] = "mdi:ear-hearing";
    doc["entity_category"] = "config";
    mqtt.publishDiscovery("switch", "react_to_sound", "React to sound", doc);
  }
}
#endif
