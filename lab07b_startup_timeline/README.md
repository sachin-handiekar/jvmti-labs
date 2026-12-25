# Lab 07b — Startup Timeline

> **Book:** companion to Chapter 7: Interacting with the JVM Runtime (§7.5) of *Learning JVMTI*. Read the chapter for the concepts; build and run the code here.

Answers one question: **why is this JVM slow to start?** Each application class the main
thread prepares is a milestone. For every long gap between two milestones the agent reports
wall time, CPU time, classes prepared and garbage collections, which together say what the
time went on.

## Build and run

```sh
cmake -S . -B build && cmake --build build
javac StartupTestApp.java
java -agentpath:$PWD/build/libstartup_agent.so StartupTestApp
```

(On macOS use `libstartup_agent.dylib`, on Windows `startup_agent.dll`.)

`min=<ms>` sets the shortest gap to report (default 20).

## Expected output

JDK 21 on macOS; your numbers will differ:

```
[Startup] JVM start-up (OnLoad to VMInit): 9 ms
[Startup] after class                   wall ms   cpu ms  classes  GCs    GC ms
[Startup] StartupTestApp$ConfigClient       306        1        3    0        0
[Startup] StartupTestApp$TemplateEngine       66       66      991    0        0
[Startup] StartupTestApp$CacheWarmer         44       23        1    3       21
[Startup] TOTAL (VMInit to last class)      438      110     1316    4       22
[Startup] last class: StartupTestApp$Ready
```

`ConfigClient` waits (wall time without CPU), `TemplateEngine` loads classes, and
`CacheWarmer` is held up by garbage collection.
