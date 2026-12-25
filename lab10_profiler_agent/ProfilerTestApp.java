/**
 * ProfilerTestApp.java
 * Lab 10: A workload with a call tree worth profiling.
 *
 * Each round loads a batch of orders, prices them, sorts them and writes a
 * report. The steps cost different amounts, so they get different widths in a
 * flamegraph.
 * At the end the program sleeps, which a CPU profile should NOT show.
 */
public class ProfilerTestApp {

    static final int ORDERS = 20_000;
    static final int ROUNDS = 500;

    /* A small random number generator, so every run does the same work */
    static int nextRandom(int seed) {
        return seed * 1_103_515_245 + 12_345;
    }

    static double[] loadOrders(int seed) {
        double[] orders = new double[ORDERS];
        for (int i = 0; i < orders.length; i++) {
            seed = nextRandom(seed);
            orders[i] = (seed >>> 8) % 100_000 / 100.0;
        }
        return orders;
    }

    static double discount(double amount) {
        double rate = 0;
        for (int i = 1; i <= 20; i++) {
            rate += Math.sin(amount / i) / i;
        }
        return amount * Math.abs(rate) / 10;
    }

    static double tax(double amount) {
        double rate = 0;
        for (int i = 1; i <= 5; i++) {
            rate += Math.cos(amount / i) / i;
        }
        return amount * Math.abs(rate) / 10;
    }

    static void priceOrders(double[] orders) {
        for (int i = 0; i < orders.length; i++) {
            orders[i] += tax(orders[i]) - discount(orders[i]);
        }
    }

    /* Shell sort: simple, and slow enough to show up */
    static void sortOrders(double[] orders) {
        for (int gap = orders.length / 2; gap > 0; gap /= 2) {
            for (int i = gap; i < orders.length; i++) {
                double current = orders[i];
                int j = i;
                while (j >= gap && orders[j - gap] > current) {
                    orders[j] = orders[j - gap];
                    j -= gap;
                }
                orders[j] = current;
            }
        }
    }

    static int buildReport(double[] orders) {
        StringBuilder report = new StringBuilder();
        for (int i = 0; i < orders.length; i += 4) {
            report.append(i).append(": ").append(orders[i]).append('\n');
        }
        return report.length();
    }

    static long processBatch(int seed) {
        double[] orders = loadOrders(seed);
        priceOrders(orders);
        sortOrders(orders);
        return buildReport(orders);
    }

    public static void main(String[] args) throws Exception {
        System.out.println("ProfilerTestApp started");

        long characters = 0;
        for (int round = 0; round < ROUNDS; round++) {
            characters += processBatch(round);
        }
        System.out.println("  report size: " + characters + " characters");

        /* Waiting, not working: no samples expected here */
        Thread.sleep(500);

        System.out.println("ProfilerTestApp finished");
    }
}
