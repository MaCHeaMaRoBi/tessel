package org.tessel.compat;

import java.applet.Applet;
import java.applet.AppletContext;
import java.applet.AppletStub;
import java.awt.Canvas;
import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import java.net.URL;
import java.util.HashMap;
import java.util.Map;

/**
 * Minimal owned launcher for Minecraft 1.0 through 1.5.2.
 *
 * Those versions ship an old LaunchWrapper main that casts the Java 25 system
 * class loader to URLClassLoader, and stock Minecraft.main opens an AWT Frame
 * that needs ComponentFactory support not present in TesselToolkit. This class
 * skips LaunchWrapper and the AWT frame shell: it injects the game directory
 * into the single private static File field of net.minecraft.client.Minecraft,
 * runs MinecraftApplet with a non-displayable stub, swaps the applet's
 * non-displayable Canvas for a lightweight Canvas subclass that reports
 * isDisplayable() (which stock LWJGL Display.createWindow requires before
 * calling our LinuxDisplay implementation), starts its game thread explicitly,
 * and waits for it to finish. Rendering still goes through the existing
 * LWJGL 2 / SDL3 / Mesa path.
 */
public final class LegacyLaunch {
    private LegacyLaunch() {
    }

    /* Stock LWJGL 2 Display.createWindow rejects a parent Canvas whose
     * isDisplayable() is false before it ever calls our LinuxDisplay
     * implementation. The applet is intentionally never realized (there is no
     * AWT screen peer on Orbis), so advertise a displayable canvas to satisfy
     * that up-front check while the real window remains the LWJGL/SDL one. */
    private static final class TesselCanvas extends Canvas {
        TesselCanvas(int width, int height) {
            setSize(width, height);
        }

        @Override
        public boolean isDisplayable() {
            return true;
        }
    }

    private static final class Stub implements AppletStub {
        private final Map<String, String> parameters = new HashMap<String, String>();

        Stub(String username, String session) {
            parameters.put("username", username);
            parameters.put("sessionid", session);
            parameters.put("demo", "false");
            parameters.put("stand-alone", "true");
            parameters.put("fullscreen", "false");
        }

        @Override
        public boolean isActive() {
            return true;
        }

        @Override
        public URL getDocumentBase() {
            try {
                return new URL("http://www.minecraft.net/game/");
            } catch (Exception e) {
                return null;
            }
        }

        @Override
        public URL getCodeBase() {
            return getDocumentBase();
        }

        @Override
        public String getParameter(String name) {
            return parameters.get(name);
        }

        @Override
        public AppletContext getAppletContext() {
            return null;
        }

        @Override
        public void appletResize(int width, int height) {
            // The real window is the SDL display; non-displayable applet.
        }
    }

    private static int parsePositiveInt(String text, int fallback) {
        try {
            int value = Integer.parseInt(text);
            return value > 0 ? value : fallback;
        } catch (Exception e) {
            return fallback;
        }
    }

    private static void setGameDirectory(File gameDir) throws Exception {
        Class<?> minecraft = Class.forName("net.minecraft.client.Minecraft");
        Field target = null;
        for (Field field : minecraft.getDeclaredFields()) {
            if (!Modifier.isStatic(field.getModifiers()))
                continue;
            if (field.getType() != File.class)
                continue;
            if (Modifier.isFinal(field.getModifiers()))
                continue;
            if (target != null) {
                throw new IllegalStateException(
                        "Minecraft has multiple static File fields");
            }
            target = field;
        }
        if (target == null)
            throw new IllegalStateException("Minecraft game directory field missing");
        target.setAccessible(true);
        target.set(null, gameDir);
    }

    private static Field singleInstanceField(Class<?> start, Class<?> want,
                                             String what) {
        Field target = null;
        for (Class<?> c = start; c != null && c != Object.class;
             c = c.getSuperclass()) {
            for (Field field : c.getDeclaredFields()) {
                if (Modifier.isStatic(field.getModifiers())) continue;
                if (field.getType() != want) continue;
                if (target != null)
                    throw new IllegalStateException(
                            "multiple " + what + " fields");
                target = field;
            }
        }
        if (target == null)
            throw new IllegalStateException(what + " field missing");
        return target;
    }

    private static Object minecraftFromApplet(Applet applet) throws Exception {
        Class<?> mc = Class.forName("net.minecraft.client.Minecraft");
        Field target = null;
        for (Class<?> c = applet.getClass(); c != null && c != Object.class;
             c = c.getSuperclass()) {
            for (Field field : c.getDeclaredFields()) {
                if (Modifier.isStatic(field.getModifiers())) continue;
                if (!mc.isAssignableFrom(field.getType())) continue;
                if (target != null)
                    throw new IllegalStateException(
                            "MinecraftApplet has multiple Minecraft fields");
                target = field;
            }
        }
        if (target == null)
            throw new IllegalStateException("MinecraftApplet Minecraft field missing");
        target.setAccessible(true);
        Object value = target.get(applet);
        if (value == null)
            throw new IllegalStateException("Minecraft instance not created by applet init");
        return value;
    }

    private static void replaceCanvas(Applet applet, Object minecraft,
                                      int width, int height) throws Exception {
        if (width <= 0) width = 1920;
        if (height <= 0) height = 1080;
        TesselCanvas canvas = new TesselCanvas(width, height);
        Field appletCanvas = singleInstanceField(applet.getClass(), Canvas.class,
                                                 "MinecraftApplet Canvas");
        appletCanvas.setAccessible(true);
        appletCanvas.set(applet, canvas);
        Field mcCanvas = singleInstanceField(minecraft.getClass(), Canvas.class,
                                             "Minecraft Canvas");
        mcCanvas.setAccessible(true);
        mcCanvas.set(minecraft, canvas);
    }

    private static void invoke(Object target, String name) throws Exception {
        Method method = target.getClass().getMethod(name);
        try {
            method.invoke(target);
        } catch (InvocationTargetException e) {
            Throwable cause = e.getCause();
            if (cause instanceof Exception)
                throw (Exception)cause;
            if (cause instanceof Error)
                throw (Error)cause;
            throw e;
        }
    }

    private static Thread gameThread(Applet applet) throws Exception {
        for (Class<?> c = applet.getClass(); c != null; c = c.getSuperclass()) {
            for (Field field : c.getDeclaredFields()) {
                if (field.getType() == Thread.class &&
                    !Modifier.isStatic(field.getModifiers())) {
                    field.setAccessible(true);
                    Object value = field.get(applet);
                    if (value instanceof Thread)
                        return (Thread)value;
                }
            }
        }
        return null;
    }

    public static void main(String[] args) {
        try {
            String username = "Player";
            String session = "0";
            String gameDirArg = null;
            int width = 854;
            int height = 480;
            int positional = 0;
            for (int i = 0; i < args.length; i++) {
                String arg = args[i];
                if ("--gameDir".equals(arg) && i + 1 < args.length) {
                    gameDirArg = args[++i];
                } else if ("--assetsDir".equals(arg) && i + 1 < args.length) {
                    i++;
                } else if ("--width".equals(arg) && i + 1 < args.length) {
                    width = parsePositiveInt(args[++i], width);
                } else if ("--height".equals(arg) && i + 1 < args.length) {
                    height = parsePositiveInt(args[++i], height);
                } else if ("--tweakClass".equals(arg) && i + 1 < args.length) {
                    i++;
                } else if ("--userProperties".equals(arg) ||
                           "--userType".equals(arg) ||
                           "--version".equals(arg)) {
                    if (i + 1 < args.length) i++;
                } else if (arg.startsWith("--")) {
                    // Unknown option; old launchers ignore it.
                } else if (positional == 0) {
                    username = arg;
                    positional++;
                } else if (positional == 1) {
                    session = arg;
                    positional++;
                }
            }
            if (username == null || username.length() == 0)
                username = "Player";
            if (session == null || session.length() == 0)
                session = "0";
            File gameDir = gameDirArg != null && gameDirArg.length() > 0
                    ? new File(gameDirArg) : new File(System.getProperty("user.dir", "."));

            setGameDirectory(gameDir);

            Class<?> appletClass = Class.forName("net.minecraft.client.MinecraftApplet");
            Object appletObj = appletClass.getDeclaredConstructor().newInstance();
            if (!(appletObj instanceof Applet))
                throw new IllegalStateException("MinecraftApplet is not an Applet");
            Applet applet = (Applet)appletObj;
            applet.setStub(new Stub(username, session));
            applet.setSize(width, height);
            invoke(applet, "init");
            Object minecraft = minecraftFromApplet(applet);
            replaceCanvas(applet, minecraft, width, height);
            invoke(applet, "start");
            // Stock Minecraft starts this thread from Canvas.addNotify(), which
            // never happens for a non-displayable applet.
            invoke(applet, "a");
            Thread thread = gameThread(applet);
            if (thread != null) {
                while (thread.isAlive()) {
                    try {
                        thread.join();
                    } catch (InterruptedException e) {
                        Thread.currentThread().interrupt();
                        break;
                    }
                }
            }
            try {
                invoke(applet, "stop");
                invoke(applet, "destroy");
            } catch (Exception e) {
                // Cleanup after a normal game exit is best-effort.
                e.printStackTrace();
            }
            System.exit(0);
        } catch (Throwable t) {
            t.printStackTrace();
            System.exit(1);
        }
    }
}
