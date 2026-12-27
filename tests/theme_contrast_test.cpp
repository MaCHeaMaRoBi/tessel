#include "tessel_theme.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

using tessel_theme::Rgb;

static double channel(double c) {
    c /= 255.0;
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

static double luminance(Rgb c) {
    return 0.2126 * channel(c.r) + 0.7152 * channel(c.g) +
           0.0722 * channel(c.b);
}

static double contrast(Rgb a, Rgb b) {
    double la = luminance(a), lb = luminance(b);
    if (la < lb) {
        double t = la;
        la = lb;
        lb = t;
    }
    return (la + 0.05) / (lb + 0.05);
}

static void require_text(Rgb fg, Rgb bg, const char *what) {
    double ratio = contrast(fg, bg);
    if (ratio < 4.5) {
        std::fprintf(stderr, "contrast fail %s: %.2f < 4.5\n", what, ratio);
        assert(ratio >= 4.5);
    }
}

static void require_ui(Rgb fg, Rgb bg, const char *what) {
    double ratio = contrast(fg, bg);
    if (ratio < 3.0) {
        std::fprintf(stderr, "UI contrast fail %s: %.2f < 3.0\n", what, ratio);
        assert(ratio >= 3.0);
    }
}

int main(void) {
    using namespace tessel_theme;

    // Text colors on every opaque panel/backdrop surface used by the UI.
    const Rgb surfaces[] = {
        backdrop_top, backdrop_bottom, panel, panel_highlight, panel_low,
        card_fill, card_wait_fill, disabled_fill, disabled_selected_fill,
        success_bg, warning_bg, error_bg,
    };
    const Rgb body_text[] = {text, text_soft, dim, muted};
    for (Rgb bg : surfaces) {
        for (Rgb fg : body_text)
            require_text(fg, bg, "body text on surface");
    }
    // Selected-row text uses the stronger selected text tokens, not muted.
    for (Rgb bg : {selected_top, selected_bottom}) {
        require_text(text, bg, "selected text");
        require_text(selected_dim, bg, "selected dim text");
        require_text(lime, bg, "selected accent text");
        require_text(success_selected, bg, "selected success text");
        require_text(warning_selected, bg, "selected warning text");
        require_text(error_selected, bg, "selected error text");
    }
    // Accent links/hints, headings and semantic labels on panels/backdrop.
    for (Rgb bg : {backdrop_top, backdrop_bottom, panel, card_fill,
                   card_wait_fill, panel_low}) {
        require_text(lime, bg, "accent text");
        require_text(success, bg, "success text");
        require_text(warning, bg, "warning text");
        require_text(error, bg, "error text");
    }
    // Semantic states on their own tinted cards/boxes.
    require_text(success, success_bg, "success on success box");
    require_text(warning, warning_bg, "warning on warning box");
    require_text(error, error_bg, "error on error box");
    require_text(text_soft, success_bg, "body on success box");
    require_text(text_soft, warning_bg, "body on warning box");
    require_text(text_soft, error_bg, "body on error box");

    // Badges, brand mark, avatar, QR code.
    require_text(badge_release_fg, badge_release_bg, "release badge");
    require_text(badge_snapshot_fg, badge_snapshot_bg, "snapshot badge");
    require_text(badge_default_fg, badge_default_bg, "default badge");
    require_text(selected_badge_text, selected_badge_bg, "selected badge");
    require_text(selected_badge_border, selected_badge_bg, "selected badge border");
    require_text(active_badge_text, active_badge_bg, "active badge");
    require_text(brand_text, brand_top, "brand mark top");
    require_text(brand_text, brand_bottom, "brand mark bottom");
    require_text(wordmark_prefix, backdrop_top, "wordmark prefix");
    require_text(wordmark_prefix, backdrop_bottom, "wordmark prefix");
    require_text(wordmark_suffix, backdrop_top, "wordmark suffix");
    require_text(wordmark_suffix, backdrop_bottom, "wordmark suffix");
    assert(wordmark_prefix.r == 0xF2 && wordmark_prefix.g == 0xFF &&
           wordmark_prefix.b == 0xF6);
    assert(wordmark_suffix.r == 0xC6 && wordmark_suffix.g == 0xFF &&
           wordmark_suffix.b == 0x3D);
    require_text(text, avatar_fill, "avatar initial");
    require_ui(avatar_icon, avatar_fill, "avatar icon");
    require_text(qr_fg, qr_bg, "QR code");

    // Non-text glyphs/icons need at least 3:1 against their surfaces.
    require_ui(icon_dim, panel, "unselected icon on panel");
    require_ui(icon_dim, panel_low, "unselected icon on row");
    require_ui(glyph_ring, panel, "footer glyph ring");
    require_ui(glyph, backdrop_bottom, "footer glyph");
    require_ui(progress_fill, progress_track, "progress fill");
    require_ui(scroll_thumb, scroll_track, "scroll thumb");
    require_ui(selected_border, selected_top, "selected row border");
    require_ui(selected_border, panel_low, "selected row border on dark");

    // All 8 saved profile color indexes remain visible on panels and distinct.
    for (int i = 0; i < 8; i++) {
        require_ui(profile_colors[i], panel, "profile dot on panel");
        require_ui(profile_colors[i], selected_top, "profile dot on selected row");
        for (int j = 0; j < i; j++) {
            int dr = (int)profile_colors[i].r - (int)profile_colors[j].r;
            int dg = (int)profile_colors[i].g - (int)profile_colors[j].g;
            int db = (int)profile_colors[i].b - (int)profile_colors[j].b;
            assert(dr * dr + dg * dg + db * db > 2000);
        }
    }

    std::printf("theme contrast self-check OK\n");
    return 0;
}
