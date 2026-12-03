/* =====================================================================================================================
 *  TLS BUFFER POOL -- the ESP32 glue (20 Nov 2026, "link fix"). Why and what: include/tls_pool.h.
 *
 *  C, not C++: mbedtls/ssl_internal.h (the exact record-buffer sizes mbedtls_ssl_setup() asks for) is a C header.
 *  Thread safety: mbedtls_calloc/free run on netTask (core 0) and inside the Wi-Fi driver (WPA keys), so the slot table
 *  is only touched under a spinlock; the 16.7 KB clear happens outside it.
 * ===================================================================================================================== */
#include <string.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "esp_heap_caps.h"
#include "mbedtls/platform.h"
#include "mbedtls/ssl.h"
#include "mbedtls/ssl_internal.h"
#include "tls_pool.h"

// What mbedtls_ssl_setup() asks for: MBEDTLS_SSL_IN_BUFFER_LEN and MBEDTLS_SSL_OUT_BUFFER_LEN (16,717 B each on core
// 2.0.17). A slot holds the larger, plus a little, so a core built with a few more bytes per record still fits.
#define TLS_POOL_BUF_LEN ((MBEDTLS_SSL_IN_BUFFER_LEN) > (MBEDTLS_SSL_OUT_BUFFER_LEN) ? (MBEDTLS_SSL_IN_BUFFER_LEN) \
                                                                                  : (MBEDTLS_SSL_OUT_BUFFER_LEN))
#define TLS_POOL_MARGIN  256
// Requests smaller than a record's content are never a record buffer.
#define TLS_POOL_MIN_REQ ((MBEDTLS_SSL_IN_CONTENT_LEN) < (MBEDTLS_SSL_OUT_CONTENT_LEN) ? (MBEDTLS_SSL_IN_CONTENT_LEN) \
                                                                                     : (MBEDTLS_SSL_OUT_CONTENT_LEN))

static TlsPool      tlsPool;
static portMUX_TYPE tlsPoolMux = portMUX_INITIALIZER_UNLOCKED;

// mbedTLS's calloc: a record buffer from a free slot, everything else from the heap exactly as the core does by itself
// (CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC: esp_mbedtls_mem_calloc = heap_caps_calloc INTERNAL|8BIT). In flash, not IRAM:
// mbedTLS itself runs from flash, so nothing calls these with the flash cache off.
static void *tlsPoolCalloc(size_t n, size_t size) {
  if (n && size > SIZE_MAX / n) return NULL;                        // n * size would overflow
  size_t bytes = n * size;
  if (tlsPoolFits(&tlsPool, bytes)) {
    int s;
    portENTER_CRITICAL(&tlsPoolMux);
    s = tlsPoolTake(&tlsPool, bytes);
    portEXIT_CRITICAL(&tlsPoolMux);
    if (s >= 0) {
      memset(tlsPool.base[s], 0, bytes);                            // calloc's promise
      return tlsPool.base[s];
    }
  }
  return heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

// mbedTLS's free: a slot goes back to the pool (never to the heap), anything else to the heap.
static void tlsPoolFree(void *ptr) {
  if (!ptr) return;
  int s = tlsPoolSlotOf(&tlsPool, ptr);                              // base[] never changes after tlsPoolBegin()
  if (s >= 0) {
    portENTER_CRITICAL(&tlsPoolMux);
    tlsPoolGive(&tlsPool, s);
    portEXIT_CRITICAL(&tlsPoolMux);
    return;
  }
  heap_caps_free(ptr);
}

int tlsPoolBegin(void) {
  int have = tlsPoolCountReserved(&tlsPool);
  if (have) return have;                                             // called twice: once is enough
  tlsPool.cap    = (size_t)TLS_POOL_BUF_LEN + TLS_POOL_MARGIN;
  tlsPool.minReq = (size_t)TLS_POOL_MIN_REQ;
  for (int i = 0; i < TLS_POOL_SLOTS; i++) {
    tlsPool.base[i] = (uint8_t *)heap_caps_malloc(tlsPool.cap, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    tlsPool.used[i] = 0;
  }
  have = tlsPoolCountReserved(&tlsPool);
  // Only with a slot to hand out. Installed once and never removed: a block the heap gave before (or gives later) is
  // still given back to the heap by tlsPoolFree, so the order never matters.
  if (have) mbedtls_platform_set_calloc_free(tlsPoolCalloc, tlsPoolFree);
  return have;
}

int tlsPoolSlotsFree(void) {
  int n;
  portENTER_CRITICAL(&tlsPoolMux);
  n = tlsPoolCountFree(&tlsPool);
  portEXIT_CRITICAL(&tlsPoolMux);
  return n;
}

size_t tlsPoolSlotBytes(void) { return tlsPoolCountReserved(&tlsPool) ? tlsPool.cap : 0; }

void tlsPoolStats(uint8_t *reserved, uint8_t *freeSlots, uint32_t *hits, uint32_t *misses) {
  portENTER_CRITICAL(&tlsPoolMux);
  if (reserved)  *reserved  = (uint8_t)tlsPoolCountReserved(&tlsPool);
  if (freeSlots) *freeSlots = (uint8_t)tlsPoolCountFree(&tlsPool);
  if (hits)      *hits      = tlsPool.hits;
  if (misses)    *misses    = tlsPool.misses;
  portEXIT_CRITICAL(&tlsPoolMux);
}
