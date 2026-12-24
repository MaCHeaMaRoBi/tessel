package org.tessel.compat;

import java.awt.datatransfer.Clipboard;
import java.awt.datatransfer.ClipboardOwner;
import java.awt.datatransfer.DataFlavor;
import java.awt.datatransfer.StringSelection;
import java.awt.datatransfer.Transferable;
import org.lwjgl.opengl.TesselBridge;

/**
 * System clipboard for the Orbis AWT provider.
 *
 * Minecraft (LWJGL 2 era) only uses the system clipboard for text.  Mirror
 * StringSelection payloads into the SDL3 clipboard (which also supplies the
 * PS4 IME prefill for text fields) and read them back from SDL, with a small
 * in-memory fallback so clipboard operations still work if SDL is absent.
 */
public final class TesselClipboard extends Clipboard {
    private String fallbackText = "";

    public TesselClipboard(String name) {
        super(name);
    }

    private static String extractText(Transferable contents) {
        if (contents == null) return "";
        try {
            if (contents.isDataFlavorSupported(DataFlavor.stringFlavor)) {
                Object value = contents.getTransferData(DataFlavor.stringFlavor);
                if (value instanceof String) return (String)value;
            }
        } catch (Throwable ignored) {
        }
        return "";
    }

    @Override
    public synchronized void setContents(Transferable contents, ClipboardOwner owner) {
        String text = extractText(contents);
        this.contents = contents;
        this.owner = owner;
        fallbackText = text;
        try {
            TesselBridge.setClipboard(text);
        } catch (Throwable ignored) {
        }
    }

    @Override
    public synchronized Transferable getContents(Object requestor) {
        String text = null;
        try {
            text = TesselBridge.getClipboard();
        } catch (Throwable ignored) {
        }
        if (text == null) text = fallbackText;
        if (text == null) text = "";
        return new StringSelection(text);
    }
}
