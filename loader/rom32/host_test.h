// rom32's test on a computer (host_test.c): the kernel's calls and the card's files, stood in for with the C library.
#include <stdio.h>
#include <stdlib.h>
static u8 host_tls[0x100];
static inline u8 *tls(void) { return host_tls; }
static u32 svc_send(u32 h) { (void)h; return 0xE401; }
static u32 svc_send_user(void *b, u32 s, u32 h) { (void)b, (void)s, (void)h; return 0xE401; }
static void svc_debug(const char *s, u32 n) { fwrite(s, 1, n, stdout); }
static void svc_sleep(u64 ns) { (void)ns; }
static FILE *host_files[8];
static u32 host_file_count;
const char *host_map, *host_nsp[2];
static u32 host_open_file(const char *path, u32 *file) {
    const char *real = !strcmp(path, "/nx2-flow/rom32.map") ? host_map : !strncmp(path, "/nx2-flow/", 10) ? host_nsp[0] : NULL;
    if (!real) return 0x202;
    FILE *f = fopen(real, "rb");
    if (!f) return 0x202;
    host_files[host_file_count] = f;
    *file = ++host_file_count;
    return 0;
}
