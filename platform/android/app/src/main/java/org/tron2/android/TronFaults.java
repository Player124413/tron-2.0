package org.tron2.android;

import java.util.ArrayList;
import java.util.List;

/** Collects the cause and the last crash of the latest engine run. */
final class TronFaults {
    private String rendererCause;
    private String startupCause;
    private final List<String> crash = new ArrayList<>();
    private boolean inCrash;

    void accept(String line) {
        if (line.startsWith("=== Tron 2.0 on Android: the engine starts ===")) {
            rendererCause = startupCause = null;
            crash.clear();
            inCrash = false;
        } else if (line.startsWith("LTRENDER failed:")) {
            rendererCause = line;
            inCrash = false;
        } else if (line.startsWith("LTSTART failed:")) {
            startupCause = line;
            inCrash = false;
        } else if (line.startsWith("LTCRASH ")) {
            crash.clear();
            crash.add(line);
            inCrash = true;
        } else if (inCrash && line.startsWith("  ")) {
            crash.add(line);
        } else {
            inCrash = false;
        }
    }

    List<String> result() {
        List<String> result = new ArrayList<>();
        if (rendererCause != null) result.add(rendererCause);
        else if (startupCause != null) result.add(startupCause);
        result.addAll(crash);
        return result;
    }
}
