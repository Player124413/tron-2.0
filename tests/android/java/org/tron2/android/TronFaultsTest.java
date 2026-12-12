package org.tron2.android;
import java.util.List;
public class TronFaultsTest {
    static void check(boolean ok) { if (!ok) throw new AssertionError(); }
    public static void main(String[] args) {
        TronFaults f = new TronFaults();
        f.accept("=== Tron 2.0 on Android: the engine starts ===");
        f.accept("LTRENDER failed: requested mode 1591x720 not accepted");
        f.accept("LTSTART failed: renderer initialization failed");
        List<String> errors = f.result();
        check(errors.size()==1 && errors.get(0).startsWith("LTRENDER failed:"));
        f.accept("LTCRASH signal=11");
        f.accept("  #0 libmain.so");
        errors = f.result();
        check(errors.size()==3 && errors.get(1).startsWith("LTCRASH") && errors.get(2).contains("libmain"));
        f.accept("=== Tron 2.0 on Android: the engine starts ===");
        check(f.result().isEmpty());
        f.accept("LTSTART failed: SDL_Init");
        check(f.result().size()==1 && f.result().get(0).contains("SDL_Init"));
        System.out.println("Android report cause tests passed");
    }
}
