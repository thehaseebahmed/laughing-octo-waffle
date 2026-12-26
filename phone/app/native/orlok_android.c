// What Orlok's Blood code asks of Java on Android, and what Java hands it. Every C function that Blood calls starts
// with orlok_.
//
// - Java's orders reach the sync through a pipe: four bytes of length, most significant first, then a JSON object.
// - The sync's news, and what the screen asks for, go to static methods of dev.orlok.app.Hub.
// - The HMAC is javax.crypto's: Blood's own cryptography is not audited.
#include <errno.h>
#include <fcntl.h>
#include <jni.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ORLOK_EXPORT __attribute__((visibility("default")))
#define ORLOK_ORDER_MOST (4u << 20)

extern int32_t blood_android_register_view(uint64_t java_vm);
extern int32_t orlok_node_main(const uint8_t *folder, size_t folder_len, const uint8_t *name, size_t name_len);

static JavaVM *g_vm;
static jclass g_hub, g_mac, g_key;
static jmethodID g_news, g_ask, g_mac_get, g_mac_init, g_mac_final, g_key_new;
static int g_orders[2] = {-1, -1};
static pthread_mutex_t g_writing = PTHREAD_MUTEX_INITIALIZER;

// The order being read: its length, then its bytes.
static uint8_t g_head[4];
static size_t g_head_got;
static uint8_t *g_body;
static size_t g_body_len, g_body_got;

static JNIEnv *env_here(void) {
    JNIEnv *env = NULL;
    if (!g_vm) return NULL;
    if ((*g_vm)->GetEnv(g_vm, (void **)&env, JNI_VERSION_1_6) == JNI_OK) return env;
    if ((*g_vm)->AttachCurrentThread(g_vm, &env, NULL) != JNI_OK) return NULL;
    return env;
}

static jbyteArray bytes_of(JNIEnv *env, const uint8_t *p, size_t n) {
    jbyteArray a = (*env)->NewByteArray(env, (jsize)n);
    if (a && n) (*env)->SetByteArrayRegion(env, a, 0, (jsize)n, (const jbyte *)p);
    return a;
}

static jclass global_class(JNIEnv *env, const char *name) {
    jclass local = (*env)->FindClass(env, name);
    if (!local) { (*env)->ExceptionClear(env); return NULL; }
    jclass global = (jclass)(*env)->NewGlobalRef(env, local);
    (*env)->DeleteLocalRef(env, local);
    return global;
}

static jint native_run(JNIEnv *env, jclass cls, jbyteArray folder, jbyteArray name);
static void native_order(JNIEnv *env, jclass cls, jbyteArray json);

// Blood's library exports only its own names and Android's entry points, so Java could not find a
// Java_dev_orlok_app_Native_* function by its name. They are handed to the class here instead.
static int register_native(JNIEnv *env) {
    jclass cls = (*env)->FindClass(env, "dev/orlok/app/Native");
    if (!cls) { (*env)->ExceptionClear(env); return -1; }
    static const JNINativeMethod methods[] = {
        {"run", "([B[B)I", (void *)native_run},
        {"order", "([B)V", (void *)native_order},
    };
    int bad = (*env)->RegisterNatives(env, cls, methods, sizeof(methods) / sizeof(methods[0])) != JNI_OK;
    (*env)->DeleteLocalRef(env, cls);
    if (bad) { (*env)->ExceptionClear(env); return -1; }
    return 0;
}

ORLOK_EXPORT jint JNI_OnLoad(JavaVM *vm, void *reserved) {
    (void)reserved;
    g_vm = vm;
    if (blood_android_register_view((uint64_t)(uintptr_t)vm) == JNI_ERR) return JNI_ERR;
    JNIEnv *env = env_here();
    if (!env) return JNI_ERR;
    if (register_native(env) != 0) return JNI_ERR;
    // Found here, where the app's own class loader is: another thread would only see the system's.
    g_hub = global_class(env, "dev/orlok/app/Hub");
    g_mac = global_class(env, "javax/crypto/Mac");
    g_key = global_class(env, "javax/crypto/spec/SecretKeySpec");
    if (!g_hub || !g_mac || !g_key) return JNI_ERR;
    g_news = (*env)->GetStaticMethodID(env, g_hub, "news", "([B)V");
    g_ask = (*env)->GetStaticMethodID(env, g_hub, "ask", "(I[B)V");
    g_mac_get = (*env)->GetStaticMethodID(env, g_mac, "getInstance", "(Ljava/lang/String;)Ljavax/crypto/Mac;");
    g_mac_init = (*env)->GetMethodID(env, g_mac, "init", "(Ljava/security/Key;)V");
    g_mac_final = (*env)->GetMethodID(env, g_mac, "doFinal", "([B)[B");
    g_key_new = (*env)->GetMethodID(env, g_key, "<init>", "([BLjava/lang/String;)V");
    if (!g_news || !g_ask || !g_mac_get || !g_mac_init || !g_mac_final || !g_key_new) return JNI_ERR;
    if (pipe2(g_orders, O_CLOEXEC) != 0) return JNI_ERR;
    fcntl(g_orders[0], F_SETFL, fcntl(g_orders[0], F_GETFL) | O_NONBLOCK);
    return JNI_VERSION_1_6;
}

// Runs the sync on the calling thread until Java orders it to stop.
static jint native_run(JNIEnv *env, jclass cls, jbyteArray folder, jbyteArray name) {
    (void)cls;
    jsize fl = (*env)->GetArrayLength(env, folder), nl = (*env)->GetArrayLength(env, name);
    jbyte *f = (*env)->GetByteArrayElements(env, folder, NULL);
    jbyte *n = (*env)->GetByteArrayElements(env, name, NULL);
    int32_t done = orlok_node_main((const uint8_t *)f, (size_t)fl, (const uint8_t *)n, (size_t)nl);
    (*env)->ReleaseByteArrayElements(env, folder, f, JNI_ABORT);
    (*env)->ReleaseByteArrayElements(env, name, n, JNI_ABORT);
    return done;
}

static int write_all(int fd, const uint8_t *p, size_t n) {
    while (n) {
        ssize_t w = write(fd, p, n);
        if (w < 0) { if (errno == EINTR) continue; return -1; }
        p += w;
        n -= (size_t)w;
    }
    return 0;
}

// One order for the sync. It may wait while the sync reads a long one, so Java never calls it on its main thread.
static void native_order(JNIEnv *env, jclass cls, jbyteArray json) {
    (void)cls;
    jsize n = (*env)->GetArrayLength(env, json);
    if (n <= 0 || (size_t)n > ORLOK_ORDER_MOST || g_orders[1] < 0) return;
    jbyte *p = (*env)->GetByteArrayElements(env, json, NULL);
    uint8_t head[4] = {(uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n};
    pthread_mutex_lock(&g_writing);
    if (write_all(g_orders[1], head, 4) == 0) write_all(g_orders[1], (const uint8_t *)p, (size_t)n);
    pthread_mutex_unlock(&g_writing);
    (*env)->ReleaseByteArrayElements(env, json, p, JNI_ABORT);
}

// Reads what the pipe has. True once a whole order is held.
static int order_held(void) {
    for (;;) {
        if (g_head_got < 4) {
            ssize_t r = read(g_orders[0], g_head + g_head_got, 4 - g_head_got);
            if (r <= 0) return 0;
            g_head_got += (size_t)r;
            if (g_head_got < 4) continue;
            g_body_len = ((size_t)g_head[0] << 24) | ((size_t)g_head[1] << 16) | ((size_t)g_head[2] << 8) | g_head[3];
            if (g_body_len == 0 || g_body_len > ORLOK_ORDER_MOST) { g_head_got = 0; continue; }
            g_body = malloc(g_body_len);
            g_body_got = 0;
            if (!g_body) { g_head_got = 0; return 0; }
        }
        if (g_body_got == g_body_len) return 1;
        ssize_t r = read(g_orders[0], g_body + g_body_got, g_body_len - g_body_got);
        if (r <= 0) return 0;
        g_body_got += (size_t)r;
    }
}

// The next order's length, copied into `out` and forgotten only when it all fits. 0 when there is none.
ORLOK_EXPORT uint64_t orlok_next_order(uint8_t *out, size_t cap) {
    if (g_orders[0] < 0 || !order_held()) return 0;
    uint64_t n = g_body_len;
    if (cap >= n && out) {
        memcpy(out, g_body, n);
        free(g_body);
        g_body = NULL;
        g_head_got = 0;
        g_body_len = g_body_got = 0;
    }
    return n;
}

// Sleeps until an order comes, a socket is ready, or the time passes.
ORLOK_EXPORT int32_t orlok_wait(const int32_t *fds, size_t n, const uint8_t *writes, size_t writes_len, int32_t timeout_ms) {
    if (n > 256) n = 256;
    struct pollfd all[257];
    all[0] = (struct pollfd){.fd = g_orders[0], .events = POLLIN};
    for (size_t i = 0; i < n; i++)
        all[i + 1] = (struct pollfd){.fd = fds[i], .events = (short)(POLLIN | (i < writes_len && writes[i] ? POLLOUT : 0))};
    // An order that is half read is waiting already.
    if (g_head_got > 0) timeout_ms = 0;
    int got = poll(all, (nfds_t)(n + 1), timeout_ms < 0 ? 0 : timeout_ms);
    return got < 0 ? 0 : got;
}

static void call_hub(jmethodID method, int with_int, uint32_t what, const uint8_t *p, size_t n) {
    JNIEnv *env = env_here();
    if (!env || !g_hub) return;
    jbyteArray a = bytes_of(env, p, n);
    if (!a) { (*env)->ExceptionClear(env); return; }
    if (with_int) (*env)->CallStaticVoidMethod(env, g_hub, method, (jint)what, a);
    else (*env)->CallStaticVoidMethod(env, g_hub, method, a);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->DeleteLocalRef(env, a);
}

ORLOK_EXPORT void orlok_news(const uint8_t *line, size_t n) { call_hub(g_news, 0, 0, line, n); }

ORLOK_EXPORT void orlok_ask(uint32_t what, const uint8_t *data, size_t n) { call_hub(g_ask, 1, what, data, n); }

ORLOK_EXPORT uint32_t orlok_hmac_sha256(const uint8_t *key, size_t key_len, const uint8_t *msg, size_t msg_len, uint8_t *out, size_t out_len) {
    JNIEnv *env = env_here();
    if (!env || out_len < 32 || key_len == 0) return 0;
    uint32_t done = 0;
    (*env)->PushLocalFrame(env, 8);
    jstring algo = (*env)->NewStringUTF(env, "HmacSHA256");
    jbyteArray k = bytes_of(env, key, key_len);
    jbyteArray m = bytes_of(env, msg, msg_len);
    jobject spec = (algo && k) ? (*env)->NewObject(env, g_key, g_key_new, k, algo) : NULL;
    jobject mac = (spec && !(*env)->ExceptionCheck(env)) ? (*env)->CallStaticObjectMethod(env, g_mac, g_mac_get, algo) : NULL;
    if (mac && !(*env)->ExceptionCheck(env)) {
        (*env)->CallVoidMethod(env, mac, g_mac_init, spec);
        if (!(*env)->ExceptionCheck(env)) {
            jbyteArray r = (jbyteArray)(*env)->CallObjectMethod(env, mac, g_mac_final, m);
            if (r && !(*env)->ExceptionCheck(env) && (*env)->GetArrayLength(env, r) == 32) {
                (*env)->GetByteArrayRegion(env, r, 0, 32, (jbyte *)out);
                done = 32;
            }
        }
    }
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
    return done;
}
