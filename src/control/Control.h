#pragma once

#include <atomic>
#include <Loriini.h>
#include "displays/Displays.h"
#include "sets/EyeSets.h"
#include "sound/Microphones.h"

// Everything that tells the eyes what to do: the web dashboard, the Eyes page and /api/eyes, MQTT with Home
// Assistant, and sounds. It only hands requests to the displays and the eye sets.
class CControl : public CModule {

public:
  CControl(CDisplays &displays, CEyeSets &sets, CMicrophones &microphones);
  const char* getName() const override { return "Control"; }

  #ifdef LORIINI_WIFI
  void webSetup(AsyncWebServer &server) override;
  std::vector<web_page_t> webPages() override;
  void printDashboardHtml(Print &out) override;
  void statusJson(JsonObject json) override;
  #endif

  #ifdef LORIINI_MQTT
  void mqttConnected(CMqtt &mqtt) override { announce(mqtt); }
  void mqttRediscover(CMqtt &mqtt) override { announce(mqtt); }
  void mqttPublish(CMqtt &mqtt, bool due, bool force) override;
  void mqttCommand(CMqtt &mqtt, const char *command, const char *payload) override;
  void mqttEntities(std::function<void(const char *objectId)> f) override;
  #endif

private:
  CDisplays &displays;
  CEyeSets &sets;
  CMicrophones &microphones;

  // The place picked by name (Home Assistant), an index of PLACES; 0 is looking around
  std::atomic<uint8_t> place{0};
  std::atomic<uint32_t> tsPlace{0};

  // The MQTT task's
  String published;
  uint32_t announcedRevision = 0;

  void react(const sound_t &sound);
  uint8_t getPlace() const;
  bool isSleeping() const;   // Or falling asleep
  void lookAt(uint8_t place);

  #ifdef LORIINI_MQTT
  void announce(CMqtt &mqtt);
  #endif
};
