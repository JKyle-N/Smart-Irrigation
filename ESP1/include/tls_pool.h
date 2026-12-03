#pragma once
/* =====================================================================================================================
 *  TLS BUFFER POOL   (20 Nov 2026, "link fix"; NOT FLASHED until the owner does it)
 *
 *  Why. Every secure connection to Firebase needs two record buffers of ~16.7 KB each, one block apiece
 *  (Arduino core 2.0.17: CONFIG_MBEDTLS_SSL_MAX_CONTENT_LEN = 16384 for BOTH directions, plus ~333 B of record overhead).
 *  ESP1 has ~33 KB of byte-addressable heap left with a connection open (SD log 18 Nov 21:24-21:32: heap=33440..34000,
 *  blk=16372..18420), so whenever the connection ends -- the hourly sign-in renewal switches to Google's token server,
 *  the server drops it, the Wi-Fi hiccups -- the two ~16.7 KB holes it leaves are soon split by small allocations, and a
 *  new connection can't find two such blocks again. 18h then skipped every request (tlsSkips 116,770 by 20 Nov 00:45,
 *  60 reports in 27 h instead of ~1,600) until memory happened to line up again: the 30 min - hours of silence.
 *
 *  What. Two blocks of exactly that size are reserved once, at the very start of setup(), while the heap is still in one
 *  piece, and mbedTLS's own allocator hook (mbedtls_platform_set_calloc_free, available because the core's mbedTLS is
 *  built with MBEDTLS_PLATFORM_MEMORY) hands them out whenever mbedTLS asks for a record buffer. Everything else mbedTLS
 *  asks for still comes from the heap exactly as before (heap_caps_calloc INTERNAL|8BIT = the core's
 *  CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC). The memory is the same ~33.5 KB a connection always held; it is simply never
 *  given back to be fragmented. A new connection then needs only its small pieces (~10-16 KB: keys, the server's
 *  certificates), which a heap with ~40 KB free always has.
 *
 *  The slot logic below is pure C (no Arduino), so it is unit-tested on a PC: test/test_tls_pool. The ESP32 glue
 *  (reserving, the hook, a spinlock) is in src/tls_pool.c.
 * ===================================================================================================================== */
#include <stddef.h>
#include <stdint.h>

#define TLS_POOL_SLOTS 2               // mbedTLS's two record buffers: incoming and outgoing

typedef struct {
  uint8_t *base[TLS_POOL_SLOTS];       // each slot: one block of `cap` bytes, reserved at boot (NULL = not reserved)
  size_t   cap;                        // bytes a slot holds
  size_t   minReq;                     // the smallest request a slot serves; anything smaller goes to the heap
  uint8_t  used[TLS_POOL_SLOTS];
  uint32_t hits;                       // record buffers served from a slot
  uint32_t misses;                     // record-buffer-sized requests that found no free slot (the heap served them)
} TlsPool;

// A request the pool exists for: one of mbedTLS's record buffers (between the record size and a slot).
static inline int tlsPoolFits(const TlsPool *p, size_t bytes) {
  return p->cap > 0 && bytes >= p->minReq && bytes <= p->cap;
}

// Takes a free reserved slot for a request of `bytes`: its index, or -1 (not a record buffer, or none free).
static inline int tlsPoolTake(TlsPool *p, size_t bytes) {
  if (!tlsPoolFits(p, bytes)) return -1;
  for (int i = 0; i < TLS_POOL_SLOTS; i++) {
    if (p->base[i] && !p->used[i]) { p->used[i] = 1; p->hits++; return i; }
  }
  p->misses++;
  return -1;
}

// The slot `ptr` points into, or -1: not ours, so it belongs to the heap.
static inline int tlsPoolSlotOf(const TlsPool *p, const void *ptr) {
  const uint8_t *q = (const uint8_t *)ptr;
  if (!q) return -1;
  for (int i = 0; i < TLS_POOL_SLOTS; i++) {
    if (p->base[i] && q >= p->base[i] && q < p->base[i] + p->cap) return i;
  }
  return -1;
}

static inline void tlsPoolGive(TlsPool *p, int slot) {
  if (slot >= 0 && slot < TLS_POOL_SLOTS) p->used[slot] = 0;
}

static inline int tlsPoolCountReserved(const TlsPool *p) {
  int n = 0;
  for (int i = 0; i < TLS_POOL_SLOTS; i++) if (p->base[i]) n++;
  return n;
}

static inline int tlsPoolCountFree(const TlsPool *p) {
  int n = 0;
  for (int i = 0; i < TLS_POOL_SLOTS; i++) if (p->base[i] && !p->used[i]) n++;
  return n;
}

#ifdef __cplusplus
extern "C" {
#endif
// ---- ESP32 side (src/tls_pool.c) ------------------------------------------------------------------------------------
// Reserves the slots and routes mbedTLS's calloc/free through them. Call it FIRST in setup(), before anything else
// takes heap. Returns the slots reserved (2; 0 = the hook was not installed and mbedTLS works exactly as before).
int    tlsPoolBegin(void);
int    tlsPoolSlotsFree(void);         // slots free right now (TLS_POOL_SLOTS = no connection holds them)
size_t tlsPoolSlotBytes(void);         // bytes per slot (0 before tlsPoolBegin)
void   tlsPoolStats(uint8_t *reserved, uint8_t *freeSlots, uint32_t *hits, uint32_t *misses);
#ifdef __cplusplus
}
#endif
