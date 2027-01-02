// The Android side of `Native`, see worker.blood: the thread of the worker, and opening an address
// in the browser and copying a text through JNI. The app needs no Java of its own for it.
//
// No address and no copied text is ever logged, and a Java exception is cleared, never described,
// because its text can hold them. The only line that is logged is the code of a trap on the worker.
// On any system but Android no thread starts, no address is opened and nothing is copied.

#include <stddef.h>
#include <stdint.h>

#ifndef __ANDROID__

int32_t bl_phone_start(uint64_t work) {
    (void)work;
    return 0;
}

int32_t bl_phone_ended(void) {
    return 0;
}

void bl_phone_keep(uint64_t link) {
    (void)link;
}

uint64_t bl_phone_kept(void) {
    return 0;
}

int32_t bl_phone_open_url(const uint8_t *url, size_t len) {
    (void)url, (void)len;
    return 0;
}

int32_t bl_phone_copy(const uint8_t *text, size_t len) {
    (void)text, (void)len;
    return 0;
}

#else

#include <android/log.h>
#include <jni.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

// --- The worker ---

// What the program exports for the worker, see worker.blood.
void bloodlabel_phone_work(uint64_t work);
// The runtime of Blood, which is part of the same library.
int32_t blood_thread_enter(void);
void blood_thread_leave(void);
int32_t blood_last_trap_code(void);

// Blood expects 8 MiB, and a thread gets about 1 MiB by itself.
#define STACK_BYTES (8 * 1024 * 1024)

// Only the main thread uses these two.
static int started;
static uint64_t kept_link;
// Set by the worker as the last thing it does.
static atomic_int over;

static void *run_worker(void *argument) {
    // Blood has to know of a thread it did not start.
    blood_thread_enter();
    bloodlabel_phone_work(*(uint64_t *)argument);
    // A call that trapped returns like any other. The text of the trap is left out.
    int32_t trap = blood_last_trap_code();
    if (trap) __android_log_print(ANDROID_LOG_ERROR, "bloodlabel", "worker trap=%d", (int)trap);
    blood_thread_leave();
    atomic_store(&over, 1);
    return NULL;
}

// Starts the one worker of the process. Nobody waits for its end: a join on the main thread could
// take as long as a request does. Returns 1, or 0 when there was one before or no thread starts.
int32_t bl_phone_start(uint64_t work) {
    // There is only one worker, so its argument can lie here.
    static uint64_t argument;
    if (started) return 0;
    pthread_attr_t attributes;
    if (pthread_attr_init(&attributes)) return 0;
    argument = work;
    pthread_t thread;
    started = !pthread_attr_setstacksize(&attributes, STACK_BYTES)
        && !pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED)
        && !pthread_create(&thread, &attributes, run_worker, &argument);
    pthread_attr_destroy(&attributes);
    return started;
}

int32_t bl_phone_ended(void) {
    return atomic_load(&over);
}

void bl_phone_keep(uint64_t link) {
    kept_link = link;
}

uint64_t bl_phone_kept(void) {
    return kept_link;
}

// --- The browser ---

// As in web.parse_address.
#define MAX_URL 8192
// android.content.Intent. A context that is no activity has to ask for a new task.
#define FLAG_ACTIVITY_NEW_TASK 0x10000000

#define CONTEXT "android/content/Context"
#define INTENT "android/content/Intent"
#define URI "android/net/Uri"

// For the two pointers below, which bl_phone_attach sets once and which then last as long as the
// process. It is not held during a call into Java other than that one.
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static JavaVM *machine;
static jobject application;

// `enter` and `leave` are the same as in secrets/phone/vault.c.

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
    if ((*env)->PushLocalFrame(env, 16) != 0) {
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

// Only printable ASCII after "https://": nothing that ends the string early, and nothing that
// Android could read as another kind of address.
static int is_https(const uint8_t *url, size_t len) {
    static const char scheme[] = "https://";
    size_t start = sizeof scheme - 1;
    if (!url || len <= start || len > MAX_URL || memcmp(url, scheme, start)) return 0;
    for (size_t i = 0; i < len; i++) {
        if (url[i] < 0x21 || url[i] > 0x7e) return 0;
    }
    return 1;
}

// startActivity(new Intent(ACTION_VIEW, Uri.parse(text)) with CATEGORY_BROWSABLE). Leaves an
// exception pending when it returns 0; `leave` clears it. No app of the phone may take the address,
// which is an exception, too.
static int view(JNIEnv *env, jobject context, const char *text) {
    // No JNI call but a few may follow one that threw, so each step is checked. A class or a method
    // that is not found throws as well.
#define OK(step) if (!(step) || (*env)->ExceptionCheck(env)) return 0
    jclass uris = (*env)->FindClass(env, URI);
    OK(uris);
    jmethodID parse = (*env)->GetStaticMethodID(env, uris, "parse", "(Ljava/lang/String;)L" URI ";");
    OK(parse);
    jstring address = (*env)->NewStringUTF(env, text);
    OK(address);
    jobject uri = (*env)->CallStaticObjectMethod(env, uris, parse, address);
    OK(uri);

    jclass intents = (*env)->FindClass(env, INTENT);
    OK(intents);
    jmethodID make = (*env)->GetMethodID(env, intents, "<init>", "(Ljava/lang/String;L" URI ";)V");
    OK(make);
    jstring action = (*env)->NewStringUTF(env, "android.intent.action.VIEW");
    OK(action);
    jobject intent = (*env)->NewObject(env, intents, make, action, uri);
    OK(intent);
    jmethodID add_category = (*env)->GetMethodID(env, intents, "addCategory", "(Ljava/lang/String;)L" INTENT ";");
    OK(add_category);
    jstring browsable = (*env)->NewStringUTF(env, "android.intent.category.BROWSABLE");
    OK(browsable);
    OK((*env)->CallObjectMethod(env, intent, add_category, browsable));
    jmethodID add_flags = (*env)->GetMethodID(env, intents, "addFlags", "(I)L" INTENT ";");
    OK(add_flags);
    OK((*env)->CallObjectMethod(env, intent, add_flags, (jint)FLAG_ACTIVITY_NEW_TASK));

    jclass contexts = (*env)->FindClass(env, CONTEXT);
    OK(contexts);
    jmethodID start = (*env)->GetMethodID(env, contexts, "startActivity", "(L" INTENT ";)V");
    OK(start);
    (*env)->CallVoidMethod(env, context, start, intent);
    OK(1);
    return 1;
#undef OK
}

// Shows an address in the browser, from any thread. Returns 0 when it is not an address that
// `is_https` takes, when no app can open it, or before bl_phone_attach. 1 only says that Android took
// the request: since Android 10 it drops one from an app that is not in front, and tells nobody. So
// the app must always offer the address as well.
int32_t bl_phone_open_url(const uint8_t *url, size_t len) {
    if (!is_https(url, len)) return 0;
    char text[MAX_URL + 1];
    memcpy(text, url, len);
    text[len] = 0;

    pthread_mutex_lock(&lock);
    JavaVM *vm = machine;
    jobject context = application;
    pthread_mutex_unlock(&lock);
    if (!vm || !context) return 0;

    int attached;
    JNIEnv *env = enter(vm, &attached);
    if (!env) return 0;
    int opened = view(env, context, text);
    leave(vm, env, attached);
    return opened;
}

// --- The clipboard ---

// Far more than any address or song text.
#define MAX_COPY (1 << 20)

// `text` in UTF-16, as Java keeps it, in `out`, which holds `len` units. NewStringUTF would take
// another encoding, which an emoji does not survive. Returns the number of units.
static size_t utf16(const uint8_t *text, size_t len, jchar *out) {
    size_t units = 0;
    for (size_t i = 0; i < len;) {
        uint32_t c = text[i];
        size_t more = c < 0x80 ? 0 : (c & 0xe0) == 0xc0 ? 1 : (c & 0xf0) == 0xe0 ? 2 : 3;
        if (more >= len - i) break;
        if (more) c &= 0x3f >> more;
        for (size_t k = 1; k <= more; k++) c = (c << 6) | (text[i + k] & 0x3f);
        i += more + 1;
        if (c < 0x10000) {
            out[units++] = (jchar)c;
        } else {
            c -= 0x10000;
            out[units++] = (jchar)(0xd800 | (c >> 10));
            out[units++] = (jchar)(0xdc00 | (c & 0x3ff));
        }
    }
    return units;
}

// clipboard.setPrimaryClip(ClipData.newPlainText("BloodLabel", text)). As `view` above.
static int put(JNIEnv *env, jobject context, const jchar *text, jsize len) {
#define OK(step) if (!(step) || (*env)->ExceptionCheck(env)) return 0
    jclass contexts = (*env)->FindClass(env, CONTEXT);
    OK(contexts);
    jmethodID service = (*env)->GetMethodID(env, contexts, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
    OK(service);
    jstring name = (*env)->NewStringUTF(env, "clipboard");
    OK(name);
    jobject board = (*env)->CallObjectMethod(env, context, service, name);
    OK(board);

    jclass clips = (*env)->FindClass(env, "android/content/ClipData");
    OK(clips);
    jmethodID make = (*env)->GetStaticMethodID(env, clips, "newPlainText",
        "(Ljava/lang/CharSequence;Ljava/lang/CharSequence;)Landroid/content/ClipData;");
    OK(make);
    jstring label = (*env)->NewStringUTF(env, "BloodLabel");
    OK(label);
    jstring value = (*env)->NewString(env, text, len);
    OK(value);
    jobject clip = (*env)->CallStaticObjectMethod(env, clips, make, label, value);
    OK(clip);

    jclass boards = (*env)->FindClass(env, "android/content/ClipboardManager");
    OK(boards);
    jmethodID set = (*env)->GetMethodID(env, boards, "setPrimaryClip", "(Landroid/content/ClipData;)V");
    OK(set);
    (*env)->CallVoidMethod(env, board, set, clip);
    OK(1);
    return 1;
#undef OK
}

// Puts a text on the clipboard. Only for the main thread. Returns 0 when Android takes none.
int32_t bl_phone_copy(const uint8_t *text, size_t len) {
    if (!text || !len || len > MAX_COPY) return 0;

    pthread_mutex_lock(&lock);
    JavaVM *vm = machine;
    jobject context = application;
    pthread_mutex_unlock(&lock);
    if (!vm || !context) return 0;

    jchar *wide = malloc(len * sizeof *wide);
    if (!wide) return 0;
    jsize units = (jsize)utf16(text, len, wide);
    int copied = 0;
    int attached;
    JNIEnv *env = enter(vm, &attached);
    if (env) {
        copied = put(env, context, wide, units);
        leave(vm, env, attached);
    }
    free(wide);
    return copied;
}

// What the host of the app calls before Blood runs, for each activity: `ANativeActivity_onCreate`
// does. `context` is an android.content.Context, such as the activity (`ANativeActivity.clazz`). It
// is only used during this call. What stays is the context of the application, which lasts as long
// as the process, so no activity is held back. The first call that gets it is the one that counts.
void bl_phone_attach(JavaVM *vm, jobject context) {
    pthread_mutex_lock(&lock);
    if (!application) {
        int attached;
        JNIEnv *env = enter(vm, &attached);
        if (env) {
            jclass contexts = (*env)->FindClass(env, CONTEXT);
            jmethodID get = contexts
                ? (*env)->GetMethodID(env, contexts, "getApplicationContext", "()L" CONTEXT ";") : NULL;
            jobject found = get ? (*env)->CallObjectMethod(env, context, get) : NULL;
            if (found && !(*env)->ExceptionCheck(env)) {
                application = (*env)->NewGlobalRef(env, found);
                machine = vm;
            }
            leave(vm, env, attached);
        }
    }
    pthread_mutex_unlock(&lock);
}

#endif
