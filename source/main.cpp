// Holy Bible for Nintendo Switch — Editorial 6-screen reader (Joy-Con + Touchscreen + swkbd)
// SPDX-License-Identifier: GPL-3.0-or-later
#include "bible_db.hpp"
#include "i18n.hpp"
#include "theme.hpp"
#include "ui.hpp"
#include <switch.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace hb;

// ------------------------------------------------------------------ pagination types
struct VerseLine {
    int verseIdx;       // index in chapter.verses
    int verseNum;       // 1-based verse number
    std::string text;
    bool isFirstLine;
    int xOffset;        // extra left indent for drop-cap lines
    int y;              // relative to column top
};

struct BiblePage {
    bool startsChapter = false;
    std::string heading;
    std::vector<VerseLine> lines;
};

// ------------------------------------------------------------------ screen & app state
enum Screen { SCR_HOME, SCR_READER, SCR_NAVIGATE, SCR_SEARCH, SCR_BOOKMARKS, SCR_PLAN };

enum SwBtn {
    BTN_A = 0, BTN_B = 1, BTN_X = 2, BTN_Y = 3,
    BTN_L = 6, BTN_R = 7, BTN_ZL = 8, BTN_ZR = 9,
    BTN_PLUS = 10, BTN_MINUS = 11,
    BTN_LEFT = 12, BTN_UP = 13, BTN_RIGHT = 14, BTN_DOWN = 15
};

static Ui gUi;
static BibleDb gDb;
static AppState gSt;
static std::vector<PlanDay> gPlan;
static SearchHit gDailyVerse;

static bool gDbOk = false;
static std::string gDbErr;
static bool gRunning = true;
static bool gDirty = true;

static Screen gScreen = SCR_HOME;
static Screen gReturnScreen = SCR_HOME;
static Screen gReaderOrigin = SCR_HOME;
static bool gSettingsOpen = false;

// Home focus (0 = Continue card, 1..5 = Index menu items) — preserved on Back!
static int gHomeFocus = 0;

// Reader state
static ChapterData gChapter;
static ChapterData gNextChapter;
static bool gHasNextChapter = false;
static std::vector<BiblePage> gPages;
static std::vector<BiblePage> gNextPages;
static int gColW = 540, gColH = 545, gLineH = 36, gBodySize = 25, gDropCap = 58;
static int gGuideSpreadIdx = -1;  // 0..leftCount-1 (left), leftCount..total-1 (right)
static int gPendingGuideEdge = 0; // 1=first, 2=last
static int gHighlightVerse = 0;   // from search/bookmark

// Active reading plan session
static int gActivePlanDay = 0;       // 0 = free reading, 1..365 = bounded plan day
static int gActivePlanChIdx = 0;

// Navigate state (preserved on Back!)
static int gNavTestament = 0;     // 0=AT, 1=NT
static int gNavBookId = 19;       // 1..66
static int gNavPane = 0;          // 0=books, 1=chapters
static int gNavChapter = 23;      // 1..chapters
static int gNavChOffset = 0;      // multiple of 45

// Search state (preserved on Back!) — cached in RAM for instant 60fps scrolling!
static std::string gSearchQuery;
static int gSearchFilter = 0;     // 0..4
static int gSearchOffset = 0;
static int gSearchFocus = 0;      // -1 = search bar, 0..5 = results
static std::vector<SearchHit> gAllSearchHits;
static SearchResult gSearchRes;
static ParsedRef gSearchRef;

// Debounced SD card persistence (zero I/O micro-stutter while flipping pages!)
static bool gStateDirty = false;
static Uint32 gStateDirtyAt = 0;
static void markStateDirty() {
    gStateDirty = true;
    gStateDirtyAt = SDL_GetTicks();
}
static void flushStateIfNeeded(bool force = false) {
    if (!gStateDirty) return;
    if (force || (SDL_GetTicks() - gStateDirtyAt) >= 1200) {
        saveAppState(gSt);
        gStateDirty = false;
    }
}

// Bookmarks & Plan state (preserved on Back!)
static int gBmOffset = 0;
static int gBmFocus = 0;
static int gPlanOffset = 0;
static int gPlanFocus = 0;

// Settings overlay row (0..9)
static int gSetRow = 0;

// ------------------------------------------------------------------ helpers
static const Palette& pal() { return kPalettes[std::clamp(gSt.paper, 0, 3)]; }
static const UiStrings& uiStr() { return uiFor(gSt.uiLang); }

static const Book& bookById(int id) {
    return gDb.books()[std::clamp(id, 1, static_cast<int>(gDb.books().size())) - 1];
}

static std::string bookTitle(int id) {
    const Book& b = bookById(id);
    return localizedBookName(b.id, b.ptName, gSt.uiLang);
}

static const Translation& activeTr() {
    int idx = gDb.findTranslationIndex(gSt.translationCode);
    return gDb.translations()[idx];
}

static int planPercent() {
    int n = static_cast<int>(gSt.completedDays.size());
    if (n <= 0) return 0;
    if (n >= 365) return 100;
    return std::clamp((n * 100) / 365, 1, 99);
}

static int nextUnreadPlanDay() {
    for (int d = 1; d <= 365; d++) {
        if (gSt.completedDays.find(d) == gSt.completedDays.end()) return d;
    }
    return 0;
}

static bool isCurrentBookmarked() {
    for (const auto& bm : gSt.bookmarks) {
        if (bm.book == gSt.lastBook && bm.chapter == gSt.lastChapter) return true;
    }
    return false;
}

static void toggleCurrentBookmark() {
    gUi.playCue(false, gSt.pageSound);
    for (auto it = gSt.bookmarks.begin(); it != gSt.bookmarks.end(); ++it) {
        if (it->book == gSt.lastBook && it->chapter == gSt.lastChapter) {
            gSt.bookmarks.erase(it);
            saveAppState(gSt);
            gDirty = true;
            return;
        }
    }
    Bookmark bm;
    bm.book = gSt.lastBook;
    bm.chapter = gSt.lastChapter;
    bm.verse = gChapter.verses.empty() ? 1 : gChapter.verses[0].verse;
    bm.translation = activeTr().shortName;
    bm.excerpt = gChapter.verses.empty() ? "" : gChapter.verses[0].text;
    gSt.bookmarks.insert(gSt.bookmarks.begin(), std::move(bm));
    if (gSt.bookmarks.size() > 120) gSt.bookmarks.resize(120);
    markStateDirty();
    gDirty = true;
}

// ------------------------------------------------------------------ pagination
static std::vector<BiblePage> paginateChapter(const ChapterData& ch, int colW, int colH, int bodySize, float ratio, int dropCapSize) {
    std::vector<BiblePage> pages;
    TTF_Font* bf = gUi.bibleFont(gSt.fontFamily, bodySize);
    TTF_Font* nf = gUi.sans(std::max(12, bodySize * 55 / 100));
    int numColW = gUi.textWidth(nf, "150") + 10;
    int lineH = static_cast<int>(bodySize * ratio);
    int dropW = gUi.textWidth(gUi.serifBold(dropCapSize), std::to_string(ch.chapter)) + 16;
    int dropLines = std::max(2, (dropCapSize + lineH - 1) / lineH);

    std::string firstHeading;
    for (const auto& h : ch.headings) {
        if (h.verse == 1) { firstHeading = h.title; break; }
    }

    BiblePage cur;
    cur.startsChapter = true;
    cur.heading = firstHeading;
    int y = firstHeading.empty() ? 6 : (kChromeSubSizes[gSt.chromeIdx] + 18);
    int dropUsed = 0;

    for (size_t vi = 0; vi < ch.verses.size(); vi++) {
        const Verse& v = ch.verses[vi];
        // Determine available width (indented beside drop-cap on chapter opening)
        bool besideDrop = cur.startsChapter && dropUsed < dropLines;
        int xOff = besideDrop ? dropW : 0;
        int availW = std::max(140, colW - numColW - xOff);
        auto wrapped = gUi.wrapText(bf, v.text, availW);

        for (size_t li = 0; li < wrapped.size(); li++) {
            int gap = (li == 0 && !cur.lines.empty()) ? 6 : 0;
            if (y + gap + lineH > colH && !cur.lines.empty()) {
                pages.push_back(std::move(cur));
                cur = BiblePage();
                cur.startsChapter = false;
                y = 6;
                gap = 0;
                xOff = 0;
            }
            y += gap;
            cur.lines.push_back({static_cast<int>(vi), v.verse, wrapped[li], li == 0, xOff, y});
            y += lineH;
            if (besideDrop) {
                dropUsed++;
                if (dropUsed >= dropLines) {
                    besideDrop = false;
                    xOff = 0;
                }
            }
        }
    }
    if (!cur.lines.empty() || pages.empty()) pages.push_back(std::move(cur));
    return pages;
}

static bool getAdjacentChapter(int delta, int& outBook, int& outChapter, int& outPlanChIdx) {
    if (gActivePlanDay > 0 && gActivePlanDay <= static_cast<int>(gPlan.size())) {
        const PlanDay& pd = gPlan[gActivePlanDay - 1];
        int nextIdx = gActivePlanChIdx + delta;
        if (nextIdx >= 0 && nextIdx < static_cast<int>(pd.chapters.size())) {
            outBook = pd.chapters[nextIdx].book;
            outChapter = pd.chapters[nextIdx].chapter;
            outPlanChIdx = nextIdx;
            return true;
        }
        return false;
    }
    int b = gSt.lastBook;
    int c = gSt.lastChapter + delta;
    if (c < 1) {
        if (b <= 1) return false;
        b--;
        c = bookById(b).chapters;
    } else if (c > bookById(b).chapters) {
        if (b >= 66) return false;
        b++;
        c = 1;
    }
    outBook = b;
    outChapter = c;
    outPlanChIdx = 0;
    return true;
}

static void rebuildReaderPagination(bool preserveVerse = false) {
    int keepVerse = 0;
    if (preserveVerse && !gPages.empty()) {
        int pi = std::clamp(gSt.lastPage, 0, static_cast<int>(gPages.size()) - 1);
        if (!gPages[pi].lines.empty()) keepVerse = gPages[pi].lines.front().verseNum;
    }

    gBodySize = kBodySizes[gSt.fontIdx];
    gDropCap = kDropCapSizes[gSt.fontIdx];
    float ratio = kSpacingRatios[gSt.spacing];
    gLineH = static_cast<int>(gBodySize * ratio);

    if (gSt.layout == L_TWO_PAGE) {
        gColW = 540;
        gColH = 540;
    } else if (gSt.layout == L_SINGLE_PAGE) {
        gColW = 860;
        gColH = 540;
    } else {
        // Study rail on left 290px
        gColW = 850;
        gColH = 540;
    }

    gPages = paginateChapter(gChapter, gColW, gColH, gBodySize, ratio, gDropCap);
    gNextPages.clear();
    if (gSt.layout == L_TWO_PAGE && gHasNextChapter) {
        gNextPages = paginateChapter(gNextChapter, gColW, gColH, gBodySize, ratio, gDropCap);
    }

    int targetVerse = preserveVerse ? keepVerse : gHighlightVerse;
    if (targetVerse > 0) {
        for (size_t p = 0; p < gPages.size(); p++) {
            for (const auto& l : gPages[p].lines) {
                if (l.verseNum == targetVerse) {
                    gSt.lastPage = static_cast<int>(p);
                    goto found;
                }
            }
        }
    }
found:
    int maxP = std::max(0, static_cast<int>(gPages.size()) - 1);
    gSt.lastPage = std::clamp(gSt.lastPage, 0, maxP);
    if (gSt.layout == L_TWO_PAGE) gSt.lastPage &= ~1;
}

static std::vector<std::pair<int, int>> currentSpreadVerses() {
    // Returns list of (column 0/1, verseNum) visible in current spread
    std::vector<std::pair<int, int>> out;
    if (gPages.empty()) return out;
    int safeIdx = std::clamp(gSt.lastPage, 0, static_cast<int>(gPages.size()) - 1);
    for (const auto& l : gPages[safeIdx].lines) {
        if (out.empty() || out.back().first != 0 || out.back().second != l.verseNum)
            out.push_back({0, l.verseNum});
    }
    if (gSt.layout == L_TWO_PAGE) {
        const BiblePage* rp = nullptr;
        if (safeIdx + 1 < static_cast<int>(gPages.size())) rp = &gPages[safeIdx + 1];
        else if (!gNextPages.empty()) rp = &gNextPages[0];
        if (rp) {
            for (const auto& l : rp->lines) {
                if (out.empty() || out.back().first != 1 || out.back().second != l.verseNum)
                    out.push_back({1, l.verseNum});
            }
        }
    }
    return out;
}

static void loadChapterIntoReader(int book, int chapter, int highlightVerse, bool toLastPage, bool playSound) {
    gSt.lastBook = std::clamp(book, 1, 66);
    gSt.lastChapter = std::clamp(chapter, 1, bookById(gSt.lastBook).chapters);
    gSt.lastPage = 0;
    gHighlightVerse = highlightVerse;

    gChapter = gDb.loadChapter(activeTr().code, gSt.lastBook, gSt.lastChapter);
    int nb = 0, nc = 0, np = 0;
    gHasNextChapter = getAdjacentChapter(1, nb, nc, np);
    if (gHasNextChapter) gNextChapter = gDb.loadChapter(activeTr().code, nb, nc);

    rebuildReaderPagination(false);
    if (toLastPage && !gPages.empty()) {
        int last = static_cast<int>(gPages.size()) - 1;
        gSt.lastPage = (gSt.layout == L_TWO_PAGE) ? (last & ~1) : last;
    }

    if (gPendingGuideEdge != 0) {
        auto sv = currentSpreadVerses();
        if (!sv.empty()) gGuideSpreadIdx = (gPendingGuideEdge == 1) ? 0 : (static_cast<int>(sv.size()) - 1);
        else gGuideSpreadIdx = -1;
        gPendingGuideEdge = 0;
    } else {
        gGuideSpreadIdx = -1;
    }

    if (playSound) gUi.playCue(true, gSt.pageSound);
    markStateDirty();
    gDirty = true;
}

static void openReaderFrom(int book, int chapter, int verse, Screen origin, int planDay = 0, int planChIdx = 0) {
    gReaderOrigin = origin;
    gActivePlanDay = planDay;
    gActivePlanChIdx = planChIdx;
    gScreen = SCR_READER;
    loadChapterIntoReader(book, chapter, verse, false, true);
}

static bool turnReaderPage(int delta) {
    int step = (gSt.layout == L_TWO_PAGE) ? 2 : 1;
    int target = gSt.lastPage + delta * step;
    if (target >= 0 && target < static_cast<int>(gPages.size())) {
        gSt.lastPage = target;
        gHighlightVerse = 0;
        if (gPendingGuideEdge != 0) {
            auto sv = currentSpreadVerses();
            gGuideSpreadIdx = sv.empty() ? -1 : (gPendingGuideEdge == 1 ? 0 : static_cast<int>(sv.size()) - 1);
            gPendingGuideEdge = 0;
        } else {
            gGuideSpreadIdx = -1;
        }
        gUi.playCue(true, gSt.pageSound);
        markStateDirty();
        gDirty = true;
        return true;
    }
    int nb = 0, nc = 0, np = 0;
    if (getAdjacentChapter(delta > 0 ? 1 : -1, nb, nc, np)) {
        gActivePlanChIdx = np;
        loadChapterIntoReader(nb, nc, 0, delta < 0, true);
        return true;
    }
    return false;
}

static void moveReadingGuide(int delta) {
    if (gSt.guideStyle == G_DESLIGADO) return;
    auto sv = currentSpreadVerses();
    if (sv.empty()) return;
    int total = static_cast<int>(sv.size());

    if (gGuideSpreadIdx < 0) {
        gGuideSpreadIdx = (delta > 0) ? 0 : (total - 1);
        gUi.playCue(false, gSt.pageSound);
        gDirty = true;
        return;
    }
    int next = gGuideSpreadIdx + delta;
    if (next >= 0 && next < total) {
        gGuideSpreadIdx = next;
        gUi.playCue(false, gSt.pageSound);
        gDirty = true;
        return;
    }
    // At bottom of right page (or single page) -> jump to next spread/chapter seamlessly!
    gPendingGuideEdge = (delta > 0) ? 1 : 2;
    if (!turnReaderPage(delta > 0 ? 1 : -1)) {
        gPendingGuideEdge = 0;
    }
}

static void sliceSearchPage() {
    gSearchRes.total = static_cast<int>(gAllSearchHits.size());
    gSearchRes.hits.clear();
    int end = std::min(gSearchRes.total, gSearchOffset + 6);
    for (int i = gSearchOffset; i < end; i++) {
        gSearchRes.hits.push_back(gAllSearchHits[i]);
    }
    gDirty = true;
}

static void runSearch() {
    gSearchRef = gDb.parseReference(gSearchQuery, gSt.uiLang);
    gAllSearchHits.clear();
    if (gSearchRef.valid) {
        SearchHit h = gDb.getVerse(activeTr().code, gSearchRef.book, gSearchRef.chapter, std::max(1, gSearchRef.verse));
        if (!h.text.empty()) gAllSearchHits.push_back(std::move(h));
    } else {
        gAllSearchHits = gDb.searchAll(activeTr().code, gSearchQuery, gSearchFilter, 2000);
    }
    gSearchOffset = 0;
    sliceSearchPage();
}

// ------------------------------------------------------------------ rendering screens
static void drawHome() {
    const Palette& p = pal();
    const UiStrings& u = uiStr();
    gUi.clear(p.bg);

    // Top editorial header
    gUi.drawText(gUi.serifBold(17), u.appTitle, 58, 18, p.ink);
    gUi.drawText(gUi.serif(15), activeTr().name + "  ·  " + u.readingEdition, kScreenW - 58, 20, p.muted, true);
    gUi.hairlineH(0, 56, kScreenW, p.line);

    // Left column: Continue Reading card + Verse of the Day
    int lx = 58, lw = 580;
    bool contFocused = (gHomeFocus == 0);
    int cy = 88, ch = 330;
    gUi.fillRect(lx, cy, lw, ch, contFocused ? p.surfaceActive : p.surface);
    gUi.drawRect(lx, cy, lw, ch, contFocused ? p.accent : p.line);
    gUi.fillRect(lx, cy, 5, ch, p.accent);
    gUi.drawRibbon(lx + lw - 44, cy, 20, 42, p.accent);

    gUi.drawText(gUi.sans(12), u.continueReading, lx + 34, cy + 28, p.accent);
    std::string bkLabel = bookTitle(gSt.lastBook) + " " + std::to_string(gSt.lastChapter);
    gUi.drawText(gUi.serifBold(38), gUi.truncateText(gUi.serifBold(38), bkLabel, lw - 100), lx + 34, cy + 50, p.ink);

    int pageNum = gDb.estimateBookPage(gSt.lastBook, gSt.lastChapter) + gSt.lastPage;
    std::string subLine;
    if (!gChapter.headings.empty() && gChapter.headings[0].verse == 1)
        subLine = gChapter.headings[0].title + "  ·  " + u.page + " " + std::to_string(pageNum);
    else
        subLine = std::string(u.page) + " " + std::to_string(pageNum);
    gUi.drawText(gUi.serifItalic(17), gUi.truncateText(gUi.serifItalic(17), subLine, lw - 68), lx + 34, cy + 102, p.muted);

    // Excerpt (3 lines)
    std::string excerpt;
    for (size_t i = 0; i < gChapter.verses.size() && i < 2; i++) {
        if (!excerpt.empty()) excerpt += " ";
        excerpt += gChapter.verses[i].text;
    }
    auto exLines = gUi.wrapText(gUi.serif(18), "“" + excerpt + "”", lw - 68, 3);
    for (size_t i = 0; i < exLines.size(); i++) {
        gUi.drawText(gUi.serif(18), exLines[i], lx + 34, cy + 140 + static_cast<int>(i) * 28, p.ink);
    }

    // Open Page CTA button
    int bx = lx + 34, by = cy + ch - 62, bw = 210, bh = 40;
    if (contFocused) gUi.fillRect(bx, by, bw, bh, p.accent);
    else gUi.drawRect(bx, by, bw, bh, p.accent);
    gUi.drawText(gUi.serif(16), std::string("A   ") + u.openPage + " " + std::to_string(pageNum),
                 bx + bw / 2, by + 9, contFocused ? p.onAccent : p.accent, false, true);

    // Verse of the Day
    int vy = 448;
    gUi.hairlineH(lx, vy, lw, p.line);
    gUi.drawText(gUi.sans(12), u.verseOfDay, lx, vy + 18, p.accent);
    auto vLines = gUi.wrapText(gUi.serif(20), "“" + gDailyVerse.text + "”", lw, 3);
    for (size_t i = 0; i < vLines.size(); i++) {
        gUi.drawText(gUi.serif(20), vLines[i], lx, vy + 44 + static_cast<int>(i) * 30, p.ink);
    }
    std::string vRef = "— " + bookTitle(gDailyVerse.book) + " " + std::to_string(gDailyVerse.chapter) + ":" + std::to_string(gDailyVerse.verse);
    gUi.drawText(gUi.serifItalic(16), vRef, lx, vy + 144, p.muted);

    // Vertical divider
    gUi.hairlineV(674, 88, 550, p.line);

    // Right column: Editorial Index
    int rx = 716, rw = 506;
    gUi.drawText(gUi.sans(12), u.indexTitle, rx, 94, p.accent);
    gUi.hairlineH(rx, 118, rw, p.line);

    int nextDay = nextUnreadPlanDay();
    std::string bmMeta = std::to_string(gSt.bookmarks.size()) + " " + (gSt.bookmarks.size() == 1 ? u.savedOne : u.savedMany);
    std::string planSub = nextDay > 0
        ? (std::string(u.bibleInOneYear) + " · " + u.day + " " + std::to_string(nextDay))
        : (std::string(u.bibleInOneYear) + " · " + u.completed);

    struct MenuItem { const char* title; std::string sub; std::string meta; };
    MenuItem items[5] = {
        {u.booksAndChapters, u.oldAndNewTestament, u.booksCount},
        {u.searchVerse, u.searchSubtitle, "Y"},
        {u.bookmarksTitle, u.bookmarksSubtitle, bmMeta},
        {u.readingPlan, planSub, std::to_string(planPercent()) + "%"},
        {u.settings, u.settingsSubtitle, "+"}
    };

    for (int i = 0; i < 5; i++) {
        int iy = 120 + i * 96;
        bool active = (gHomeFocus == i + 1);
        if (active) {
            gUi.fillRect(rx, iy, rw, 94, p.surface);
            gUi.fillRect(rx, iy, 4, 94, p.accent);
        }
        gUi.drawText(gUi.serif(24), items[i].title, rx + (active ? 20 : 8), iy + 18, active ? p.accent : p.ink);
        gUi.drawText(gUi.sans(14), items[i].sub, rx + (active ? 20 : 8), iy + 54, p.muted);
        gUi.drawText(gUi.sans(14), items[i].meta, rx + rw - 14, iy + 36, active ? p.accent : p.subtle, true);
        gUi.hairlineH(rx, iy + 95, rw, p.line);
    }

    // Bottom footer
    gUi.hairlineH(0, 668, kScreenW, p.line);
    int hx = 58;
    gUi.drawHint(hx, 682, "D-PAD", u.navigate, p, false);
    gUi.drawHint(hx, 682, "A", u.open, p, true);
    gUi.drawHint(hx, 682, "X", u.booksAndChapters, p, true);
    gUi.drawHint(hx, 682, "Y", u.search, p, true);
    gUi.drawHint(hx, 682, "+", u.settings, p, true);
    gUi.drawHint(hx, 682, "-", u.quit, p, true);
}

static void drawPageColumn(const BiblePage& pg, int colIdx, int cx, int cy, int colW, int chapterNum,
                           int guidedCol, int guidedVerseNum, const Palette& p) {
    TTF_Font* bf = gUi.bibleFont(gSt.fontFamily, gBodySize);
    TTF_Font* nf = gUi.sans(std::max(12, gBodySize * 55 / 100));
    int numColW = gUi.textWidth(nf, "150") + 10;
    GuideVisual gv = resolveGuideVisual(gSt.guideStyle, p);

    if (!pg.heading.empty()) {
        gUi.drawText(gUi.serifItalic(kChromeSubSizes[gSt.chromeIdx]),
                     gUi.truncateText(gUi.serifItalic(kChromeSubSizes[gSt.chromeIdx]), pg.heading, colW),
                     cx, cy, p.muted);
    }
    if (pg.startsChapter) {
        int dy = pg.heading.empty() ? cy : (cy + kChromeSubSizes[gSt.chromeIdx] + 12);
        gUi.drawText(gUi.serifBold(gDropCap), std::to_string(chapterNum), cx, dy - 6, p.accent);
    }

    // Group verse bounding boxes for reading guide / search highlight
    if ((guidedCol == colIdx && guidedVerseNum > 0 && gv.mode != 0) || (colIdx == 0 && gHighlightVerse > 0)) {
        auto drawVerseBand = [&](int targetVerse, int mode, SDL_Color bg, SDL_Color lineCol) {
            int y0 = -1, y1 = -1, xLeft = cx;
            for (const auto& l : pg.lines) {
                if (l.verseNum == targetVerse) {
                    if (y0 < 0) { y0 = cy + l.y; xLeft = cx + l.xOffset; }
                    y1 = cy + l.y + gLineH;
                }
            }
            if (y0 >= 0) {
                if (mode == 2) {
                    gUi.fillRect(xLeft - 6, y0 - 2, (cx + colW) - xLeft + 12, (y1 - y0) + 2, bg);
                    gUi.fillRect(xLeft - 6, y0 - 2, 3, (y1 - y0) + 2, lineCol);
                } else if (mode == 1) {
                    gUi.fillRect(xLeft, y1 - 4, (cx + colW) - xLeft, 2, lineCol);
                }
            }
        };
        if (colIdx == 0 && gHighlightVerse > 0 && !(guidedCol == 0 && guidedVerseNum == gHighlightVerse)) {
            drawVerseBand(gHighlightVerse, 2, p.accentSoft, p.accent);
        }
        if (guidedCol == colIdx && guidedVerseNum > 0 && gv.mode != 0) {
            drawVerseBand(guidedVerseNum, gv.mode, gv.bg, gv.line);
        }
    }

    for (const auto& l : pg.lines) {
        if (l.isFirstLine) {
            gUi.drawText(nf, std::to_string(l.verseNum), cx + l.xOffset, cy + l.y + std::max(2, gBodySize / 6), p.accent);
        }
        gUi.drawText(bf, l.text, cx + l.xOffset + numColW, cy + l.y, p.ink);
    }
}

static void drawReader() {
    const Palette& p = pal();
    const UiStrings& u = uiStr();
    gUi.clear(p.bg);

    int leftMargin = (gSt.layout == L_STUDY_RAIL) ? 310 : 58;

    // Collapsible Study Rail (Option 3)
    if (gSt.layout == L_STUDY_RAIL) {
        gUi.fillRect(0, 0, 286, 668, p.panelBg);
        gUi.hairlineV(286, 0, 668, p.line);
        gUi.drawText(gUi.serifBold(18), u.appTitle, 24, 18, p.ink);
        gUi.drawText(gUi.sans(12), activeTr().shortName + "  ·  " + bookTitle(gSt.lastBook), 24, 44, p.muted);
        gUi.hairlineH(24, 70, 238, p.line);

        const Book& bk = bookById(gSt.lastBook);
        int startCh = std::max(1, gSt.lastChapter - 4);
        int endCh = std::min(bk.chapters, startCh + 9);
        for (int c = startCh; c <= endCh; c++) {
            int ry = 84 + (c - startCh) * 46;
            bool cur = (c == gSt.lastChapter);
            if (cur) {
                gUi.fillRect(0, ry, 286, 42, p.surfaceActive);
                gUi.fillRect(0, ry, 4, 42, p.accent);
            }
            gUi.drawText(cur ? gUi.serifBold(19) : gUi.serif(19),
                         bookTitle(bk.id) + " " + std::to_string(c),
                         24, ry + 8, cur ? p.accent : p.ink);
        }

        // Bottom quick summary in rail
        gUi.hairlineH(0, 608, 286, p.line);
        int nd = nextUnreadPlanDay();
        gUi.drawText(gUi.sans(13), std::string(u.readingPlan) + " · " + (nd > 0 ? (std::string(u.day) + " " + std::to_string(nd)) : "100%"),
                     24, 622, p.muted);
        gUi.drawText(gUi.sans(13), std::to_string(gSt.bookmarks.size()) + " " + (gSt.bookmarks.size() == 1 ? u.savedOne : u.savedMany),
                     24, 642, p.subtle);
    }

    // Header
    int hdrSz = kChromeHeaderSizes[gSt.chromeIdx];
    std::string leftTitle = bookTitle(gSt.lastBook) + " " + std::to_string(gSt.lastChapter);
    if (gActivePlanDay > 0 && gActivePlanDay <= static_cast<int>(gPlan.size())) {
        const PlanDay& pd = gPlan[gActivePlanDay - 1];
        leftTitle = std::string(u.day) + " " + std::to_string(gActivePlanDay) + " (" +
                    std::to_string(gActivePlanChIdx + 1) + "/" + std::to_string(pd.chapters.size()) + ")  ·  " + leftTitle;
    }
    gUi.drawText(gUi.sans(hdrSz), leftTitle, leftMargin, 18, p.muted);

    int safeIdx = std::clamp(gSt.lastPage, 0, std::max(0, static_cast<int>(gPages.size()) - 1));
    int pageNum = gDb.estimateBookPage(gSt.lastBook, gSt.lastChapter) + safeIdx;
    std::string rightHdr = activeTr().shortName + "  ·  " + u.pageAbbr + " " + std::to_string(pageNum);
    gUi.drawText(gUi.sans(hdrSz), rightHdr, kScreenW - 88, 18, p.muted, true);

    // Top-right Bookmark Ribbon (filled if bookmarked, subtle if not)
    if (isCurrentBookmarked()) {
        gUi.drawRibbon(kScreenW - 64, 0, 20, 44, p.accent);
    } else {
        gUi.drawRibbon(kScreenW - 64, 0, 20, 32, p.line);
    }
    gUi.hairlineH(leftMargin, 50, kScreenW - leftMargin - 58, p.line);

    // Determine guided verse (col, verseNum)
    int gCol = -1, gVerseNum = 0;
    if (gGuideSpreadIdx >= 0) {
        auto sv = currentSpreadVerses();
        if (gGuideSpreadIdx < static_cast<int>(sv.size())) {
            gCol = sv[gGuideSpreadIdx].first;
            gVerseNum = sv[gGuideSpreadIdx].second;
        }
    }

    int bodyY = 72;
    if (gSt.layout == L_TWO_PAGE) {
        int xL = 58, xR = 682;
        if (!gPages.empty()) {
            drawPageColumn(gPages[safeIdx], 0, xL, bodyY, gColW, gSt.lastChapter, gCol, gVerseNum, p);
        }
        gUi.hairlineV(640, bodyY, gColH, p.line);
        if (safeIdx + 1 < static_cast<int>(gPages.size())) {
            drawPageColumn(gPages[safeIdx + 1], 1, xR, bodyY, gColW, gSt.lastChapter, gCol, gVerseNum, p);
        } else if (!gNextPages.empty()) {
            drawPageColumn(gNextPages[0], 1, xR, bodyY, gColW, gNextChapter.chapter, gCol, gVerseNum, p);
        }
        // Page numbers
        gUi.drawText(gUi.sans(hdrSz), std::to_string(pageNum), xL + gColW / 2, 636, p.subtle, false, true);
        gUi.drawText(gUi.sans(hdrSz), std::to_string(pageNum + 1), xR + gColW / 2, 636, p.subtle, false, true);
    } else if (gSt.layout == L_SINGLE_PAGE) {
        int xC = (kScreenW - gColW) / 2;
        if (!gPages.empty()) {
            drawPageColumn(gPages[safeIdx], 0, xC, bodyY, gColW, gSt.lastChapter, gCol, gVerseNum, p);
        }
        gUi.drawText(gUi.sans(hdrSz), std::to_string(pageNum), kScreenW / 2, 636, p.subtle, false, true);
    } else {
        // Study rail mode
        if (!gPages.empty()) {
            drawPageColumn(gPages[safeIdx], 0, 338, bodyY, gColW, gSt.lastChapter, gCol, gVerseNum, p);
        }
        gUi.drawText(gUi.sans(hdrSz), std::to_string(pageNum), 338 + gColW / 2, 636, p.subtle, false, true);
    }

    // Plan day completion banner on final page of bounded plan session
    bool atPlanEnd = false;
    if (gActivePlanDay > 0 && gActivePlanDay <= static_cast<int>(gPlan.size())) {
        const PlanDay& pd = gPlan[gActivePlanDay - 1];
        int step = (gSt.layout == L_TWO_PAGE) ? 2 : 1;
        if (gActivePlanChIdx == static_cast<int>(pd.chapters.size()) - 1 &&
            safeIdx + step >= static_cast<int>(gPages.size())) {
            atPlanEnd = true;
            int bw = 460, bh = 44, bx = (kScreenW - bw) / 2, by = 612;
            gUi.fillRect(bx, by, bw, bh, p.accent);
            gUi.drawText(gUi.serif(16), std::string("A   ") + u.markDayAndReturn, bx + bw / 2, by + 10, p.onAccent, false, true);
        }
    }

    // Bottom hints
    gUi.hairlineH(0, 668, kScreenW, p.line);
    int hx = 58;
    gUi.drawHint(hx, 682, "← →", u.turnPage, p, false);
    gUi.drawHint(hx, 682, "↑ ↓", u.guideHint, p, false);
    gUi.drawHint(hx, 682, "L R", u.chapter, p, false);
    gUi.drawHint(hx, 682, "X", u.booksAndChapters, p, true);
    gUi.drawHint(hx, 682, "Y", u.search, p, true);
    gUi.drawHint(hx, 682, "ZL", u.bookmarkToggle, p, false);
    gUi.drawHint(hx, 682, "-", u.railToggle, p, true);
    gUi.drawHint(hx, 682, "+", u.settings, p, true);
    if (!atPlanEnd) gUi.drawHint(hx, 682, "B", u.back, p, true);
}

static void drawNavigate() {
    const Palette& p = pal();
    const UiStrings& u = uiStr();
    gUi.clear(p.bg);

    // Top bar with Testament tabs
    gUi.drawText(gUi.serifBold(17), u.booksAndChapters, 58, 18, p.ink);

    int t1x = 460, t2x = 680;
    gUi.drawText(gNavTestament == 0 ? gUi.serifBold(18) : gUi.serif(18), u.oldTestament, t1x, 16,
                 gNavTestament == 0 ? p.ink : p.subtle);
    if (gNavTestament == 0) gUi.fillRect(t1x, 48, gUi.textWidth(gUi.serifBold(18), u.oldTestament), 3, p.accent);

    gUi.drawText(gNavTestament == 1 ? gUi.serifBold(18) : gUi.serif(18), u.newTestament, t2x, 16,
                 gNavTestament == 1 ? p.ink : p.subtle);
    if (gNavTestament == 1) gUi.fillRect(t2x, 48, gUi.textWidth(gUi.serifBold(18), u.newTestament), 3, p.accent);

    gUi.drawText(gUi.sans(14), bookTitle(gNavBookId) + "  ·  " + u.chapter + " " + std::to_string(gNavChapter),
                 kScreenW - 58, 20, p.muted, true);
    gUi.hairlineH(0, 56, kScreenW, p.line);

    // Left: 3-column book list (39 OT = 13 rows x 3 cols; 27 NT = 9 rows x 3 cols)
    int startId = (gNavTestament == 0) ? 1 : 40;
    int count = (gNavTestament == 0) ? 39 : 27;
    int rowsPerCol = (gNavTestament == 0) ? 13 : 9;
    int colW = 212, colGap = 16, rowH = (gNavTestament == 0) ? 43 : 56;

    for (int i = 0; i < count; i++) {
        int bid = startId + i;
        int col = i / rowsPerCol;
        int row = i % rowsPerCol;
        int x = 58 + col * (colW + colGap);
        int y = 76 + row * rowH;
        bool sel = (bid == gNavBookId);
        bool focused = (sel && gNavPane == 0);
        if (focused) {
            gUi.fillRect(x, y, colW, rowH - 3, p.surfaceActive);
            gUi.fillRect(x, y, 4, rowH - 3, p.accent);
        } else if (sel) {
            gUi.fillRect(x, y, colW, rowH - 3, p.surface);
            gUi.fillRect(x, y, 3, rowH - 3, p.accent);
        }
        gUi.drawText(sel ? gUi.serifBold(17) : gUi.serif(17),
                     gUi.truncateText(gUi.serif(17), bookTitle(bid), colW - 18),
                     x + 12, y + (rowH - 24) / 2, sel ? p.accent : p.ink);
        gUi.hairlineH(x, y + rowH - 2, colW, p.line);
    }

    gUi.hairlineV(746, 76, 566, p.line);

    // Right: 5-column Chapter Grid
    const Book& bk = bookById(gNavBookId);
    int rx = 776;
    gUi.drawText(gUi.sans(12), u.chooseChapter, rx, 76, p.accent);
    gUi.drawText(gUi.serifBold(28), bookTitle(bk.id), rx, 94, p.ink);
    gUi.drawText(gUi.sans(14), std::to_string(bk.chapters) + " " + (bk.chapters == 1 ? u.chapter : u.chapters),
                 kScreenW - 58, 108, p.muted, true);

    int cellW = 82, cellH = 44, gap = 8;
    int endCh = std::min(bk.chapters, gNavChOffset + 45);
    for (int ch = gNavChOffset + 1; ch <= endCh; ch++) {
        int idx = ch - (gNavChOffset + 1);
        int cx = rx + (idx % 5) * (cellW + gap);
        int cy = 144 + (idx / 5) * (cellH + gap);
        bool isCur = (bk.id == gSt.lastBook && ch == gSt.lastChapter);
        bool focused = (gNavPane == 1 && ch == gNavChapter);
        SDL_Color bg = focused ? p.accent : (isCur ? p.surfaceActive : p.surface);
        gUi.fillRect(cx, cy, cellW, cellH, bg);
        gUi.drawRect(cx, cy, cellW, cellH, (focused || isCur) ? p.accent : p.line);
        gUi.drawText(gUi.serif(18), std::to_string(ch), cx + cellW / 2, cy + 10,
                     focused ? p.onAccent : (isCur ? p.accent : p.ink), false, true);
    }
    if (bk.chapters > 45) {
        gUi.drawText(gUi.sans(13), std::string(u.chapters) + " " + std::to_string(gNavChOffset + 1) + "–" +
                     std::to_string(endCh) + " / " + std::to_string(bk.chapters) + "  ·  ZL / ZR",
                     kScreenW - 58, 636, p.muted, true);
    }

    gUi.hairlineH(0, 668, kScreenW, p.line);
    int hx = 58;
    gUi.drawHint(hx, 682, "L R", u.testament, p, false);
    gUi.drawHint(hx, 682, "D-PAD", u.navigate, p, false);
    gUi.drawHint(hx, 682, "A", u.open, p, true);
    gUi.drawHint(hx, 682, "B", u.back, p, true);
}

static void drawSearch() {
    const Palette& p = pal();
    const UiStrings& u = uiStr();
    gUi.clear(p.bg);

    gUi.drawText(gUi.serifBold(17), u.searchVerse, 58, 18, p.ink);
    gUi.drawText(gUi.sans(14), std::string(u.concordance) + "  ·  " + activeTr().shortName, kScreenW - 58, 20, p.muted, true);
    gUi.hairlineH(0, 56, kScreenW, p.line);

    // Search bar
    int sx = 76, sw = kScreenW - 152, sy = 76;
    bool barFocused = (gSearchFocus == -1);
    if (barFocused) gUi.fillRect(sx, sy, sw, 52, p.surface);
    gUi.fillRect(sx, sy + 51, sw, 2, barFocused ? p.accent : p.ink);
    gUi.drawText(gUi.serif(28), gSearchQuery.empty() ? u.typeSearch : gSearchQuery, sx + 12, sy + 8,
                 gSearchQuery.empty() ? p.subtle : p.ink);

    std::string countInfo;
    if (gSearchRef.valid) {
        countInfo = bookTitle(gSearchRef.book) + " " + std::to_string(gSearchRef.chapter) +
                    (gSearchRef.verse > 0 ? (":" + std::to_string(gSearchRef.verse)) : "");
    } else if (gSearchRes.total > 6) {
        int curP = gSearchOffset / 6 + 1;
        int totP = (gSearchRes.total + 5) / 6;
        countInfo = std::to_string(gSearchOffset + 1) + "–" +
                    std::to_string(std::min(gSearchRes.total, gSearchOffset + static_cast<int>(gSearchRes.hits.size()))) +
                    " / " + std::to_string(gSearchRes.total) + "  (" + u.pageAbbr + " " + std::to_string(curP) + "/" + std::to_string(totP) + ")";
    } else {
        countInfo = std::to_string(gSearchRes.total);
    }
    gUi.drawText(gUi.sans(15), countInfo, sx + sw - 12, sy + 18, p.muted, true);

    // Filter tabs
    const char* filters[5] = {u.allBible, u.oldTestament, u.newTestament, u.psalms, u.gospels};
    int fx = sx;
    for (int i = 0; i < 5; i++) {
        bool act = (i == gSearchFilter);
        int fw = gUi.drawText(gUi.sans(14), filters[i], fx, 144, act ? p.accent : p.muted);
        if (act) gUi.fillRect(fx, 166, fw, 2, p.accent);
        fx += fw + 26;
    }

    // Results list
    int ly = 186;
    if (gSearchRes.hits.empty()) {
        gUi.drawText(gUi.serifItalic(22), std::string(u.noResultsFor) + " “" + gSearchQuery + "”.", kScreenW / 2, 320, p.muted, false, true);
        gUi.drawText(gUi.sans(15), u.searchTip, kScreenW / 2, 364, p.subtle, false, true);
    } else {
        for (size_t i = 0; i < gSearchRes.hits.size(); i++) {
            const SearchHit& h = gSearchRes.hits[i];
            int ry = ly + static_cast<int>(i) * 76;
            bool act = (gSearchFocus == static_cast<int>(i));
            if (act) {
                gUi.fillRect(sx, ry, sw, 74, p.surface);
                gUi.fillRect(sx, ry, 4, 74, p.accent);
            }
            std::string ref = bookTitle(h.book) + " " + std::to_string(h.chapter) + ":" + std::to_string(h.verse);
            gUi.drawText(gUi.serifBold(18), gUi.truncateText(gUi.serifBold(18), ref, 185), sx + 18, ry + 24, p.accent);

            auto lines = gUi.wrapText(gUi.serif(17), "“" + h.text + "”", sw - 310, 2);
            for (size_t li = 0; li < lines.size(); li++) {
                gUi.drawText(gUi.serif(17), lines[li], sx + 216, ry + 12 + static_cast<int>(li) * 26, p.ink);
            }
            int pg = gDb.estimateBookPage(h.book, h.chapter);
            gUi.drawText(gUi.sans(13), std::string(u.pageAbbr) + " " + std::to_string(pg), sx + sw - 16, ry + 28,
                         act ? p.accent : p.subtle, true);
            gUi.hairlineH(sx, ry + 75, sw, p.line);
        }
    }

    gUi.hairlineH(0, 668, kScreenW, p.line);
    int hx = 58;
    gUi.drawHint(hx, 682, "A", u.goToVerse, p, true);
    gUi.drawHint(hx, 682, "Y", u.typeSearch, p, true);
    gUi.drawHint(hx, 682, "L R", u.filter, p, false);
    gUi.drawHint(hx, 682, "ZL ZR", u.page, p, false);
    gUi.drawHint(hx, 682, "B", u.back, p, true);
}

static void drawBookmarks() {
    const Palette& p = pal();
    const UiStrings& u = uiStr();
    gUi.clear(p.bg);

    gUi.drawText(gUi.serifBold(17), u.bookmarksTitle, 58, 18, p.ink);
    gUi.drawText(gUi.sans(14), std::to_string(gSt.bookmarks.size()) + " " + (gSt.bookmarks.size() == 1 ? u.savedOne : u.savedMany),
                 kScreenW - 58, 20, p.muted, true);
    gUi.hairlineH(0, 56, kScreenW, p.line);

    int sx = 76, sw = kScreenW - 152;
    if (gSt.bookmarks.empty()) {
        gUi.drawRibbon(kScreenW / 2 - 12, 230, 24, 48, p.accent);
        gUi.drawText(gUi.serif(24), u.noBookmarks, kScreenW / 2, 304, p.ink, false, true);
        gUi.drawText(gUi.sans(15), u.noBookmarksHint, kScreenW / 2, 344, p.muted, false, true);
    } else {
        int maxOff = std::max(0, static_cast<int>(gSt.bookmarks.size()) - 7);
        gBmOffset = std::clamp(gBmOffset, 0, maxOff);
        int vis = std::min(7, static_cast<int>(gSt.bookmarks.size()) - gBmOffset);
        gBmFocus = std::clamp(gBmFocus, 0, std::max(0, vis - 1));

        for (int i = 0; i < vis; i++) {
            const Bookmark& bm = gSt.bookmarks[gBmOffset + i];
            int ry = 84 + i * 78;
            bool act = (i == gBmFocus);
            if (act) {
                gUi.fillRect(sx, ry, sw, 76, p.surface);
                gUi.fillRect(sx, ry, 4, 76, p.accent);
            }
            gUi.drawText(gUi.serifBold(19), bookTitle(bm.book) + " " + std::to_string(bm.chapter) + ":" + std::to_string(bm.verse),
                         sx + 18, ry + 14, p.accent);
            gUi.drawText(gUi.sans(13), bm.translation, sx + 18, ry + 44, p.subtle);

            auto lines = gUi.wrapText(gUi.serif(17), "“" + bm.excerpt + "”", sw - 260, 2);
            for (size_t li = 0; li < lines.size(); li++) {
                gUi.drawText(gUi.serif(17), lines[li], sx + 230, ry + 14 + static_cast<int>(li) * 26, p.ink);
            }
            gUi.hairlineH(sx, ry + 77, sw, p.line);
        }
    }

    gUi.hairlineH(0, 668, kScreenW, p.line);
    int hx = 58;
    gUi.drawHint(hx, 682, "A", u.open, p, true);
    gUi.drawHint(hx, 682, "X", u.removeBookmark, p, true);
    gUi.drawHint(hx, 682, "B", u.back, p, true);
}

static void drawPlan() {
    const Palette& p = pal();
    const UiStrings& u = uiStr();
    gUi.clear(p.bg);

    int pct = planPercent();
    gUi.drawText(gUi.serifBold(17), std::string(u.readingPlan) + "  ·  " + u.bibleInOneYear, 58, 18, p.ink);
    gUi.drawText(gUi.sans(14), std::to_string(gSt.completedDays.size()) + " " + u.daysCompleted + " (" + std::to_string(pct) + "%)",
                 kScreenW - 58, 20, p.accent, true);
    gUi.hairlineH(0, 56, kScreenW, p.line);

    int sx = 76, sw = kScreenW - 152;
    int maxOff = std::max(0, static_cast<int>(gPlan.size()) - 7);
    gPlanOffset = std::clamp(gPlanOffset, 0, maxOff);
    int vis = std::min(7, static_cast<int>(gPlan.size()) - gPlanOffset);
    gPlanFocus = std::clamp(gPlanFocus, 0, std::max(0, vis - 1));

    const PlanDay& focusedDay = gPlan[gPlanOffset + gPlanFocus];
    int week = (focusedDay.day - 1) / 7 + 1;
    gUi.drawText(gUi.sans(13), std::string(u.weekOf) + " " + std::to_string(week) + " / 53  ·  " +
                 kPlanSections[gSt.uiLang][focusedDay.sectionIdx], sx, 74, p.accent);
    int nd = nextUnreadPlanDay();
    gUi.drawText(gUi.sans(13), nd > 0 ? (std::string(u.nextPending) + ": " + u.day + " " + std::to_string(nd)) : u.planCompleted,
                 sx + sw, 74, p.muted, true);

    // Progress bar
    gUi.fillRect(sx, 100, sw, 5, p.line);
    gUi.fillRect(sx, 100, (sw * pct) / 100, 5, p.accent);
    gUi.hairlineH(sx, 120, sw, p.line);

    for (int i = 0; i < vis; i++) {
        const PlanDay& pd = gPlan[gPlanOffset + i];
        int ry = 122 + i * 74;
        bool act = (i == gPlanFocus);
        bool done = gSt.completedDays.find(pd.day) != gSt.completedDays.end();
        if (act) {
            gUi.fillRect(sx, ry, sw, 72, p.surface);
            gUi.fillRect(sx, ry, 4, 72, p.accent);
        }
        gUi.drawText(gUi.sans(14), std::string(u.day) + " " + std::to_string(pd.day), sx + 20, ry + 26, done ? p.accent : p.muted);
        gUi.drawText(act ? gUi.serifBold(20) : gUi.serif(20), gDb.formatPlanLabel(pd, gSt.uiLang), sx + 124, ry + 12, p.ink);
        gUi.drawText(gUi.sans(13), std::string(kPlanSections[gSt.uiLang][pd.sectionIdx]) + " · " +
                     std::to_string(pd.chapters.size()) + " " + (pd.chapters.size() == 1 ? u.chapter : u.chapters),
                     sx + 124, ry + 42, p.subtle);
        gUi.drawText(gUi.sans(14), done ? ("✓ " + std::string(u.completed)) : u.pending, sx + sw - 18, ry + 26,
                     done ? p.accent : p.subtle, true);
        gUi.hairlineH(sx, ry + 73, sw, p.line);
    }

    gUi.hairlineH(0, 668, kScreenW, p.line);
    int hx = 58;
    gUi.drawHint(hx, 682, "A", u.open, p, true);
    gUi.drawHint(hx, 682, "Y", u.toggleDayDone, p, true);
    gUi.drawHint(hx, 682, "X", u.jumpToNext, p, true);
    gUi.drawHint(hx, 682, "L R", "±7", p, false);
    gUi.drawHint(hx, 682, "ZL ZR", "±30", p, false);
    gUi.drawHint(hx, 682, "B", u.back, p, true);
}

static void drawSettingsOverlay() {
    const Palette& p = pal();
    const UiStrings& u = uiStr();
    gUi.clear(p.bg);

    // Left 52%: Live Bible preview (paper, font, details, and live reading guide on verse 2!)
    int lw = 660;
    int hdrSz = kChromeHeaderSizes[gSt.chromeIdx];
    gUi.drawText(gUi.sans(hdrSz), bookTitle(gSt.lastBook) + " " + std::to_string(gSt.lastChapter), 52, 26, p.subtle);
    gUi.drawText(gUi.sans(hdrSz), u.livePreview, lw - 52, 26, p.subtle, true);
    gUi.hairlineH(52, 54, lw - 104, p.line);

    gUi.drawText(gUi.serifBold(32), bookTitle(gSt.lastBook) + " " + std::to_string(gSt.lastChapter), 52, 74, p.ink);
    int py = 122;
    if (!gChapter.headings.empty() && gChapter.headings[0].verse == 1) {
        gUi.drawText(gUi.serifItalic(kChromeSubSizes[gSt.chromeIdx]), gChapter.headings[0].title, 52, py, p.accent);
        py += kChromeSubSizes[gSt.chromeIdx] + 18;
    }

    int bodySz = kBodySizes[gSt.fontIdx];
    TTF_Font* previewFont = gUi.bibleFont(gSt.fontFamily, bodySz);
    int lh = static_cast<int>(bodySz * kSpacingRatios[gSt.spacing]);
    GuideVisual gv = resolveGuideVisual(gSt.guideStyle, p);

    for (size_t i = 0; i < gChapter.verses.size() && i < 3 && py < 610; i++) {
        const Verse& v = gChapter.verses[i];
        auto ls = gUi.wrapText(previewFont, std::to_string(v.verse) + "  " + v.text, lw - 116, 4);
        int bh = static_cast<int>(ls.size()) * lh;
        bool sampleGuide = (i == 1 && gv.mode != 0);
        if (sampleGuide && gv.mode == 2) {
            gUi.fillRect(46, py - 2, lw - 96, bh + 4, gv.bg);
            gUi.fillRect(46, py - 2, 3, bh + 4, gv.line);
        }
        for (size_t k = 0; k < ls.size(); k++) {
            gUi.drawText(previewFont, ls[k], 54, py + static_cast<int>(k) * lh, p.ink);
        }
        if (sampleGuide && gv.mode == 1) {
            gUi.fillRect(54, py + bh - 4, lw - 112, 2, gv.line);
        }
        py += bh + 10;
    }

    gUi.hairlineH(52, 650, lw - 104, p.line);
    gUi.drawText(gUi.sans(hdrSz), std::to_string(gDb.estimateBookPage(gSt.lastBook, gSt.lastChapter)), lw / 2, 666, p.subtle, false, true);

    // Right 48%: Settings Panel (10 rows)
    gUi.hairlineV(lw, 0, kScreenH, p.line);
    gUi.fillRect(lw + 1, 0, kScreenW - lw - 1, kScreenH, p.panelBg);

    int rx = lw + 36, rw = kScreenW - lw - 72;
    gUi.drawText(gUi.sans(12), u.readingSettings, rx, 20, p.accent);
    gUi.drawText(gUi.serifBold(26), u.settings, rx, 36, p.ink);
    gUi.hairlineH(rx, 76, rw, p.line);

    const Translation& tr = activeTr();
    struct RowDef { const char* label; std::string value; bool isPaper; };
    RowDef rows[10] = {
        {u.setUiLang, kUiLangLabels[gSt.uiLang], false},
        {u.setTranslation, tr.shortName + " (" + std::to_string(gDb.findTranslationIndex(tr.code) + 1) + "/" + std::to_string(gDb.translations().size()) + ")", false},
        {u.setFontFamily, u.fontFamilyNames[gSt.fontFamily], false},
        {u.setFontSize, u.fontNames[gSt.fontIdx], false},
        {u.setChromeSize, u.chromeNames[gSt.chromeIdx], false},
        {u.setGuideStyle, u.guideNames[gSt.guideStyle], false},
        {u.setPaper, u.paperNames[gSt.paper], true},
        {u.setLayout, u.layoutNames[gSt.layout], false},
        {u.setSpacing, u.spacingNames[gSt.spacing], false},
        {u.setSound, gSt.pageSound ? u.on : u.off, false}
    };

    for (int i = 0; i < 10; i++) {
        int ry = 82 + i * 57;
        bool act = (i == gSetRow);
        if (act) {
            gUi.fillRect(rx, ry, rw, 54, p.surface);
            gUi.fillRect(rx, ry, 4, 54, p.accent);
        }
        gUi.drawText(gUi.serif(18), rows[i].label, rx + (act ? 18 : 8), ry + 14, act ? p.accent : p.ink);

        if (rows[i].isPaper) {
            int sx0 = rx + rw - 160;
            for (int pi = 0; pi < 4; pi++) {
                int cx = sx0 + pi * 40 + 14;
                int cy = ry + 27;
                if (pi == gSt.paper) gUi.drawFilledCircle(cx, cy, 14, p.accent);
                gUi.drawFilledCircle(cx, cy, 11, kPalettes[pi].swatch);
                gUi.drawCircleOutline(cx, cy, 11, p.line);
            }
        } else {
            std::string val = act ? ("‹  " + rows[i].value + "  ›") : rows[i].value;
            gUi.drawText(gUi.sans(15), val, rx + rw - 12, ry + 16, act ? p.accent : p.muted, true);
        }
        gUi.hairlineH(rx, ry + 55, rw, p.line);
    }

    int hx = rx;
    gUi.drawHint(hx, 676, "← →", u.adjust, p, false);
    gUi.drawHint(hx, 676, "B", u.back, p, true);
}

static void renderAll() {
    if (!gDbOk) {
        const Palette& p = pal();
        gUi.clear(p.bg);
        gUi.drawText(gUi.serifBold(28), "Bible database could not be opened", kScreenW / 2, 280, p.ink, false, true);
        gUi.drawText(gUi.sans(16), gDbErr, kScreenW / 2, 330, p.accent, false, true);
        gUi.present();
        return;
    }
    if (gSettingsOpen) {
        drawSettingsOverlay();
    } else {
        switch (gScreen) {
            case SCR_HOME: drawHome(); break;
            case SCR_READER: drawReader(); break;
            case SCR_NAVIGATE: drawNavigate(); break;
            case SCR_SEARCH: drawSearch(); break;
            case SCR_BOOKMARKS: drawBookmarks(); break;
            case SCR_PLAN: drawPlan(); break;
        }
    }
    gUi.present();
}

// ------------------------------------------------------------------ input handlers
static void adjustSetting(int row, int d) {
    gUi.playCue(false, gSt.pageSound);
    switch (row) {
        case 0:
            gSt.uiLang = static_cast<UiLang>((static_cast<int>(gSt.uiLang) + d + LANG_COUNT) % LANG_COUNT);
            break;
        case 1: {
            int n = static_cast<int>(gDb.translations().size());
            int cur = gDb.findTranslationIndex(gSt.translationCode);
            gSt.translationCode = gDb.translations()[(cur + d + n) % n].code;
            gChapter = gDb.loadChapter(activeTr().code, gSt.lastBook, gSt.lastChapter);
            gDailyVerse = gDb.getRandomVerse(activeTr().code, armGetSystemTick() ^ 0x2819ULL);
            break;
        }
        case 2: gSt.fontFamily = (gSt.fontFamily + d + BFONT_COUNT) % BFONT_COUNT; break;
        case 3: gSt.fontIdx = std::clamp(gSt.fontIdx + d, 0, 5); break;
        case 4: gSt.chromeIdx = std::clamp(gSt.chromeIdx + d, 0, 2); break;
        case 5: gSt.guideStyle = (gSt.guideStyle + d + G_COUNT) % G_COUNT; break;
        case 6: gSt.paper = (gSt.paper + d + 4) % 4; break;
        case 7: gSt.layout = (gSt.layout + d + L_COUNT) % L_COUNT; break;
        case 8: gSt.spacing = (gSt.spacing + d + 3) % 3; break;
        case 9: gSt.pageSound = !gSt.pageSound; break;
    }
    rebuildReaderPagination(true);
    markStateDirty();
    gDirty = true;
}

static void openNavigate(Screen from, int focusPane) {
    gReturnScreen = from;
    const Book& b = bookById(gSt.lastBook);
    gNavTestament = (b.testament == "NT") ? 1 : 0;
    gNavBookId = gSt.lastBook;
    gNavChapter = gSt.lastChapter;
    gNavChOffset = ((std::max(1, gNavChapter) - 1) / 45) * 45;
    gNavPane = focusPane;
    gScreen = SCR_NAVIGATE;
    gDirty = true;
}

static void openSearch(Screen from) {
    gReturnScreen = from;
    if (gSearchQuery.empty()) {
        gSearchQuery = (gSt.uiLang == LANG_PT || gSt.uiLang == LANG_ES) ? "pastor" : "Jo 3:16";
    }
    runSearch();
    gScreen = SCR_SEARCH;
    gDirty = true;
}

static void handleButton(int b) {
    if (!gDbOk) {
        if (b == BTN_MINUS || b == BTN_PLUS || b == BTN_B) gRunning = false;
        return;
    }

    if (gSettingsOpen) {
        if (b == BTN_DOWN) { gSetRow = (gSetRow + 1) % 10; gUi.playCue(false, gSt.pageSound); gDirty = true; }
        else if (b == BTN_UP) { gSetRow = (gSetRow + 9) % 10; gUi.playCue(false, gSt.pageSound); gDirty = true; }
        else if (b == BTN_LEFT) adjustSetting(gSetRow, -1);
        else if (b == BTN_RIGHT || b == BTN_A) adjustSetting(gSetRow, 1);
        else if (b == BTN_B || b == BTN_PLUS) { gSettingsOpen = false; flushStateIfNeeded(true); gUi.playCue(false, gSt.pageSound); gDirty = true; }
        return;
    }

    if (gScreen == SCR_HOME) {
        if (b == BTN_MINUS) { gRunning = false; return; }
        if (b == BTN_PLUS) { gSettingsOpen = true; gUi.playCue(false, gSt.pageSound); gDirty = true; return; }
        if (b == BTN_X) { gHomeFocus = 1; openNavigate(SCR_HOME, 0); return; }
        if (b == BTN_Y) { gHomeFocus = 2; openSearch(SCR_HOME); return; }

        if (b == BTN_RIGHT && gHomeFocus == 0) { gHomeFocus = 1; gUi.playCue(false, gSt.pageSound); gDirty = true; }
        else if (b == BTN_LEFT && gHomeFocus > 0) { gHomeFocus = 0; gUi.playCue(false, gSt.pageSound); gDirty = true; }
        else if (b == BTN_DOWN && gHomeFocus >= 1 && gHomeFocus < 5) { gHomeFocus++; gUi.playCue(false, gSt.pageSound); gDirty = true; }
        else if (b == BTN_UP && gHomeFocus > 1) { gHomeFocus--; gUi.playCue(false, gSt.pageSound); gDirty = true; }
        else if (b == BTN_A) {
            if (gHomeFocus == 0) { gActivePlanDay = 0; gReaderOrigin = SCR_HOME; gScreen = SCR_READER; gUi.playCue(true, gSt.pageSound); gDirty = true; }
            else if (gHomeFocus == 1) openNavigate(SCR_HOME, 0);
            else if (gHomeFocus == 2) openSearch(SCR_HOME);
            else if (gHomeFocus == 3) { gScreen = SCR_BOOKMARKS; gUi.playCue(false, gSt.pageSound); gDirty = true; }
            else if (gHomeFocus == 4) { gScreen = SCR_PLAN; gUi.playCue(false, gSt.pageSound); gDirty = true; }
            else if (gHomeFocus == 5) { gSettingsOpen = true; gUi.playCue(false, gSt.pageSound); gDirty = true; }
        }
        return;
    }

    if (gScreen == SCR_READER) {
        if (b == BTN_B) {
            if (gReaderOrigin == SCR_NAVIGATE) {
                openNavigate(SCR_HOME, 1);  // exact chapter focus restoration!
            } else {
                gActivePlanDay = 0;
                gScreen = gReaderOrigin;
                gDirty = true;
            }
            gUi.playCue(false, gSt.pageSound);
            return;
        }
        if (b == BTN_LEFT) turnReaderPage(-1);
        else if (b == BTN_RIGHT) turnReaderPage(1);
        else if (b == BTN_DOWN) moveReadingGuide(1);
        else if (b == BTN_UP) moveReadingGuide(-1);
        else if (b == BTN_L) {
            int nb = 0, nc = 0, np = 0;
            if (getAdjacentChapter(-1, nb, nc, np)) { gActivePlanChIdx = np; loadChapterIntoReader(nb, nc, 0, false, true); }
        } else if (b == BTN_R) {
            int nb = 0, nc = 0, np = 0;
            if (getAdjacentChapter(1, nb, nc, np)) { gActivePlanChIdx = np; loadChapterIntoReader(nb, nc, 0, false, true); }
        } else if (b == BTN_X) openNavigate(SCR_READER, 0);
        else if (b == BTN_Y) openSearch(SCR_READER);
        else if (b == BTN_PLUS) { gSettingsOpen = true; gUi.playCue(false, gSt.pageSound); gDirty = true; }
        else if (b == BTN_MINUS) {
            // Toggle Collapsible Study Rail <-> Two-Page Spread!
            gSt.layout = (gSt.layout == L_STUDY_RAIL) ? L_TWO_PAGE : L_STUDY_RAIL;
            rebuildReaderPagination(true);
            saveAppState(gSt);
            gUi.playCue(false, gSt.pageSound);
            gDirty = true;
        } else if (b == BTN_ZL) {
            toggleCurrentBookmark();
        } else if (b == BTN_A && gActivePlanDay > 0) {
            // Complete active plan day and return to Plan
            gSt.completedDays.insert(gActivePlanDay);
            saveAppState(gSt);
            gActivePlanDay = 0;
            gScreen = SCR_PLAN;
            gUi.playCue(false, gSt.pageSound);
            gDirty = true;
        }
        return;
    }

    if (gScreen == SCR_NAVIGATE) {
        int startId = (gNavTestament == 0) ? 1 : 40;
        int count = (gNavTestament == 0) ? 39 : 27;
        int rowsPerCol = (gNavTestament == 0) ? 13 : 9;
        const Book& bk = bookById(gNavBookId);

        if (b == BTN_L || b == BTN_R) {
            gNavTestament = 1 - gNavTestament;
            gNavBookId = (gNavTestament == 0) ? 1 : 40;
            gNavChapter = 1;
            gNavChOffset = 0;
            gNavPane = 0;
            gUi.playCue(false, gSt.pageSound);
            gDirty = true;
            return;
        }
        if (b == BTN_ZL && bk.chapters > 45) {
            gNavChOffset = std::max(0, gNavChOffset - 45);
            gNavChapter = gNavChOffset + 1;
            gDirty = true;
            return;
        }
        if (b == BTN_ZR && bk.chapters > 45) {
            if (gNavChOffset + 45 < bk.chapters) {
                gNavChOffset += 45;
                gNavChapter = gNavChOffset + 1;
                gDirty = true;
            }
            return;
        }

        if (gNavPane == 0) {
            int idx = gNavBookId - startId;
            if (b == BTN_DOWN && idx + 1 < count) idx++;
            else if (b == BTN_UP && idx > 0) idx--;
            else if (b == BTN_RIGHT) {
                if (idx + rowsPerCol < count) idx += rowsPerCol;
                else { gNavPane = 1; gNavChapter = std::clamp(gNavChapter, 1, bk.chapters); gDirty = true; return; }
            } else if (b == BTN_LEFT && idx - rowsPerCol >= 0) idx -= rowsPerCol;
            else if (b == BTN_A) { gNavPane = 1; gNavChapter = (gNavBookId == gSt.lastBook) ? gSt.lastChapter : 1; gNavChOffset = ((gNavChapter - 1) / 45) * 45; gDirty = true; return; }
            else if (b == BTN_B) { gScreen = gReturnScreen; gUi.playCue(false, gSt.pageSound); gDirty = true; return; }
            gNavBookId = startId + idx;
            gNavChapter = 1;
            gNavChOffset = 0;
            gUi.playCue(false, gSt.pageSound);
            gDirty = true;
        } else {
            if (b == BTN_RIGHT && gNavChapter < bk.chapters) gNavChapter++;
            else if (b == BTN_LEFT) {
                if ((gNavChapter - gNavChOffset - 1) % 5 == 0) { gNavPane = 0; gDirty = true; return; }
                gNavChapter--;
            } else if (b == BTN_DOWN && gNavChapter + 5 <= bk.chapters) gNavChapter += 5;
            else if (b == BTN_UP && gNavChapter - 5 >= 1) gNavChapter -= 5;
            else if (b == BTN_A) { openReaderFrom(gNavBookId, gNavChapter, 0, SCR_NAVIGATE); return; }
            else if (b == BTN_B) { gNavPane = 0; gDirty = true; return; }
            gNavChOffset = ((gNavChapter - 1) / 45) * 45;
            gUi.playCue(false, gSt.pageSound);
            gDirty = true;
        }
        return;
    }

    if (gScreen == SCR_SEARCH) {
        if (b == BTN_B) { gScreen = gReturnScreen; gUi.playCue(false, gSt.pageSound); gDirty = true; return; }
        if (b == BTN_Y || (b == BTN_A && gSearchFocus == -1)) {
            std::string typed;
            if (gUi.openSwitchKeyboard(uiStr().searchVerse, gSearchQuery, typed)) {
                gSearchQuery = typed;
                gSearchOffset = 0;
                gSearchFocus = 0;
                runSearch();
            }
            return;
        }
        if (b == BTN_L) { gSearchFilter = (gSearchFilter + 4) % 5; gSearchOffset = 0; gSearchFocus = 0; runSearch(); return; }
        if (b == BTN_R) { gSearchFilter = (gSearchFilter + 1) % 5; gSearchOffset = 0; gSearchFocus = 0; runSearch(); return; }
        if (b == BTN_ZR && gSearchOffset + 6 < gSearchRes.total) { gSearchOffset += 6; gSearchFocus = 0; sliceSearchPage(); return; }
        if (b == BTN_ZL && gSearchOffset > 0) { gSearchOffset = std::max(0, gSearchOffset - 6); gSearchFocus = 0; sliceSearchPage(); return; }

        int n = static_cast<int>(gSearchRes.hits.size());
        if (b == BTN_DOWN) {
            if (gSearchFocus < n - 1) { gSearchFocus++; gDirty = true; }
            else if (gSearchOffset + 6 < gSearchRes.total) { gSearchOffset++; sliceSearchPage(); }
        } else if (b == BTN_UP) {
            if (gSearchFocus > 0) { gSearchFocus--; gDirty = true; }
            else if (gSearchOffset > 0) { gSearchOffset--; sliceSearchPage(); }
            else { gSearchFocus = -1; gDirty = true; }
        } else if (b == BTN_A && gSearchFocus >= 0 && gSearchFocus < n) {
            const SearchHit& h = gSearchRes.hits[gSearchFocus];
            openReaderFrom(h.book, h.chapter, h.verse, SCR_SEARCH);
        }
        return;
    }

    if (gScreen == SCR_BOOKMARKS) {
        if (b == BTN_B) { gScreen = SCR_HOME; gUi.playCue(false, gSt.pageSound); gDirty = true; return; }
        if (gSt.bookmarks.empty()) return;
        int vis = std::min(7, static_cast<int>(gSt.bookmarks.size()) - gBmOffset);
        if (b == BTN_DOWN) {
            if (gBmFocus < vis - 1) gBmFocus++;
            else if (gBmOffset + 7 < static_cast<int>(gSt.bookmarks.size())) gBmOffset++;
            gDirty = true;
        } else if (b == BTN_UP) {
            if (gBmFocus > 0) gBmFocus--;
            else if (gBmOffset > 0) gBmOffset--;
            gDirty = true;
        } else if (b == BTN_A) {
            const Bookmark& bm = gSt.bookmarks[gBmOffset + gBmFocus];
            openReaderFrom(bm.book, bm.chapter, bm.verse, SCR_BOOKMARKS);
        } else if (b == BTN_X) {
            gSt.bookmarks.erase(gSt.bookmarks.begin() + gBmOffset + gBmFocus);
            saveAppState(gSt);
            gUi.playCue(false, gSt.pageSound);
            gDirty = true;
        }
        return;
    }

    if (gScreen == SCR_PLAN) {
        if (b == BTN_B) { gScreen = SCR_HOME; gUi.playCue(false, gSt.pageSound); gDirty = true; return; }
        int maxOff = std::max(0, static_cast<int>(gPlan.size()) - 7);
        if (b == BTN_DOWN) {
            if (gPlanFocus < 6) gPlanFocus++;
            else if (gPlanOffset < maxOff) gPlanOffset++;
            gDirty = true;
        } else if (b == BTN_UP) {
            if (gPlanFocus > 0) gPlanFocus--;
            else if (gPlanOffset > 0) gPlanOffset--;
            gDirty = true;
        } else if (b == BTN_R) { gPlanOffset = std::min(maxOff, gPlanOffset + 7); gDirty = true; }
        else if (b == BTN_L) { gPlanOffset = std::max(0, gPlanOffset - 7); gDirty = true; }
        else if (b == BTN_ZR) { gPlanOffset = std::min(maxOff, gPlanOffset + 30); gDirty = true; }
        else if (b == BTN_ZL) { gPlanOffset = std::max(0, gPlanOffset - 30); gDirty = true; }
        else if (b == BTN_Y) {
            int day = gPlan[gPlanOffset + gPlanFocus].day;
            if (gSt.completedDays.count(day)) gSt.completedDays.erase(day);
            else gSt.completedDays.insert(day);
            saveAppState(gSt);
            gUi.playCue(false, gSt.pageSound);
            gDirty = true;
        } else if (b == BTN_X) {
            int nd = nextUnreadPlanDay();
            if (nd > 0) {
                gPlanOffset = std::clamp(nd - 1 - gPlanFocus, 0, maxOff);
                gUi.playCue(false, gSt.pageSound);
                gDirty = true;
            }
        } else if (b == BTN_A) {
            const PlanDay& pd = gPlan[gPlanOffset + gPlanFocus];
            if (!pd.chapters.empty()) {
                openReaderFrom(pd.chapters[0].book, pd.chapters[0].chapter, 0, SCR_PLAN, pd.day, 0);
            }
        }
    }
}

static void handleTouch(int tx, int ty) {
    if (!gDbOk) return;
    if (gSettingsOpen) {
        if (tx < 660) { gSettingsOpen = false; flushStateIfNeeded(true); gDirty = true; return; }
        int row = (ty - 82) / 57;
        if (row >= 0 && row < 10) {
            gSetRow = row;
            adjustSetting(row, 1);
        }
        return;
    }
    if (gScreen == SCR_HOME) {
        if (tx >= 58 && tx <= 638 && ty >= 88 && ty <= 418) {
            gHomeFocus = 0; handleButton(BTN_A); return;
        }
        if (tx >= 716 && tx <= 1222 && ty >= 120 && ty <= 600) {
            int idx = (ty - 120) / 96;
            if (idx >= 0 && idx < 5) { gHomeFocus = idx + 1; handleButton(BTN_A); }
        }
        return;
    }
    if (gScreen == SCR_READER) {
        // Top-right bookmark ribbon tap
        if (tx >= kScreenW - 84 && ty <= 56) { toggleCurrentBookmark(); return; }
        if (tx < 220) { turnReaderPage(-1); return; }
        if (tx > kScreenW - 220) { turnReaderPage(1); return; }
        // Tap middle advances guide
        moveReadingGuide(1);
    }
}

// ------------------------------------------------------------------ main
int main(int, char**) {
    romfsInit();
    if (!gUi.init()) { romfsExit(); return 1; }

    gDbOk = gDb.open(gDbErr);
    if (gDbOk) {
        loadAppState(gSt, gDb);
        gPlan = gDb.buildReadingPlan();
        int nd = nextUnreadPlanDay();
        if (nd > 0) gPlanOffset = ((nd - 1) / 7) * 7;

        gDailyVerse = gDb.getRandomVerse(activeTr().code, armGetSystemTick() ^ 0x2819ULL);
        gChapter = gDb.loadChapter(activeTr().code, gSt.lastBook, gSt.lastChapter);
        int nb = 0, nc = 0, np = 0;
        gHasNextChapter = getAdjacentChapter(1, nb, nc, np);
        if (gHasNextChapter) gNextChapter = gDb.loadChapter(activeTr().code, nb, nc);
        rebuildReaderPagination(false);
    }

    // Smooth Left Analog Stick + D-Pad hold-to-repeat state
    int heldStickDir = -1;   // BTN_LEFT/RIGHT/UP/DOWN or -1
    Uint32 stickNextAt = 0;
    int heldDpadBtn = -1;
    Uint32 dpadNextAt = 0;

    while (gRunning) {
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, 16)) {
            do {
                if (e.type == SDL_QUIT) gRunning = false;
                else if (e.type == SDL_JOYBUTTONDOWN) {
                    int b = e.jbutton.button;
                    handleButton(b);
                    if (b == BTN_LEFT || b == BTN_RIGHT || b == BTN_UP || b == BTN_DOWN) {
                        heldDpadBtn = b;
                        dpadNextAt = SDL_GetTicks() + 300;
                    }
                } else if (e.type == SDL_JOYBUTTONUP) {
                    if (e.jbutton.button == heldDpadBtn) heldDpadBtn = -1;
                } else if (e.type == SDL_FINGERDOWN) {
                    handleTouch(static_cast<int>(e.tfinger.x * kScreenW), static_cast<int>(e.tfinger.y * kScreenH));
                }
            } while (SDL_PollEvent(&e));
        }

        Uint32 now = SDL_GetTicks();

        // D-Pad smooth repeat
        if (heldDpadBtn >= 0 && now >= dpadNextAt) {
            handleButton(heldDpadBtn);
            dpadNextAt = now + 115;
        }

        // Left Analog Stick (dominant cardinal axis with clean deadzone 16000)
        // Reader: Left/Right turns page, Up/Down moves reading guide.
        // All other screens & Settings: Left/Right/Up/Down navigates menus & adjusts values!
        SDL_Joystick* joy = gUi.primaryJoystick();
        if (joy) {
            int ax = SDL_JoystickGetAxis(joy, 0);
            int ay = SDL_JoystickGetAxis(joy, 1);
            int absX = ax < 0 ? -ax : ax;
            int absY = ay < 0 ? -ay : ay;
            int dir = -1;
            const int kDeadzone = 16000;
            if (absX > kDeadzone || absY > kDeadzone) {
                if (absX > absY) dir = (ax < 0) ? BTN_LEFT : BTN_RIGHT;
                else dir = (ay < 0) ? BTN_UP : BTN_DOWN;
            }
            if (dir != heldStickDir) {
                heldStickDir = dir;
                if (dir >= 0) {
                    handleButton(dir);
                    stickNextAt = now + 300;
                }
            } else if (heldStickDir >= 0 && now >= stickNextAt) {
                handleButton(heldStickDir);
                stickNextAt = now + 135;
            }
        }

        flushStateIfNeeded(false);

        if (gDirty) {
            gDirty = false;
            renderAll();
        }
    }

    if (gDbOk) flushStateIfNeeded(true);
    gDb.close();
    gUi.shutdown();
    romfsExit();
    return 0;
}
