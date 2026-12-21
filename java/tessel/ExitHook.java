package tessel;

/**
 * JVM shutdown hook installed by the launcher before Minecraft's main class
 * runs. Some Minecraft versions (notably 1.16.5) call System.exit(0) from
 * Minecraft.stop() instead of returning from main(); the native run() below
 * asks PS4 SystemService to reload the Tessel eboot so exiting the game
 * returns to the launcher instead of the PS4 home screen.
 */
public final class ExitHook implements Runnable {
    public ExitHook() {}

    @Override
    public native void run();
}
