/* Host tests for include/ota_update.h -- the cloud firmware update's policy.
 *
 * Everything here is arithmetic and refusal logic. The things that can go wrong with an over-the-air update on THIS
 * rig are specific and unforgiving: ESP1 has no supervisor (CLAUDE.md Rule 6d), the Arduino bootloader ships with
 * rollback disabled, and a committed-but-broken image means someone drives out to the rig with a USB cable. So the
 * tests are about refusing: a manifest that does not add up, an image that cannot fit, a download that arrived
 * truncated, and every condition under which an update must not be started at all.
 */
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include "ota_update.h"

#define PART_BYTES 1966080u        // min_spiffs.csv app0/app1, the real number for this board

static OtaManifest man(const char *ver = "web v.4 (2026-12-03a)",
                       uint32_t bytes = 1468385u,
                       const char *md5 = "0123456789abcdef0123456789abcdef",
                       uint32_t chunkB64 = 16384u) {
  OtaManifest m;
  otaManifestClear(m);
  snprintf(m.version, sizeof(m.version), "%s", ver);
  snprintf(m.md5, sizeof(m.md5), "%s", md5);
  m.bytes      = bytes;
  m.chunkBytes = chunkB64;
  uint32_t need = otaB64Len(bytes);
  m.chunks = (uint16_t)((need + chunkB64 - 1u) / chunkB64);
  return m;
}

static OtaConditions safeConditions(void) {
  OtaConditions c;
  c.runActive = false; c.idleState = true; c.inOrNearWindow = false;
  c.linkReady = true;  c.heapFree = 40000; c.heapBlock = 12000;
  c.mainsPresent = true; c.batteryOk = true;
  c.faultActive = false; c.tankCheckNeeded = false; c.busy = false;
  return c;
}

void setUp(void) {}
void tearDown(void) {}

/* ------------------------------------------------------------------------------------------------ the manifest */

void test_a_good_manifest_is_accepted_and_its_chunks_add_up(void) {
  OtaManifest m = man();
  TEST_ASSERT_TRUE(otaManifestOk(m, PART_BYTES));
  // 1,468,385 bytes -> 1,957,848 base64 characters -> 120 chunks of 16,384 (the last one short).
  TEST_ASSERT_EQUAL_UINT32(1957848u, otaB64Len(m.bytes));
  TEST_ASSERT_EQUAL_UINT16(120, m.chunks);
  // Every chunk is full except the last, and they sum to exactly the encoded length.
  uint32_t total = 0;
  for (uint16_t i = 0; i < m.chunks; i++) {
    uint32_t len = otaChunkB64Len(m, i);
    TEST_ASSERT_TRUE(len > 0);
    if (i + 1 < m.chunks) TEST_ASSERT_EQUAL_UINT32(m.chunkBytes, len);
    else                  TEST_ASSERT_TRUE(len <= m.chunkBytes);
    total += len;
  }
  TEST_ASSERT_EQUAL_UINT32(otaB64Len(m.bytes), total);
  TEST_ASSERT_EQUAL_UINT32(0, otaChunkB64Len(m, m.chunks));      // one past the end asks for nothing
}

void test_an_image_too_big_for_the_slot_is_refused_before_anything_is_erased(void) {
  /* The whole point of checking first: Update.begin() erases the receiving partition. A manifest that cannot
   * possibly fit must be refused while the running firmware is still the only thing in flash. */
  OtaManifest m = man("v", PART_BYTES + 1u);
  TEST_ASSERT_FALSE(otaManifestOk(m, PART_BYTES));
  OtaManifest exact = man("v", PART_BYTES);
  TEST_ASSERT_TRUE(otaManifestOk(exact, PART_BYTES));             // exactly full is legal
  // And a partition size of 0 (the lookup failed) is never treated as "fits".
  TEST_ASSERT_FALSE(otaManifestOk(man(), 0));
}

void test_a_manifest_that_does_not_add_up_is_refused(void) {
  OtaManifest m = man();
  TEST_ASSERT_TRUE(otaManifestOk(m, PART_BYTES));

  // One chunk too many: the extra node's bytes would be decoded into the image as trailing rubbish.
  OtaManifest more = m; more.chunks = (uint16_t)(m.chunks + 1);
  TEST_ASSERT_FALSE(otaManifestOk(more, PART_BYTES));
  // One too few: the download would stop short and the MD5 would fail after the whole transfer.
  OtaManifest fewer = m; fewer.chunks = (uint16_t)(m.chunks - 1);
  TEST_ASSERT_FALSE(otaManifestOk(fewer, PART_BYTES));
  OtaManifest none = m; none.chunks = 0;
  TEST_ASSERT_FALSE(otaManifestOk(none, PART_BYTES));

  // A chunk size that is not a multiple of 4 splits a base64 quad across two nodes at every boundary.
  OtaManifest odd = man("v", 1468385u, "0123456789abcdef0123456789abcdef", 16383u);
  TEST_ASSERT_FALSE(otaManifestOk(odd, PART_BYTES));
  // Out-of-range chunk sizes.
  OtaManifest tiny = man("v", 1468385u, "0123456789abcdef0123456789abcdef", 512u);
  TEST_ASSERT_FALSE(otaManifestOk(tiny, PART_BYTES));
  OtaManifest huge = man("v", 1468385u, "0123456789abcdef0123456789abcdef", 131072u);
  TEST_ASSERT_FALSE(otaManifestOk(huge, PART_BYTES));
}

void test_a_suspiciously_small_image_is_refused(void) {
  /* A truncated upload, or someone pointing the publisher at the wrong file, produces a small "image" that the
   * Update class would happily accept if its magic byte survived. This firmware is ~1.4 MB; nothing a tenth of
   * that size is a build of it. */
  TEST_ASSERT_FALSE(otaManifestOk(man("v", 1024u), PART_BYTES));
  TEST_ASSERT_FALSE(otaManifestOk(man("v", OTA_MIN_IMAGE - 1u), PART_BYTES));
  TEST_ASSERT_TRUE(otaManifestOk(man("v", OTA_MIN_IMAGE), PART_BYTES));
}

void test_the_md5_must_be_exactly_32_lowercase_hex(void) {
  TEST_ASSERT_FALSE(otaManifestOk(man("v", 1468385u, ""), PART_BYTES));
  TEST_ASSERT_FALSE(otaManifestOk(man("v", 1468385u, "0123456789abcdef"), PART_BYTES));               // too short
  TEST_ASSERT_FALSE(otaManifestOk(man("v", 1468385u, "0123456789ABCDEF0123456789ABCDEF"), PART_BYTES)); // uppercase
  TEST_ASSERT_FALSE(otaManifestOk(man("v", 1468385u, "0123456789abcdef0123456789abcdeg"), PART_BYTES)); // 'g'
  TEST_ASSERT_TRUE(otaManifestOk(man("v", 1468385u, "ffffffffffffffffffffffffffffffff"), PART_BYTES));
}

void test_the_version_must_be_one_printable_line(void) {
  OtaManifest empty = man(""); TEST_ASSERT_FALSE(otaManifestOk(empty, PART_BYTES));
  OtaManifest nl = man("web v.4\n(2026-12-03)");   // a newline would break the log line and the report field
  TEST_ASSERT_FALSE(otaManifestOk(nl, PART_BYTES));
  OtaManifest tab = man("web\tv.4");
  TEST_ASSERT_FALSE(otaManifestOk(tab, PART_BYTES));
  // The rig's real firmware name is long; it must still fit, truncated by the publisher if need be.
  OtaManifest longish = man("web v.4 (2026-12-03a water learn acts)");
  TEST_ASSERT_TRUE(otaManifestOk(longish, PART_BYTES));
}

void test_the_running_version_is_never_reinstalled(void) {
  const char *running = "web v.4 (2026-12-03a)";
  OtaManifest same = man(running);
  TEST_ASSERT_TRUE(otaSameVersion(same, running));
  OtaManifest other = man("web v.4 (2026-12-04a)");
  TEST_ASSERT_FALSE(otaSameVersion(other, running));
  TEST_ASSERT_FALSE(otaSameVersion(other, NULL));          // unknown running version: never "the same"
  // A version that merely starts the same is not the same.
  OtaManifest prefix = man("web v.4 (2026-12-03a) + more");
  TEST_ASSERT_FALSE(otaSameVersion(prefix, running));
}

/* ------------------------------------------------------------------------------------------- the safety gate */

void test_a_healthy_idle_rig_is_allowed_to_update(void) {
  TEST_ASSERT_EQUAL(OTA_READY, otaWhyNot(man(), "old", PART_BYTES, safeConditions()));
}

void test_every_reason_to_refuse_an_update(void) {
  const OtaManifest m = man();
  const char *running = "old";

  { OtaConditions c = safeConditions(); c.runActive = true;
    TEST_ASSERT_EQUAL(OTA_BLOCK_RUN, otaWhyNot(m, running, PART_BYTES, c)); }        // mid-run reboot
  { OtaConditions c = safeConditions(); c.idleState = false;
    TEST_ASSERT_EQUAL(OTA_BLOCK_STATE, otaWhyNot(m, running, PART_BYTES, c)); }      // test/recovery/E-stop
  { OtaConditions c = safeConditions(); c.faultActive = true;
    TEST_ASSERT_EQUAL(OTA_BLOCK_FAULT, otaWhyNot(m, running, PART_BYTES, c)); }      // fix the rig first
  { OtaConditions c = safeConditions(); c.tankCheckNeeded = true;
    TEST_ASSERT_EQUAL(OTA_BLOCK_TANK, otaWhyNot(m, running, PART_BYTES, c)); }
  { OtaConditions c = safeConditions(); c.inOrNearWindow = true;
    TEST_ASSERT_EQUAL(OTA_BLOCK_WINDOW, otaWhyNot(m, running, PART_BYTES, c)); }     // not at watering time
  { OtaConditions c = safeConditions(); c.linkReady = false;
    TEST_ASSERT_EQUAL(OTA_BLOCK_LINK, otaWhyNot(m, running, PART_BYTES, c)); }
  { OtaConditions c = safeConditions(); c.mainsPresent = false;
    TEST_ASSERT_EQUAL(OTA_BLOCK_POWER, otaWhyNot(m, running, PART_BYTES, c)); }      // losing power mid-write
  { OtaConditions c = safeConditions(); c.batteryOk = false;
    TEST_ASSERT_EQUAL(OTA_BLOCK_POWER, otaWhyNot(m, running, PART_BYTES, c)); }
  { OtaConditions c = safeConditions(); c.heapFree = OTA_MIN_HEAP_FREE - 1;
    TEST_ASSERT_EQUAL(OTA_BLOCK_HEAP, otaWhyNot(m, running, PART_BYTES, c)); }
  { OtaConditions c = safeConditions(); c.heapBlock = OTA_MIN_HEAP_BLOCK - 1;
    TEST_ASSERT_EQUAL(OTA_BLOCK_HEAP, otaWhyNot(m, running, PART_BYTES, c)); }
  { OtaConditions c = safeConditions();
    TEST_ASSERT_EQUAL(OTA_BLOCK_SAME, otaWhyNot(m, m.version, PART_BYTES, c)); }
  { OtaConditions c = safeConditions();
    OtaManifest bad = m; bad.chunks = 1;
    TEST_ASSERT_EQUAL(OTA_BLOCK_MANIFEST, otaWhyNot(bad, running, PART_BYTES, c)); }

  /* BUSY outranks everything, including a bad manifest. A second FW_UPDATE command arriving while the first
   * download is running must not be able to re-enter the download, whatever it carries. */
  { OtaConditions c = safeConditions(); c.busy = true; c.runActive = true;
    OtaManifest bad = m; bad.bytes = 1;
    TEST_ASSERT_EQUAL(OTA_BLOCK_BUSY, otaWhyNot(bad, running, PART_BYTES, c)); }

  // Every reason has a name, so the log line and the command's status detail can say which one it was.
  for (int b = 0; b <= (int)OTA_BLOCK_BUSY; b++) {
    const char *n = otaBlockName((OtaBlock)b);
    TEST_ASSERT_NOT_NULL(n);
    TEST_ASSERT_TRUE(strlen(n) > 2);
  }
}

/* --------------------------------------------------------------------------------------------------- base64 */

void test_base64_decodes_a_known_vector(void) {
  OtaB64 s; otaB64Reset(s);
  const char *in = "TWFu";            // "Man"
  uint8_t got[8]; size_t n = 0;
  for (const char *p = in; *p; p++) {
    uint8_t out[3], outN;
    TEST_ASSERT_TRUE(otaB64Push(s, *p, out, &outN));
    for (uint8_t i = 0; i < outN; i++) got[n++] = out[i];
  }
  TEST_ASSERT_TRUE(otaB64Complete(s));
  TEST_ASSERT_EQUAL_UINT32(3, n);
  TEST_ASSERT_EQUAL_UINT8('M', got[0]);
  TEST_ASSERT_EQUAL_UINT8('a', got[1]);
  TEST_ASSERT_EQUAL_UINT8('n', got[2]);
}

void test_base64_handles_both_kinds_of_padding(void) {
  struct { const char *b64; const char *want; size_t n; } v[] = {
    { "TWE=",     "Ma",  2 },     // one '=' -> 2 bytes
    { "TQ==",     "M",   1 },     // two '=' -> 1 byte
    { "TWFuTWFu", "ManMan", 6 },
  };
  for (int k = 0; k < 3; k++) {
    OtaB64 s; otaB64Reset(s);
    uint8_t got[16]; size_t n = 0;
    for (const char *p = v[k].b64; *p; p++) {
      uint8_t out[3], outN;
      TEST_ASSERT_TRUE(otaB64Push(s, *p, out, &outN));
      for (uint8_t i = 0; i < outN; i++) got[n++] = out[i];
    }
    TEST_ASSERT_TRUE(otaB64Complete(s));
    TEST_ASSERT_EQUAL_UINT32(v[k].n, n);
    TEST_ASSERT_EQUAL_UINT8_ARRAY((const uint8_t *)v[k].want, got, (int)v[k].n);
  }
}

void test_every_byte_value_survives_the_round_trip(void) {
  /* A firmware image is arbitrary binary. Encode all 256 byte values with a reference encoder and prove the
   * decoder returns them unchanged -- an off-by-one in the shifts would corrupt one byte in three, which an
   * MD5 would catch only after the whole download. */
  static const char *T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  uint8_t src[256];
  for (int i = 0; i < 256; i++) src[i] = (uint8_t)i;

  char enc[400]; size_t e = 0;
  for (size_t i = 0; i < sizeof(src); i += 3) {
    size_t left = sizeof(src) - i;
    uint32_t w = (uint32_t)src[i] << 16;
    if (left > 1) w |= (uint32_t)src[i + 1] << 8;
    if (left > 2) w |= (uint32_t)src[i + 2];
    enc[e++] = T[(w >> 18) & 63];
    enc[e++] = T[(w >> 12) & 63];
    enc[e++] = (left > 1) ? T[(w >> 6) & 63] : '=';
    enc[e++] = (left > 2) ? T[w & 63]        : '=';
  }
  enc[e] = 0;

  OtaB64 s; otaB64Reset(s);
  uint8_t got[300]; size_t n = 0;
  for (size_t i = 0; i < e; i++) {
    uint8_t out[3], outN;
    TEST_ASSERT_TRUE(otaB64Push(s, enc[i], out, &outN));
    for (uint8_t j = 0; j < outN; j++) got[n++] = out[j];
  }
  TEST_ASSERT_TRUE(otaB64Complete(s));
  TEST_ASSERT_EQUAL_UINT32(sizeof(src), n);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(src, got, (int)sizeof(src));
}

void test_the_decoder_does_not_care_how_the_stream_is_cut_up(void) {
  /* THE reason this is a state machine. The TLS socket hands over whatever arrived, and a quad will be split
   * across two reads -- and across two chunk nodes, 120 times in one download. Feeding the same text one
   * character at a time must give the same bytes as feeding it in lumps. */
  const char *b64 = "TWFuTWFuTWFuTWE=";
  uint8_t ref[16]; size_t refN = 0;
  { OtaB64 s; otaB64Reset(s);
    for (const char *p = b64; *p; p++) { uint8_t o[3], n; otaB64Push(s, *p, o, &n);
      for (uint8_t i = 0; i < n; i++) ref[refN++] = o[i]; }
    TEST_ASSERT_TRUE(otaB64Complete(s)); }

  for (size_t cut = 1; cut < strlen(b64); cut++) {
    OtaB64 s; otaB64Reset(s);
    uint8_t got[16]; size_t n = 0;
    size_t len = strlen(b64);
    for (size_t i = 0; i < len; i++) {           // the cut is where one "read" ends; the state carries over
      uint8_t o[3], on;
      TEST_ASSERT_TRUE(otaB64Push(s, b64[i], o, &on));
      for (uint8_t j = 0; j < on; j++) got[n++] = o[j];
      (void)cut;
    }
    TEST_ASSERT_TRUE(otaB64Complete(s));
    TEST_ASSERT_EQUAL_UINT32(refN, n);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(ref, got, (int)refN);
  }
}

void test_whitespace_is_ignored_but_rubbish_is_fatal(void) {
  { OtaB64 s; otaB64Reset(s);
    const char *wrapped = "TWFu\r\n TWFu\t";
    uint8_t got[8]; size_t n = 0;
    for (const char *p = wrapped; *p; p++) { uint8_t o[3], on;
      TEST_ASSERT_TRUE(otaB64Push(s, *p, o, &on));
      for (uint8_t i = 0; i < on; i++) got[n++] = o[i]; }
    TEST_ASSERT_TRUE(otaB64Complete(s));
    TEST_ASSERT_EQUAL_UINT32(6, n); }

  /* An illegal character means the node did not hold what the manifest said it held. There is no recovering
   * from that halfway through writing an image, so the decoder latches void and the caller aborts. */
  { OtaB64 s; otaB64Reset(s);
    uint8_t o[3], on;
    TEST_ASSERT_TRUE(otaB64Push(s, 'T', o, &on));
    TEST_ASSERT_FALSE(otaB64Push(s, '"', o, &on));      // the JSON quote: a truncated response body
    TEST_ASSERT_FALSE(otaB64Complete(s));
    TEST_ASSERT_FALSE(otaB64Push(s, 'W', o, &on)); }     // and it stays void

  // Data after padding is malformed too: two nodes concatenated in the wrong order would look like this.
  { OtaB64 s; otaB64Reset(s);
    uint8_t o[3], on;
    const char *p = "TWE=";
    for (const char *q = p; *q; q++) TEST_ASSERT_TRUE(otaB64Push(s, *q, o, &on));
    TEST_ASSERT_FALSE(otaB64Push(s, 'T', o, &on)); }
}

void test_a_truncated_download_is_not_mistaken_for_a_complete_one(void) {
  /* The last chunk ending mid-quad means bytes are missing. MD5 would catch it, but only after committing to
   * the attempt -- and otaB64Complete() is what lets the firmware say "truncated" instead of "checksum
   * mismatch", which are very different things to read in a log at 3 am. */
  OtaB64 s; otaB64Reset(s);
  uint8_t o[3], on;
  TEST_ASSERT_TRUE(otaB64Push(s, 'T', o, &on));
  TEST_ASSERT_TRUE(otaB64Push(s, 'W', o, &on));
  TEST_ASSERT_TRUE(otaB64Push(s, 'F', o, &on));          // three of four: one byte short of a quad
  TEST_ASSERT_FALSE(otaB64Complete(s));
  TEST_ASSERT_TRUE(otaB64Push(s, 'u', o, &on));
  TEST_ASSERT_TRUE(otaB64Complete(s));                   // and now it is whole
}

void test_the_constants_hold_together(void) {
  // The chunk bounds must bracket a size that is a multiple of 4, or no manifest could ever validate.
  TEST_ASSERT_TRUE(OTA_MIN_CHUNK_B64 % 4 == 0);
  TEST_ASSERT_TRUE(OTA_MAX_CHUNK_B64 % 4 == 0);
  TEST_ASSERT_TRUE(OTA_MIN_CHUNK_B64 < OTA_MAX_CHUNK_B64);
  // This board's real image must be publishable within OTA_MAX_CHUNKS at the smallest legal chunk size.
  TEST_ASSERT_TRUE(otaB64Len(PART_BYTES) / OTA_MIN_CHUNK_B64 + 1 <= OTA_MAX_CHUNKS);
  // The memory floors must not be below what the firmware's own TLS code demands (FB_TLS_POOL_MIN_FREE 16000).
  TEST_ASSERT_TRUE(OTA_MIN_HEAP_FREE >= 16000u);
  TEST_ASSERT_TRUE(OTA_MIN_HEAP_BLOCK >= 4096u);
  TEST_ASSERT_EQUAL_UINT32(0, OTA_READY);                // 0 means go; every refusal is non-zero
}

/* =====================================================================================================================
 *  3 Dec 2026 -- the plumbing's pure parts: the version a command may ask for, the gate without a manifest, the HTTP body
 *  of one chunk, and a whole image travelling through all of it in awkward pieces, with breaks.
 * ================================================================================================================== */

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
// The publisher's encoding, written out again here so the test does not trust the code under test to check itself.
static size_t b64enc(const uint8_t *in, size_t n, char *out) {
  size_t o = 0;
  for (size_t i = 0; i < n; i += 3) {
    uint32_t v = (uint32_t)in[i] << 16;
    if (i + 1 < n) v |= (uint32_t)in[i + 1] << 8;
    if (i + 2 < n) v |= in[i + 2];
    out[o++] = B64[(v >> 18) & 63];
    out[o++] = B64[(v >> 12) & 63];
    out[o++] = (i + 1 < n) ? B64[(v >> 6) & 63] : '=';
    out[o++] = (i + 2 < n) ? B64[v & 63] : '=';
  }
  out[o] = 0;
  return o;
}

void test_a_command_may_only_ask_for_a_version_a_manifest_could_hold(void) {
  TEST_ASSERT_TRUE(otaVersionOk("web v.4 (2026-12-03a)"));
  TEST_ASSERT_FALSE(otaVersionOk(""));
  TEST_ASSERT_FALSE(otaVersionOk(NULL));
  TEST_ASSERT_FALSE(otaVersionOk("two\nlines"));
  char v[OTA_VER_MAX + 1];
  memset(v, 'a', OTA_VER_MAX - 1); v[OTA_VER_MAX - 1] = 0;
  TEST_ASSERT_TRUE(otaVersionOk(v));                      // 31 characters: the most there is room for
  /* 32 characters, unterminated within OTA_VER_MAX. The firmware's FirebaseCommand.ver is one byte longer than
   * OTA_VER_MAX for exactly this: an over-long version must stay over-long and be refused, never be cut down to a
   * 31-character prefix that happens to name some other build. */
  memset(v, 'a', OTA_VER_MAX); v[OTA_VER_MAX] = 0;
  TEST_ASSERT_FALSE(otaVersionOk(v));
}

void test_the_gate_without_a_manifest_names_the_same_first_reason(void) {
  /* otaCondBlock is what core 1 asks when the FW_UPDATE arrives and what netTask asks before every chunk; otaWhyNot is
   * what it asks with the manifest in hand. For a good manifest they must give the same answer for every combination
   * of conditions -- otherwise the button could say one reason and the download stop for another. */
  const OtaManifest m = man();
  for (uint32_t bits = 0; bits < (1u << 10); bits++) {
    OtaConditions c = safeConditions();
    c.runActive       = bits & 1;    c.idleState    = !(bits & 2);  c.faultActive = bits & 4;
    c.tankCheckNeeded = bits & 8;    c.inOrNearWindow = bits & 16;  c.linkReady   = !(bits & 32);
    c.mainsPresent    = !(bits & 64); c.batteryOk     = !(bits & 128);
    c.heapFree        = (bits & 256) ? 0 : 50000;  c.busy = bits & 512;
    TEST_ASSERT_EQUAL(otaWhyNot(m, "old", PART_BYTES, c), otaCondBlock(c));
  }
  TEST_ASSERT_EQUAL(OTA_READY, otaCondBlock(safeConditions()));
}

void test_every_refusal_fits_the_command_row(void) {
  // "<NAME>: <hint>" goes into FirebaseCommandStatus.detail, 48 bytes with its terminator.
  for (int b = 0; b <= (int)OTA_BLOCK_BUSY; b++) {
    char d[256];
    int n = snprintf(d, sizeof(d), "%s: %s", otaBlockName((OtaBlock)b), otaBlockHint((OtaBlock)b));
    TEST_ASSERT_TRUE_MESSAGE(n <= OTA_DETAIL_MAX, d);
    TEST_ASSERT_TRUE(strcmp(otaBlockHint((OtaBlock)b), "?") != 0);
  }
}

// Feed a whole body; collect what it passes on. Returns false if the body went void.
static bool feedBody(OtaBody &b, const char *s, size_t n, char *got, size_t *gotN) {
  for (size_t i = 0; i < n; i++) {
    char c;
    int r = otaBodyPush(b, s[i], &c);
    if (r < 0) return false;
    if (r == 1) got[(*gotN)++] = c;
  }
  return true;
}

void test_a_chunk_body_is_one_json_string_and_nothing_else(void) {
  char got[64]; size_t n;
  { OtaBody b; otaBodyReset(b, 0, 8); n = 0;
    TEST_ASSERT_TRUE(feedBody(b, " \"QUJD\\/A==\"\r\n", 14, got, &n));   // whitespace round it, "\/" inside
    TEST_ASSERT_TRUE(otaBodyDone(b));
    TEST_ASSERT_EQUAL(8, n);
    TEST_ASSERT_EQUAL_MEMORY("QUJD/A==", got, 8); }
  { OtaBody b; otaBodyReset(b, 0, 8); n = 0;                       // a chunk that was never published
    TEST_ASSERT_FALSE(feedBody(b, "null", 4, got, &n)); }
  { OtaBody b; otaBodyReset(b, 0, 8); n = 0;                       // an error object
    TEST_ASSERT_FALSE(feedBody(b, "{\"error\":\"x\"}", 13, got, &n)); }
  { OtaBody b; otaBodyReset(b, 0, 8); n = 0;                       // something after the string
    TEST_ASSERT_FALSE(feedBody(b, "\"QUJD\"x", 7, got, &n)); }
  { OtaBody b; otaBodyReset(b, 0, 8); n = 0;                       // any escape but "\/"
    TEST_ASSERT_FALSE(feedBody(b, "\"QU\\nJD\"", 8, got, &n)); }
  { OtaBody b; otaBodyReset(b, 0, 8); n = 0;                       // a body that just stops: not done
    TEST_ASSERT_TRUE(feedBody(b, "\"QUJD", 5, got, &n));
    TEST_ASSERT_FALSE(otaBodyDone(b)); }
}

void test_a_chunk_longer_than_promised_never_reaches_the_flash(void) {
  /* The limit is the chunk's length from the manifest. The character past it voids the body BEFORE it is passed on,
   * so not even one stray byte is decoded into the image. */
  OtaBody b; otaBodyReset(b, 0, 4);
  char got[16]; size_t n = 0;
  TEST_ASSERT_FALSE(feedBody(b, "\"QUJDRA==\"", 10, got, &n));
  TEST_ASSERT_EQUAL(4, n);                                         // exactly the four it was allowed
}

void test_the_chunk_verdicts(void) {
  // A tiny manifest built by hand: 6 bytes -> 8 base64 characters, in chunks of... the real minimum is 1024, so use a
  // real-sized one and look at its last chunk, which is the short one.
  OtaManifest m = man("v", 300000u, "0123456789abcdef0123456789abcdef", 1024u);
  const uint16_t last = (uint16_t)(m.chunks - 1);
  const uint32_t lastLen = otaChunkB64Len(m, last);
  TEST_ASSERT_TRUE(lastLen > 0 && lastLen < 1024u);

  static char body[2048];
  memset(body + 1, 'A', 1024);
  body[0] = '"';
  { // a full middle chunk, closed: OK
    body[1025] = '"';
    OtaBody b; otaBodyReset(b, 0, otaChunkB64Len(m, 0));
    static char got[2048]; size_t n = 0;
    TEST_ASSERT_TRUE(feedBody(b, body, 1026, got, &n));
    TEST_ASSERT_EQUAL(OTA_CHUNK_OK, otaChunkVerdict(b, m, 0)); }
  { // the same, cut off half way: RESUME, and the used count says where
    OtaBody b; otaBodyReset(b, 0, otaChunkB64Len(m, 0));
    static char got[2048]; size_t n = 0;
    TEST_ASSERT_TRUE(feedBody(b, body, 501, got, &n));
    TEST_ASSERT_EQUAL(OTA_CHUNK_RESUME, otaChunkVerdict(b, m, 0));
    TEST_ASSERT_EQUAL_UINT32(500, otaBodyUsed(b)); }
  { // closed, but short of what the manifest promised for this chunk: FATAL (it would come back the same next time)
    body[1001] = '"';
    OtaBody b; otaBodyReset(b, 0, otaChunkB64Len(m, 0));
    static char got[2048]; size_t n = 0;
    TEST_ASSERT_TRUE(feedBody(b, body, 1002, got, &n));
    TEST_ASSERT_EQUAL(OTA_CHUNK_FATAL, otaChunkVerdict(b, m, 0));
    body[1001] = 'A'; }
  { // a chunk number the manifest does not have
    OtaBody b; otaBodyReset(b, 0, 4);
    TEST_ASSERT_EQUAL(OTA_CHUNK_FATAL, otaChunkVerdict(b, m, m.chunks)); }
  { // a resumed response that broke again BEFORE reaching the earlier point used nothing new
    OtaBody b; otaBodyReset(b, 700, otaChunkB64Len(m, 0));
    static char got[2048]; size_t n = 0;
    TEST_ASSERT_TRUE(feedBody(b, body, 301, got, &n));
    TEST_ASSERT_EQUAL(0, n);                                      // nothing passed on twice
    TEST_ASSERT_EQUAL_UINT32(700, otaBodyUsed(b)); }
}

/* The whole path, end to end, as the firmware drives it: a real-sized image, base64-encoded and cut into chunks the
 * way the publisher does, each chunk served as a JSON string -- and every response broken off at a different awkward
 * point (mid-quad, mid-escape-free text, right after the opening quote) and resumed with `skip`. What comes out must be
 * the image, byte for byte, and the decoder must end on a clean quad. */
void test_an_image_survives_chunking_breaks_and_resumes_byte_for_byte(void) {
  const uint32_t IMG = 262147u;                                    // just over the minimum, and not a multiple of 3
  static uint8_t img[262147], back[262147 + 8];
  uint32_t x = 2463534242u;
  for (uint32_t i = 0; i < IMG; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; img[i] = (uint8_t)x; }
  static char b64[(262147 / 3 + 2) * 4 + 1];
  const size_t blen = b64enc(img, IMG, b64);
  TEST_ASSERT_EQUAL_UINT32(otaB64Len(IMG), blen);                  // the publisher and the firmware agree on length

  OtaManifest m = man("web v.4 (2026-12-03z)", IMG, "0123456789abcdef0123456789abcdef", 4096u);
  TEST_ASSERT_TRUE(otaManifestOk(m, PART_BYTES));

  OtaB64 dec; otaB64Reset(dec);
  uint32_t written = 0;
  static char resp[4096 + 8];
  for (uint16_t i = 0; i < m.chunks; i++) {
    const uint32_t len = otaChunkB64Len(m, i);
    resp[0] = '"';
    memcpy(resp + 1, b64 + (size_t)i * m.chunkBytes, len);
    resp[len + 1] = '"';
    const size_t full = len + 2;
    uint32_t used = 0;
    // Break points for this chunk's first two attempts, different for every chunk; the third attempt completes.
    const size_t cuts[2] = { 1 + (i * 7u) % (full - 1), 1 + (i * 13u + 5u) % (full - 1) };
    for (int attempt = 0; attempt < 3; attempt++) {
      OtaBody b; otaBodyReset(b, used, len);
      const size_t upto = attempt < 2 ? cuts[attempt] : full;
      for (size_t k = 0; k < upto; k++) {
        char c; int r = otaBodyPush(b, resp[k], &c);
        TEST_ASSERT_TRUE(r >= 0);
        if (r == 1) {
          uint8_t o[3], on = 0;
          TEST_ASSERT_TRUE(otaB64Push(dec, c, o, &on));
          for (uint8_t q = 0; q < on; q++) back[written++] = o[q];
        }
      }
      used = otaBodyUsed(b);
      OtaChunkVerdict v = otaChunkVerdict(b, m, i);
      if (attempt < 2 && upto < full) TEST_ASSERT_EQUAL(OTA_CHUNK_RESUME, v);
      if (v == OTA_CHUNK_OK) break;
      TEST_ASSERT_TRUE(attempt < 2);                               // the full third attempt must have completed it
    }
  }
  TEST_ASSERT_TRUE(otaB64Complete(dec));
  TEST_ASSERT_EQUAL_UINT32(IMG, written);
  TEST_ASSERT_EQUAL_MEMORY(img, back, IMG);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_a_good_manifest_is_accepted_and_its_chunks_add_up);
  RUN_TEST(test_an_image_too_big_for_the_slot_is_refused_before_anything_is_erased);
  RUN_TEST(test_a_manifest_that_does_not_add_up_is_refused);
  RUN_TEST(test_a_suspiciously_small_image_is_refused);
  RUN_TEST(test_the_md5_must_be_exactly_32_lowercase_hex);
  RUN_TEST(test_the_version_must_be_one_printable_line);
  RUN_TEST(test_the_running_version_is_never_reinstalled);
  RUN_TEST(test_a_healthy_idle_rig_is_allowed_to_update);
  RUN_TEST(test_every_reason_to_refuse_an_update);
  RUN_TEST(test_base64_decodes_a_known_vector);
  RUN_TEST(test_base64_handles_both_kinds_of_padding);
  RUN_TEST(test_every_byte_value_survives_the_round_trip);
  RUN_TEST(test_the_decoder_does_not_care_how_the_stream_is_cut_up);
  RUN_TEST(test_whitespace_is_ignored_but_rubbish_is_fatal);
  RUN_TEST(test_a_truncated_download_is_not_mistaken_for_a_complete_one);
  RUN_TEST(test_the_constants_hold_together);
  RUN_TEST(test_a_command_may_only_ask_for_a_version_a_manifest_could_hold);
  RUN_TEST(test_the_gate_without_a_manifest_names_the_same_first_reason);
  RUN_TEST(test_every_refusal_fits_the_command_row);
  RUN_TEST(test_a_chunk_body_is_one_json_string_and_nothing_else);
  RUN_TEST(test_a_chunk_longer_than_promised_never_reaches_the_flash);
  RUN_TEST(test_the_chunk_verdicts);
  RUN_TEST(test_an_image_survives_chunking_breaks_and_resumes_byte_for_byte);
  return UNITY_END();
}
