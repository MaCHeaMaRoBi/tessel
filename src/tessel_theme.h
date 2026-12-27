// Tessel dark-green theme palette.
//
// Single source of truth for launcher colors. Values are sampled from
// assets/icon0.png and the Tessel brand kit v1.0:
//   Lime #C6FF3D, Mint #14E0B0, Teal #0AA37F, Ink #101A16,
//   Carbon #080D0B, Mist #F2FFF6.
// Panels and borders are derived dark greens; semantic states use distinct
// mint (success), amber (warning) and red (error) hues.
#pragma once

#include <cstdint>

namespace tessel_theme {

struct Rgb {
    std::uint8_t r;
    std::uint8_t g;
    std::uint8_t b;
};

constexpr Rgb rgb(std::uint32_t hex) {
    return Rgb{
        static_cast<std::uint8_t>((hex >> 16) & 0xffu),
        static_cast<std::uint8_t>((hex >> 8) & 0xffu),
        static_cast<std::uint8_t>(hex & 0xffu),
    };
}

// Core brand colors.
inline constexpr Rgb lime = rgb(0xC6FF3D);
inline constexpr Rgb mint = rgb(0x14E0B0);
inline constexpr Rgb teal = rgb(0x0AA37F);
inline constexpr Rgb ink = rgb(0x101A16);
inline constexpr Rgb carbon = rgb(0x080D0B);
inline constexpr Rgb mist = rgb(0xF2FFF6);

// Backdrop.
inline constexpr Rgb backdrop_top = rgb(0x0B1511);
inline constexpr Rgb backdrop_bottom = rgb(0x060B08);
inline constexpr Rgb backdrop_arc_deep = rgb(0x09120E);
inline constexpr Rgb backdrop_arc_mid = rgb(0x0D1D16);
inline constexpr Rgb backdrop_arc_soft = rgb(0x12291E);
inline constexpr Rgb backdrop_arc_rim = rgb(0x2A5A40);

// Panels and structures.
inline constexpr Rgb panel = rgb(0x101C16);
inline constexpr Rgb panel_highlight = rgb(0x172922);
inline constexpr Rgb panel_low = rgb(0x0B1410);
inline constexpr Rgb card_fill = rgb(0x0C1712);
inline constexpr Rgb card_wait_fill = rgb(0x0C1914);
inline constexpr Rgb card_border = rgb(0x254234);
inline constexpr Rgb border = rgb(0x1E3A2C);
inline constexpr Rgb border_strong = rgb(0x3A6B52);
inline constexpr Rgb divider = rgb(0x203C2E);
inline constexpr Rgb panel_highlight_line = rgb(0x2E5641);
inline constexpr Rgb row_border = rgb(0x224232);
inline constexpr Rgb shadow = rgb(0x040805);
inline constexpr Rgb disabled_fill = rgb(0x101B15);
inline constexpr Rgb disabled_selected_fill = rgb(0x13261C);
inline constexpr Rgb disabled_border = rgb(0x223C2F);

// Text.
inline constexpr Rgb text = mist;
inline constexpr Rgb text_soft = rgb(0xD8EADF);
inline constexpr Rgb dim = rgb(0xA9C4B5);
inline constexpr Rgb muted = rgb(0x86A393);
inline constexpr Rgb icon_dim = rgb(0x9EC4AE);
inline constexpr Rgb glyph = text_soft;
inline constexpr Rgb glyph_ring = rgb(0x739A84);

// Accents and selection.
inline constexpr Rgb accent_lime = lime;
inline constexpr Rgb accent_mint = mint;
inline constexpr Rgb accent_pale = rgb(0xD9FFA8);
inline constexpr Rgb accent_solid = rgb(0x0A6655);
inline constexpr Rgb accent_solid_border = mint;
inline constexpr Rgb brand_top = lime;
inline constexpr Rgb brand_bottom = mint;
inline constexpr Rgb brand_text = rgb(0x08100C);
// Two-tone brand wordmark from assets/branding/tessel: "tes" Mist, "sel" Lime.
inline constexpr Rgb wordmark_prefix = text;
inline constexpr Rgb wordmark_suffix = lime;
inline constexpr Rgb on_accent = rgb(0x08100C);
inline constexpr Rgb selected_top = rgb(0x25543A);
inline constexpr Rgb selected_bottom = rgb(0x1D4130);
inline constexpr Rgb selected_border = lime;
inline constexpr Rgb selected_text = mist;
inline constexpr Rgb selected_dim = rgb(0xD9F5E6);
inline constexpr Rgb selected_badge_bg = rgb(0x0B2118);
inline constexpr Rgb selected_badge_border = lime;
inline constexpr Rgb selected_badge_text = mist;

// Semantic states: distinct mint/teal success (not lime), amber warning, red error.
inline constexpr Rgb success = mint;
inline constexpr Rgb success_selected = rgb(0x5CF2D0);
inline constexpr Rgb success_bg = rgb(0x0E2A22);
inline constexpr Rgb success_border = rgb(0x1F6B58);
inline constexpr Rgb warning = rgb(0xFFD166);
inline constexpr Rgb warning_selected = rgb(0xFFE08A);
inline constexpr Rgb warning_bg = rgb(0x2B2410);
inline constexpr Rgb warning_border = rgb(0x6B5320);
inline constexpr Rgb error = rgb(0xFF7A86);
inline constexpr Rgb error_selected = rgb(0xFFB3BA);
inline constexpr Rgb error_bg = rgb(0x2A151A);
inline constexpr Rgb error_border = rgb(0x7A3340);

// Progress, scrollbars, badges.
inline constexpr Rgb progress_fill = lime;
inline constexpr Rgb progress_track = rgb(0x1A3328);
inline constexpr Rgb scroll_track = rgb(0x162B21);
inline constexpr Rgb scroll_thumb = rgb(0x5C9E78);
inline constexpr Rgb badge_release_fg = success;
inline constexpr Rgb badge_release_bg = success_bg;
inline constexpr Rgb badge_release_border = success_border;
inline constexpr Rgb badge_snapshot_fg = warning;
inline constexpr Rgb badge_snapshot_bg = warning_bg;
inline constexpr Rgb badge_snapshot_border = warning_border;
inline constexpr Rgb badge_default_fg = rgb(0xB7D2C1);
inline constexpr Rgb badge_default_bg = rgb(0x14241C);
inline constexpr Rgb badge_default_border = rgb(0x29483A);
inline constexpr Rgb active_badge_bg = success_bg;
inline constexpr Rgb active_badge_border = success_border;
inline constexpr Rgb active_badge_text = success;

// App icon (assets/icon0.png) 5x5 tile mark.
inline constexpr Rgb icon_bg_top = rgb(0x22311A);
inline constexpr Rgb icon_bg_bottom = rgb(0x080D0B);
inline constexpr Rgb icon_border = rgb(0x2D4A30);
inline constexpr Rgb icon_tile_outline = rgb(0x4B631F);
inline constexpr Rgb icon_tile_lime = rgb(0xC6FF3D);
inline constexpr Rgb icon_tile_green = rgb(0x6DF076);
inline constexpr Rgb icon_tile_teal = rgb(0x14E0B0);

// QR codes.
inline constexpr Rgb qr_bg = mist;
inline constexpr Rgb qr_fg = rgb(0x08100C);

// Decorative game tile / block art.
inline constexpr Rgb tile_top = rgb(0x14291E);
inline constexpr Rgb tile_bottom = rgb(0x0A140F);
inline constexpr Rgb tile_border = rgb(0x345E45);
inline constexpr Rgb avatar_fill = rgb(0x0A6655);
inline constexpr Rgb avatar_border = mint;
inline constexpr Rgb avatar_icon = rgb(0xC4E2D0);
inline constexpr Rgb block_outline = rgb(0x040805);
inline constexpr Rgb block_border = rgb(0x345A43);
inline constexpr Rgb art_grass[4] = {
    rgb(0x4E9A38), rgb(0x67B548), rgb(0x7CCB5C), rgb(0x3E7F2E),
};
inline constexpr Rgb art_dirt[5] = {
    rgb(0x8B5A3B), rgb(0x7A4B30), rgb(0x9A6A48), rgb(0x6B4028), rgb(0x5A3520),
};

// Saved profile color indexes (ProfileColorId order: blue, teal, green,
// amber, orange, pink, purple, gray) tuned for visibility on dark-green panels.
inline constexpr Rgb profile_colors[8] = {
    rgb(0x5FB4FF), rgb(0x2DE2C4), rgb(0x7CFF8A), rgb(0xFFD166),
    rgb(0xFF9F5A), rgb(0xFF7AB8), rgb(0xC59BFF), rgb(0xC0D6C9),
};

}  // namespace tessel_theme
