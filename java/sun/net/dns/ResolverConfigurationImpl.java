package sun.net.dns;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/**
 * Minimal resolver configuration for the Orbis JDK DNS provider.
 *
 * The PS4 has no usable /etc/resolv.conf. The launcher writes the console's
 * configured DNS servers to /data/tessel/dns.conf before starting the JVM.
 * Fall back to the normal resolver configuration file when that file is not
 * available (for example during host testing).
 */
public final class ResolverConfigurationImpl extends ResolverConfiguration {
    private static final String DEFAULT_FILE = "/data/tessel/dns.conf";
    private final List<String> searchlist;
    private final List<String> nameservers;
    private final Options options = new OptionsImpl();

    public ResolverConfigurationImpl() {
        String override = System.getProperty("tessel.dns.config");
        String primary = (override != null && !override.isEmpty()) ? override : DEFAULT_FILE;
        List<String> servers = parseFile(primary, true);
        if (servers.isEmpty() && !primary.equals("/etc/resolv.conf"))
            servers = parseFile("/etc/resolv.conf", false);
        this.nameservers = Collections.unmodifiableList(servers);
        this.searchlist = Collections.emptyList();
    }

    private static List<String> parseFile(String path, boolean allowBare) {
        List<String> servers = new ArrayList<>();
        if (path == null || path.isEmpty()) return servers;
        Path p;
        try {
            p = Paths.get(path);
        } catch (RuntimeException e) {
            return servers;
        }
        List<String> lines;
        try {
            lines = Files.readAllLines(p, StandardCharsets.ISO_8859_1);
        } catch (IOException | RuntimeException e) {
            return servers;
        }
        for (String raw : lines) {
            if (raw == null) continue;
            String line = raw.trim();
            if (line.isEmpty() || line.charAt(0) == '#' || line.charAt(0) == ';')
                continue;
            String token = null;
            if (line.equals("nameserver") || line.startsWith("nameserver ")
                    || line.startsWith("nameserver\t")) {
                String rest = line.substring("nameserver".length()).trim();
                if (rest.isEmpty()) continue;
                int end = 0;
                while (end < rest.length() && !Character.isWhitespace(rest.charAt(end)))
                    end++;
                token = rest.substring(0, end);
            } else if (allowBare) {
                int end = 0;
                while (end < line.length() && !Character.isWhitespace(line.charAt(end)))
                    end++;
                token = line.substring(0, end);
            }
            if (token == null || token.isEmpty() || servers.contains(token))
                continue;
            servers.add(token);
        }
        return servers;
    }

    @Override
    public List<String> searchlist() {
        return searchlist;
    }

    @Override
    public List<String> nameservers() {
        return nameservers;
    }

    @Override
    public Options options() {
        return options;
    }
}
