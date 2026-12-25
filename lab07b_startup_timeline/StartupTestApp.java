import java.io.StringReader;
import java.io.StringWriter;
import java.util.ArrayList;
import java.util.List;
import javax.xml.transform.Transformer;
import javax.xml.transform.TransformerFactory;
import javax.xml.transform.stream.StreamResult;
import javax.xml.transform.stream.StreamSource;

/**
 * StartupTestApp.java — Companion test app for Lab 07b.
 *
 * A program that is slow to start for three different reasons, one per
 * class. The agent's report tells them apart.
 */
public class StartupTestApp {

    /** Waits: stands in for a slow call to a configuration server. */
    static class ConfigClient {
        static void load() throws InterruptedException {
            Thread.sleep(300);
        }
    }

    /** Loads classes: the first XSLT transform pulls in hundreds. */
    static class TemplateEngine {
        static String render() throws Exception {
            String xsl = "<xsl:stylesheet version='1.0' "
                + "xmlns:xsl='http://www.w3.org/1999/XSL/Transform'>"
                + "<xsl:template match='/'><p><xsl:value-of select='.'/></p>"
                + "</xsl:template></xsl:stylesheet>";
            Transformer t = TransformerFactory.newInstance()
                .newTransformer(new StreamSource(new StringReader(xsl)));
            StringWriter out = new StringWriter();
            t.transform(new StreamSource(new StringReader("<m>hi</m>")),
                        new StreamResult(out));
            return out.toString();
        }
    }

    /** Fills the heap: millions of small live objects for the GC to copy. */
    static class CacheWarmer {
        static List<int[]> warm() {
            List<int[]> cache = new ArrayList<>();
            for (int i = 0; i < 3_000_000; i++) cache.add(new int[4]);
            return cache;
        }
    }

    /** The last class to be prepared: start-up is over. */
    static class Ready {
        static void announce(String page, int entries) {
            System.out.println("StartupTestApp ready: " + page.length()
                + " chars, " + entries + " cache entries");
        }
    }

    public static void main(String[] args) throws Exception {
        ConfigClient.load();
        String page = TemplateEngine.render();
        List<int[]> cache = CacheWarmer.warm();
        Ready.announce(page, cache.size());
    }
}
