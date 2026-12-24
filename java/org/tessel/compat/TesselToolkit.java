package org.tessel.compat;

import java.awt.Dimension;
import java.awt.EventQueue;
import java.awt.Font;
import java.awt.FontMetrics;
import java.awt.Frame;
import java.awt.GraphicsConfiguration;
import java.awt.Image;
import java.awt.Insets;
import java.awt.PrintJob;
import java.awt.Toolkit;
import java.awt.datatransfer.Clipboard;
import java.awt.event.InputEvent;
import java.awt.font.TextAttribute;
import java.awt.image.BufferedImage;
import java.awt.image.ColorModel;
import java.awt.image.ImageProducer;
import java.net.URL;
import java.util.Collections;
import java.util.Map;
import java.util.Properties;
import java.awt.im.InputMethodHighlight;

/**
 * Minimal AWT Toolkit provider for the Orbis JDK.
 *
 * The Orbis JDK defaults to headless mode, whose toolkit throws
 * HeadlessException from getSystemClipboard().  LWJGL 2 Minecraft uses the
 * clipboard for the PS4 IME text-field flow, so Orbis launches select this
 * provider with -Dorbis.awt.toolkit and -Djava.awt.headless=false.
 */
public final class TesselToolkit extends Toolkit {
    private final TesselClipboard clipboard = new TesselClipboard("system");
    private EventQueue eventQueue;

    public TesselToolkit() {
    }

    @Override
    public Dimension getScreenSize() {
        return new Dimension(1920, 1080);
    }

    @Override
    public int getScreenResolution() {
        return 96;
    }

    @Override
    public Insets getScreenInsets(GraphicsConfiguration gc) {
        return new Insets(0, 0, 0, 0);
    }

    @Override
    public ColorModel getColorModel() {
        return ColorModel.getRGBdefault();
    }

    @Override
    public String[] getFontList() {
        return new String[0];
    }

    @Override
    public FontMetrics getFontMetrics(Font font) {
        BufferedImage image = new BufferedImage(1, 1, BufferedImage.TYPE_INT_ARGB);
        try {
            return image.createGraphics().getFontMetrics(font);
        } finally {
            image.flush();
        }
    }

    @Override
    public void sync() {
    }

    @Override
    public Image getImage(String filename) {
        return null;
    }

    @Override
    public Image getImage(URL url) {
        return null;
    }

    @Override
    public Image createImage(String filename) {
        return null;
    }

    @Override
    public Image createImage(URL url) {
        return null;
    }

    @Override
    public boolean prepareImage(Image image, int width, int height, java.awt.image.ImageObserver observer) {
        return false;
    }

    @Override
    public int checkImage(Image image, int width, int height, java.awt.image.ImageObserver observer) {
        return 0;
    }

    @Override
    public Image createImage(ImageProducer producer) {
        return null;
    }

    @Override
    public Image createImage(byte[] imagedata, int imageoffset, int imagelength) {
        return null;
    }

    @Override
    public PrintJob getPrintJob(Frame frame, String jobtitle, Properties props) {
        return null;
    }

    @Override
    public void beep() {
    }

    @Override
    public Clipboard getSystemClipboard() {
        return clipboard;
    }

    @Override
    public Clipboard getSystemSelection() {
        return null;
    }

    @Override
    public int getMenuShortcutKeyMask() {
        return InputEvent.CTRL_MASK;
    }

    @Override
    public boolean isModalityTypeSupported(java.awt.Dialog.ModalityType modalityType) {
        return false;
    }

    @Override
    public boolean isModalExclusionTypeSupported(java.awt.Dialog.ModalExclusionType modalExclusionType) {
        return false;
    }

    @Override
    public Map<TextAttribute, ?> mapInputMethodHighlight(InputMethodHighlight highlight) {
        return Collections.emptyMap();
    }

    @Override
    protected EventQueue getSystemEventQueueImpl() {
        synchronized (this) {
            if (eventQueue == null) eventQueue = new EventQueue();
            return eventQueue;
        }
    }
}
