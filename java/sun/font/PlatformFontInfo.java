package sun.font;

/**
 * Tessel java.desktop compatibility patch for the bundled Orbis OpenJDK 25.
 *
 * The Orbis runtime includes OrbisFontManager/OrbisFontConfiguration but not
 * PlatformFontInfo, which FontManagerFactory calls when AWT font rendering is
 * first used. Pre-1.6 Minecraft draws its missing-texture placeholder with
 * Graphics2D.drawString, so restore that hook by returning the packaged
 * Orbis font manager. Loaded only for pre-1.6 launches via
 * --patch-module=java.desktop=/data/tessel/jdkpatch/desktop.
 */
final class PlatformFontInfo {
    private PlatformFontInfo() {
    }

    static FontManager createFontManager() {
        return new OrbisFontManager();
    }
}
