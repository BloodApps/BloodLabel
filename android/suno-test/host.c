// The smallest host for the test of Suno: a NativeActivity without Java. Each start of the app
// does the one step that the test wrote into the file `step`, on a thread that stands for Android's
// main thread, logs the answers under the tag `blsuno` and closes. android/suno-test/run.sh reads
// that log. The worker is the one of the app, from app/phone/phone.c.
#ifdef __ANDROID__
#include <android/log.h>
#include <android/native_activity.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// secrets/phone/vault.c and app/phone/phone.c
void bl_vault_attach(JavaVM *vm, jobject context);
void bl_phone_attach(JavaVM *vm, jobject context);
int32_t bl_phone_open_url(const uint8_t *url, size_t len);
// As `blood build --emit-header` declares them for probe.blood and the runtime of Blood.
void bloodlabel_phone_probe(void);
int32_t blood_thread_enter(void);
void blood_thread_leave(void);
int32_t blood_last_trap_code(void);

// The package `app` brings the pages along, and they ask for the drawing functions of the host of
// `ui.android`, which is not in this test. Nothing here draws, and a call would end the process.
#define NOT_HERE(name) __attribute__((weak)) void name(void) { abort(); }
NOT_HERE(blood_ui_a11y_update)
NOT_HERE(blood_ui_field_offsets)
NOT_HERE(blood_ui_font_metrics)
NOT_HERE(blood_ui_gpu_fence)
NOT_HERE(blood_ui_measure_text)
NOT_HERE(blood_ui_present_frame)
NOT_HERE(blood_ui_set_ime_cursor)
NOT_HERE(blood_ui_set_overlay_hits)
NOT_HERE(blood_ui_toggle_fullscreen)

// The same numbers as in probe.blood.
#define WORK 1
#define BROKEN 2
#define LINKS 3
#define FAULT 4
#define FAULT_SIGN_IN 5

// Written before the threads start.
static uint32_t step;
static char folder[480];
// The worker reads it, and what starts the worker writes it before.
static atomic_uint fake_port;

void bl_probe_say(const uint8_t *line, size_t len) {
    __android_log_print(ANDROID_LOG_INFO, "blsuno", "%.*s", (int)len, (const char *)line);
}

static void say(const char *line) {
    bl_probe_say((const uint8_t *)line, strlen(line));
}

uint32_t bl_probe_step(void) {
    return step;
}

void bl_probe_keep_port(uint16_t port) {
    atomic_store(&fake_port, port);
}

uint16_t bl_probe_port(void) {
    return (uint16_t)atomic_load(&fake_port);
}

// The file is private to the app, so that the address is in no log. The test reads it once the
// process has stopped, so it is whole then.
void bl_probe_sleep(const uint8_t *callback, size_t len) {
    char path[512];
    snprintf(path, sizeof path, "%s/callback", folder);
    FILE *file = fopen(path, "w");
    int written = file && fwrite(callback, 1, len, file) == len;
    if (file && fclose(file)) written = 0;
    if (!written) {
        say("trap=no callback");
        return;
    }
    // Every thread stops here, until the test sends SIGCONT.
    kill(getpid(), SIGSTOP);
}

// What `Browser` in Blood lets through to C is HTTPS already, so the second check is asked here.
static void try_addresses(void) {
    static const char *const bad[] = {
        "", "https://", "http://example.com/", "HTTPS://example.com/", "intent://example.com/#Intent;end",
        "file:///sdcard/example", "https://example.com/\n", "https://example.com/a b", "https://example.com/\x7f",
        "https://example.com/\xc3\xbc",
    };
    int opened = 0;
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        opened += bl_phone_open_url((const uint8_t *)bad[i], strlen(bad[i]));
    }
    static const uint8_t zero[] = "https://example.com/\0a";
    opened += bl_phone_open_url(zero, sizeof zero - 1);
    static uint8_t far_too_long[8193];
    memset(far_too_long, 'a', sizeof far_too_long);
    memcpy(far_too_long, "https://example.com/", 20);
    opened += bl_phone_open_url(far_too_long, sizeof far_too_long);
    say(opened ? "c_link=opened" : "c_link=not_opened");
}

static void *ask(void *argument) {
    ANativeActivity *activity = argument;
    JavaVM *vm = activity->vm;
    // Blood has to know of a thread it did not start.
    blood_thread_enter();
    if (step == LINKS) try_addresses();
    bloodlabel_phone_probe();
    if (blood_last_trap_code()) say("trap=probe");
    blood_thread_leave();
    JNIEnv *env = NULL;
    say((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) == JNI_EDETACHED ? "thread=as_before" : "thread=changed");
    say("done");
    ANativeActivity_finish(activity);
    return NULL;
}

__attribute__((visibility("default")))
void ANativeActivity_onCreate(ANativeActivity *activity, void *saved, size_t saved_size) {
    (void)saved;
    (void)saved_size;
    bl_vault_attach(activity->vm, activity->clazz);
    bl_phone_attach(activity->vm, activity->clazz);

    snprintf(folder, sizeof folder, "%s", activity->internalDataPath);
    char path[512];
    snprintf(path, sizeof path, "%s/step", folder);
    char name[32] = "";
    FILE *file = fopen(path, "r");
    if (file) {
        if (!fgets(name, sizeof name, file)) name[0] = 0;
        fclose(file);
    }
    name[strcspn(name, "\r\n")] = 0;
    step = !strcmp(name, "work") ? WORK : !strcmp(name, "broken") ? BROKEN : !strcmp(name, "links") ? LINKS
        : !strcmp(name, "fault") ? FAULT : !strcmp(name, "fault_sign_in") ? FAULT_SIGN_IN : 0;
    if (!step) {
        say("trap=no step");
        say("done");
        ANativeActivity_finish(activity);
        return;
    }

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
