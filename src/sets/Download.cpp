#include "Download.h"

#include <ArduinoLog.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_tls.h>
#include <esp_tls_errors.h>
#include <mbedtls/error.h>
#include <mbedtls/platform.h>
#include <mbedtls/x509.h>

#define TIMEOUT_MS 10000        // Without an answer, or any more of it
#define TOTAL_MS 180000
#define REDIRECTS_MAX 4

static bool isAllowed(const char *url) {
  #ifdef DOWNLOAD_ALLOW_HTTP   // Only to test against a server of one's own: nothing vouches for what comes back
  if (!strncmp(url, "http://", 7)) return true;
  #endif
  return !strncmp(url, "https://", 8);
}

// TLS keeps its buffers, 40 KB and more, in internal memory, which the displays and microphones have most of
static void* allocate(size_t count, size_t size) {
  void *p = count * size >= 512 ? heap_caps_calloc(count, size, MALLOC_CAP_SPIRAM) : nullptr;
  return p ? p : heap_caps_calloc(count, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

struct failure_t { int tls = 0, flags = 0; esp_err_t error = ESP_OK; };

// The TLS layer's own reason, which is gone by the time opening returns
static esp_err_t onEvent(esp_http_client_event_t *event) {
  if (event->event_id == HTTP_EVENT_DISCONNECTED || event->event_id == HTTP_EVENT_ERROR) {
    failure_t failure;
    failure.error = esp_tls_get_and_clear_last_error((esp_tls_error_handle_t)event->data, &failure.tls, &failure.flags);
    if (failure.error != ESP_OK) *(failure_t*)event->user_data = failure;
  }
  return ESP_OK;
}

static const char* explain(const failure_t &f) {
  Log.warningln("Download: error %x, TLS -%x, certificate %x; %u KB of internal memory free, %u in one piece", f.error, abs(f.tls), f.flags,
    (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024),
    (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024));
  if (f.flags || f.tls == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED || abs(f.tls) == -MBEDTLS_ERR_X509_CERT_VERIFY_FAILED
    || abs(f.tls) == -MBEDTLS_ERR_X509_FATAL_ERROR) return "the server's certificate isn't valid";
  if (abs(f.tls) == -MBEDTLS_ERR_SSL_ALLOC_FAILED || abs(f.tls) == -MBEDTLS_ERR_X509_ALLOC_FAILED) return "not enough memory for a secure connection";
  return "can't connect to the server";
}

// Opens url, following redirects, up to the start of the content. length: -1 when the server doesn't say.
static const char* open(esp_http_client_handle_t client, int64_t &length, const failure_t &failure) {
  for (uint8_t i = 0; i <= REDIRECTS_MAX; i++) {
    char url[256];
    if (esp_http_client_get_url(client, url, sizeof(url)) != ESP_OK || !isAllowed(url)) return "not an https address";
    if (esp_http_client_open(client, 0) != ESP_OK) return explain(failure);
    length = esp_http_client_fetch_headers(client);
    if (length < 0) return "no answer from the server";
    if (esp_http_client_is_chunked_response(client)) length = -1;
    const int status = esp_http_client_get_status_code(client);
    if (status == 200) return nullptr;
    if (status == 404) return "not found on the server";
    if (status < 300 || status >= 400) return "the server answered with an error";
    if (esp_http_client_set_redirection(client) != ESP_OK) return "the server redirects to nowhere";
    esp_http_client_close(client);
  }
  return "too many redirects";
}

static const char* read(esp_http_client_handle_t client, int64_t length, size_t maxSize, uint8_t *&data, size_t &size,
    std::atomic<uint8_t> *progress) {
  if (length > (int64_t)maxSize) return "larger than it should be";
  const size_t room = length > 0 ? length : maxSize;
  data = (uint8_t*)heap_caps_malloc(room, MALLOC_CAP_SPIRAM);
  if (!data) return "not enough memory";
  const uint32_t start = millis();
  while (size < room) {
    const int n = esp_http_client_read(client, (char*)data + size, min<size_t>(room - size, 4096));
    if (n < 0) return "the connection broke off";
    if (n == 0) break;
    size += n;
    if (progress) *progress = size * 100 / room;
    if (millis() - start > TOTAL_MS) return "too slow";
  }
  if (length > 0 ? size < room : !esp_http_client_is_complete_data_received(client)) return "the connection broke off";
  return nullptr;
}

const char* DOWNLOAD_get(const String &url, size_t maxSize, uint8_t *&data, size_t &size, std::atomic<uint8_t> *progress) {
  data = nullptr;
  size = 0;
  if (!isAllowed(url.c_str())) return "not an https address";

  mbedtls_platform_set_calloc_free(allocate, heap_caps_free);
  esp_http_client_config_t config = {};
  config.url = url.c_str();
  config.timeout_ms = TIMEOUT_MS;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  failure_t failure;
  config.event_handler = onEvent;
  config.user_data = &failure;
  config.disable_auto_redirect = true;
  config.buffer_size = 2048;       // Redirects and CDNs come with long headers
  config.buffer_size_tx = 1024;
  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (!client) return "not a valid address";
  int64_t length = 0;
  const char *problem = open(client, length, failure);
  if (!problem) problem = read(client, length, maxSize, data, size, progress);
  esp_http_client_cleanup(client);
  if (problem) {
    heap_caps_free(data);
    data = nullptr;
    size = 0;
    Log.warningln("Download of %s: %s", url.c_str(), problem);
  }
  return problem;
}
