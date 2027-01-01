/* A disc image that is packed as a CHD (Compressed Hunks of Data, the format of MAME's chdman): reads any part of the image in it. C, so that the Windows setup (sources.cpp) and the Linux setup (linux_setup/engine/ps3.py, as a small library) use the same code.
   What is read: version 5, made by "chdman createdvd" from a decrypted image, whole in itself. The unpacking is libchdr's (third_party/libchdr), the same library and version as in RPCS3. One reader is for one thread at a time. */
#ifndef DISC_CHD_H
#define DISC_CHD_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#ifdef _WIN32
#define DISC_CHD_API
#else
#define DISC_CHD_API __attribute__((visibility("default")))
#endif
typedef struct DiscChd DiscChd;
typedef int (*DiscChdRead)(void* user, uint64_t at, void* to, size_t bytes);    /* reads from the packed file; 0: not all of it was there */
enum { DISC_CHD_RIGHT, DISC_CHD_DAMAGED, DISC_CHD_OTHER_KIND, DISC_CHD_NO_MEMORY };      /* OTHER_KIND: of a CD or a hard disk, of an older version, or only the difference to another CHD */
DISC_CHD_API int disc_chd_is(const void* first_bytes, size_t bytes);           /* the first 8 bytes say it, whatever the file is called */
DISC_CHD_API DiscChd* disc_chd_open(DiscChdRead read, void* user, uint64_t packed_bytes, int* why);
DISC_CHD_API uint64_t disc_chd_bytes(const DiscChd*);                          /* of the image, unpacked */
DISC_CHD_API int disc_chd_read(DiscChd*, uint64_t at, void* to, size_t bytes);  /* 0: behind the end, or damaged. Every block is checked against its sum */
DISC_CHD_API void disc_chd_close(DiscChd*);
#ifndef _WIN32
DISC_CHD_API DiscChd* disc_chd_open_file(int file, uint64_t packed_bytes, int* why);      /* an open file; it stays the caller's */
#endif
#ifdef __cplusplus
}
#endif
#endif
