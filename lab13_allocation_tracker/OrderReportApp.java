import java.lang.management.ManagementFactory;
import java.util.*;

/**
 * Lab 13: a program that allocates far more than it needs to.
 *
 * It adds up a few thousand orders, several times over. The code looks
 * harmless; use the allocation tracker to find out what is wrong with it.
 *
 *   java OrderReportApp         the program as written
 *   java OrderReportApp fixed   the same program after the fix
 */
public class OrderReportApp {

    static final int ORDERS = 2_000;
    static final int ITEMS  = 40;
    static final int ROUNDS = 100;

    static boolean fixed = false;

    static class Order {
        private final int id;
        private final List<Integer> prices = new ArrayList<>();

        Order(int id) {
            this.id = id;
            for (int i = 0; i < ITEMS; i++) prices.add((id * 31 + i * 17) % 100);
        }

        /* Callers must not be able to change this order's own list */
        List<Integer> prices() {
            if (fixed) return Collections.unmodifiableList(prices);
            return new ArrayList<>(prices);
        }
    }

    static int total(Order order) {
        int total = 0;
        for (int i = 0; i < order.prices().size(); i++) {
            total += order.prices().get(i);
        }
        return total;
    }

    static String describe(Order order) {
        return "order " + order.id + ": " + total(order);
    }

    /* Bytes allocated so far by this thread, counted exactly by the JVM */
    static long allocatedBytes() {
        com.sun.management.ThreadMXBean threads =
            (com.sun.management.ThreadMXBean) ManagementFactory.getThreadMXBean();
        return threads.getCurrentThreadAllocatedBytes();
    }

    public static void main(String[] args) {
        fixed = args.length > 0 && args[0].equals("fixed");

        List<Order> orders = new ArrayList<>();
        for (int id = 0; id < ORDERS; id++) orders.add(new Order(id));

        allocatedBytes();   /* load the management classes before measuring */
        long bytesBefore = allocatedBytes();
        long start = System.nanoTime();

        long characters = 0;
        for (int round = 0; round < ROUNDS; round++) {
            for (Order order : orders) characters += describe(order).length();
        }

        long ms = (System.nanoTime() - start) / 1_000_000;
        long mb = (allocatedBytes() - bytesBefore) / (1024 * 1024);
        System.out.println("Report: " + characters + " characters");
        System.out.println("Allocated " + mb + " MB in " + ms + " ms");
    }
}
