// The smallest host for the Keystore test: a NativeActivity without Java. Each start of the app
// does the one step that the test wrote into the file `step`, on a thread of its own, logs the
// answers under the tag `blvault` and closes. android/vault-test/run.sh reads that log. It starts
// the vault as the app does in ANativeActivity_onCreate, see android/host.patch.
#ifdef __ANDROID__
#include <android/log.h>
#include <android/native_activity.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// secrets/phone/vault.c
void bl_vault_attach(JavaVM *vm, jobject context);
// As `blood build --emit-header` declares them for probe.blood and the runtime of Blood.
uint32_t bloodlabel_vault_probe(const uint8_t *step_ptr, size_t step_len, uint8_t *out_ptr, size_t out_len);
int32_t blood_thread_enter(void);
void blood_thread_leave(void);
int32_t blood_last_trap_code(void);
const char *blood_last_trap_msg(void);

static char step[32];

static void say(const char *line) {
    __android_log_print(ANDROID_LOG_INFO, "blvault", "%s", line);
}

// Puts a key under `alias` that can only decrypt (purpose 2), in place of the one that is there. It
// stands for a key that Android refuses to use, for example a damaged one: `Cipher.init` throws
// InvalidKeyException for it, and the next save must replace it.
static int spoil(JNIEnv *env, const char *alias) {
// JNI must not be used further while an exception is pending.
#define OK(x)                                  \
    if ((*env)->ExceptionCheck(env) || !(x)) { \
        (*env)->ExceptionClear(env);           \
        return 0;                              \
    }
#define BUILDER "android/security/keystore/KeyGenParameterSpec$Builder"
#define SET "([Ljava/lang/String;)L" BUILDER ";"
    jclass builders = (*env)->FindClass(env, BUILDER);
    OK(builders)
    jclass strings = (*env)->FindClass(env, "java/lang/String");
    OK(strings)
    jclass generators = (*env)->FindClass(env, "javax/crypto/KeyGenerator");
    OK(generators)
    jmethodID init = (*env)->GetMethodID(env, builders, "<init>", "(Ljava/lang/String;I)V");
    OK(init)
    jmethodID modes = (*env)->GetMethodID(env, builders, "setBlockModes", SET);
    OK(modes)
    jmethodID paddings = (*env)->GetMethodID(env, builders, "setEncryptionPaddings", SET);
    OK(paddings)
    jmethodID build = (*env)->GetMethodID(env, builders, "build", "()Landroid/security/keystore/KeyGenParameterSpec;");
    OK(build)
    jmethodID get = (*env)->GetStaticMethodID(env, generators, "getInstance",
                                              "(Ljava/lang/String;Ljava/lang/String;)Ljavax/crypto/KeyGenerator;");
    OK(get)
    jmethodID use = (*env)->GetMethodID(env, generators, "init", "(Ljava/security/spec/AlgorithmParameterSpec;)V");
    OK(use)
    jmethodID generate = (*env)->GetMethodID(env, generators, "generateKey", "()Ljavax/crypto/SecretKey;");
    OK(generate)
    jstring name = (*env)->NewStringUTF(env, alias);
    OK(name)
    jobject builder = (*env)->NewObject(env, builders, init, name, (jint)2);
    OK(builder)
    jobjectArray gcm = (*env)->NewObjectArray(env, 1, strings, (*env)->NewStringUTF(env, "GCM"));
    OK(gcm)
    (*env)->CallObjectMethod(env, builder, modes, gcm);
    OK(1)
    jobjectArray none = (*env)->NewObjectArray(env, 1, strings, (*env)->NewStringUTF(env, "NoPadding"));
    OK(none)
    (*env)->CallObjectMethod(env, builder, paddings, none);
    OK(1)
    jobject spec = (*env)->CallObjectMethod(env, builder, build);
    OK(spec)
    jstring aes = (*env)->NewStringUTF(env, "AES");
    OK(aes)
    jstring keystore = (*env)->NewStringUTF(env, "AndroidKeyStore");
    OK(keystore)
    jobject generator = (*env)->CallStaticObjectMethod(env, generators, get, aes, keystore);
    OK(generator)
    (*env)->CallVoidMethod(env, generator, use, spec);
    OK(1)
    jobject key = (*env)->CallObjectMethod(env, generator, generate);
    OK(key)
    return 1;
#undef OK
}

static void *ask(void *argument) {
    ANativeActivity *activity = argument;
    JavaVM *vm = activity->vm;
    // A thread that Java knows already must be left attached, any other one detached. The step
    // `restart` runs on the first kind.
    JNIEnv *env = NULL;
    int attached = !strcmp(step, "restart") && (*vm)->AttachCurrentThread(vm, (void *)&env, NULL) == JNI_OK;
    // Blood has to know of a thread it did not start.
    blood_thread_enter();
    char report[2048];
    uint32_t n = bloodlabel_vault_probe((const uint8_t *)step, strlen(step), (uint8_t *)report, sizeof report - 1);
    // A trapped call returns 0, so the trap code comes first.
    if (blood_last_trap_code()) {
        __android_log_print(ANDROID_LOG_ERROR, "blvault", "trap=%s", blood_last_trap_msg());
    } else {
        report[n < sizeof report ? n : sizeof report - 1] = 0;
        char *rest = NULL;
        for (char *line = strtok_r(report, "\n", &rest); line; line = strtok_r(NULL, "\n", &rest)) say(line);
    }
    blood_thread_leave();
    jint state = (*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6);
    say(state == (attached ? JNI_OK : JNI_EDETACHED) ? "thread=as_before" : "thread=changed");
    if (attached) (*vm)->DetachCurrentThread(vm);
    say("done");
    ANativeActivity_finish(activity);
    return NULL;
}

__attribute__((visibility("default")))
void ANativeActivity_onCreate(ANativeActivity *activity, void *saved, size_t saved_size) {
    (void)saved;
    (void)saved_size;
    bl_vault_attach(activity->vm, activity->clazz);

    char path[512];
    snprintf(path, sizeof path, "%s/step", activity->internalDataPath);
    FILE *file = fopen(path, "r");
    if (!file || !fgets(step, sizeof step, file)) say("trap=no step");
    // For the step `spoiled`, the second line names the key to spoil.
    char alias[128] = "";
    if (file && !fgets(alias, sizeof alias, file)) alias[0] = 0;
    if (file) fclose(file);
    step[strcspn(step, "\r\n")] = 0;
    alias[strcspn(alias, "\r\n")] = 0;
    if (!strcmp(step, "spoiled")) say(spoil(activity->env, alias) ? "spoiled=yes" : "spoiled=no");

    pthread_attr_t attributes;
    pthread_t thread;
    pthread_attr_init(&attributes);
    // Blood wants more stack than a thread gets by itself.
    pthread_attr_setstacksize(&attributes, 8 * 1024 * 1024);
    pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&thread, &attributes, ask, activity)) say("trap=no thread");
    pthread_attr_destroy(&attributes);
}
#else
typedef int host_is_for_android_only;
#endif
