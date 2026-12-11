// Holy Bible for Nintendo Switch — Editorial rendering primitives, audio cues & native swkbd
#include "ui.hpp"
#include <switch.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace hb {

struct CachedTex {
    SDL_Texture* tex = nullptr;
    int w = 0;
    int h = 0;
};

static std::map<int, TTF_Font*> gSerif, gSerifBold, gSerifItalic, gSans, gBookSerif, gAtkinson;
static std::map<std::string, CachedTex> gTexCache;

static TTF_Font* getOrOpen(std::map<int, TTF_Font*>& map, const char* path, int size) {
    auto it = map.find(size);
    if (it != map.end()) return it->second;
    TTF_Font* f = TTF_OpenFont(path, size);
    map[size] = f;
    return f;
}

bool Ui::init() {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK) != 0) return false;
    if (TTF_Init() != 0) return false;

    win_ = SDL_CreateWindow("Holy Bible", 0, 0, kScreenW, kScreenH, SDL_WINDOW_FULLSCREEN);
    if (!win_) return false;
    ren_ = SDL_CreateRenderer(win_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren_) return false;
    SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);
    SDL_RenderSetLogicalSize(ren_, kScreenW, kScreenH);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        SDL_Joystick* j = SDL_JoystickOpen(i);
        if (!joy_ && j) joy_ = j;
    }

    // Load subtle WAV sound effects from RomFS
    SDL_AudioSpec wavSpec{};
    if (SDL_LoadWAV("romfs:/sfx/page-turn.wav", &wavSpec, &pageBuf_, &pageLen_)) {
        audioDev_ = SDL_OpenAudioDevice(nullptr, 0, &wavSpec, nullptr, 0);
        if (audioDev_) SDL_PauseAudioDevice(audioDev_, 0);
    }
    SDL_AudioSpec tickSpec{};
    SDL_LoadWAV("romfs:/sfx/ui-tick.wav", &tickSpec, &tickBuf_, &tickLen_);

    return true;
}

void Ui::shutdown() {
    if (audioDev_) { SDL_CloseAudioDevice(audioDev_); audioDev_ = 0; }
    if (pageBuf_) { SDL_FreeWAV(pageBuf_); pageBuf_ = nullptr; }
    if (tickBuf_) { SDL_FreeWAV(tickBuf_); tickBuf_ = nullptr; }
    clearTexCache();
    for (auto& kv : gSerif) if (kv.second) TTF_CloseFont(kv.second);
    for (auto& kv : gSerifBold) if (kv.second) TTF_CloseFont(kv.second);
    for (auto& kv : gSerifItalic) if (kv.second) TTF_CloseFont(kv.second);
    for (auto& kv : gSans) if (kv.second) TTF_CloseFont(kv.second);
    for (auto& kv : gBookSerif) if (kv.second) TTF_CloseFont(kv.second);
    for (auto& kv : gAtkinson) if (kv.second) TTF_CloseFont(kv.second);
    gSerif.clear(); gSerifBold.clear(); gSerifItalic.clear(); gSans.clear(); gBookSerif.clear(); gAtkinson.clear();
    TTF_Quit();
    if (ren_) { SDL_DestroyRenderer(ren_); ren_ = nullptr; }
    if (win_) { SDL_DestroyWindow(win_); win_ = nullptr; }
    SDL_Quit();
}

void Ui::clearTexCache() {
    for (auto& kv : gTexCache) if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
    gTexCache.clear();
}

TTF_Font* Ui::serif(int size) { return getOrOpen(gSerif, "romfs:/fonts/NotoSerif-Regular.ttf", size); }
TTF_Font* Ui::serifBold(int size) { return getOrOpen(gSerifBold, "romfs:/fonts/NotoSerif-Bold.ttf", size); }
TTF_Font* Ui::serifItalic(int size) { return getOrOpen(gSerifItalic, "romfs:/fonts/NotoSerif-Italic.ttf", size); }
TTF_Font* Ui::sans(int size) { return getOrOpen(gSans, "romfs:/fonts/NotoSans-Regular.ttf", size); }

TTF_Font* Ui::bibleFont(int family, int size) {
    if (family == BFONT_LITERATA) return getOrOpen(gBookSerif, "romfs:/fonts/Literata-Regular.ttf", size);
    if (family == BFONT_ATKINSON) return getOrOpen(gAtkinson, "romfs:/fonts/AtkinsonHyperlegible-Regular.ttf", size);
    return serif(size);
}

int Ui::textWidth(TTF_Font* f, const std::string& s) {
    int w = 0, h = 0;
    if (f && !s.empty()) TTF_SizeUTF8(f, s.c_str(), &w, &h);
    return w;
}

int Ui::drawText(TTF_Font* f, const std::string& s, int x, int y, SDL_Color c, bool alignRight, bool alignCenter) {
    if (!f || s.empty()) return 0;
    char hdr[48];
    snprintf(hdr, sizeof hdr, "%p|%02x%02x%02x%02x|", static_cast<void*>(f), c.r, c.g, c.b, c.a);
    std::string key = std::string(hdr) + s;
    CachedTex ct;
    auto it = gTexCache.find(key);
    if (it != gTexCache.end()) {
        ct = it->second;
    } else {
        if (gTexCache.size() > 1800) clearTexCache();
        SDL_Surface* sf = TTF_RenderUTF8_Blended(f, s.c_str(), c);
        if (sf) {
            ct.tex = SDL_CreateTextureFromSurface(ren_, sf);
            ct.w = sf->w;
            ct.h = sf->h;
            SDL_FreeSurface(sf);
        }
        gTexCache[key] = ct;
    }
    if (!ct.tex) return 0;
    int dx = alignRight ? (x - ct.w) : (alignCenter ? (x - ct.w / 2) : x);
    SDL_Rect r{dx, y, ct.w, ct.h};
    SDL_RenderCopy(ren_, ct.tex, nullptr, &r);
    return ct.w;
}

std::string Ui::truncateText(TTF_Font* f, const std::string& s, int maxW) {
    if (!f || textWidth(f, s) <= maxW) return s;
    std::string cur = s;
    while (cur.size() > 4) {
        // Step back one full UTF-8 codepoint
        cur.pop_back();
        while (!cur.empty() && (static_cast<unsigned char>(cur.back()) & 0xC0) == 0x80) cur.pop_back();
        std::string cand = cur + "…";
        if (textWidth(f, cand) <= maxW) return cand;
    }
    return cur;
}

std::vector<std::string> Ui::wrapText(TTF_Font* f, const std::string& s, int maxW, int maxLines) {
    std::vector<std::string> lines;
    std::string cur, word;
    auto flushWord = [&]() {
        if (word.empty()) return;
        std::string cand = cur.empty() ? word : (cur + " " + word);
        if (!cur.empty() && textWidth(f, cand) > maxW) {
            lines.push_back(cur);
            cur = word;
        } else {
            cur = cand;
        }
        word.clear();
    };
    for (char ch : s) {
        if (ch == ' ' || ch == '\n') flushWord();
        else word.push_back(ch);
    }
    flushWord();
    if (!cur.empty()) lines.push_back(cur);
    if (lines.empty()) lines.push_back("");
    if (maxLines > 0 && static_cast<int>(lines.size()) > maxLines) {
        lines.resize(maxLines);
        lines.back() = truncateText(f, lines.back() + "…", maxW);
    }
    return lines;
}

void Ui::clear(SDL_Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_RenderClear(ren_);
}

void Ui::present() { SDL_RenderPresent(ren_); }

void Ui::fillRect(int x, int y, int w, int h, SDL_Color c) {
    if (w <= 0 || h <= 0) return;
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_Rect r{x, y, w, h};
    SDL_RenderFillRect(ren_, &r);
}

void Ui::drawRect(int x, int y, int w, int h, SDL_Color c) {
    if (w <= 0 || h <= 0) return;
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_Rect r{x, y, w, h};
    SDL_RenderDrawRect(ren_, &r);
}

void Ui::hairlineH(int x, int y, int w, SDL_Color c) { fillRect(x, y, w, 1, c); }
void Ui::hairlineV(int x, int y, int h, SDL_Color c) { fillRect(x, y, 1, h, c); }

// Classic notched silk bookmark ribbon
void Ui::drawRibbon(int x, int y, int w, int h, SDL_Color c) {
    int notchH = std::max(6, w / 2);
    int bodyH = std::max(2, h - notchH);
    fillRect(x, y, w, bodyH, c);
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    int half = w / 2;
    for (int row = 0; row < notchH; row++) {
        int span = half - (row * half) / notchH;
        if (span > 0) {
            SDL_RenderDrawLine(ren_, x, y + bodyH + row, x + span - 1, y + bodyH + row);
            SDL_RenderDrawLine(ren_, x + w - span, y + bodyH + row, x + w - 1, y + bodyH + row);
        }
    }
}

void Ui::drawFilledCircle(int cx, int cy, int r, SDL_Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    for (int dy = -r; dy <= r; dy++) {
        int dx = static_cast<int>(std::sqrt(static_cast<double>(r * r - dy * dy)));
        SDL_RenderDrawLine(ren_, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

void Ui::drawCircleOutline(int cx, int cy, int r, SDL_Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    for (int a = 0; a < 360; a += 6) {
        double rad = a * 3.14159265 / 180.0;
        SDL_RenderDrawPoint(ren_, cx + static_cast<int>(std::round(r * std::cos(rad))),
                            cy + static_cast<int>(std::round(r * std::sin(rad))));
    }
}

void Ui::drawHint(int& x, int y, const char* key, const std::string& label, const Palette& p, bool circle) {
    TTF_Font* kf = sans(13);
    TTF_Font* lf = sans(14);
    if (circle) {
        int r = 11;
        drawFilledCircle(x + r, y + 11, r, p.surface);
        drawCircleOutline(x + r, y + 11, r, p.line);
        drawText(kf, key, x + r, y + 2, p.ink, false, true);
        x += r * 2 + 7;
    } else {
        int kw = std::max(28, textWidth(kf, key) + 14);
        fillRect(x, y, kw, 22, p.surface);
        drawRect(x, y, kw, 22, p.line);
        drawText(kf, key, x + kw / 2, y + 2, p.ink, false, true);
        x += kw + 7;
    }
    x += drawText(lf, label, x, y + 1, p.muted) + 20;
}

void Ui::playCue(bool isPage, bool enabled) {
    if (!enabled || !audioDev_) return;
    Uint8* buf = isPage ? pageBuf_ : tickBuf_;
    Uint32 len = isPage ? pageLen_ : tickLen_;
    if (!buf || !len) return;
    SDL_ClearQueuedAudio(audioDev_);
    SDL_QueueAudio(audioDev_, buf, len);
}

bool Ui::openSwitchKeyboard(const std::string& header, const std::string& initial, std::string& out) {
    SwkbdConfig kbd;
    if (R_FAILED(swkbdCreate(&kbd, 0))) return false;
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetHeaderText(&kbd, header.c_str());
    swkbdConfigSetInitialText(&kbd, initial.c_str());
    swkbdConfigSetStringLenMax(&kbd, 48);
    char buf[96] = {};
    Result rc = swkbdShow(&kbd, buf, sizeof(buf));
    swkbdClose(&kbd);
    if (R_SUCCEEDED(rc)) {
        out = buf;
        return true;
    }
    return false;
}

}  // namespace hb
