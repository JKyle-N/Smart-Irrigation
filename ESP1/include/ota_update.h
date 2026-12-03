#pragma once
/* =====================================================================================================================
 *  CLOUD FIRMWARE UPDATE -- the policy   (3 Dec 2026)
 *
 *  The owner, 3 Dec 2026: "I also want you to prepare the firmware for the cloud firmware update, and where do I call
 *  the system that there is an update and push it to the system through cloud. I prefer using firebase as it is already
 *  integrated if possible" -- and, asked where the binary should live, chose the Realtime Database, base64, readable
 *  only by the device's own uid.
 *
 *  WHY NOT HOSTING. CLAUDE.md forbids putting a firmware .bin on Firebase Hosting and this is why: `public: "."` serves
 *  the whole folder to the open internet, and ESP1's image compiles in SECRET_AP_PASS, SECRET_ADMIN_PIN and
 *  SECRET_OWNER_NUMBER. Anyone who fetched that file would have the rig's AP password, its admin PIN and the owner's
 *  phone number -- `strings firmware.bin` is all it takes. The database node below is readable by one uid and nobody
 *  else, which is the whole reason it was chosen over the simpler transport.
 *
 *  WHERE IT LIVES (outside irrigation/live, deliberately -- the report PUT REPLACES that node every 12 s and would
 *  erase anything kept inside it):
 *      /firmware/manifest              { version, bytes, md5, chunks, chunkBytes, publishedAt, notes }
 *      /firmware/blob/<0..chunks-1>    base64 text, chunkBytes characters each (the last one shorter)
 *
 *  HOW IT IS TRIGGERED. Not by polling. ESP1 already polls `irrigation/commands` every 3 s through machinery that is
 *  written, tested and indexed, so an update is just another command there -- FW_UPDATE, carrying the version it
 *  expects. Publishing the blob does nothing by itself; pressing the button does. That costs no extra requests while
 *  no update exists, which matters on the Spark plan, and it means an update can never start because a stale manifest
 *  was left lying in the database.
 *
 *  HOW IT IS VERIFIED. Arduino's Update class checks the image's own magic byte and, given setMD5(), the MD5 of every
 *  byte written -- and refuses to commit if it does not match. That is the integrity check this needs: the node is
 *  auth-gated, so the threat is a truncated or corrupted download, not a forged image. The manifest's `bytes` is
 *  checked against the receiving partition BEFORE a single byte is written, and against what actually arrived after.
 *
 *  WHAT THIS DOES NOT GIVE YOU. The Arduino ESP32 2.0.17 prebuilt bootloader ships with rollback disabled, so there is
 *  no automatic "boot the old image if the new one misbehaves". A committed image that then fails to run needs a USB
 *  reflash. Everything here is therefore built to refuse rather than to recover: verify before committing, and never
 *  start at all unless the rig is idle, mains-safe and has the memory. Do not describe this as rollback-protected.
 *
 *  Pure C++ -- no Arduino, no WiFi, no Update class. The firmware owns the socket and the flash; this owns the
 *  manifest's validation, the base64 state machine and the "is it safe to do this now" decision, and is unit-tested on
 *  a PC (test/test_ota_update).
 * ================================================================================================================== */
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define OTA_VER_MAX        32      // version string, including its terminator
#define OTA_MD5_CHARS      32      // an MD5 as lowercase hex
#define OTA_MIN_IMAGE      262144u // 256 KB: smaller than this is not a build of this firmware, it is a mistake
#define OTA_MAX_CHUNKS     4096u   // at the chunk size below this covers ~192 MB: a bound, never a real limit
#define OTA_MIN_CHUNK_B64  1024u   // smaller wastes round trips
#define OTA_MAX_CHUNK_B64  65536u  // the stream is decoded as it arrives, so this costs round trips, not RAM

struct OtaManifest {
  char     version[OTA_VER_MAX];
  char     md5[OTA_MD5_CHARS + 1];
  uint32_t bytes;        // the image's real (decoded) size
  uint16_t chunks;       // how many /firmware/blob/<i> nodes
  uint32_t chunkBytes;   // base64 CHARACTERS per node (the last node may hold fewer)
};

static inline void otaManifestClear(OtaManifest &m) {
  m.version[0] = 0; m.md5[0] = 0; m.bytes = 0; m.chunks = 0; m.chunkBytes = 0;
}

/* How many base64 characters encode `n` bytes: 4 per 3 bytes, padded up to a multiple of 4. The publisher and the
 * firmware must agree on this exactly, or the last chunk is short by a few characters and the MD5 fails at the end of
 * a two-minute download instead of before it starts. */
static inline uint32_t otaB64Len(uint32_t n) { return ((n + 2u) / 3u) * 4u; }

static inline bool otaIsHexLower(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

/* A version string this firmware will accept: 1..OTA_VER_MAX-1 characters of one line of printable ASCII. Used for
 * the manifest's version AND for the version an FW_UPDATE command asks for (3 Dec 2026), so the two can never be
 * judged by different rules. `s` need not be terminated within OTA_VER_MAX: an over-long one is refused. */
static inline bool otaVersionOk(const char *s) {
  if (!s) return false;
  size_t vn = strnlen(s, OTA_VER_MAX);
  if (vn == 0 || vn >= OTA_VER_MAX) return false;
  for (size_t i = 0; i < vn; i++) {
    char c = s[i];
    if (c < 0x20 || c > 0x7E) return false;              // one line of printable ASCII: it is logged and reported
  }
  return true;
}

/* Is this manifest self-consistent, and will it fit? `partitionBytes` is the size of the OTA slot that will receive
 * it -- 1,966,080 with min_spiffs.csv. Refuses rather than clamps: a manifest that does not add up has either been
 * written by a publisher that disagrees with this firmware or been corrupted, and in both cases guessing is worse than
 * stopping. */
static inline bool otaManifestOk(const OtaManifest &m, uint32_t partitionBytes) {
  if (!otaVersionOk(m.version)) return false;
  if (strnlen(m.md5, OTA_MD5_CHARS + 1) != OTA_MD5_CHARS) return false;
  for (int i = 0; i < OTA_MD5_CHARS; i++) if (!otaIsHexLower(m.md5[i])) return false;

  if (m.bytes < OTA_MIN_IMAGE)      return false;
  if (partitionBytes == 0)          return false;
  if (m.bytes > partitionBytes)     return false;        // it cannot land: refuse before erasing anything
  if (m.chunks == 0)                return false;
  if (m.chunks > OTA_MAX_CHUNKS)    return false;
  if (m.chunkBytes < OTA_MIN_CHUNK_B64 || m.chunkBytes > OTA_MAX_CHUNK_B64) return false;
  if (m.chunkBytes % 4u != 0u)      return false;        // every chunk but the last must end on a base64 quad

  /* The chunk count has to be exactly what this image needs -- not merely enough. One chunk too many means the
   * publisher sized it differently, and the extra node would be decoded into the image as trailing rubbish. */
  uint32_t need = otaB64Len(m.bytes);
  uint32_t want = (need + m.chunkBytes - 1u) / m.chunkBytes;
  if (want != (uint32_t)m.chunks) return false;
  return true;
}

// The base64 length of chunk `i` -- chunkBytes for all but the last, the remainder for that one.
static inline uint32_t otaChunkB64Len(const OtaManifest &m, uint16_t i) {
  if (i >= m.chunks) return 0;
  uint32_t need = otaB64Len(m.bytes);
  uint32_t off  = (uint32_t)i * m.chunkBytes;
  if (off >= need) return 0;
  uint32_t left = need - off;
  return (left < m.chunkBytes) ? left : m.chunkBytes;
}

/* Is this the firmware already running? The version strings are compared whole: this rig's name carries its date and
 * its feature list, so an equal string really does mean an equal build. Re-flashing the running image is refused
 * because it is a two-minute download, a flash erase and a reboot in exchange for nothing. */
static inline bool otaSameVersion(const OtaManifest &m, const char *running) {
  if (!running) return false;
  return strncmp(m.version, running, OTA_VER_MAX) == 0;
}

/* ---------------------------------------------------------------------------------------------------------------------
 *  IS IT SAFE TO DO THIS NOW?
 *
 *  An update erases the other app slot and reboots the controller. Every one of these refusals is something that would
 *  otherwise be interrupted by that reboot, or would make the download fail halfway and waste the attempt.
 * ------------------------------------------------------------------------------------------------------------------ */
enum OtaBlock : uint8_t {
  OTA_READY          = 0,
  OTA_BLOCK_RUN      = 1,   // a watering run is live: a reboot mid-run leaves valves and pumps mid-sequence
  OTA_BLOCK_STATE    = 2,   // not IDLE_STATE: test mode, recovery, safe mode, emergency stop
  OTA_BLOCK_WINDOW   = 3,   // inside (or about to enter) a service window: do not be rebooting at watering time
  OTA_BLOCK_LINK     = 4,   // no Wi-Fi / no Firebase token: the download cannot even start
  OTA_BLOCK_HEAP     = 5,   // not enough byte-addressable memory for a TLS session plus the decode
  OTA_BLOCK_POWER    = 6,   // on battery, or the battery is low: losing power mid-write is how a board is bricked
  OTA_BLOCK_FAULT    = 7,   // an unacknowledged fault: fix the rig before changing its firmware
  OTA_BLOCK_TANK     = 8,   // the operator still has to confirm the tank
  OTA_BLOCK_SAME     = 9,   // this version is already running
  OTA_BLOCK_MANIFEST = 10,  // the manifest does not add up (see otaManifestOk)
  OTA_BLOCK_BUSY     = 11   // an update is already in progress
};

struct OtaConditions {
  bool     runActive;
  bool     idleState;
  bool     inOrNearWindow;
  bool     linkReady;        // Wi-Fi associated AND a Firebase token in hand
  uint32_t heapFree;         // heap8Free()
  uint32_t heapBlock;        // heap8Block()
  bool     mainsPresent;
  bool     batteryOk;
  bool     faultActive;
  bool     tankCheckNeeded;
  bool     busy;
};

/* The memory floors are the firmware's own TLS numbers (FB_TLS_POOL_MIN_FREE / _MIN_BLOCK in main.cpp) plus room for
 * the decode buffers. Deliberately NOT lower than an ordinary report needs: if the rig cannot publish a report right
 * now it certainly should not be starting a 1.4 MB download. */
#define OTA_MIN_HEAP_FREE  20000u
#define OTA_MIN_HEAP_BLOCK 6144u

/* The rig's own conditions only, without a manifest (3 Dec 2026). The firmware asks this twice more besides inside
 * otaWhyNot: on the control core when the FW_UPDATE command arrives -- so an operator pressing the button mid-run is
 * told so at once, before a single request is made -- and again between every chunk of the download, so a run that
 * starts (an operator's forced run, an E-stop, a window coming up) ends the download instead of being interrupted by
 * the reboot at its end. Same order as otaWhyNot below, so the two always name the same first reason. */
static inline OtaBlock otaCondBlock(const OtaConditions &c) {
  if (c.busy)                                return OTA_BLOCK_BUSY;
  if (c.runActive)                           return OTA_BLOCK_RUN;
  if (!c.idleState)                          return OTA_BLOCK_STATE;
  if (c.faultActive)                         return OTA_BLOCK_FAULT;
  if (c.tankCheckNeeded)                     return OTA_BLOCK_TANK;
  if (c.inOrNearWindow)                      return OTA_BLOCK_WINDOW;
  if (!c.linkReady)                          return OTA_BLOCK_LINK;
  if (!c.mainsPresent || !c.batteryOk)       return OTA_BLOCK_POWER;
  if (c.heapFree < OTA_MIN_HEAP_FREE)        return OTA_BLOCK_HEAP;
  if (c.heapBlock < OTA_MIN_HEAP_BLOCK)      return OTA_BLOCK_HEAP;
  return OTA_READY;
}

static inline OtaBlock otaWhyNot(const OtaManifest &m, const char *running,
                                 uint32_t partitionBytes, const OtaConditions &c) {
  if (c.busy)                                return OTA_BLOCK_BUSY;
  if (!otaManifestOk(m, partitionBytes))     return OTA_BLOCK_MANIFEST;
  if (otaSameVersion(m, running))            return OTA_BLOCK_SAME;
  return otaCondBlock(c);                    // run, state, fault, tank, window, link, power, heap -- in that order
}

static inline const char *otaBlockName(OtaBlock b) {
  switch (b) {
    case OTA_READY:          return "READY";
    case OTA_BLOCK_RUN:      return "RUN_ACTIVE";
    case OTA_BLOCK_STATE:    return "NOT_IDLE";
    case OTA_BLOCK_WINDOW:   return "SERVICE_WINDOW";
    case OTA_BLOCK_LINK:     return "NO_LINK";
    case OTA_BLOCK_HEAP:     return "LOW_MEMORY";
    case OTA_BLOCK_POWER:    return "POWER_NOT_SAFE";
    case OTA_BLOCK_FAULT:    return "FAULT_ACTIVE";
    case OTA_BLOCK_TANK:     return "TANK_CHECK";
    case OTA_BLOCK_SAME:     return "ALREADY_RUNNING";
    case OTA_BLOCK_MANIFEST: return "BAD_MANIFEST";
    case OTA_BLOCK_BUSY:     return "ALREADY_UPDATING";
    default:                 return "?";
  }
}

/* What the operator reads on the website's command row: "<otaBlockName>: <otaBlockHint>". The row's detail holds 47
 * characters, and test_every_refusal_fits_the_command_row holds every pair to that -- a reason cut short is the one
 * thing an operator acting on it cannot work round. */
#define OTA_DETAIL_MAX 47
static inline const char *otaBlockHint(OtaBlock b) {
  switch (b) {
    case OTA_READY:          return "ready";
    case OTA_BLOCK_RUN:      return "a run or test is in progress";
    case OTA_BLOCK_STATE:    return "the rig is not idle";
    case OTA_BLOCK_WINDOW:   return "watering window open or near";
    case OTA_BLOCK_LINK:     return "no Wi-Fi or not signed in";
    case OTA_BLOCK_HEAP:     return "not enough free memory";
    case OTA_BLOCK_POWER:    return "battery low or on backup";
    case OTA_BLOCK_FAULT:    return "a fault is held";
    case OTA_BLOCK_TANK:     return "the tank check is waiting";
    case OTA_BLOCK_SAME:     return "that version is running";
    case OTA_BLOCK_MANIFEST: return "manifest does not add up";
    case OTA_BLOCK_BUSY:     return "one is in progress";
    default:                 return "?";
  }
}

/* ---------------------------------------------------------------------------------------------------------------------
 *  BASE64, AS A STATE MACHINE
 *
 *  The decoder has to survive being fed the stream in whatever pieces the TLS socket hands over -- a quad can and will
 *  be split across two reads, and across two chunk nodes. So it keeps the partial quad rather than requiring aligned
 *  input. This is what makes the download streamable, which is what makes it possible at all: holding a whole chunk as
 *  a String would need a block of memory the heap does not have while a TLS session is open.
 * ------------------------------------------------------------------------------------------------------------------ */
struct OtaB64 {
  uint8_t quad[4];
  uint8_t n;        // characters held so far, 0..3
  bool    ended;    // '=' seen: no further data may follow
  bool    bad;      // an illegal character: the whole transfer is void
};

static inline void otaB64Reset(OtaB64 &s) { s.n = 0; s.ended = false; s.bad = false; }

static inline int otaB64Val(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

/* Feed one character. Whitespace is ignored (a publisher may wrap lines); '=' closes the stream. `out` receives 0-3
 * decoded bytes and *outN says how many. Returns false once the stream is void -- the caller aborts the update rather
 * than writing a partially-decoded image. */
static inline bool otaB64Push(OtaB64 &s, char c, uint8_t out[3], uint8_t *outN) {
  *outN = 0;
  if (s.bad) return false;
  if (c == '\r' || c == '\n' || c == ' ' || c == '\t') return true;
  if (c == '=') {
    /* Padding. Two '=' means the quad holds 2 characters (1 byte), one '=' means 3 (2 bytes). Anything else is
     * malformed, and a character after the padding is too. */
    if (s.n == 2) {
      uint32_t v = ((uint32_t)s.quad[0] << 18) | ((uint32_t)s.quad[1] << 12);
      out[0] = (uint8_t)(v >> 16); *outN = 1;
      s.n = 0; s.ended = true;
      return true;
    }
    if (s.n == 3) {
      uint32_t v = ((uint32_t)s.quad[0] << 18) | ((uint32_t)s.quad[1] << 12) | ((uint32_t)s.quad[2] << 6);
      out[0] = (uint8_t)(v >> 16); out[1] = (uint8_t)(v >> 8); *outN = 2;
      s.n = 0; s.ended = true;
      return true;
    }
    if (s.ended) return true;            // the second '=' of a two-'=' pair: already accounted for
    s.bad = true; return false;
  }
  if (s.ended) { s.bad = true; return false; }   // real data after padding: malformed
  int v = otaB64Val(c);
  if (v < 0) { s.bad = true; return false; }
  s.quad[s.n++] = (uint8_t)v;
  if (s.n == 4) {
    uint32_t w = ((uint32_t)s.quad[0] << 18) | ((uint32_t)s.quad[1] << 12)
               | ((uint32_t)s.quad[2] << 6)  |  (uint32_t)s.quad[3];
    out[0] = (uint8_t)(w >> 16); out[1] = (uint8_t)(w >> 8); out[2] = (uint8_t)w;
    *outN = 3;
    s.n = 0;
  }
  return true;
}

// Is the decoder sitting on a clean quad boundary? Anything else at the end of the last chunk means a truncated feed.
static inline bool otaB64Complete(const OtaB64 &s) { return !s.bad && s.n == 0; }

/* ---------------------------------------------------------------------------------------------------------------------
 *  ONE CHUNK'S HTTP BODY   (3 Dec 2026)
 *
 *  GET /firmware/blob/<i>.json answers with the chunk as a JSON string: a quote, the base64 text, a quote. This peels
 *  that wrapper off byte by byte as the socket hands it over, so the chunk is never held in memory (see above).
 *
 *  JSON lets a server write '/' as "\/". The Realtime Database does not today, but a decoder that choked on it would
 *  fail in the field on the day it started to, so "\/" is taken as '/'. Every other escape is refused: nothing else
 *  can legitimately appear inside base64 text. Anything that is not one JSON string -- `null` for a chunk that was
 *  never published, an error object -- is refused too.
 *
 *  RESUMING A CHUNK. Update.write() cannot be taken back, so a chunk whose transfer breaks halfway cannot simply be
 *  fetched again from its start: its first part is already in flash. But the published text never changes, so the
 *  firmware fetches the chunk again and `skip`s exactly as many characters as it already used -- the decoder then
 *  carries on from the character it stopped at, partial quad and all. The whole image's MD5 is still checked at the
 *  end, so a resume that went wrong cannot be committed.
 * ------------------------------------------------------------------------------------------------------------------ */
enum OtaBodyPhase : uint8_t { OTA_BODY_BEFORE = 0, OTA_BODY_IN = 1, OTA_BODY_AFTER = 2, OTA_BODY_BAD = 3 };

struct OtaBody {
  uint8_t  phase;   // OtaBodyPhase
  bool     esc;     // the previous character inside the string was a backslash
  uint32_t chars;   // characters of the string seen in THIS response (after unescaping)
  uint32_t skip;    // the first `skip` of them were already used by an earlier, broken response: not emitted again
  uint32_t limit;   // the chunk's promised length: one character more voids the body BEFORE it reaches the flash
};

static inline void otaBodyReset(OtaBody &b, uint32_t skip, uint32_t limit) {
  b.phase = OTA_BODY_BEFORE; b.esc = false; b.chars = 0; b.skip = skip; b.limit = limit;
}

static inline bool otaBodyWs(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

/* Feed one byte of the response body. Returns -1 once the body is void (the caller abandons this response), 0 when
 * there is nothing to pass on, 1 when *out holds one base64 character for otaB64Push. */
static inline int otaBodyPush(OtaBody &b, char c, char *out) {
  switch (b.phase) {
    case OTA_BODY_BEFORE:
      if (otaBodyWs(c)) return 0;
      if (c == '"') { b.phase = OTA_BODY_IN; return 0; }
      b.phase = OTA_BODY_BAD; return -1;                   // `null`, `{`, anything that is not a string
    case OTA_BODY_IN:
      if (b.esc) {
        b.esc = false;
        if (c != '/') { b.phase = OTA_BODY_BAD; return -1; }
      } else if (c == '\\') {
        b.esc = true; return 0;
      } else if (c == '"') {
        b.phase = OTA_BODY_AFTER; return 0;
      }
      if (b.chars >= b.limit) { b.phase = OTA_BODY_BAD; return -1; }   // longer than promised: never decoded
      b.chars++;
      if (b.chars <= b.skip) return 0;                     // used already, by the response that broke
      *out = c;
      return 1;
    case OTA_BODY_AFTER:
      if (otaBodyWs(c)) return 0;
      b.phase = OTA_BODY_BAD; return -1;                   // nothing may follow the closing quote
    default:
      return -1;
  }
}

// The response held one whole JSON string -- both quotes seen, nothing after.
static inline bool otaBodyDone(const OtaBody &b) { return b.phase == OTA_BODY_AFTER && !b.esc; }

/* How many of the chunk's characters have now been used, counting those an earlier response used. The firmware keeps
 * this between attempts and passes it back as the next attempt's `skip`. A response that ended before reaching the
 * earlier attempt's point used nothing new. */
static inline uint32_t otaBodyUsed(const OtaBody &b) { return b.chars > b.skip ? b.chars : b.skip; }

/* Is chunk `i` complete and exactly the length the manifest promised? More characters than promised means the
 * publisher and this firmware disagree about the chunk size: decoding on would build the wrong image, so it is fatal.
 * Fewer, with the closing quote seen, means a chunk node holds the wrong text: also fatal (it would come back the
 * same next time). Fewer without the closing quote is a broken transfer: resume it. */
enum OtaChunkVerdict : uint8_t { OTA_CHUNK_OK = 0, OTA_CHUNK_RESUME = 1, OTA_CHUNK_FATAL = 2 };

static inline OtaChunkVerdict otaChunkVerdict(const OtaBody &b, const OtaManifest &m, uint16_t i) {
  uint32_t want = otaChunkB64Len(m, i);
  if (want == 0 || b.phase == OTA_BODY_BAD) return OTA_CHUNK_FATAL;
  if (b.chars > want)                       return OTA_CHUNK_FATAL;
  if (otaBodyDone(b))                       return b.chars == want ? OTA_CHUNK_OK : OTA_CHUNK_FATAL;
  return OTA_CHUNK_RESUME;
}
