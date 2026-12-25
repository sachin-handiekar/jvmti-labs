/**
 * Lab 12b — Crash Demo: an agent with a bug to find
 *
 * §12.7 walkthrough. The agent counts exceptions by the method that
 * handles them. It works on every exception the application catches —
 * and crashes the JVM on the first one it doesn't. The chapter tracks
 * the bug down from the JVM's crash log.
 *
 * THIS AGENT CRASHES ON PURPOSE. Load it with the option safe=true to
 * run the corrected code instead.
 *
 * Build (with debug symbols, so addresses map to source lines):
 *   cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build
 *
 * Run:
 *   javac CrashTestApp.java
 *   java -agentpath:./build/libcrash_demo.so CrashTestApp
 *   java -agentpath:./build/libcrash_demo.so=safe=true CrashTestApp
 */

#include "jvmti_utils.h"

#define BUCKETS 64

static jrawMonitorID lock;
static long handled[BUCKETS];   /* exceptions per handler-name hash */
static long uncaught = 0;
static int  safe_mode = 0;

static unsigned hash_name(const char *name) {
    unsigned h = 5381;
    while (*name != '\0') h = h * 33 + (unsigned char)*name++;
    return h % BUCKETS;
}

static void JNICALL cbException(jvmtiEnv *jvmti, JNIEnv *jni, jthread thread,
                                jmethodID method, jlocation location,
                                jobject exception, jmethodID catch_method,
                                jlocation catch_location) {
    /* The fix: no handler means no name to look up (§8.2) */
    if (safe_mode && catch_method == NULL) {
        (*jvmti)->RawMonitorEnter(jvmti, lock);
        uncaught++;
        (*jvmti)->RawMonitorExit(jvmti, lock);
        return;
    }

    char *handler = NULL;
    (*jvmti)->GetMethodName(jvmti, catch_method, &handler, NULL, NULL);

    unsigned bucket = hash_name(handler);
    (*jvmti)->RawMonitorEnter(jvmti, lock);
    handled[bucket]++;
    (*jvmti)->RawMonitorExit(jvmti, lock);

    (*jvmti)->Deallocate(jvmti, (unsigned char*)handler);
}

static void JNICALL cbVMDeath(jvmtiEnv *jvmti, JNIEnv *jni) {
    long total = 0;
    (*jvmti)->RawMonitorEnter(jvmti, lock);
    for (int i = 0; i < BUCKETS; i++) total += handled[i];
    printf("[CrashDemo] %ld exceptions handled, %ld uncaught\n", total, uncaught);
    (*jvmti)->RawMonitorExit(jvmti, lock);
    fflush(stdout);
}

JNIEXPORT jint JNICALL Agent_OnLoad(JavaVM *vm, char *options, void *reserved) {
    jvmtiEnv *jvmti = jvmti_get_env(vm);
    if (!jvmti) return JNI_ERR;
    safe_mode = options != NULL && strcmp(options, "safe=true") == 0;

    jvmtiError err = (*jvmti)->CreateRawMonitor(jvmti, "crash_demo", &lock);
    CHECK_JVMTI_ERROR(jvmti, err, "CreateRawMonitor");
    if (err != JVMTI_ERROR_NONE) return JNI_ERR;

    jvmtiCapabilities caps;
    memset(&caps, 0, sizeof(caps));
    caps.can_generate_exception_events = 1;
    err = (*jvmti)->AddCapabilities(jvmti, &caps);
    CHECK_JVMTI_ERROR(jvmti, err, "AddCapabilities");
    if (err != JVMTI_ERROR_NONE) return JNI_ERR;

    jvmtiEventCallbacks callbacks;
    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.Exception = &cbException;
    callbacks.VMDeath   = &cbVMDeath;
    err = (*jvmti)->SetEventCallbacks(jvmti, &callbacks, sizeof(callbacks));
    CHECK_JVMTI_ERROR(jvmti, err, "SetEventCallbacks");
    if (err != JVMTI_ERROR_NONE) return JNI_ERR;

    const jvmtiEvent events[] = { JVMTI_EVENT_EXCEPTION, JVMTI_EVENT_VM_DEATH };
    for (size_t i = 0; i < sizeof(events) / sizeof(events[0]); i++) {
        err = (*jvmti)->SetEventNotificationMode(jvmti, JVMTI_ENABLE, events[i], NULL);
        CHECK_JVMTI_ERROR(jvmti, err, "SetEventNotificationMode");
        if (err != JVMTI_ERROR_NONE) return JNI_ERR;
    }

    printf("[CrashDemo] Agent loaded (Lab 12b)%s\n", safe_mode ? ", safe mode" : "");
    fflush(stdout);
    return JNI_OK;
}
