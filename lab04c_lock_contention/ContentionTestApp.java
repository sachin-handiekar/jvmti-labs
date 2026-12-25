import java.util.concurrent.locks.ReentrantLock;

/**
 * ContentionTestApp.java — Companion test app for Lab 04c.
 *
 * Four threads share three locks: one held for 5 ms at a time, one held
 * only for an instant, and one ReentrantLock, also held for 5 ms, that
 * monitor events cannot see.
 */
public class ContentionTestApp {

    static class ReportLock { }
    static class CounterLock { }

    static final Object REPORT = new ReportLock();
    static final Object COUNTER = new CounterLock();
    static final ReentrantLock INVISIBLE = new ReentrantLock();
    static long counter;

    static void writeReport() throws InterruptedException {
        synchronized (REPORT) {
            Thread.sleep(5);          // slow work while holding the lock
        }
    }

    static void count() {
        synchronized (COUNTER) {
            counter++;
        }
    }

    static void writeWithReentrantLock() throws InterruptedException {
        INVISIBLE.lock();
        try {
            Thread.sleep(5);
        } finally {
            INVISIBLE.unlock();
        }
    }

    public static void main(String[] args) throws InterruptedException {
        Thread[] workers = new Thread[4];
        for (int t = 0; t < workers.length; t++) {
            workers[t] = new Thread(() -> {
                try {
                    for (int i = 0; i < 20; i++) {
                        writeReport();
                        count();
                        writeWithReentrantLock();
                    }
                } catch (InterruptedException e) {
                    Thread.currentThread().interrupt();
                }
            }, "Worker-" + t);
            workers[t].start();
        }
        for (Thread w : workers) w.join();
        System.out.println("ContentionTestApp finished, counter = " + counter);
    }
}
