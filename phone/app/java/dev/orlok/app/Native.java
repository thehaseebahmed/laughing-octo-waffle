package dev.orlok.app;

/** The Blood library: the sync's loop, and the orders it takes. */
final class Native {
    static { System.loadLibrary("orlok"); }

    private Native() {}

    /** Runs the sync on this thread until it is ordered to stop. */
    static native int run(byte[] folder, byte[] name);

    /** One order, as JSON. It may wait while the sync reads a long one, so never on the main thread. */
    static native void order(byte[] json);

    /** Makes sure the library is loaded before a BloodView needs it. */
    static void load() {}
}
