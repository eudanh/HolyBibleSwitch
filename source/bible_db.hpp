// Holy Bible for Nintendo Switch — SQLite database, search, reference parser, 365-day plan & persistence
#pragma once
#include "i18n.hpp"
#include "theme.hpp"
#include <set>
#include <string>
#include <vector>

namespace hb {

struct Book {
    int id = 1;
    std::string ptName;
    std::string abbr;
    std::string aliases;
    std::string testament;  // "AT" or "NT"
    int chapters = 1;
};

struct Translation {
    std::string code;
    std::string name;
    std::string shortName;
    std::string langCode;
    std::string langName;
};

struct Verse {
    int verse = 1;
    std::string text;
};

struct Heading {
    int verse = 1;
    std::string title;
};

struct ChapterData {
    int book = 19;
    int chapter = 23;
    std::vector<Heading> headings;
    std::vector<Verse> verses;
};

struct SearchHit {
    int book = 19;
    int chapter = 23;
    int verse = 1;
    std::string text;
};

struct SearchResult {
    int total = 0;
    std::vector<SearchHit> hits;
};

struct ParsedRef {
    bool valid = false;
    int book = 0;
    int chapter = 0;
    int verse = 0;  // 0 = whole chapter
};

struct Bookmark {
    int book = 19;
    int chapter = 23;
    int verse = 1;
    std::string translation;
    std::string excerpt;
};

struct PlanChapterRef {
    int book = 1;
    int chapter = 1;
};

struct PlanDay {
    int day = 1;         // 1..365
    int sectionIdx = 0;  // 0..11
    std::vector<PlanChapterRef> chapters;
};

struct AppState {
    UiLang uiLang = LANG_EN;
    std::string translationCode = "EN_NIV";
    int fontFamily = BFONT_NOTO_SERIF;  // 0..2
    int fontIdx = 2;                    // 0..5
    int chromeIdx = 0;     // 0..2
    int guideStyle = 0;    // 0..6
    int paper = 0;         // 0..3
    int layout = L_TWO_PAGE;
    int spacing = 1;       // 0..2
    bool pageSound = true;
    int lastBook = 19;
    int lastChapter = 23;
    int lastPage = 0;
    std::vector<Bookmark> bookmarks;
    std::set<int> completedDays;
};

std::string normalizeUtf8(const std::string& input);

class BibleDb {
public:
    bool open(std::string& errOut);
    void close();

    const std::vector<Book>& books() const { return books_; }
    const std::vector<Translation>& translations() const { return translations_; }
    int findTranslationIndex(const std::string& code) const;
    std::string defaultTranslationFor(UiLang lang) const;

    ChapterData loadChapter(const std::string& tr, int book, int chapter) const;
    SearchHit getVerse(const std::string& tr, int book, int chapter, int verse) const;
    SearchHit getRandomVerse(const std::string& tr, uint64_t seed) const;
    SearchResult search(const std::string& tr, const std::string& rawQuery, int filterIdx, int limit, int offset) const;
    std::vector<SearchHit> searchAll(const std::string& tr, const std::string& rawQuery, int filterIdx, int maxHits = 2000) const;
    ParsedRef parseReference(const std::string& rawQuery, UiLang lang) const;
    int estimateBookPage(int book, int chapter) const;
    std::vector<PlanDay> buildReadingPlan() const;
    std::string formatPlanLabel(const PlanDay& entry, UiLang lang) const;

private:
    void* db_ = nullptr;  // sqlite3*
    std::vector<Book> books_;
    std::vector<Translation> translations_;
};

UiLang detectSwitchLanguage();
void loadAppState(AppState& st, const BibleDb& db);
void saveAppState(const AppState& st);

}  // namespace hb
