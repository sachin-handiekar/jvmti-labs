/**
 * Lab 07b — Startup Timeline: why is this JVM slow to start?
 *
 * §7.5 example. Uses the application's own classes as milestones. Each
 * time the main thread prepares one, the agent notes four things: the
 * time, the CPU time used, the classes prepared and the time spent in GC
 * pauses. A long gap between two milestones is where start-up time went,
 * and the other three numbers say why.
 *
 * Options:
 *   min=<ms>   report only gaps at least this long (default 20)
 *
 * Build:
 *   cmake -S . -B build && cmake --build build
 *
 * Run:
 *   javac StartupTestApp.java
 *   java -agentpath:./build/libstartup_agent.so StartupTestApp
 */

#include "jvmti_utils.h"
#include <stdlib.h>

#define MAX_GAPS 100
#define NAME_LEN 128

/* What we know at one moment. Subtract two of these to describe a gap. */
typedef struct {
    jlong wall_ns;
    jlong cpu_ns;      /* CPU time of the main thread */
    long  classes;     /* classes prepared so far, by any thread */
    long  gc_count;
    jlong gc_ns;       /* total time in GC pauses */
} Snapshot;

typedef struct {
    char     after[NAME_LEN];   /* the milestone that opened the gap */
    Snapshot used;
} Gap;

static jlong    min_gap_ns = 20 * 1000000LL;
static jlong    onload_ns = 0;
static jthread  main_thread = NULL;      /* global ref, set in VMInit */

/* Used only by the main thread, then read at VMDeath */
static Snapshot last;
static char     last_name[NAME_LEN] = "VMInit";
static Gap      gaps[MAX_GAPS];
static int      gap_count = 0;
static long     gaps_dropped = 0;
static Snapshot at_vm_init;

/* Two locks. gc_lock is also taken in GC callbacks, so it is never held
   across a JNI or JVMTI call that could wait for a GC (§9.1). */
static jrawMonitorID count_lock;
static jrawMonitorID gc_lock;
static long  class_count = 0;            /* protected by count_lock */
static jlong gc_start_ns = 0;            /* these three by gc_lock */
static jlong gc_total_ns = 0;
static long  gc_count = 0;

/* ------------------------------------------------------------------ */
/*  Measuring                                                          */
/* ------------------------------------------------------------------ */

/* Call on the main thread: CPU time is the current thread's */
static Snapshot take_snapshot(jvmtiEnv *jvmti) {
    Snapshot s;
    memset(&s, 0, sizeof(s));
    (*jvmti)->GetTime(jvmti, &s.wall_ns);
    (*jvmti)->GetCurrentThreadCpuTime(jvmti, &s.cpu_ns);

    (*jvmti)->RawMonitorEnter(jvmti, count_lock);
    s.classes = class_count;
    (*jvmti)->RawMonitorExit(jvmti, count_lock);

    (*jvmti)->RawMonitorEnter(jvmti, gc_lock);
    s.gc_count = gc_count;
    s.gc_ns = gc_total_ns;
    (*jvmti)->RawMonitorExit(jvmti, gc_lock);
    return s;
}

static Snapshot difference(Snapshot from, Snapshot to) {
    Snapshot d;
    d.wall_ns  = to.wall_ns  - from.wall_ns;
    d.cpu_ns   = to.cpu_ns   - from.cpu_ns;
    d.classes  = to.classes  - from.classes;
    d.gc_count = to.gc_count - from.gc_count;
    d.gc_ns    = to.gc_ns    - from.gc_ns;
    return d;
}

/* GC callbacks: restricted environment, bookkeeping only (§7.3) */
static void JNICALL cbGCStart(jvmtiEnv *jvmti) {
    (*jvmti)->RawMonitorEnter(jvmti, gc_lock);
    (*jvmti)->GetTime(jvmti, &gc_start_ns);
    (*jvmti)->RawMonitorExit(jvmti, gc_lock);
}

static void JNICALL cbGCFinish(jvmtiEnv *jvmti) {
    jlong now = 0;
    (*jvmti)->GetTime(jvmti, &now);
    (*jvmti)->RawMonitorEnter(jvmti, gc_lock);
    gc_total_ns += now - gc_start_ns;
    gc_count++;
    (*jvmti)->RawMonitorExit(jvmti, gc_lock);
}

/* ------------------------------------------------------------------ */
/*  Milestones                                                         */
/* ------------------------------------------------------------------ */

/* "Lcom/example/Foo;" -> "com/example/Foo" */
static void copy_class_name(char *out, const char *sig) {
    size_t len = strlen(sig);
    if (len >= 2 && sig[0] == 'L' && sig[len - 1] == ';') { sig++; len -= 2; }
    if (len >= NAME_LEN) len = NAME_LEN - 1;
    memcpy(out, sig, len);
    out[len] = '\0';
}

static void JNICALL cbClassPrepare(jvmtiEnv *jvmti, JNIEnv *jni,
                                   jthread thread, jclass klass) {
    (*jvmti)->RawMonitorEnter(jvmti, count_lock);
    class_count++;
    (*jvmti)->RawMonitorExit(jvmti, count_lock);

    /* Milestones are application classes prepared by the main thread */
    if (main_thread == NULL || !(*jni)->IsSameObject(jni, thread, main_thread))
        return;
    jobject loader = NULL;
    if ((*jvmti)->GetClassLoader(jvmti, klass, &loader) != JVMTI_ERROR_NONE ||
        loader == NULL)
        return;                          /* bootstrap loader: a JDK class */

    char *sig = NULL;
    if ((*jvmti)->GetClassSignature(jvmti, klass, &sig, NULL) != JVMTI_ERROR_NONE)
        return;

    Snapshot now = take_snapshot(jvmti);
    Snapshot used = difference(last, now);
    if (used.wall_ns >= min_gap_ns) {
        if (gap_count < MAX_GAPS) {
            memcpy(gaps[gap_count].after, last_name, NAME_LEN);
            gaps[gap_count].used = used;
            gap_count++;
        } else {
            gaps_dropped++;
        }
    }
    last = now;
    copy_class_name(last_name, sig);
    (*jvmti)->Deallocate(jvmti, (unsigned char*)sig);
}

static void JNICALL cbVMInit(jvmtiEnv *jvmti, JNIEnv *jni, jthread thread) {
    last = at_vm_init = take_snapshot(jvmti);
    main_thread = (*jni)->NewGlobalRef(jni, thread);
}

/* ------------------------------------------------------------------ */
/*  Report                                                             */
/* ------------------------------------------------------------------ */

static void print_row(const char *name, const Snapshot *s) {
    printf("[Startup] %-28s %8.0f %8.0f %8ld %4ld %8.0f\n", name,
           (double)s->wall_ns / 1e6, (double)s->cpu_ns / 1e6,
           s->classes, s->gc_count, (double)s->gc_ns / 1e6);
}

static void JNICALL cbVMDeath(jvmtiEnv *jvmti, JNIEnv *jni) {
    printf("[Startup] JVM start-up (OnLoad to VMInit): %.0f ms\n",
           (double)(at_vm_init.wall_ns - onload_ns) / 1e6);
    printf("[Startup] %-28s %8s %8s %8s %4s %8s\n",
           "after class", "wall ms", "cpu ms", "classes", "GCs", "GC ms");
    for (int i = 0; i < gap_count; i++) print_row(gaps[i].after, &gaps[i].used);

    Snapshot total = difference(at_vm_init, last);
    print_row("TOTAL (VMInit to last class)", &total);
    printf("[Startup] last class: %s\n", last_name);
    if (gaps_dropped > 0)
        printf("[Startup] WARNING: %ld more gaps not shown\n", gaps_dropped);
    fflush(stdout);
}

/* ------------------------------------------------------------------ */
/*  Agent lifecycle                                                    */
/* ------------------------------------------------------------------ */

JNIEXPORT jint JNICALL Agent_OnLoad(JavaVM *vm, char *options, void *reserved) {
    jvmtiEnv *jvmti = jvmti_get_env(vm);
    if (!jvmti) return JNI_ERR;
    (*jvmti)->GetTime(jvmti, &onload_ns);

    if (options != NULL && strncmp(options, "min=", 4) == 0) {
        long ms = strtol(options + 4, NULL, 10);
        if (ms >= 0 && ms <= 60000) min_gap_ns = (jlong)ms * 1000000LL;
    }

    jvmtiError err = (*jvmti)->CreateRawMonitor(jvmti, "startup counts", &count_lock);
    CHECK_JVMTI_ERROR(jvmti, err, "CreateRawMonitor");
    if (err != JVMTI_ERROR_NONE) return JNI_ERR;
    err = (*jvmti)->CreateRawMonitor(jvmti, "startup gc", &gc_lock);
    CHECK_JVMTI_ERROR(jvmti, err, "CreateRawMonitor");
    if (err != JVMTI_ERROR_NONE) return JNI_ERR;

    jvmtiCapabilities caps;
    memset(&caps, 0, sizeof(caps));
    caps.can_get_current_thread_cpu_time = 1;
    caps.can_generate_garbage_collection_events = 1;
    err = (*jvmti)->AddCapabilities(jvmti, &caps);
    CHECK_JVMTI_ERROR(jvmti, err, "AddCapabilities");
    if (err != JVMTI_ERROR_NONE) return JNI_ERR;

    jvmtiEventCallbacks callbacks;
    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.VMInit = &cbVMInit;
    callbacks.VMDeath = &cbVMDeath;
    callbacks.ClassPrepare = &cbClassPrepare;
    callbacks.GarbageCollectionStart = &cbGCStart;
    callbacks.GarbageCollectionFinish = &cbGCFinish;
    err = (*jvmti)->SetEventCallbacks(jvmti, &callbacks, sizeof(callbacks));
    CHECK_JVMTI_ERROR(jvmti, err, "SetEventCallbacks");
    if (err != JVMTI_ERROR_NONE) return JNI_ERR;

    const jvmtiEvent events[] = {
        JVMTI_EVENT_VM_INIT, JVMTI_EVENT_VM_DEATH, JVMTI_EVENT_CLASS_PREPARE,
        JVMTI_EVENT_GARBAGE_COLLECTION_START, JVMTI_EVENT_GARBAGE_COLLECTION_FINISH
    };
    for (size_t i = 0; i < sizeof(events) / sizeof(events[0]); i++) {
        err = (*jvmti)->SetEventNotificationMode(jvmti, JVMTI_ENABLE, events[i], NULL);
        CHECK_JVMTI_ERROR(jvmti, err, "SetEventNotificationMode");
        if (err != JVMTI_ERROR_NONE) return JNI_ERR;
    }
    return JNI_OK;
}
