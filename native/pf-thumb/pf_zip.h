/* task PF P7 (H37, lane O): find a picture at the front of a Fortuan 4:2:1 song file (.421) without the zip table.
   A .421 starts with plain stored parts (spec section 2 and the Opus review 1): mimetype "application/x-fortuan-song", then
   preview/icon.png (512 x 512) and preview/wide.png (1280 x 720), each with its real sizes and CRC in the local header. This reader walks at
   most 8 local headers inside the bytes it was given (the caller reads the first 1 MB), accepts only stored parts without a data descriptor,
   checks the CRC, and never trusts a size past the buffer. No knowledge of the song itself. Shared by the Windows thumbnail DLL and the tests;
   the Mac extension has the same walk in Swift (mac/PFZip.swift). Plain C, no allocation. */
#ifndef PF_ZIP_H
#define PF_ZIP_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#define PF_MIME "application/x-fortuan-song"
static uint32_t pf_u32(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t pf_u16(const unsigned char *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t pf_crc32(const unsigned char *b, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; i++) { c ^= b[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u))); }
  return c ^ 0xFFFFFFFFu;
}
/* returns 1 and the data's offset and length when `name` is found; 0 when the file is not a song or the part is missing or damaged */
static int pf_find(const unsigned char *b, size_t n, const char *name, size_t *off, size_t *len) {
  size_t o = 0, want = strlen(name);
  for (int k = 0; k < 8; k++) {
    if (n < 30 || o > n - 30 || pf_u32(b + o) != 0x04034b50u) return 0;
    uint16_t fl = pf_u16(b + o + 6), m = pf_u16(b + o + 8), nl = pf_u16(b + o + 26), xl = pf_u16(b + o + 28);
    uint32_t crc = pf_u32(b + o + 14), cs = pf_u32(b + o + 18), us = pf_u32(b + o + 22);
    if ((fl & 8) || m != 0 || cs != us || cs == 0xFFFFFFFFu) return 0;
    size_t d = o + 30 + (size_t)nl + (size_t)xl;
    if (d > n || cs > n - d) return 0;
    const unsigned char *nm = b + o + 30;
    if (k == 0 && !(nl == 8 && !memcmp(nm, "mimetype", 8) && cs == sizeof(PF_MIME) - 1 && !memcmp(b + d, PF_MIME, cs))) return 0;
    if (nl == want && !memcmp(nm, name, want)) {
      if (pf_crc32(b + d, cs) != crc) return 0;
      *off = d; *len = cs; return 1;
    }
    o = d + cs;
  }
  return 0;
}
#endif
