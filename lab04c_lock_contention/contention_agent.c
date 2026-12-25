/**
 * Lab 04c — Lock Contention: where do threads wait for each other?
 *
 * §4.6 example. MonitorContendedEnter fires when a thread finds a
 * monitor taken, MonitorContendedEntered when it finally gets it. The
 * time between them is time lost to that lock. The agent adds it up per
 * place in the code and prints the worst places at VMDeath.
 *
 * Covers `synchronized` only. java.util.concurrent locks park threads
 * instead, and send neither event.
 *
 * Build:
 *   cmake -S . -B build && cmake --build build
 *
 * Run:
 *   javac ContentionTestApp.java
 *   java -agentpath:./build/libcontention_agent.so ContentionTestApp
 */

#include "jvmti_utils.h"
#include <stdlib.h>

#define MAX_SITES 256
#define KEY_LEN   256
#define TOP_N     10

typedef struct {
    char  key[KEY_LEN];    /* "Class.method (line N) waiting for LockClass" */
    long  count;
    jlong total_ns;
    jlong max_ns;
} Site;

static jrawMonitorID lock;             /* protects everything below */
static Site sites[MAX_SITES];
static int  site_count = 0;
static long dropped = 0;

/* ------------------------------------------------------------------ */
/*  Describing a contended lock                                        */
/* ------------------------------------------------------------------ */

static jint line_of(jvmtiEnv *jvmti, jmethodID method, jlocation loc) {
    jint n = 0, line = -1;
    jvmtiLineNumberEntry *table = NULL;
    if ((*jvmti)->GetLineNumberTable(jvmti, method, &n, &table) != JVMTI_ERROR_NONE)
        return -1;
    jlocation best = -1;
    for (jint i = 0; i < n; i++) {
        if (table[i].start_location <= loc && table[i].start_location > best) {
            best = table[i].start_location;
            line = table[i].line_number;
        }
    }
    (*jvmti)->Deallocate(jvmti, (unsigned char*)table);
    return line;
}

static void describe(jvmtiEnv *jvmti, JNIEnv *jni, jthread thread,
                     jobject object, char *out) {
    jvmtiFrameInfo frame;
    jint depth = 0;
    char *cls_sig = NULL, *name = NULL, *lock_sig = NULL;
    jint line = -1;

    if ((*jvmti)->GetStackTrace(jvmti, thread, 0, 1, &frame, &depth)
            == JVMTI_ERROR_NONE && depth == 1) {
        jclass cls = NULL;
        if ((*jvmti)->GetMethodDeclaringClass(jvmti, frame.method, &cls) == JVMTI_ERROR_NONE)
            (*jvmti)->GetClassSignature(jvmti, cls, &cls_sig, NULL);
        (*jvmti)->GetMethodName(jvmti, frame.method, &name, NULL, NULL);
        line = line_of(jvmti, frame.method, frame.location);
    }
    (*jvmti)->GetClassSignature(jvmti, (*jni)->GetObjectClass(jni, object),
                                &lock_sig, NULL);

    snprintf(out, KEY_LEN, "%s%s (line %d) waiting for %s",
             cls_sig ? cls_sig : "?;", name ? name : "?", (int)line,
             lock_sig ? lock_sig : "?");
    if (cls_sig)  (*jvmti)->Deallocate(jvmti, (unsigned char*)cls_sig);
    if (name)     (*jvmti)->Deallocate(jvmti, (unsigned char*)name);
    if (lock_sig) (*jvmti)->Deallocate(jvmti, (unsigned char*)lock_sig);
}

/* ------------------------------------------------------------------ */
/*  Event callbacks — both run on the waiting thread                   */
/* ------------------------------------------------------------------ */

static void JNICALL cbContendedEnter(jvmtiEnv *jvmti, JNIEnv *jni,
                                     jthread thread, jobject object) {
    jlong *start = malloc(sizeof(*start));
    if (start == NULL) return;
    (*jvmti)->GetTime(jvmti, start);
    if ((*jvmti)->SetThreadLocalStorage(jvmti, thread, start) != JVMTI_ERROR_NONE)
        free(start);
}

static void JNICALL cbContendedEntered(jvmtiEnv *jvmti, JNIEnv *jni,
                                       jthread thread, jobject object) {
    jlong now = 0;
    (*jvmti)->GetTime(jvmti, &now);          /* first, before our own work */

    jlong *start = NULL;
    (*jvmti)->GetThreadLocalStorage(jvmti, thread, (void**)&start);
    if (start == NULL) return;
    jlong waited = now - *start;
    (*jvmti)->SetThreadLocalStorage(jvmti, thread, NULL);
    free(start);

    /* All JVMTI and JNI calls happen before we take our lock (§9.1) */
    char key[KEY_LEN];
    describe(jvmti, jni, thread, object, key);

    (*jvmti)->RawMonitorEnter(jvmti, lock);
    int i = 0;
    while (i < site_count && strcmp(sites[i].key, key) != 0) i++;
    if (i == MAX_SITES) {
        dropped++;
    } else {
        if (i == site_count) {               /* a new site */
            memcpy(sites[i].key, key, KEY_LEN);
            site_count++;
        }
        sites[i].count++;
        sites[i].total_ns += waited;
        if (waited > sites[i].max_ns) sites[i].max_ns = waited;
    }
    (*jvmti)->RawMonitorExit(jvmti, lock);
}

static int by_total_desc(const void *a, const void *b) {
    jlong x = ((const Site*)a)->total_ns, y = ((const Site*)b)->total_ns;
    return (x < y) - (x > y);
}

static void JNICALL cbVMDeath(jvmtiEnv *jvmti, JNIEnv *jni) {
    (*jvmti)->SetEventNotificationMode(jvmti, JVMTI_DISABLE,
                                       JVMTI_EVENT_MONITOR_CONTENDED_ENTERED, NULL);
    (*jvmti)->RawMonitorEnter(jvmti, lock);
    qsort(sites, (size_t)site_count, sizeof(sites[0]), by_total_desc);
    printf("[Contention] %d place(s) where threads waited for a monitor:\n", site_count);
    for (int i = 0; i < site_count && i < TOP_N; i++) {
        printf("[Contention] %8.1f ms total, %4ld waits, %6.1f ms max: %s\n",
               (double)sites[i].total_ns / 1e6, sites[i].count,
               (double)sites[i].max_ns / 1e6, sites[i].key);
    }
    if (dropped > 0) printf("[Contention] WARNING: %ld waits not recorded\n", dropped);
    (*jvmti)->RawMonitorExit(jvmti, lock);
    fflush(stdout);
}

/* ------------------------------------------------------------------ */
/*  Agent lifecycle                                                    */
/* ------------------------------------------------------------------ */

JNIEXPORT jint JNICALL Agent_OnLoad(JavaVM *vm, char *options, void *reserved) {
    jvmtiEnv *jvmti = jvmti_get_env(vm);
    if (!jvmti) return JNI_ERR;

    jvmtiError err = (*jvmti)->CreateRawMonitor(jvmti, "contention sites", &lock);
    CHECK_JVMTI_ERROR(jvmti, err, "CreateRawMonitor");
    if (err != JVMTI_ERROR_NONE) return JNI_ERR;

    jvmtiCapabilities caps;
    memset(&caps, 0, sizeof(caps));
    caps.can_generate_monitor_events = 1;
    caps.can_get_line_numbers = 1;
    err = (*jvmti)->AddCapabilities(jvmti, &caps);
    CHECK_JVMTI_ERROR(jvmti, err, "AddCapabilities");
    if (err != JVMTI_ERROR_NONE) return JNI_ERR;

    jvmtiEventCallbacks callbacks;
    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.MonitorContendedEnter   = &cbContendedEnter;
    callbacks.MonitorContendedEntered = &cbContendedEntered;
    callbacks.VMDeath                 = &cbVMDeath;
    err = (*jvmti)->SetEventCallbacks(jvmti, &callbacks, sizeof(callbacks));
    CHECK_JVMTI_ERROR(jvmti, err, "SetEventCallbacks");
    if (err != JVMTI_ERROR_NONE) return JNI_ERR;

    const jvmtiEvent events[] = {
        JVMTI_EVENT_MONITOR_CONTENDED_ENTER,
        JVMTI_EVENT_MONITOR_CONTENDED_ENTERED,
        JVMTI_EVENT_VM_DEATH
    };
    for (size_t i = 0; i < sizeof(events) / sizeof(events[0]); i++) {
        err = (*jvmti)->SetEventNotificationMode(jvmti, JVMTI_ENABLE, events[i], NULL);
        CHECK_JVMTI_ERROR(jvmti, err, "SetEventNotificationMode");
        if (err != JVMTI_ERROR_NONE) return JNI_ERR;
    }
    return JNI_OK;
}
