// HMAC-SHA256 from Windows' own CNG.
#include <windows.h>
#include <bcrypt.h>
#include <stddef.h>
#include <stdint.h>

#ifndef NT_SUCCESS
#define NT_SUCCESS(s) (((NTSTATUS)(s)) >= 0)
#endif

uint32_t orlok_hmac_sha256(const uint8_t *key, size_t key_len, const uint8_t *msg, size_t msg_len, uint8_t *out, size_t out_len) {
    if (out_len < 32 || key_len == 0 || key_len > 1024 || msg_len > 0x7FFFFFFF) return 0;
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE h = NULL;
    uint32_t done = 0;
    if (NT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG))
        && NT_SUCCESS(BCryptCreateHash(alg, &h, NULL, 0, (PUCHAR)key, (ULONG)key_len, 0))
        && NT_SUCCESS(BCryptHashData(h, (PUCHAR)msg, (ULONG)msg_len, 0))
        && NT_SUCCESS(BCryptFinishHash(h, out, 32, 0)))
        done = 32;
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    return done;
}
