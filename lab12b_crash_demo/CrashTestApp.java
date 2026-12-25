/**
 * CrashTestApp.java — Companion test app for Lab 12b.
 *
 * Throws 100 exceptions it catches, then one on a worker thread that
 * nothing catches. That is harmless in Java: the worker thread ends and
 * the program carries on. With the buggy agent it takes down the JVM.
 */
public class CrashTestApp {

    static void parse(String s) {
        try {
            Integer.parseInt(s);
        } catch (NumberFormatException e) {
            // expected
        }
    }

    static void processOrder(int[] items) {
        items[3] = 1;   // out of bounds, and nobody catches it
    }

    public static void main(String[] args) throws InterruptedException {
        for (int i = 0; i < 100; i++) parse("not-a-number");
        System.out.println("CrashTestApp: 100 bad inputs handled");

        Thread worker = new Thread(() -> processOrder(new int[3]), "OrderWorker");
        worker.start();
        worker.join();

        System.out.println("CrashTestApp: finished normally");
    }
}
