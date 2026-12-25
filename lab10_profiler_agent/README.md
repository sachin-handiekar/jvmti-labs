# Lab 10 — Building a Minimal Profiler

> **Book:** companion to Chapter 10: Building a Minimal Profiler of *Learning JVMTI*. Read the chapter for the concepts; build and run the code here.

A minimal **sampling CPU profiler**: a dedicated agent thread periodically snapshots
every Java thread's stack and aggregates identical stacks into collapsed-stack format,
ready for flamegraph visualization. Profilers such as JProfiler and YourKit
sample too; async-profiler samples from signals instead of an agent thread (§10.5).

> **Why sampling, not instrumentation?** Method entry/exit hooks fire for *every* call —
> millions per second — and distort the very timings they measure. Sampling captures
> stacks at fixed intervals (10ms here) for a statistical picture with low overhead.
> See §10.1.

## How It Works

1. `VMInit` creates a `java.lang.Thread` via JNI and starts it with `RunAgentThread`
2. Every 10ms (a timed `RawMonitorWait`) the sampling loop calls `GetAllThreads` and
   samples only threads running Java code: `RUNNABLE`, not `IN_NATIVE`, and not parked in
   a native method. Without this, idle JDK threads (Reference Handler, Finalizer,
   Common-Cleaner) dominate the profile
3. Stacks are collapsed bottom-up into `frame;frame;frame` keys and counted
4. `VMDeath` stops the sampler and waits for it to finish (`RawMonitorNotifyAll`
   handshake), then writes `profiler_output.txt` in flamegraph "collapsed" format

## Building

```sh
mkdir build && cd build
cmake ..
cmake --build .
```

## Usage

```sh
javac ProfilerTestApp.java
java -agentpath:./build/libprofiler_agent.so ProfilerTestApp
```

(On Windows use `build\profiler_agent.dll`, on macOS `build/libprofiler_agent.dylib`.)

## Generating a Flamegraph

```sh
git clone https://github.com/brendangregg/FlameGraph.git
cat profiler_output.txt | ./FlameGraph/flamegraph.pl > profile.svg
```

## See Safepoint Bias for Yourself

The test program spends most of its time in `tax` and `discount`, but they're
missing from the profile: their samples are credited to `priceOrders`, which calls
them. Run it again with only the simpler JIT compiler, which leaves more places
where a thread can be sampled, and they appear (§10.5):

```sh
java -XX:TieredStopAtLevel=1 -agentpath:./build/libprofiler_agent.so ProfilerTestApp
```

## Notes

- `GetStackTrace` is safe and portable but **safepoint-biased** — production profilers
  like async-profiler use the non-standard `AsyncGetCallTrace` HotSpot API to avoid this
- Never call `GetStackTrace` from a signal handler; the dedicated-thread approach used
  here works on every platform
