/* lzss.c - small LZSS compressor for files saved on the Beeb.
 *
 * Format: "RZ1" 0, original length (4 bytes, little-endian), then groups of
 * one flag byte followed by up to 8 items. Flag bit set = a literal byte;
 * clear = a 2-byte match: 12-bit distance back (1-4096) and 4-bit length (3-18).
 * Rogue's save files shrink from about 38K to 5K, so they fit on a DFS disc.
 */
#include <stdlib.h>
#include <string.h>
#include "lzss.h"

#define WINDOW   4096
#define MINMATCH 3
#define MAXMATCH 18

static const unsigned char magic[4] = { 'R', 'Z', '1', 0 };

int lzss_is_packed(const unsigned char *src, int len)
{
    return len >= 8 && memcmp(src, magic, 4) == 0;
}

int lzss_unpacked_size(const unsigned char *src)
{
    return src[4] | (src[5] << 8) | (src[6] << 16) | (src[7] << 24);
}

/* Compress src[0..len) into a newly malloc'd buffer; returns its length, or -1. */
int lzss_pack(const unsigned char *src, int len, unsigned char **out)
{
    int cap = 8 + len + len / 8 + 16;          /* worst case: all literals */
    unsigned char *dst = malloc(cap);
    if (!dst) return -1;
    memcpy(dst, magic, 4);
    dst[4] = len & 0xFF; dst[5] = (len >> 8) & 0xFF;
    dst[6] = (len >> 16) & 0xFF; dst[7] = (len >> 24) & 0xFF;
    int o = 8, i = 0;
    while (i < len) {
        int flagpos = o++;
        unsigned char flags = 0;
        for (int bit = 0; bit < 8 && i < len; bit++) {
            int best_len = 0, best_dist = 0;
            int start = i > WINDOW ? i - WINDOW : 0;
            int maxlen = len - i < MAXMATCH ? len - i : MAXMATCH;
            for (int j = i - 1; j >= start && best_len < maxlen; j--) {
                if (src[j] != src[i]) continue;
                int k = 1;
                while (k < maxlen && src[j + k] == src[i + k]) k++;
                if (k > best_len) { best_len = k; best_dist = i - j; }
            }
            if (best_len >= MINMATCH) {
                int d = best_dist - 1;                     /* 0..4095 */
                dst[o++] = d & 0xFF;
                dst[o++] = ((d >> 8) << 4) | (best_len - MINMATCH);
                i += best_len;
            } else {
                flags |= 1 << bit;
                dst[o++] = src[i++];
            }
        }
        dst[flagpos] = flags;
    }
    *out = dst;
    return o;
}

/* Decompress a packed buffer into a newly malloc'd buffer; returns its length, or -1. */
int lzss_unpack(const unsigned char *src, int len, unsigned char **out)
{
    if (!lzss_is_packed(src, len)) return -1;
    int n = lzss_unpacked_size(src);
    unsigned char *dst = malloc(n > 0 ? n : 1);
    if (!dst) return -1;
    int i = 8, o = 0;
    while (o < n && i < len) {
        unsigned char flags = src[i++];
        for (int bit = 0; bit < 8 && o < n && i < len; bit++) {
            if (flags & (1 << bit)) {
                dst[o++] = src[i++];
            } else {
                if (i + 1 >= len) { free(dst); return -1; }
                int d = src[i] | ((src[i + 1] >> 4) << 8);
                int l = (src[i + 1] & 0x0F) + MINMATCH;
                i += 2;
                int from = o - (d + 1);
                if (from < 0) { free(dst); return -1; }
                for (int k = 0; k < l && o < n; k++)
                    dst[o++] = dst[from + k];
            }
        }
    }
    if (o != n) { free(dst); return -1; }
    *out = dst;
    return n;
}
