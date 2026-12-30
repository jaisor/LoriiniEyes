#include "EyeSets.h"

#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <mbedtls/sha256.h>
#include "Download.h"

#define FOLDER "/sets"
#define TASK_STACK 8192           // A download takes about 4 KB
#define TASK_PRIORITY 1
#define WRITE_BYTES 4096
#define SPARE_BYTES (64 * 1024)   // LittleFS needs room for its own

#define CATALOG_URL "https://jaisor.github.io/LoriiniEyeSets/catalog.json"
#define CATALOG_VERSION 1
#define CATALOG_BYTES_MAX (64 * 1024)
#define OFFERS_MAX 100

static String pathOf(const char *id, const char *ending = ".eye") {
  return String(FOLDER "/") + id + ending;
}

bool CEyeSets::isValidId(const char *id) {
  const size_t length = strlen(id);
  if (!length || length >= EYE_SET_ID_SIZE) return false;
  for (const char *c = id; *c; c++) {
    if (!(*c >= 'a' && *c <= 'z') && !(*c >= '0' && *c <= '9') && *c != '-' && *c != '_') return false;
  }
  return true;
}

void CEyeSets::addSettings(CSettings &settings) {
  settings.addText("eyeSet", "Eye set", selected, sizeof(selected), EYE_SET_DEFAULT, nullptr, 1,
    [](const char *value, String &error) {
      if (isValidId(value)) return true;
      error = "an eye set's id has only a-z, 0-9, - and _";
      return false;
    }).hidden();   // The page has a list to pick from
  settings.page("eyes");
  settings.group("Eye sets online");
  settings.addText("eyeCatalog", "Catalog address", catalogUrl, sizeof(catalogUrl), CATALOG_URL,
    "Where Get more eye sets looks, https only", 0, [](const char *value, String &error) {
      if (!*value) return true;
      #ifndef DOWNLOAD_ALLOW_HTTP
      if (strncmp(value, "https://", 8)) {
        error = "the address has to start with https://";
        return false;
      }
      #endif
      for (const char *c = value; *c; c++) {
        if (*c <= ' ' || *c > '~' || strchr("\"'<>\\?#", *c)) {
          error = "the address has characters that don't belong there";
          return false;
        }
      }
      return true;
    });
}

void CEyeSets::begin(CDevice &device) {
  jobs = xQueueCreate(6, sizeof(job_t));
  if (!jobs || xTaskCreatePinnedToCore([](void *self) { ((CEyeSets*)self)->run(); }, "eye_sets", TASK_STACK, this,
      TASK_PRIORITY, nullptr, 1) != pdPASS) {
    Log.errorln("Eye sets: starting the task failed");
    jobs = nullptr;
    displays.showSet(nullptr);
  }
}

// The selection is a setting, so it can change in several ways: the page, MQTT, an import
void CEyeSets::loop() {
  if (!jobs || !strcmp(asked, selected)) return;
  char now[EYE_SET_ID_SIZE];
  strlcpy(now, selected, sizeof(now));
  if (!enqueue(makeJob(Job::LOAD, now))) strlcpy(asked, now, sizeof(asked));
}

const char* CEyeSets::resolve(const char *id) {
  return strcmp(id, EYE_SET_BUILT_IN) ? id : EYE_SET_DEFAULT;
}

CEyeSets::job_t CEyeSets::makeJob(Job job, const char *id) {
  job_t j = {};
  j.job = job;
  strlcpy(j.id, resolve(id), sizeof(j.id));
  return j;
}

const char* CEyeSets::enqueue(const job_t &job) {
  return jobs && xQueueSend(jobs, &job, 0) == pdTRUE ? nullptr : "busy, try again in a moment";
}

// Asked for by others ---------------------------------------------------------------------------------

String CEyeSets::getActive() {
  std::lock_guard<std::mutex> guard(lock);
  return active;
}

std::vector<String> CEyeSets::getIds() {
  std::vector<String> ids;
  std::lock_guard<std::mutex> guard(lock);
  for (const set_t &s : sets) ids.push_back(s.id);
  return ids;
}

void CEyeSets::setsJson(JsonObject json) {
  std::lock_guard<std::mutex> guard(lock);
  json["active"] = active;
  json["selected"] = resolve(selected);   // Not active yet, or it failed
  json["busy"] = busy;
  json["progress"] = progress.load();
  json["problem"] = problem;
  json["free_kb"] = freeBytes / 1024;
  JsonArray list = json["sets"].to<JsonArray>();
  for (const set_t &s : sets) {
    JsonObject o = list.add<JsonObject>();
    o["id"] = s.id;
    o["name"] = s.name;
    o["author"] = s.author;
    o["built_in"] = s.builtIn;
    if (!s.builtIn) o["size"] = s.size;   // Of the space for sets
  }
}

void CEyeSets::catalogJson(JsonObject json) {
  std::lock_guard<std::mutex> guard(lock);
  json["base"] = offersBase;
  json["format"] = EYE_FORMAT;
  JsonArray list = json["sets"].to<JsonArray>();
  for (const offer_t &offer : offers) {
    JsonObject o = list.add<JsonObject>();
    o["id"] = offer.id;
    o["name"] = offer.name;
    o["author"] = offer.author;
    o["license"] = offer.license;
    o["preview"] = offer.preview;
    o["size"] = offer.size;
    o["format"] = offer.format;
  }
}

bool CEyeSets::isKnown(const char *id) {
  std::lock_guard<std::mutex> guard(lock);
  for (const set_t &s : sets) {
    if (s.id == id) return true;
  }
  return false;
}

bool CEyeSets::isStored(const char *id) {
  std::lock_guard<std::mutex> guard(lock);
  for (const set_t &s : sets) {
    if (s.id == id) return !s.builtIn;
  }
  return false;
}

const char* CEyeSets::select(const char *id) {
  id = resolve(id);
  if (!isKnown(id)) return "there is no such eye set";
  {
    std::lock_guard<std::mutex> guard(lock);
    problem = "";   // An earlier job's
  }
  if (!strcmp(selected, id)) return enqueue(makeJob(Job::LOAD, id));   // Again, as it may have failed
  strlcpy(selected, id, sizeof(selected));   // loop() sees it
  CONFIG_save();
  return nullptr;
}

const char* CEyeSets::add(const char *id, uint8_t *file, size_t size) {
  const char *problem = !isValidId(id) || !strcmp(id, EYE_SET_BUILT_IN) ? "the name isn't valid" : CEyeSet::check(file, size);
  if (!problem) {
    job_t job = makeJob(Job::STORE, id);
    job.file = file;
    job.size = size;
    problem = enqueue(job);
  }
  if (problem) heap_caps_free(file);
  return problem;
}

const char* CEyeSets::remove(const char *id) {
  if (!isKnown(id)) return "there is no such eye set";
  return isStored(id) ? enqueue(makeJob(Job::REMOVE, id)) : "a built-in eye set can't be deleted";
}

const char* CEyeSets::fetchCatalog() {
  return *catalogUrl ? enqueue(makeJob(Job::CATALOG)) : "no catalog address is set";
}

const char* CEyeSets::install(const char *id) {
  return isValidId(id) ? enqueue(makeJob(Job::INSTALL, id)) : "there is no such eye set";
}

// The task --------------------------------------------------------------------------------------------

void CEyeSets::run() {
  scan();   // The built-in ones: mounting can take a while, when it formats
  mount();
  scan();
  // The settings are loaded, and loop() hasn't run yet: the first set to show
  job_t job = makeJob(Job::LOAD, selected);
  for (;;) {
    static const char * const DOING[] = { "Loading", "Saving", "Deleting", "Getting the catalog", "Downloading" };
    {
      std::lock_guard<std::mutex> guard(lock);
      busy = String(DOING[(uint8_t)job.job]) + (job.id[0] ? String(" ") + job.id : String());
    }
    progress = 0;
    const String result = runJob(job);
    heap_caps_free(job.file);
    if (result.length()) Log.warningln("Eye sets: %s", result.c_str());
    {
      std::lock_guard<std::mutex> guard(lock);
      problem = result;
      busy = "";
    }
    xQueueReceive(jobs, &job, portMAX_DELAY);
  }
}

String CEyeSets::runJob(const job_t &job) {
  const char *failed = nullptr;
  switch (job.job) {
    case Job::LOAD:
      if (getActive() != job.id) failed = load(job.id);
      if (failed && !getActive().length()) loadBuiltIn(BUILT_IN[0]);   // At startup: rather that than nothing
      break;
    case Job::STORE:
      failed = store(job.id, job.file, job.size);
      break;
    case Job::REMOVE:
      failed = removeFile(job.id);
      break;
    case Job::CATALOG:
      failed = readCatalog();
      break;
    case Job::INSTALL:
      failed = installOffer(job.id);
      break;
  }
  if (!failed) return String();
  return (job.id[0] ? String(job.id) : String("Catalog")) + ": " + failed;
}

void CEyeSets::mount() {
  mounted = LittleFS.begin(false);
  if (!mounted) {
    Log.noticeln("Eye sets: formatting the file system");
    mounted = LittleFS.begin(true);
  }
  if (mounted && !LittleFS.exists(FOLDER)) LittleFS.mkdir(FOLDER);
  if (!mounted) Log.errorln("Eye sets: no file system, only the built-in sets");
}

void CEyeSets::scan() {
  std::vector<set_t> found;
  std::vector<String> leftovers;
  size_t space = 0;
  if (mounted) {
    File folder = LittleFS.open(FOLDER);
    for (File f = folder.openNextFile(); f; f = folder.openNextFile()) {
      const String name = f.name();
      eye_header_t h;
      if (!name.endsWith(".eye")) {
        leftovers.push_back(f.path());   // Being written when the power went
        continue;
      }
      const String id = name.substring(0, name.length() - 4);
      if (!isValidId(id.c_str()) || f.read((uint8_t*)&h, sizeof(h)) != sizeof(h)) continue;
      found.push_back({ id, String(h.name, strnlen(h.name, sizeof(h.name))),
        String(h.author, strnlen(h.author, sizeof(h.author))), (uint32_t)f.size(), false });
    }
    folder.close();
    for (const String &path : leftovers) LittleFS.remove(path);
    space = LittleFS.totalBytes() - LittleFS.usedBytes();
    space = space > SPARE_BYTES ? space - SPARE_BYTES : 0;
  }
  std::sort(found.begin(), found.end(), [](const set_t &a, const set_t &b) { return strcmp(a.id.c_str(), b.id.c_str()) < 0; });
  std::vector<set_t> all;
  for (size_t i = 0; i < BUILT_IN_COUNT; i++) {
    const char *id = BUILT_IN[i].id;
    if (std::any_of(found.begin(), found.end(), [id](const set_t &s) { return s.id == id; })) continue;
    const eye_header_t h = BUILT_IN[i].header();
    all.push_back({ id, String(h.name, strnlen(h.name, sizeof(h.name))),
      String(h.author, strnlen(h.author, sizeof(h.author))), 0, true });
  }
  all.insert(all.end(), found.begin(), found.end());
  std::lock_guard<std::mutex> guard(lock);
  sets = std::move(all);
  freeBytes = space;
  revision++;
}

const char* CEyeSets::load(const char *id) {
  if (!isStored(id)) {
    const built_in_t *builtIn = BUILT_IN_find(id);
    return builtIn ? loadBuiltIn(*builtIn) : "there is no such eye set";
  }
  CEyeSet *set = new CEyeSet();
  const char *failed = nullptr;
  File f = LittleFS.open(pathOf(id));
  const size_t size = f ? f.size() : 0;
  uint8_t *file = nullptr;
  if (!f) {
    failed = "can't be opened";
  } else if (size > EYE_FILE_MAX) {
    failed = "wrong size";
  } else if (!(file = (uint8_t*)heap_caps_malloc(size, MALLOC_CAP_SPIRAM))) {
    failed = "not enough memory";
  } else if (f.read(file, size) != size) {
    heap_caps_free(file);
    failed = "can't be read";
  } else {
    failed = set->adopt(file, size);
  }
  return show(id, set, failed);
}

const char* CEyeSets::loadBuiltIn(const built_in_t &builtIn) {
  CEyeSet *set = new CEyeSet();
  const char *failed = show(builtIn.id, set, builtIn.load(*set));
  if (failed && !getActive().length()) displays.showSet(nullptr);
  return failed;
}

// The set that shows stays until the new one is ready
const char* CEyeSets::show(const char *id, CEyeSet *set, const char *failed) {
  if (failed) {
    delete set;
    return failed;
  }
  Log.infoln("Eye set '%s': %s", id, set->getName().c_str());
  displays.showSet(set);
  std::lock_guard<std::mutex> guard(lock);
  active = id;
  revision++;
  return nullptr;
}

// Under another name until it's complete, so a set is never half there. The file has been checked.
const char* CEyeSets::store(const char *id, const uint8_t *file, size_t size) {
  if (!mounted) return "no file system";
  {
    std::lock_guard<std::mutex> guard(lock);
    if (size > freeBytes) return "not enough space, delete another one first";
  }
  const String temporary = pathOf(id, ".tmp");
  File f = LittleFS.open(temporary, "w");
  size_t written = 0;
  while (f && written < size) {
    const size_t part = min<size_t>(size - written, WRITE_BYTES);
    if (f.write(file + written, part) != part) break;
    written += part;
    progress = written * 100 / size;
    vTaskDelay(1);   // Writing stops everything else that isn't in RAM
  }
  if (f) f.close();
  const bool ok = written == size && LittleFS.rename(temporary, pathOf(id));
  if (!ok) LittleFS.remove(temporary);
  scan();
  if (!ok) return "writing it failed";
  // Selected: show it, or its new version
  return !strcmp(resolve(selected), id) ? load(id) : nullptr;
}

const char* CEyeSets::removeFile(const char *id) {
  const bool ok = mounted && LittleFS.remove(pathOf(id));
  scan();
  if (!ok) return "can't be deleted";
  // Next is the built-in one it took the place of, or else the default
  const char *next = isKnown(id) ? id : EYE_SET_DEFAULT;
  if (strcmp(next, id) && !strcmp(selected, id)) {
    strlcpy(selected, next, sizeof(selected));
    CONFIG_save();
  }
  return getActive() == id ? load(next) : nullptr;
}

// The catalog -----------------------------------------------------------------------------------------

// A file next to the catalog: no folders, no other server
static bool isPlainFile(const String &name) {
  if (!name.length() || name.length() > 64 || name[0] == '.') return false;
  for (size_t i = 0; i < name.length(); i++) {
    if (!isalnum((unsigned char)name[i]) && !strchr("._-", name[i])) return false;
  }
  return true;
}

static bool readHex(const char *hex, uint8_t *out, size_t bytes) {
  if (strlen(hex) != 2 * bytes) return false;
  for (size_t i = 0; i < 2 * bytes; i++) {
    if (!isxdigit((unsigned char)hex[i])) return false;
    const uint8_t digit = isdigit((unsigned char)hex[i]) ? hex[i] - '0' : tolower(hex[i]) - 'a' + 10;
    out[i / 2] = i % 2 ? out[i / 2] | digit : digit << 4;
  }
  return true;
}

const char* CEyeSets::readCatalog() {
  const String url = catalogUrl;
  uint8_t *data;
  size_t size;
  std::vector<offer_t> found;
  const char *failed = DOWNLOAD_get(url, CATALOG_BYTES_MAX, data, size);
  if (!failed) failed = parseCatalog(data, size, found);
  heap_caps_free(data);
  if (failed) return failed;
  Log.infoln("Eye sets: %u in the catalog", (unsigned)found.size());
  std::lock_guard<std::mutex> guard(lock);
  offers = std::move(found);
  offersBase = url.substring(0, url.lastIndexOf('/') + 1);
  return nullptr;
}

const char* CEyeSets::parseCatalog(const uint8_t *data, size_t size, std::vector<offer_t> &found) {
  JsonDocument json;
  if (deserializeJson(json, data, size) || !json["sets"].is<JsonArray>()) return "not a catalog";
  if ((json["version"] | 0) != CATALOG_VERSION) return "made for another firmware version";
  for (JsonObject o : json["sets"].as<JsonArray>()) {
    offer_t offer;
    offer.id = o["id"] | "";
    offer.name = String(o["name"] | "").substring(0, 64);
    offer.author = String(o["author"] | "").substring(0, 64);
    offer.license = String(o["license"] | "").substring(0, 64);
    offer.file = o["file"] | "";
    offer.preview = o["preview"] | "";
    offer.size = o["size"] | 0;
    offer.format = o["format"] | 0;
    if (!isValidId(offer.id.c_str()) || offer.id == EYE_SET_BUILT_IN || !isPlainFile(offer.file)
      || !offer.size || offer.size > EYE_FILE_MAX || !readHex(o["sha256"] | "", offer.sha256, sizeof(offer.sha256))) {
      Log.warningln("Eye sets: skipped an entry of the catalog that isn't valid");
      continue;
    }
    if (!isPlainFile(offer.preview)) offer.preview = "";
    if (found.size() < OFFERS_MAX) found.push_back(offer);
  }
  return nullptr;
}

const char* CEyeSets::installOffer(const char *id) {
  offer_t offer;
  String url;
  {
    std::lock_guard<std::mutex> guard(lock);
    for (const offer_t &o : offers) {
      if (o.id == id) {
        offer = o;
        url = offersBase + o.file;
      }
    }
  }
  if (!url.length()) return "not in the catalog";
  if (offer.format > EYE_FORMAT) return "made for a newer firmware";

  uint8_t *file;
  size_t size;
  const char *failed = DOWNLOAD_get(url, offer.size, file, size, &progress);
  if (failed) return failed;
  uint8_t sum[32];
  if (size != offer.size || mbedtls_sha256(file, size, sum, 0) || memcmp(sum, offer.sha256, sizeof(sum))) {
    failed = "not the file the catalog says";
  } else {
    failed = CEyeSet::check(file, size);
  }
  if (!failed) failed = store(id, file, size);
  heap_caps_free(file);
  return failed;
}
