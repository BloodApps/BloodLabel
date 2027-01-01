// The smallest host for the HTTPS test: a NativeActivity without Java, which asks Blood once on
// its own thread, logs the answers under the tag `bltls` and closes. run.sh reads that log.
#include <android/log.h>
#include <android/native_activity.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "ca.h"   // CA: the authority of this run's test certificates, made by build.sh.
#include "probe.h"

// The computer that runs the emulator, as the emulator sees it.
static const char SERVER[] = "10.0.2.2";

static void *ask(void *activity) {
    // Blood has to know of a thread it did not start.
    blood_thread_enter();
    char report[1024];
    uint32_t n = bloodlabel_tls_probe((const uint8_t *)SERVER, strlen(SERVER), (const uint8_t *)CA,
                                      strlen(CA), (uint8_t *)report, sizeof report - 1);
    // A trapped call returns 0, so the trap code comes first.
    if (blood_last_trap_code()) {
        __android_log_print(ANDROID_LOG_ERROR, "bltls", "trap=%s", blood_last_trap_msg());
    } else {
        report[n < sizeof report ? n : sizeof report - 1] = 0;
        char *rest = NULL;
        for (char *line = strtok_r(report, "\n", &rest); line; line = strtok_r(NULL, "\n", &rest))
            __android_log_print(ANDROID_LOG_INFO, "bltls", "%s", line);
    }
    __android_log_print(ANDROID_LOG_INFO, "bltls", "done");
    blood_thread_leave();
    ANativeActivity_finish(activity);
    return NULL;
}

__attribute__((visibility("default")))
void ANativeActivity_onCreate(ANativeActivity *activity, void *saved, size_t saved_size) {
    (void)saved;
    (void)saved_size;
    // Android must not wait for the network, and Blood wants more stack than a thread gets by itself.
    pthread_attr_t attributes;
    pthread_t thread;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, 8 * 1024 * 1024);
    pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&thread, &attributes, ask, activity))
        __android_log_print(ANDROID_LOG_ERROR, "bltls", "trap=no thread");
    pthread_attr_destroy(&attributes);
}
