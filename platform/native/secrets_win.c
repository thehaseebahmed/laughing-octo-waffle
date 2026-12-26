// Windows: API keys in the Credential Manager, as generic credentials named "Orlok:<provider>" for this user.
#include <windows.h>
#include <wincred.h>
#include <stdint.h>
#include <string.h>

static int target(const uint8_t *who, uint64_t length, wchar_t *out, int room) {
    char narrow[128] = "Orlok:";
    if (length == 0 || length > sizeof narrow - 7) return 0;
    memcpy(narrow + 6, who, length);
    narrow[6 + length] = 0;
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, narrow, -1, out, room) > 0;
}

uint32_t orlok_secret_put(const uint8_t *who, uint64_t who_length, const uint8_t *secret, uint64_t length) {
    wchar_t name[160];
    if (!target(who, who_length, name, 160) || length == 0 || length > CRED_MAX_CREDENTIAL_BLOB_SIZE) return 0;
    CREDENTIALW c = { 0 };
    c.Type = CRED_TYPE_GENERIC;
    c.TargetName = name;
    c.Comment = L"Orlok: an API key for AI";
    c.CredentialBlobSize = (DWORD)length;
    c.CredentialBlob = (LPBYTE)secret;
    c.Persist = CRED_PERSIST_LOCAL_MACHINE;
    c.UserName = L"Orlok";
    return CredWriteW(&c, 0) ? 1 : 0;
}

uint64_t orlok_secret_get(const uint8_t *who, uint64_t who_length, uint8_t *out, uint64_t room) {
    wchar_t name[160];
    if (!target(who, who_length, name, 160)) return 0;
    PCREDENTIALW c = NULL;
    if (!CredReadW(name, CRED_TYPE_GENERIC, 0, &c) || !c) return 0;
    uint64_t length = c->CredentialBlobSize;
    if (length <= room) memcpy(out, c->CredentialBlob, length);
    SecureZeroMemory(c->CredentialBlob, c->CredentialBlobSize);
    CredFree(c);
    return length;
}

uint32_t orlok_secret_drop(const uint8_t *who, uint64_t who_length) {
    wchar_t name[160];
    if (!target(who, who_length, name, 160)) return 0;
    return CredDeleteW(name, CRED_TYPE_GENERIC, 0) || GetLastError() == ERROR_NOT_FOUND;
}
