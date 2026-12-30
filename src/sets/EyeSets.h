#pragma once

#include <atomic>
#include <mutex>
#include <vector>
#include <Loriini.h>
#include "displays/Displays.h"
#include "BuiltIn.h"

#define EYE_SET_ID_SIZE 32
#define EYE_SET_BUILT_IN "built-in"   // Stands for EYE_SET_DEFAULT, in settings from when there was only one

// The eye sets: the built-in ones, those in the file system, and an online catalog to get more from
// (docs/EYE_SETS.md). A set is a file, and its id the file's name: lower case letters, digits, '-' and '_'.
// A file with a built-in set's id takes its place until it's deleted.
// Reading, writing and downloading happen one after the other in a task of its own; the rest only asks for it.
class CEyeSets : public CModule {

public:
  struct set_t {
    String id, name, author;
    uint32_t size;
    bool builtIn;
  };

  explicit CEyeSets(CDisplays &displays) : displays(displays) {}
  const char* getName() const override { return "Eye sets"; }

  void addSettings(CSettings &settings) override;
  void begin(CDevice &device) override;
  void loop() override;

  // From any task ------------------------------------------------------------------------------------
  static bool isValidId(const char *id);
  String getActive();                     // The id of the set that shows
  std::vector<String> getIds();           // The built-in ones first
  uint32_t getRevision() const { return revision; }   // Changes when the list or the active set does
  void setsJson(JsonObject json);
  void catalogJson(JsonObject json);

  // What's wrong, or nullptr when it is being done; how that goes is in setsJson()
  const char* select(const char *id);
  const char* add(const char *id, uint8_t *file, size_t size);   // Takes over the file (heap_caps_malloc)
  const char* remove(const char *id);
  const char* fetchCatalog();
  const char* install(const char *id);    // From the catalog fetched last

private:
  enum class Job : uint8_t { LOAD, STORE, REMOVE, CATALOG, INSTALL };
  struct job_t {
    Job job;
    char id[EYE_SET_ID_SIZE];
    uint8_t *file;
    size_t size;
  };
  struct offer_t {                        // A set in the catalog
    String id, name, author, license, file, preview;
    uint32_t size;
    uint16_t format;
    uint8_t sha256[32];
  };

  CDisplays &displays;
  QueueHandle_t jobs = nullptr;
  bool mounted = false;                   // The task's

  // Settings, changed from other tasks
  char selected[EYE_SET_ID_SIZE] = EYE_SET_DEFAULT;
  char catalogUrl[160] = "";
  char asked[EYE_SET_ID_SIZE] = "";       // loop(): the selection that was last passed on

  std::mutex lock;                        // For these
  std::vector<set_t> sets;
  std::vector<offer_t> offers;
  String offersBase;                      // Where their files are; empty: no catalog yet
  String active;
  String busy;                            // What the task is doing, empty for nothing
  String problem;                         // How the last job ended, empty for well
  size_t freeBytes = 0;
  std::atomic<uint8_t> progress{0};       // Of a download, percent
  std::atomic<uint32_t> revision{0};

  static const char* resolve(const char *id);   // EYE_SET_BUILT_IN is another name for the default one
  bool isKnown(const char *id);           // In the list
  bool isStored(const char *id);          // In the file system
  const char* enqueue(const job_t &job);
  static job_t makeJob(Job job, const char *id = "");
  void run();
  void mount();
  void scan();
  String runJob(const job_t &job);        // What went wrong, or empty
  const char* load(const char *id);       // From the file system or the firmware
  const char* loadBuiltIn(const built_in_t &builtIn);
  const char* show(const char *id, CEyeSet *set, const char *failed);   // Takes over the set
  const char* store(const char *id, const uint8_t *file, size_t size);
  const char* removeFile(const char *id);
  const char* readCatalog();
  const char* parseCatalog(const uint8_t *data, size_t size, std::vector<offer_t> &found);
  const char* installOffer(const char *id);
};
