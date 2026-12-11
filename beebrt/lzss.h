/* lzss.h - small LZSS compressor used for files saved on the Beeb */
#ifndef LZSS_H
#define LZSS_H

int lzss_is_packed(const unsigned char *src, int len);
int lzss_unpacked_size(const unsigned char *src);
int lzss_pack(const unsigned char *src, int len, unsigned char **out);    /* returns packed length or -1 */
int lzss_unpack(const unsigned char *src, int len, unsigned char **out);  /* returns unpacked length or -1 */

#endif
