# Lab 04c — Lock Contention

> **Book:** companion to Chapter 4: Inspecting Threads, Stacks, and Methods (§4.6) of *Learning JVMTI*. Read the chapter for the concepts; build and run the code here.

Measures where threads wait for each other's `synchronized` locks. `MonitorContendedEnter`
starts the clock, `MonitorContendedEntered` stops it, and the time is added up per place in
the code.

## Build and run

```sh
cmake -S . -B build && cmake --build build
javac ContentionTestApp.java
java -agentpath:$PWD/build/libcontention_agent.so ContentionTestApp
```

(On macOS use `libcontention_agent.dylib`, on Windows `contention_agent.dll`.)

## Expected output

JDK 21 on macOS; your numbers will differ:

```
ContentionTestApp finished, counter = 80
[Contention] 1 place(s) where threads waited for a monitor:
[Contention]    910.6 ms total,   57 waits,   56.0 ms max: LContentionTestApp;writeReport (line 22) waiting for LContentionTestApp$ReportLock;
```

The app holds a `ReentrantLock` for just as long, but it isn't listed:
`java.util.concurrent` locks park threads and send no monitor events.
