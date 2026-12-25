# Lab 13 — Case Study: Allocation Tracker Agent

> **Book:** companion to Chapter 13: Case Study — Building an Allocation Tracker of *Learning JVMTI*. Read the chapter for the concepts; build and run the code here.

A complete JVMTI agent that samples object allocations and produces a JSON report.

## Features

- **SampledObjectAlloc event** ([JEP 331](https://openjdk.org/jeps/331), JDK 11+) — sees **all** allocation
  paths, including plain bytecode `new`, on a statistical sampling basis
- **Tunable sampling rate** via `SetHeapSamplingInterval` (64 KB here; the JVM default is 512 KB)
- **Per-class sample counts and byte totals** via a simple lookup table
- **Thread-safe** data access with a raw monitor
- **JSON output** (`alloc_report.json`, or any path via the `output=<path>` agent option) on JVM shutdown

> **Why not `VMObjectAlloc`?** It only fires for allocations the VM performs internally
> (JNI, reflection) — it misses every `new` in Java bytecode, which is nearly all allocation
> in a typical app. See §13.2.

## Build

```sh
mkdir build && cd build
cmake ..
cmake --build .
```

## Run

```sh
javac AllocTestApp.java
java -agentpath:./build/liballoc_tracker.so AllocTestApp

# Custom report path
java -agentpath:./build/liballoc_tracker.so=output=/tmp/alloc.json AllocTestApp
```

(On Windows use `build\alloc_tracker.dll`, on macOS `build/liballoc_tracker.dylib`.)

## Expected Output

`AllocTestApp` is the companion app from §13.4 (100,000 strings, 1,000 × 8 KB buffers,
a 10,000-entry `HashMap`) — enough allocation to produce a few hundred samples.

```
[Tracker] alloc_tracker loaded (Lab 13 Case Study)
AllocTestApp started
  Created 100000 strings
  Created 1000 byte arrays (8KB each)
  Created HashMap with 10000 entries
AllocTestApp finished

[Tracker] === Allocation Report (sampled) ===
[Tracker] Classes seen:         5
[Tracker] Sampled allocations:  227
[Tracker] Sampled bytes:        2050704
[Tracker] Top allocators (by samples):
  1. [B — 165 samples, 881120 bytes
  2. Ljava/lang/String; — 51 samples, 1224 bytes
  3. [Ljava/lang/Object; — 6 samples, 1168216 bytes
  4. Ljava/util/HashMap$Node; — 4 samples, 128 bytes
  5. Ljava/lang/Integer; — 1 samples, 16 bytes
[Tracker] Full report: alloc_report.json
[Tracker] ============================
```

`alloc_report.json` (excerpt — numbers vary run to run):

```json
{
  "summary": {
    "total_classes": 5,
    "sampled_allocations": 227,
    "sampled_bytes": 2050704,
    "sampling_interval_bytes": 65536
  },
  "classes": [ ... ]
}
```

> **Reading sampled numbers:** These are *samples*, not totals — with a 64 KB interval each
> sample statistically represents ~64 KB of allocation. Exact numbers vary run to run; what's
> stable (and what matters) is the *ranking*: `[B` (byte[]) leads by samples, because every
> `String` stores its characters in a `byte[]` since JDK 9 — you won't see `[C` entries.

## Find a Real Problem

`OrderReportApp` allocates about 2.7 GB to write a small report. Use the tracker to
see *what* it allocates, and the agent in `solutions/allocation_sites` to see *where*.
Then compare with the fixed version. §13.6 works through it.

```sh
javac OrderReportApp.java
java -agentpath:./build/liballoc_tracker.so OrderReportApp
java -agentpath:./build/liballoc_tracker.so OrderReportApp fixed
```

## Requirements

- JDK 11 or newer (the agent fails fast with a clear message on older JVMs)
