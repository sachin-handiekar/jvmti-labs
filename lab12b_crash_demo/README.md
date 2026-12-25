# Lab 12b — Finding a Crash

> **Book:** companion to [Chapter 12: Security and Stability](https://github.com/sachin-handiekar/learning-jvmti/blob/master/manuscript/chapter12.md) (§12.7) of *Learning JVMTI*. Read the chapter for the concepts; build and run the code here.

**This agent crashes the JVM on purpose.** It counts exceptions by the method that handles
them, and works until the first exception that *nothing* handles. Use it to practise
finding a native bug from the JVM's crash log, `hs_err_pid*.log`.

## Build

Build with debug symbols, so addresses can be mapped to source lines:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

## Run

```sh
javac CrashTestApp.java
java -agentpath:$PWD/build/libcrash_demo.so CrashTestApp             # crashes
java -agentpath:$PWD/build/libcrash_demo.so=safe=true CrashTestApp   # corrected code
```

(On macOS use `libcrash_demo.dylib`, on Windows `crash_demo.dll`.)

## Find the bug

1. Read the *Problematic frame* line in the crash log: the library, an offset and a function.
2. Turn the offset into a source line:
   `addr2line -f -e build/libcrash_demo.so <offset>` (Linux) or
   `atos -o build/libcrash_demo.dylib <offset>` (macOS).
3. Look at `si_addr` (the address that was read) and at the Java frames (what the program was
   doing), and work out which value was wrong.

§12.7 walks through every step.
