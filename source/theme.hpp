// Holy Bible for Nintendo Switch — Editorial matte paper palettes & typography presets
#pragma once
#include <SDL.h>

namespace hb {

struct Palette {
    SDL_Color swatch;
    SDL_Color bg;
    SDL_Color surface;
    SDL_Color surfaceActive;
    SDL_Color panelBg;
    SDL_Color ink;
    SDL_Color muted;
    SDL_Color subtle;
    SDL_Color line;
    SDL_Color accent;
    SDL_Color accentSoft;
    SDL_Color onAccent;
    bool isDark;
};

// Exact matte editorial palettes from Holy Bible PS5 (zero gradients, zero blue tint)
inline constexpr Palette kPalettes[4] = {
    // 0: Marfim (Ivory)
    {
        {246, 241, 231, 255}, {246, 241, 231, 255}, {239, 232, 218, 255}, {231, 222, 201, 255},
        {241, 234, 223, 255}, {30, 27, 24, 255},    {107, 98, 87, 255},   {146, 136, 123, 255},
        {220, 210, 194, 255}, {122, 41, 35, 255},   {238, 226, 217, 255}, {250, 246, 238, 255}, false
    },
    // 1: Branco (White)
    {
        {252, 251, 248, 255}, {252, 251, 248, 255}, {243, 241, 236, 255}, {234, 230, 222, 255},
        {245, 243, 238, 255}, {26, 25, 24, 255},    {100, 96, 91, 255},   {142, 137, 130, 255},
        {223, 219, 211, 255}, {122, 41, 35, 255},   {243, 232, 230, 255}, {255, 255, 255, 255}, false
    },
    // 2: Sepia (Parchment)
    {
        {232, 217, 188, 255}, {239, 228, 206, 255}, {230, 216, 190, 255}, {219, 201, 169, 255},
        {232, 218, 192, 255}, {38, 30, 22, 255},    {108, 91, 73, 255},   {138, 120, 99, 255},
        {210, 193, 163, 255}, {122, 41, 35, 255},   {226, 209, 188, 255}, {250, 243, 230, 255}, false
    },
    // 3: Noturno (Night)
    {
        {23, 21, 19, 255},    {23, 21, 19, 255},    {33, 30, 27, 255},    {46, 41, 36, 255},
        {28, 25, 22, 255},    {234, 226, 211, 255}, {168, 158, 143, 255}, {122, 113, 101, 255},
        {54, 49, 43, 255},    {201, 115, 91, 255},  {48, 36, 32, 255},    {23, 21, 19, 255}, true
    },
};

enum GuideStyle {
    G_LINHA_VINHO = 0,
    G_AMARELO,
    G_AMBAR,
    G_VERDE,
    G_ROSA,
    G_LINHA_TINTA,
    G_DESLIGADO,
    G_COUNT
};

struct GuideVisual {
    int mode;  // 0=none, 1=underline, 2=highlight
    SDL_Color bg;
    SDL_Color line;
};

inline GuideVisual resolveGuideVisual(int style, const Palette& p) {
    switch (style) {
        case G_LINHA_VINHO:
            return {1, {0, 0, 0, 0}, p.accent};
        case G_AMARELO:
            return p.isDark
                ? GuideVisual{2, {58, 49, 26, 255}, {184, 154, 78, 255}}
                : GuideVisual{2, {245, 236, 184, 255}, {198, 168, 72, 255}};
        case G_AMBAR:
            return p.isDark
                ? GuideVisual{2, {62, 43, 31, 255}, {196, 134, 92, 255}}
                : GuideVisual{2, {246, 225, 200, 255}, {196, 128, 76, 255}};
        case G_VERDE:
            return p.isDark
                ? GuideVisual{2, {35, 51, 39, 255}, {126, 168, 134, 255}}
                : GuideVisual{2, {220, 236, 216, 255}, {110, 152, 114, 255}};
        case G_ROSA:
            return p.isDark
                ? GuideVisual{2, {58, 36, 40, 255}, {196, 124, 134, 255}}
                : GuideVisual{2, {244, 222, 224, 255}, {184, 114, 122, 255}};
        case G_LINHA_TINTA:
            return {1, {0, 0, 0, 0}, p.muted};
        default:
            return {0, {0, 0, 0, 0}, p.accent};
    }
}

enum LayoutMode {
    L_TWO_PAGE = 0,
    L_SINGLE_PAGE = 1,
    L_STUDY_RAIL = 2,
    L_COUNT
};

enum BibleFontFamily {
    BFONT_NOTO_SERIF = 0,
    BFONT_LITERATA = 1,
    BFONT_ATKINSON = 2,
    BFONT_COUNT
};

// Tuned for 1280x720 logical canvas (crisp 1:1 on Switch Handheld OLED/LCD & clean scale on TV)
inline constexpr int kBodySizes[6] = {19, 22, 25, 29, 34, 40};
inline constexpr int kDropCapSizes[6] = {46, 52, 58, 64, 72, 82};
inline constexpr float kSpacingRatios[3] = {1.36f, 1.50f, 1.66f};
inline constexpr int kChromeHeaderSizes[3] = {14, 17, 20};
inline constexpr int kChromeSubSizes[3] = {18, 22, 26};

}  // namespace hb
