#pragma once

#include <Arduino.h>
#include <atomic>

// Fetches a file over HTTPS, with the server's certificate checked, into memory of its own in PSRAM (free with
// heap_caps_free). Blocks, for seconds. What went wrong, or nullptr. progress, if any, goes to 100.
const char* DOWNLOAD_get(const String &url, size_t maxSize, uint8_t *&data, size_t &size,
  std::atomic<uint8_t> *progress = nullptr);
