// HMAC-SHA256 from the system's OpenSSL, found when it is first needed. Linux has no other cryptography that every
// desktop brings along, and Blood's own is not audited.
#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>

typedef const void *(*orlok_md_fn)(void);
typedef unsigned char *(*orlok_hmac_fn)(const void *md, const void *key, int key_len, const unsigned char *d, size_t n, unsigned char *out, unsigned int *out_len);

static orlok_md_fn sha256;
static orlok_hmac_fn hmac;

static int found(void) {
    if (hmac && sha256) return 1;
    const char *names[] = {"libcrypto.so.3", "libcrypto.so.1.1", "libcrypto.so"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        void *lib = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
        if (!lib) continue;
        sha256 = (orlok_md_fn)dlsym(lib, "EVP_sha256");
        hmac = (orlok_hmac_fn)dlsym(lib, "HMAC");
        if (hmac && sha256) return 1;
        dlclose(lib);
    }
    return 0;
}

uint32_t orlok_hmac_sha256(const uint8_t *key, size_t key_len, const uint8_t *msg, size_t msg_len, uint8_t *out, size_t out_len) {
    if (out_len < 32 || key_len == 0 || key_len > 1024 || !found()) return 0;
    unsigned int n = 0;
    if (!hmac(sha256(), key, (int)key_len, msg, msg_len, out, &n) || n != 32) return 0;
    return 32;
}
