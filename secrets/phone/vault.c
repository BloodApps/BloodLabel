// The Android side of `Vault` and of `folder`, see keystore.blood: AES-256-GCM with one key for
// each account in the Android Keystore, and the folder of the app that Android does not back up,
// both through JNI. The app needs no Java of its own for it.
//
// A sealed secret is: the version (1), the length of the IV (12), the IV that the Keystore chose,
// and the ciphertext with its tag of 16 bytes. The account is authenticated with it (AAD). The
// name of a key is "bloodlabel.secrets." and the SHA-256 of the account in hex.
//
// Nothing here logs, and a Java exception is cleared, never described, so that no secret, account
// or path reaches a log. Calls run one after the other. On any system but Android every call
// answers that there is no such library.

#include <stddef.h>
#include <stdint.h>

// The same numbers as `check` in keystore.blood.
#define NO_LIBRARY (-1)
#define NOT_FOUND (-6)
#define FAILED (-8)
#define BAD_INPUT (-9)

#ifndef __ANDROID__

int64_t bl_vault_seal(const uint8_t *account, size_t account_len, const uint8_t *plain, size_t plain_len,
                      uint8_t *out, size_t cap) {
    (void)account, (void)account_len, (void)plain, (void)plain_len, (void)out, (void)cap;
    return NO_LIBRARY;
}

int64_t bl_vault_open(const uint8_t *account, size_t account_len, const uint8_t *sealed, size_t sealed_len,
                      uint8_t *out, size_t cap) {
    (void)account, (void)account_len, (void)sealed, (void)sealed_len, (void)out, (void)cap;
    return NO_LIBRARY;
}

int64_t bl_vault_drop(const uint8_t *account, size_t account_len) {
    (void)account, (void)account_len;
    return NO_LIBRARY;
}

int64_t bl_vault_folder(uint8_t *out, size_t cap) {
    (void)out, (void)cap;
    return NO_LIBRARY;
}

#else

#include <jni.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define VERSION 1
#define IV_BYTES 12
#define TAG_BYTES 16
#define HEADER (2 + IV_BYTES)
#define DIGEST_BYTES 32
// Far more than keystore.blood passes. It keeps every length within a jsize.
#define MAX_BYTES (1 << 20)
// javax.crypto.Cipher
#define ENCRYPT_MODE 1
#define DECRYPT_MODE 2
// android.security.keystore.KeyProperties: PURPOSE_ENCRYPT | PURPOSE_DECRYPT
#define PURPOSES 3

#define CIPHER "javax/crypto/Cipher"
#define KEY_STORE "java/security/KeyStore"
#define GENERATOR "javax/crypto/KeyGenerator"
#define BUILDER "android/security/keystore/KeyGenParameterSpec$Builder"
#define TO_BUILDER "Landroid/security/keystore/KeyGenParameterSpec$Builder;"

static const char PREFIX[] = "bloodlabel.secrets.";
static const char FOLDER[] = "/secrets";

// One lock for the two pointers below and for every use of the Keystore.
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
// Set by bl_vault_attach and kept for the life of the process.
static JavaVM *machine;
static char *folder;

// Whether a Java exception is pending. Until it is cleared, almost no JNI call may follow. The
// functions below leave it pending when they return NULL or 0, and `leave` clears it.
static int pending(JNIEnv *env) {
    return (*env)->ExceptionCheck(env) == JNI_TRUE;
}

// The pending exception, which is cleared, or NULL.
static jthrowable take(JNIEnv *env) {
    jthrowable thrown = (*env)->ExceptionOccurred(env);
    if (thrown) (*env)->ExceptionClear(env);
    return thrown;
}

static int is_a(JNIEnv *env, jthrowable thrown, const char *type) {
    // `IsInstanceOf` says yes for NULL.
    if (!thrown) return 0;
    jclass class = (*env)->FindClass(env, type);
    if (!class) {
        (*env)->ExceptionClear(env);
        return 0;
    }
    return (*env)->IsInstanceOf(env, thrown, class) == JNI_TRUE;
}

static jmethodID method(JNIEnv *env, const char *type, const char *name, const char *signature) {
    jclass class = (*env)->FindClass(env, type);
    return class ? (*env)->GetMethodID(env, class, name, signature) : NULL;
}

// Calls a method that returns an object. NULL when it returned null or threw.
static jobject call(JNIEnv *env, jobject object, const char *type, const char *name, const char *signature, ...) {
    jmethodID id = method(env, type, name, signature);
    if (!id) return NULL;
    va_list arguments;
    va_start(arguments, signature);
    jobject result = (*env)->CallObjectMethodV(env, object, id, arguments);
    va_end(arguments);
    return pending(env) ? NULL : result;
}

// Calls a method that returns nothing. 0 when it threw.
static int run(JNIEnv *env, jobject object, const char *type, const char *name, const char *signature, ...) {
    jmethodID id = method(env, type, name, signature);
    if (!id) return 0;
    va_list arguments;
    va_start(arguments, signature);
    (*env)->CallVoidMethodV(env, object, id, arguments);
    va_end(arguments);
    return !pending(env);
}

// Calls a static method that returns an object. NULL when it returned null or threw.
static jobject call_static(JNIEnv *env, const char *type, const char *name, const char *signature, ...) {
    jclass class = (*env)->FindClass(env, type);
    if (!class) return NULL;
    jmethodID id = (*env)->GetStaticMethodID(env, class, name, signature);
    if (!id) return NULL;
    va_list arguments;
    va_start(arguments, signature);
    jobject result = (*env)->CallStaticObjectMethodV(env, class, id, arguments);
    va_end(arguments);
    return pending(env) ? NULL : result;
}

// A new object. `signature` is that of the constructor.
static jobject make(JNIEnv *env, const char *type, const char *signature, ...) {
    jclass class = (*env)->FindClass(env, type);
    if (!class) return NULL;
    jmethodID id = (*env)->GetMethodID(env, class, "<init>", signature);
    if (!id) return NULL;
    va_list arguments;
    va_start(arguments, signature);
    jobject result = (*env)->NewObjectV(env, class, id, arguments);
    va_end(arguments);
    return pending(env) ? NULL : result;
}

static jbyteArray to_java(JNIEnv *env, const uint8_t *bytes, size_t len) {
    jbyteArray array = (*env)->NewByteArray(env, (jsize)len);
    if (array && len) (*env)->SetByteArrayRegion(env, array, 0, (jsize)len, (const jbyte *)bytes);
    return array;
}

// Overwrites a Java array that held a secret. No exception may be pending.
static void wipe(JNIEnv *env, jbyteArray array) {
    static const jbyte zeros[256];
    jsize len = (*env)->GetArrayLength(env, array);
    for (jsize at = 0; at < len; at += 256) {
        (*env)->SetByteArrayRegion(env, array, at, len - at < 256 ? len - at : 256, zeros);
    }
}

// A String[] with one string. `text` is ASCII.
static jobjectArray one_string(JNIEnv *env, const char *text) {
    jclass class = (*env)->FindClass(env, "java/lang/String");
    if (!class) return NULL;
    jstring string = (*env)->NewStringUTF(env, text);
    return string ? (*env)->NewObjectArray(env, 1, class, string) : NULL;
}

// The name of the key of an account. The account never becomes a Java string, so any bytes are
// safe, and the name is short and ASCII.
static jstring alias_of(JNIEnv *env, jbyteArray account) {
    jstring algorithm = (*env)->NewStringUTF(env, "SHA-256");
    if (!algorithm) return NULL;
    jobject digest = call_static(env, "java/security/MessageDigest", "getInstance",
                                 "(Ljava/lang/String;)Ljava/security/MessageDigest;", algorithm);
    if (!digest) return NULL;
    jbyteArray hash = call(env, digest, "java/security/MessageDigest", "digest", "([B)[B", account);
    if (!hash || (*env)->GetArrayLength(env, hash) != DIGEST_BYTES) return NULL;
    jbyte raw[DIGEST_BYTES];
    (*env)->GetByteArrayRegion(env, hash, 0, DIGEST_BYTES, raw);
    char alias[sizeof PREFIX + 2 * DIGEST_BYTES];
    size_t at = sizeof PREFIX - 1;
    memcpy(alias, PREFIX, at);
    for (size_t i = 0; i < DIGEST_BYTES; i++) {
        alias[at++] = "0123456789abcdef"[(uint8_t)raw[i] >> 4];
        alias[at++] = "0123456789abcdef"[(uint8_t)raw[i] & 15];
    }
    alias[at] = 0;
    return (*env)->NewStringUTF(env, alias);
}

// The loaded AndroidKeyStore.
static jobject key_store(JNIEnv *env) {
    jstring name = (*env)->NewStringUTF(env, "AndroidKeyStore");
    if (!name) return NULL;
    jobject store = call_static(env, KEY_STORE, "getInstance", "(Ljava/lang/String;)Ljava/security/KeyStore;", name);
    if (!store) return NULL;
    if (!run(env, store, KEY_STORE, "load", "(Ljava/security/KeyStore$LoadStoreParameter;)V", (jobject)NULL))
        return NULL;
    return store;
}

// NULL when there is no such key, and also when asking threw: see `pending`.
static jobject key_of(JNIEnv *env, jobject store, jstring alias) {
    return call(env, store, KEY_STORE, "getKey", "(Ljava/lang/String;[C)Ljava/security/Key;", alias, (jobject)NULL);
}

// Not `containsAlias` first: from Android 12 it answers no also when it cannot look, and the key
// would stay. `deleteEntry` takes an alias that is not there.
static int delete_key(JNIEnv *env, jobject store, jstring alias) {
    return run(env, store, KEY_STORE, "deleteEntry", "(Ljava/lang/String;)V", alias);
}

// Makes the key in the Keystore. Randomized encryption stays required, as it is by default: the
// Keystore chooses each IV itself.
static jobject new_key(JNIEnv *env, jstring alias) {
    jstring aes = (*env)->NewStringUTF(env, "AES");
    if (!aes) return NULL;
    jstring provider = (*env)->NewStringUTF(env, "AndroidKeyStore");
    if (!provider) return NULL;
    jobject generator = call_static(env, GENERATOR, "getInstance",
                                    "(Ljava/lang/String;Ljava/lang/String;)Ljavax/crypto/KeyGenerator;", aes, provider);
    if (!generator) return NULL;
    jobject builder = make(env, BUILDER, "(Ljava/lang/String;I)V", alias, (jint)PURPOSES);
    if (!builder) return NULL;
    jobjectArray modes = one_string(env, "GCM");
    if (!modes || !call(env, builder, BUILDER, "setBlockModes", "([Ljava/lang/String;)" TO_BUILDER, modes))
        return NULL;
    jobjectArray paddings = one_string(env, "NoPadding");
    if (!paddings || !call(env, builder, BUILDER, "setEncryptionPaddings", "([Ljava/lang/String;)" TO_BUILDER, paddings))
        return NULL;
    if (!call(env, builder, BUILDER, "setKeySize", "(I)" TO_BUILDER, (jint)256)) return NULL;
    jobject spec = call(env, builder, BUILDER, "build", "()Landroid/security/keystore/KeyGenParameterSpec;");
    if (!spec) return NULL;
    if (!run(env, generator, GENERATOR, "init", "(Ljava/security/spec/AlgorithmParameterSpec;)V", spec)) return NULL;
    return call(env, generator, GENERATOR, "generateKey", "()Ljavax/crypto/SecretKey;");
}

static jobject new_cipher(JNIEnv *env) {
    jstring name = (*env)->NewStringUTF(env, "AES/GCM/NoPadding");
    if (!name) return NULL;
    return call_static(env, CIPHER, "getInstance", "(Ljava/lang/String;)Ljavax/crypto/Cipher;", name);
}

static int64_t seal(JNIEnv *env, const uint8_t *account, size_t account_len, const uint8_t *plain, size_t plain_len,
                    uint8_t *out, size_t cap) {
    jbyteArray aad = to_java(env, account, account_len);
    if (!aad) return FAILED;
    jstring alias = alias_of(env, aad);
    if (!alias) return FAILED;
    jobject store = key_store(env);
    if (!store) return FAILED;
    jobject cipher = new_cipher(env);
    if (!cipher) return FAILED;

    // A key that the Keystore refuses is replaced, or no new secret could ever be saved: a damaged
    // one, for example, makes `init` throw a plain InvalidKeyException. Android throws these for
    // passing troubles, too, so a key that still works may be replaced. What it sealed is then
    // lost, also when the rest of this save fails.
    int replace = 0;
    jobject key = key_of(env, store, alias);
    jthrowable thrown = take(env);
    if (thrown) {
        if (!is_a(env, thrown, "java/security/UnrecoverableKeyException")) return FAILED;
        replace = 1;
    }
    if (key && !run(env, cipher, CIPHER, "init", "(ILjava/security/Key;)V", (jint)ENCRYPT_MODE, key)) {
        thrown = take(env);
        // The second is a kind of the first, and says that the user has to unlock, not that the
        // key is bad.
        if (!is_a(env, thrown, "java/security/InvalidKeyException") ||
            is_a(env, thrown, "android/security/keystore/UserNotAuthenticatedException"))
            return FAILED;
        replace = 1;
        key = NULL;
    }
    if (!key) {
        if (replace && !delete_key(env, store, alias)) return FAILED;
        key = new_key(env, alias);
        if (!key) return FAILED;
        // A new one: a cipher whose `init` threw need not take another key.
        cipher = new_cipher(env);
        if (!cipher || !run(env, cipher, CIPHER, "init", "(ILjava/security/Key;)V", (jint)ENCRYPT_MODE, key))
            return FAILED;
    }

    if (!run(env, cipher, CIPHER, "updateAAD", "([B)V", aad)) return FAILED;
    jbyteArray clear = to_java(env, plain, plain_len);
    if (!clear) return FAILED;
    jbyteArray sealed = call(env, cipher, CIPHER, "doFinal", "([B)[B", clear);
    int broken = take(env) != NULL;
    wipe(env, clear);
    if (broken || !sealed) return FAILED;
    jbyteArray iv = call(env, cipher, CIPHER, "getIV", "()[B");
    if (!iv || (*env)->GetArrayLength(env, iv) != IV_BYTES) return FAILED;
    size_t body = (size_t)(*env)->GetArrayLength(env, sealed);
    if (body != plain_len + TAG_BYTES || cap < HEADER + body) return FAILED;
    out[0] = VERSION;
    out[1] = IV_BYTES;
    (*env)->GetByteArrayRegion(env, iv, 0, IV_BYTES, (jbyte *)(out + 2));
    (*env)->GetByteArrayRegion(env, sealed, 0, (jsize)body, (jbyte *)(out + HEADER));
    return (int64_t)(HEADER + body);
}

// `sealed` has the right version and length of IV, and room for a tag.
static int64_t unseal(JNIEnv *env, const uint8_t *account, size_t account_len, const uint8_t *sealed,
                      size_t sealed_len, uint8_t *out, size_t cap) {
    jbyteArray aad = to_java(env, account, account_len);
    if (!aad) return FAILED;
    jstring alias = alias_of(env, aad);
    if (!alias) return FAILED;
    jobject store = key_store(env);
    if (!store) return FAILED;
    // Any exception here may pass, so the key is not called gone.
    jobject key = key_of(env, store, alias);
    if (pending(env)) return FAILED;
    if (!key) return NOT_FOUND;

    jbyteArray iv = to_java(env, sealed + 2, IV_BYTES);
    if (!iv) return FAILED;
    jobject spec = make(env, "javax/crypto/spec/GCMParameterSpec", "(I[B)V", (jint)(8 * TAG_BYTES), iv);
    if (!spec) return FAILED;
    jobject cipher = new_cipher(env);
    if (!cipher) return FAILED;
    if (!run(env, cipher, CIPHER, "init", "(ILjava/security/Key;Ljava/security/spec/AlgorithmParameterSpec;)V",
             (jint)DECRYPT_MODE, key, spec)) {
        int gone = is_a(env, take(env), "android/security/keystore/KeyPermanentlyInvalidatedException");
        return gone ? NOT_FOUND : FAILED;
    }
    if (!run(env, cipher, CIPHER, "updateAAD", "([B)V", aad)) return FAILED;
    jbyteArray body = to_java(env, sealed + HEADER, sealed_len - HEADER);
    if (!body) return FAILED;
    jbyteArray clear = call(env, cipher, CIPHER, "doFinal", "([B)[B", body);
    jthrowable thrown = take(env);
    // The bytes were changed, or sealed for another account or with another key.
    if (thrown) return is_a(env, thrown, "javax/crypto/AEADBadTagException") ? NOT_FOUND : FAILED;
    if (!clear) return FAILED;
    jsize len = (*env)->GetArrayLength(env, clear);
    int64_t result = FAILED;
    if ((size_t)len <= cap) {
        (*env)->GetByteArrayRegion(env, clear, 0, len, (jbyte *)out);
        result = len;
    }
    wipe(env, clear);
    return result;
}

// The Java environment of the calling thread, with a frame for its local references, or NULL.
// Sets `attached` when the thread had to be attached here.
static JNIEnv *enter(JavaVM *vm, int *attached) {
    JNIEnv *env = NULL;
    *attached = 0;
    jint state = (*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6);
    if (state == JNI_EDETACHED) {
        // The headers of Android and of a JDK give the second argument different types.
        if ((*vm)->AttachCurrentThread(vm, (void *)&env, NULL) != JNI_OK) return NULL;
        *attached = 1;
    } else if (state != JNI_OK) {
        return NULL;
    }
    if ((*env)->PushLocalFrame(env, 64) != 0) {
        (*env)->ExceptionClear(env);
        if (*attached) (*vm)->DetachCurrentThread(vm);
        return NULL;
    }
    return env;
}

// Clears what was thrown, frees the local references, and detaches only a thread that `enter`
// attached.
static void leave(JavaVM *vm, JNIEnv *env, int attached) {
    (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
    if (attached) (*vm)->DetachCurrentThread(vm);
}

int64_t bl_vault_seal(const uint8_t *account, size_t account_len, const uint8_t *plain, size_t plain_len,
                      uint8_t *out, size_t cap) {
    if (account_len == 0 || account_len > MAX_BYTES || plain_len > MAX_BYTES) return BAD_INPUT;
    pthread_mutex_lock(&lock);
    int64_t result = NO_LIBRARY;
    if (machine) {
        int attached;
        JNIEnv *env = enter(machine, &attached);
        result = FAILED;
        if (env) {
            result = seal(env, account, account_len, plain, plain_len, out, cap);
            leave(machine, env, attached);
        }
    }
    pthread_mutex_unlock(&lock);
    return result;
}

int64_t bl_vault_open(const uint8_t *account, size_t account_len, const uint8_t *sealed, size_t sealed_len,
                      uint8_t *out, size_t cap) {
    if (account_len == 0 || account_len > MAX_BYTES) return BAD_INPUT;
    pthread_mutex_lock(&lock);
    int64_t result = NO_LIBRARY;
    if (machine) {
        // What is not in the format never opens, with or without the Keystore.
        result = NOT_FOUND;
        if (sealed_len >= HEADER + TAG_BYTES && sealed_len <= MAX_BYTES && sealed[0] == VERSION
            && sealed[1] == IV_BYTES) {
            int attached;
            JNIEnv *env = enter(machine, &attached);
            result = FAILED;
            if (env) {
                result = unseal(env, account, account_len, sealed, sealed_len, out, cap);
                leave(machine, env, attached);
            }
        }
    }
    pthread_mutex_unlock(&lock);
    return result;
}

int64_t bl_vault_drop(const uint8_t *account, size_t account_len) {
    if (account_len == 0 || account_len > MAX_BYTES) return BAD_INPUT;
    pthread_mutex_lock(&lock);
    int64_t result = NO_LIBRARY;
    if (machine) {
        int attached;
        JNIEnv *env = enter(machine, &attached);
        result = FAILED;
        if (env) {
            jbyteArray bytes = to_java(env, account, account_len);
            jstring alias = bytes ? alias_of(env, bytes) : NULL;
            jobject store = alias ? key_store(env) : NULL;
            if (store && delete_key(env, store, alias)) result = 0;
            leave(machine, env, attached);
        }
    }
    pthread_mutex_unlock(&lock);
    return result;
}

int64_t bl_vault_folder(uint8_t *out, size_t cap) {
    pthread_mutex_lock(&lock);
    int64_t result = machine ? FAILED : NO_LIBRARY;
    if (folder) {
        size_t len = strlen(folder);
        if (len <= cap) {
            memcpy(out, folder, len);
            result = (int64_t)len;
        }
    }
    pthread_mutex_unlock(&lock);
    return result;
}

// `context.getNoBackupFilesDir()` and "/secrets", or NULL. The path of an app is ASCII, so the
// modified UTF-8 of JNI is its name.
static char *private_folder(JNIEnv *env, jobject context) {
    jobject directory = call(env, context, "android/content/Context", "getNoBackupFilesDir", "()Ljava/io/File;");
    if (!directory) return NULL;
    jstring path = call(env, directory, "java/io/File", "getAbsolutePath", "()Ljava/lang/String;");
    if (!path) return NULL;
    const char *text = (*env)->GetStringUTFChars(env, path, NULL);
    if (!text) return NULL;
    size_t len = strlen(text);
    char *result = malloc(len + sizeof FOLDER);
    if (result) {
        memcpy(result, text, len);
        memcpy(result + len, FOLDER, sizeof FOLDER);
    }
    (*env)->ReleaseStringUTFChars(env, path, text);
    return result;
}

// What the host of the app calls before Blood runs: `ANativeActivity_onCreate` does. `context` is
// an android.content.Context, such as the activity (`ANativeActivity.clazz`). It is only used
// during this call, so nothing is left behind that the end of an activity could break: what stays
// is the machine and a copy of the path, which both last as long as the process.
void bl_vault_attach(JavaVM *vm, jobject context) {
    pthread_mutex_lock(&lock);
    machine = vm;
    if (!folder) {
        int attached;
        JNIEnv *env = enter(vm, &attached);
        if (env) {
            folder = private_folder(env, context);
            leave(vm, env, attached);
        }
    }
    pthread_mutex_unlock(&lock);
}

#endif
