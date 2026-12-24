package org.tessel.compat;

import java.awt.Color;
import java.awt.Font;
import java.awt.Graphics2D;
import java.awt.GraphicsDevice;
import java.awt.GraphicsEnvironment;
import java.awt.HeadlessException;
import java.awt.image.BufferedImage;
import java.util.Locale;
import sun.java2d.SunGraphics2D;
import sun.java2d.SurfaceData;

/**
 * Minimal GraphicsEnvironment provider for the Orbis JDK.
 *
 * Reports no physical screen devices while still allowing offscreen
 * BufferedImage graphics and font queries.  Orbis launches select this class
 * with -Dorbis.awt.graphicsenv so Toolkit.getDefaultToolkit() does not wrap
 * the custom TesselToolkit in HeadlessToolkit.
 */
public final class TesselGraphicsEnvironment extends GraphicsEnvironment {
    private static final GraphicsDevice[] NO_DEVICES = new GraphicsDevice[0];
    private static final Font[] NO_FONTS = new Font[0];
    private static final String[] NO_NAMES = new String[0];

    public TesselGraphicsEnvironment() {
    }

    @Override
    public GraphicsDevice[] getScreenDevices() {
        return NO_DEVICES;
    }

    @Override
    public GraphicsDevice getDefaultScreenDevice() {
        throw new HeadlessException();
    }

    @Override
    public Graphics2D createGraphics(BufferedImage image) {
        if (image == null) {
            throw new NullPointerException("BufferedImage cannot be null");
        }
        /* Mirror SunGraphicsEnvironment.createGraphics(). Calling
         * image.createGraphics() here recurses through
         * BufferedImage.createGraphics() and stack-overflows. */
        SurfaceData surface = SurfaceData.getPrimarySurfaceData(image);
        return new SunGraphics2D(surface, Color.white, Color.black,
                                 new Font(Font.DIALOG, Font.PLAIN, 12));
    }

    @Override
    public Font[] getAllFonts() {
        return NO_FONTS;
    }

    @Override
    public String[] getAvailableFontFamilyNames() {
        return NO_NAMES;
    }

    @Override
    public String[] getAvailableFontFamilyNames(Locale locale) {
        return NO_NAMES;
    }

    @Override
    public java.awt.Point getCenterPoint() {
        return new java.awt.Point(960, 540);
    }

    @Override
    public java.awt.Rectangle getMaximumWindowBounds() {
        return new java.awt.Rectangle(0, 0, 1920, 1080);
    }
}
