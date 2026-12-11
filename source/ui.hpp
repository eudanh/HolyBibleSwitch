// Holy Bible for Nintendo Switch — Editorial rendering primitives, audio cues & native swkbd
#pragma once
#include "theme.hpp"
#include <SDL.h>
#include <SDL_ttf.h>
#include <string>
#include <vector>

namespace hb {

inline constexpr int kScreenW = 1280;
inline constexpr int kScreenH = 720;

class Ui {
public:
    bool init();
    void shutdown();

    SDL_Renderer* renderer() const { return ren_; }
    SDL_Joystick* primaryJoystick() const { return joy_; }

    TTF_Font* serif(int size);
    TTF_Font* serifBold(int size);
    TTF_Font* serifItalic(int size);
    TTF_Font* sans(int size);
    TTF_Font* bibleFont(int family, int size);

    int textWidth(TTF_Font* f, const std::string& s);
    int drawText(TTF_Font* f, const std::string& s, int x, int y, SDL_Color c,
                 bool alignRight = false, bool alignCenter = false);
    std::string truncateText(TTF_Font* f, const std::string& s, int maxW);
    std::vector<std::string> wrapText(TTF_Font* f, const std::string& s, int maxW, int maxLines = 0);

    void clear(SDL_Color c);
    void present();
    void fillRect(int x, int y, int w, int h, SDL_Color c);
    void drawRect(int x, int y, int w, int h, SDL_Color c);
    void hairlineH(int x, int y, int w, SDL_Color c);
    void hairlineV(int x, int y, int h, SDL_Color c);
    void drawRibbon(int x, int y, int w, int h, SDL_Color c);
    void drawFilledCircle(int cx, int cy, int r, SDL_Color c);
    void drawCircleOutline(int cx, int cy, int r, SDL_Color c);

    // Draws a Switch button badge + label and advances x
    void drawHint(int& x, int y, const char* key, const std::string& label, const Palette& p, bool circle = false);

    // Subtle matte paper page-turn & UI tick audio cues
    void playCue(bool isPage, bool enabled);

    // Native Nintendo Switch on-screen keyboard
    bool openSwitchKeyboard(const std::string& header, const std::string& initial, std::string& out);

private:
    SDL_Window* win_ = nullptr;
    SDL_Renderer* ren_ = nullptr;
    SDL_Joystick* joy_ = nullptr;

    SDL_AudioDeviceID audioDev_ = 0;
    Uint8* pageBuf_ = nullptr;
    Uint32 pageLen_ = 0;
    Uint8* tickBuf_ = nullptr;
    Uint32 tickLen_ = 0;

    void clearTexCache();
};

}  // namespace hb
