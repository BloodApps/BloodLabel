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
    if (file) fclose(file);
    step[strcspn(step, "\r\n")] = 0;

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
