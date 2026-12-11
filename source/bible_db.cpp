// Holy Bible for Nintendo Switch — SQLite switch-ro VFS, search, plan & state persistence
#include "bible_db.hpp"
#include <sqlite3.h>
#include <switch.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <sys/stat.h>

namespace hb {

static const char* kDir = "sdmc:/switch/HolyBible";
static const char* kDbSd = "sdmc:/switch/HolyBible/biblia.sqlite";
static const char* kDbRomfs = "romfs:/biblia.sqlite";
static const char* kStatePath = "sdmc:/switch/HolyBible/state_v2.cfg";

// ------------------------------------------------------------------ UTF-8 accent folding
std::string normalizeUtf8(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    const unsigned char* p = reinterpret_cast<const unsigned char*>(input.data());
    size_t n = input.size();
    for (size_t i = 0; i < n;) {
        unsigned char c = p[i];
        if (c < 0x80) {
            if (std::isalnum(c)) out.push_back(static_cast<char>(std::tolower(c)));
            else if (c == ' ' || c == '\t' || c == '-' || c == ':') out.push_back(c == ':' ? ':' : ' ');
            i++;
        } else if (c == 0xC3 && i + 1 < n) {
            unsigned char d = p[i + 1];
            char mapped = 0;
            if ((d >= 0x80 && d <= 0x85) || (d >= 0xA0 && d <= 0xA5)) mapped = 'a';
            else if (d == 0x87 || d == 0xA7) mapped = 'c';
            else if ((d >= 0x88 && d <= 0x8B) || (d >= 0xA8 && d <= 0xAB)) mapped = 'e';
            else if ((d >= 0x8C && d <= 0x8F) || (d >= 0xAC && d <= 0xAF)) mapped = 'i';
            else if (d == 0x91 || d == 0xB1) mapped = 'n';
            else if ((d >= 0x92 && d <= 0x96) || (d >= 0xB2 && d <= 0xB6)) mapped = 'o';
            else if ((d >= 0x99 && d <= 0x9C) || (d >= 0xB9 && d <= 0xBC)) mapped = 'u';
            else if (d == 0x9F) { out.append("ss"); i += 2; continue; }
            if (mapped) out.push_back(mapped);
            i += 2;
        } else {
            // Skip other multi-byte punctuation/diacritics gracefully
            if ((c & 0xE0) == 0xC0) i += 2;
            else if ((c & 0xF0) == 0xE0) i += 3;
            else if ((c & 0xF8) == 0xF0) i += 4;
            else i += 1;
        }
    }
    // Collapse repeated spaces
    std::string clean;
    clean.reserve(out.size());
    bool prevSpace = true;
    for (char ch : out) {
        if (ch == ' ') {
            if (!prevSpace) { clean.push_back(' '); prevSpace = true; }
        } else {
            clean.push_back(ch);
            prevSpace = false;
        }
    }
    if (!clean.empty() && clean.back() == ' ') clean.pop_back();
    return clean;
}

// Fast zero-allocation UTF-8 accent-folding normalize into stack buffer + substring check
static bool containsNormalized(const char* hay, const std::string& normNeedle) {
    if (!hay || normNeedle.empty()) return false;
    char buf[768];
    size_t out = 0;
    bool prevSpace = true;
    const unsigned char* p = reinterpret_cast<const unsigned char*>(hay);
    while (*p && out + 3 < sizeof(buf)) {
        unsigned char c = *p;
        if (c < 0x80) {
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
                buf[out++] = static_cast<char>((c >= 'A' && c <= 'Z') ? (c + 32) : c);
                prevSpace = false;
            } else if (c == ' ' || c == '\t' || c == '-' || c == ':') {
                if (c == ':') { buf[out++] = ':'; prevSpace = false; }
                else if (!prevSpace) { buf[out++] = ' '; prevSpace = true; }
            }
            p++;
        } else if (c == 0xC3 && p[1]) {
            unsigned char d = p[1];
            char mapped = 0;
            if ((d >= 0x80 && d <= 0x85) || (d >= 0xA0 && d <= 0xA5)) mapped = 'a';
            else if (d == 0x87 || d == 0xA7) mapped = 'c';
            else if ((d >= 0x88 && d <= 0x8B) || (d >= 0xA8 && d <= 0xAB)) mapped = 'e';
            else if ((d >= 0x8C && d <= 0x8F) || (d >= 0xAC && d <= 0xAF)) mapped = 'i';
            else if (d == 0x91 || d == 0xB1) mapped = 'n';
            else if ((d >= 0x92 && d <= 0x96) || (d >= 0xB2 && d <= 0xB6)) mapped = 'o';
            else if ((d >= 0x99 && d <= 0x9C) || (d >= 0xB9 && d <= 0xBC)) mapped = 'u';
            else if (d == 0x9F) { buf[out++] = 's'; buf[out++] = 's'; prevSpace = false; p += 2; continue; }
            if (mapped) { buf[out++] = mapped; prevSpace = false; }
            p += 2;
        } else {
            if ((c & 0xE0) == 0xC0 && p[1]) p += 2;
            else if ((c & 0xF0) == 0xE0 && p[1] && p[2]) p += 3;
            else if ((c & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) p += 4;
            else p += 1;
        }
    }
    buf[out] = '\0';
    return strstr(buf, normNeedle.c_str()) != nullptr;
}

static void sqlNormFunc(sqlite3_context* ctx, int argc, sqlite3_value** argv) {
    if (argc != 1 || sqlite3_value_type(argv[0]) == SQLITE_NULL) {
        sqlite3_result_text(ctx, "", 0, SQLITE_STATIC);
        return;
    }
    const unsigned char* s = sqlite3_value_text(argv[0]);
    std::string res = normalizeUtf8(s ? reinterpret_cast<const char*>(s) : "");
    sqlite3_result_text(ctx, res.c_str(), static_cast<int>(res.size()), SQLITE_TRANSIENT);
}

// ------------------------------------------------------------------ switch-ro VFS
struct SwitchRoFile {
    sqlite3_file base;
    FILE* fp;
    sqlite3_int64 size;
};

static int sroClose(sqlite3_file* f) {
    auto* sf = reinterpret_cast<SwitchRoFile*>(f);
    if (sf->fp) { fclose(sf->fp); sf->fp = nullptr; }
    return SQLITE_OK;
}
static int sroRead(sqlite3_file* f, void* buf, int amt, sqlite3_int64 ofst) {
    auto* sf = reinterpret_cast<SwitchRoFile*>(f);
    if (!sf->fp || ofst < 0) return SQLITE_IOERR_READ;
    if (fseeko(sf->fp, static_cast<off_t>(ofst), SEEK_SET) != 0) return SQLITE_IOERR_READ;
    size_t got = fread(buf, 1, static_cast<size_t>(amt), sf->fp);
    if (static_cast<int>(got) == amt) return SQLITE_OK;
    if (got < static_cast<size_t>(amt)) {
        memset(static_cast<char*>(buf) + got, 0, static_cast<size_t>(amt) - got);
        return SQLITE_IOERR_SHORT_READ;
    }
    return SQLITE_IOERR_READ;
}
static int sroWrite(sqlite3_file*, const void*, int, sqlite3_int64) { return SQLITE_READONLY; }
static int sroTruncate(sqlite3_file*, sqlite3_int64) { return SQLITE_READONLY; }
static int sroSync(sqlite3_file*, int) { return SQLITE_OK; }
static int sroFileSize(sqlite3_file* f, sqlite3_int64* out) {
    *out = reinterpret_cast<SwitchRoFile*>(f)->size;
    return SQLITE_OK;
}
static int sroLock(sqlite3_file*, int) { return SQLITE_OK; }
static int sroUnlock(sqlite3_file*, int) { return SQLITE_OK; }
static int sroCheckReservedLock(sqlite3_file*, int* out) { *out = 0; return SQLITE_OK; }
static int sroFileControl(sqlite3_file*, int, void*) { return SQLITE_NOTFOUND; }
static int sroSectorSize(sqlite3_file*) { return 4096; }
static int sroDeviceChar(sqlite3_file*) { return SQLITE_IOCAP_IMMUTABLE; }

static const sqlite3_io_methods kSwitchRoMethods = {
    1, sroClose, sroRead, sroWrite, sroTruncate, sroSync, sroFileSize,
    sroLock, sroUnlock, sroCheckReservedLock, sroFileControl, sroSectorSize, sroDeviceChar,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr
};

static int sroVfsOpen(sqlite3_vfs*, const char* zName, sqlite3_file* f, int, int* pOutFlags) {
    auto* sf = reinterpret_cast<SwitchRoFile*>(f);
    sf->base.pMethods = nullptr;
    sf->fp = nullptr;
    sf->size = 0;
    if (!zName || !*zName) return SQLITE_CANTOPEN;
    FILE* fp = fopen(zName, "rb");
    if (!fp) return SQLITE_CANTOPEN;
    if (fseeko(fp, 0, SEEK_END) != 0) { fclose(fp); return SQLITE_CANTOPEN; }
    off_t sz = ftello(fp);
    if (sz < 0) { fclose(fp); return SQLITE_CANTOPEN; }
    fseeko(fp, 0, SEEK_SET);
    sf->base.pMethods = &kSwitchRoMethods;
    sf->fp = fp;
    sf->size = static_cast<sqlite3_int64>(sz);
    if (pOutFlags) *pOutFlags = SQLITE_OPEN_READONLY;
    return SQLITE_OK;
}
static int sroVfsDelete(sqlite3_vfs*, const char*, int) { return SQLITE_READONLY; }
static int sroVfsAccess(sqlite3_vfs*, const char* zName, int flags, int* pResOut) {
    if (flags == SQLITE_ACCESS_READWRITE) { *pResOut = 0; return SQLITE_OK; }
    FILE* fp = zName ? fopen(zName, "rb") : nullptr;
    if (fp) { fclose(fp); *pResOut = 1; } else { *pResOut = 0; }
    return SQLITE_OK;
}
static int sroVfsFullPathname(sqlite3_vfs*, const char* zName, int nOut, char* zOut) {
    snprintf(zOut, static_cast<size_t>(nOut), "%s", zName ? zName : "");
    return SQLITE_OK;
}
static int sroVfsRandomness(sqlite3_vfs*, int nByte, char* zOut) {
    memset(zOut, 0x5A, static_cast<size_t>(nByte));
    return nByte;
}
static int sroVfsSleep(sqlite3_vfs*, int) { return 0; }
static int sroVfsCurrentTime(sqlite3_vfs*, double* pOut) { *pOut = 2460000.0; return SQLITE_OK; }

static void registerSwitchRoVfs() {
    static bool registered = false;
    if (registered) return;
    registered = true;
    static sqlite3_vfs vfs = {
        1, static_cast<int>(sizeof(SwitchRoFile)), 512, nullptr, "switch-ro", nullptr,
        sroVfsOpen, sroVfsDelete, sroVfsAccess, sroVfsFullPathname,
        nullptr, nullptr, nullptr, nullptr, sroVfsRandomness, sroVfsSleep, sroVfsCurrentTime,
        nullptr, nullptr, nullptr, nullptr, nullptr
    };
    sqlite3_vfs_register(&vfs, 0);
}

static std::string colStr(sqlite3_stmt* st, int idx) {
    const unsigned char* t = sqlite3_column_text(st, idx);
    return t ? reinterpret_cast<const char*>(t) : "";
}

// ------------------------------------------------------------------ BibleDb
bool BibleDb::open(std::string& errOut) {
    registerSwitchRoVfs();
    FILE* probe = fopen(kDbSd, "rb");
    const char* path = kDbRomfs;
    if (probe) { fclose(probe); path = kDbSd; }

    sqlite3* db = nullptr;
    int rc = sqlite3_open_v2(path, &db, SQLITE_OPEN_READONLY, "switch-ro");
    if (rc != SQLITE_OK) {
        errOut = std::string(path) + " (rc=" + std::to_string(rc) + "): " + (db ? sqlite3_errmsg(db) : "null");
        if (db) sqlite3_close(db);
        return false;
    }
    db_ = db;
    sqlite3_exec(db, "PRAGMA cache_size = -8192;", nullptr, nullptr, nullptr);
    sqlite3_create_function(db, "norm", 1, SQLITE_UTF8 | SQLITE_DETERMINISTIC, nullptr, sqlNormFunc, nullptr, nullptr);

    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT code,name,short_name,language_code,language_name FROM translations ORDER BY sort_order", -1, &st, nullptr) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            translations_.push_back({colStr(st, 0), colStr(st, 1), colStr(st, 2), colStr(st, 3), colStr(st, 4)});
        }
        sqlite3_finalize(st);
    } else if (sqlite3_prepare_v2(db, "SELECT code,name,short_name,language_code FROM translations ORDER BY sort_order", -1, &st, nullptr) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            translations_.push_back({colStr(st, 0), colStr(st, 1), colStr(st, 2), colStr(st, 3), colStr(st, 3)});
        }
        sqlite3_finalize(st);
    }

    if (sqlite3_prepare_v2(db, "SELECT id,name,abbr,aliases,testament,chapters FROM books ORDER BY id", -1, &st, nullptr) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            books_.push_back({sqlite3_column_int(st, 0), colStr(st, 1), colStr(st, 2), colStr(st, 3), colStr(st, 4), sqlite3_column_int(st, 5)});
        }
        sqlite3_finalize(st);
    } else if (sqlite3_prepare_v2(db, "SELECT id,name,abbr,testament,chapters FROM books ORDER BY id", -1, &st, nullptr) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            books_.push_back({sqlite3_column_int(st, 0), colStr(st, 1), colStr(st, 2), "", colStr(st, 3), sqlite3_column_int(st, 4)});
        }
        sqlite3_finalize(st);
    }

    if (translations_.empty() || books_.size() != 66) {
        errOut = "Invalid DB schema (translations=" + std::to_string(translations_.size()) + ", books=" + std::to_string(books_.size()) + ")";
        return false;
    }
    return true;
}

void BibleDb::close() {
    if (db_) {
        sqlite3_close(static_cast<sqlite3*>(db_));
        db_ = nullptr;
    }
}

int BibleDb::findTranslationIndex(const std::string& code) const {
    for (size_t i = 0; i < translations_.size(); i++) {
        if (translations_[i].code == code) return static_cast<int>(i);
    }
    return 0;
}

std::string BibleDb::defaultTranslationFor(UiLang lang) const {
    const char* want = "EN_NIV";
    switch (lang) {
        case LANG_PT: want = "NVI"; break;
        case LANG_EN: want = "EN_NIV"; break;
        case LANG_ES: want = "ES_RVR60"; break;
        case LANG_FR: want = "FR_APEE"; break;
        case LANG_DE: want = "DE_SCH51"; break;
        case LANG_IT: want = "IT_IRB"; break;
        default: want = "EN_NIV"; break;
    }
    for (const auto& t : translations_) {
        if (t.code == want) return t.code;
    }
    return translations_.empty() ? "NVI" : translations_[0].code;
}

ChapterData BibleDb::loadChapter(const std::string& tr, int book, int chapter) const {
    ChapterData out;
    out.book = book;
    out.chapter = chapter;
    auto* db = static_cast<sqlite3*>(db_);
    if (!db) return out;

    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT verse,title FROM headings WHERE translation=? AND book=? AND chapter=? ORDER BY verse", -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, tr.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(st, 2, book);
        sqlite3_bind_int(st, 3, chapter);
        while (sqlite3_step(st) == SQLITE_ROW) {
            out.headings.push_back({sqlite3_column_int(st, 0), colStr(st, 1)});
        }
        sqlite3_finalize(st);
    }
    if (sqlite3_prepare_v2(db, "SELECT verse,text FROM verses WHERE translation=? AND book=? AND chapter=? ORDER BY verse", -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, tr.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(st, 2, book);
        sqlite3_bind_int(st, 3, chapter);
        while (sqlite3_step(st) == SQLITE_ROW) {
            out.verses.push_back({sqlite3_column_int(st, 0), colStr(st, 1)});
        }
        sqlite3_finalize(st);
    }
    return out;
}

SearchHit BibleDb::getVerse(const std::string& tr, int book, int chapter, int verse) const {
    SearchHit out{book, chapter, verse, ""};
    auto* db = static_cast<sqlite3*>(db_);
    if (!db) return out;
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT text FROM verses WHERE translation=? AND book=? AND chapter=? AND verse=?", -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, tr.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(st, 2, book);
        sqlite3_bind_int(st, 3, chapter);
        sqlite3_bind_int(st, 4, verse);
        if (sqlite3_step(st) == SQLITE_ROW) out.text = colStr(st, 0);
        sqlite3_finalize(st);
    }
    return out;
}

SearchHit BibleDb::getRandomVerse(const std::string& tr, uint64_t seed) const {
    SearchHit out{19, 119, 105, ""};
    auto* db = static_cast<sqlite3*>(db_);
    if (!db) return out;
    const char* where =
        "WHERE translation=? AND book IN (19,20,23,24,40,42,43,45,46,49,50,51,58,59,60,62) "
        "AND LENGTH(text) BETWEEN 45 AND 195";
    int total = 0;
    sqlite3_stmt* st = nullptr;
    std::string countSql = std::string("SELECT COUNT(*) FROM verses ") + where;
    if (sqlite3_prepare_v2(db, countSql.c_str(), -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, tr.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(st) == SQLITE_ROW) total = sqlite3_column_int(st, 0);
        sqlite3_finalize(st);
    }
    if (total <= 0) return getVerse(tr, 19, 23, 1);

    uint64_t h = seed * 0x9e3779b97f4a7c15ULL;
    h ^= h >> 30;
    h *= 0xbf58476d1ce4e5b9ULL;
    h ^= h >> 27;
    int offset = static_cast<int>(h % static_cast<uint64_t>(total));

    std::string pickSql = std::string("SELECT book,chapter,verse,text FROM verses ") + where + " LIMIT 1 OFFSET ?";
    if (sqlite3_prepare_v2(db, pickSql.c_str(), -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, tr.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(st, 2, offset);
        if (sqlite3_step(st) == SQLITE_ROW) {
            out.book = sqlite3_column_int(st, 0);
            out.chapter = sqlite3_column_int(st, 1);
            out.verse = sqlite3_column_int(st, 2);
            out.text = colStr(st, 3);
        }
        sqlite3_finalize(st);
    }
    return out;
}

std::vector<SearchHit> BibleDb::searchAll(const std::string& tr, const std::string& rawQuery, int filterIdx, int maxHits) const {
    std::vector<SearchHit> hits;
    auto* db = static_cast<sqlite3*>(db_);
    if (!db) return hits;
    std::string norm = normalizeUtf8(rawQuery);
    if (norm.size() < 2) return hits;

    std::string sql = "SELECT book,chapter,verse,text FROM verses WHERE translation=?";
    if (filterIdx == 1) sql += " AND book BETWEEN 1 AND 39";
    else if (filterIdx == 2) sql += " AND book BETWEEN 40 AND 66";
    else if (filterIdx == 3) sql += " AND book = 19";
    else if (filterIdx == 4) sql += " AND book BETWEEN 40 AND 43";

    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, tr.c_str(), -1, SQLITE_TRANSIENT);
        while (sqlite3_step(st) == SQLITE_ROW) {
            const unsigned char* txt = sqlite3_column_text(st, 3);
            if (txt && containsNormalized(reinterpret_cast<const char*>(txt), norm)) {
                hits.push_back({sqlite3_column_int(st, 0), sqlite3_column_int(st, 1),
                                sqlite3_column_int(st, 2), reinterpret_cast<const char*>(txt)});
                if (static_cast<int>(hits.size()) >= maxHits) break;
            }
        }
        sqlite3_finalize(st);
    }
    return hits;
}

SearchResult BibleDb::search(const std::string& tr, const std::string& rawQuery, int filterIdx, int limit, int offset) const {
    SearchResult res;
    auto all = searchAll(tr, rawQuery, filterIdx, 2000);
    res.total = static_cast<int>(all.size());
    for (int i = offset; i < res.total && static_cast<int>(res.hits.size()) < limit; i++) {
        res.hits.push_back(std::move(all[i]));
    }
    return res;
}

ParsedRef BibleDb::parseReference(const std::string& rawQuery, UiLang lang) const {
    ParsedRef out;
    std::string q = normalizeUtf8(rawQuery);
    if (q.size() < 3) return out;

    // Split trailing chapter[:verse]
    size_t sp = q.rfind(' ');
    if (sp == std::string::npos || sp == 0) return out;
    std::string bookPart = q.substr(0, sp);
    std::string numPart = q.substr(sp + 1);

    auto parsePos = [](const std::string& s) -> int {
        if (s.empty()) return 0;
        char* end = nullptr;
        long v = std::strtol(s.c_str(), &end, 10);
        return (end && *end == '\0' && v > 0 && v < 1000) ? static_cast<int>(v) : 0;
    };
    int ch = 0, vs = 0;
    size_t colon = numPart.find(':');
    if (colon == std::string::npos) {
        ch = parsePos(numPart);
    } else {
        ch = parsePos(numPart.substr(0, colon));
        vs = parsePos(numPart.substr(colon + 1));
    }
    if (ch < 1) return out;

    // Remove spaces in bookPart for matching ("1 co" -> "1co")
    std::string compact;
    for (char c : bookPart) if (c != ' ') compact.push_back(c);

    for (const auto& b : books_) {
        std::string loc = normalizeUtf8(localizedBookName(b.id, b.ptName, lang));
        std::string locCompact;
        for (char c : loc) if (c != ' ') locCompact.push_back(c);

        std::string ptNorm = normalizeUtf8(b.ptName);
        std::string ptCompact;
        for (char c : ptNorm) if (c != ' ') ptCompact.push_back(c);

        bool matched = (compact == locCompact || compact == ptCompact ||
                        compact == normalizeUtf8(b.abbr) ||
                        (compact.size() >= 2 && locCompact.rfind(compact, 0) == 0));
        if (!matched && !b.aliases.empty()) {
            std::stringstream ss(b.aliases);
            std::string tok;
            while (std::getline(ss, tok, ',')) {
                if (normalizeUtf8(tok) == compact) { matched = true; break; }
            }
        }
        if (matched && ch <= b.chapters) {
            out.valid = true;
            out.book = b.id;
            out.chapter = ch;
            out.verse = std::max(0, vs);
            return out;
        }
    }
    return out;
}

int BibleDb::estimateBookPage(int book, int chapter) const {
    int total = 1;
    for (const auto& b : books_) {
        if (b.id < book) total += b.chapters;
        else if (b.id == book) { total += std::max(0, chapter - 1); break; }
    }
    return total;
}

std::vector<PlanDay> BibleDb::buildReadingPlan() const {
    static const int kSecRange[12][2] = {
        {1,1},{2,5},{6,8},{9,10},{11,17},{18,22},{23,27},{28,39},{40,43},{44,44},{45,57},{58,66}
    };
    struct Bucket { int secIdx; std::vector<PlanChapterRef> chs; int days; double rem; };
    std::vector<Bucket> buckets;
    int totalChapters = 0;
    for (int s = 0; s < 12; s++) {
        Bucket bk{s, {}, 1, 0.0};
        for (const auto& b : books_) {
            if (b.id >= kSecRange[s][0] && b.id <= kSecRange[s][1]) {
                for (int c = 1; c <= b.chapters; c++) bk.chs.push_back({b.id, c});
            }
        }
        if (!bk.chs.empty()) {
            totalChapters += static_cast<int>(bk.chs.size());
            buckets.push_back(std::move(bk));
        }
    }
    if (buckets.empty()) return {};

    int sumDays = 0;
    for (auto& bk : buckets) {
        double exact = (static_cast<double>(bk.chs.size()) / totalChapters) * 365.0;
        bk.days = std::max(1, static_cast<int>(exact));
        bk.rem = exact - bk.days;
        sumDays += bk.days;
    }
    while (sumDays < 365) {
        int best = 0;
        for (size_t i = 1; i < buckets.size(); i++) if (buckets[i].rem > buckets[best].rem) best = static_cast<int>(i);
        buckets[best].days++;
        buckets[best].rem = -1.0;
        sumDays++;
    }
    while (sumDays > 365) {
        int best = -1;
        for (size_t i = 0; i < buckets.size(); i++) {
            if (buckets[i].days > 1 && (best < 0 || buckets[i].rem < buckets[best].rem)) best = static_cast<int>(i);
        }
        if (best < 0) break;
        buckets[best].days--;
        sumDays--;
    }

    std::vector<PlanDay> plan;
    plan.reserve(365);
    int dayNum = 1;
    for (const auto& bk : buckets) {
        int S = static_cast<int>(bk.chs.size());
        int D = bk.days;
        for (int i = 0; i < D; i++) {
            int start = (i * S) / D;
            int end = ((i + 1) * S) / D;
            PlanDay pd;
            pd.day = dayNum++;
            pd.sectionIdx = bk.secIdx;
            if (end > start) {
                for (int k = start; k < end; k++) pd.chapters.push_back(bk.chs[k]);
            } else {
                pd.chapters.push_back(bk.chs[std::min(S - 1, start)]);
            }
            plan.push_back(std::move(pd));
        }
    }
    return plan;
}

std::string BibleDb::formatPlanLabel(const PlanDay& entry, UiLang lang) const {
    struct Range { int book; int s; int e; };
    std::vector<Range> ranges;
    for (const auto& c : entry.chapters) {
        if (!ranges.empty() && ranges.back().book == c.book && c.chapter == ranges.back().e + 1) {
            ranges.back().e = c.chapter;
        } else {
            ranges.push_back({c.book, c.chapter, c.chapter});
        }
    }
    std::string out;
    for (size_t i = 0; i < ranges.size(); i++) {
        if (i > 0) out += " · ";
        int bid = ranges[i].book;
        std::string bname = (bid >= 1 && bid <= static_cast<int>(books_.size()))
            ? localizedBookName(bid, books_[bid - 1].ptName, lang)
            : ("Book " + std::to_string(bid));
        out += bname + " " + std::to_string(ranges[i].s);
        if (ranges[i].e > ranges[i].s) out += "–" + std::to_string(ranges[i].e);
    }
    return out;
}

// ------------------------------------------------------------------ system language & persistence
UiLang detectSwitchLanguage() {
    UiLang out = LANG_EN;
    if (R_SUCCEEDED(setInitialize())) {
        u64 code = 0;
        if (R_SUCCEEDED(setGetSystemLanguage(&code))) {
            const char* c = reinterpret_cast<const char*>(&code);
            if (c[0] == 'p' && c[1] == 't') out = LANG_PT;
            else if (c[0] == 'e' && c[1] == 's') out = LANG_ES;
            else if (c[0] == 'f' && c[1] == 'r') out = LANG_FR;
            else if (c[0] == 'd' && c[1] == 'e') out = LANG_DE;
            else if (c[0] == 'i' && c[1] == 't') out = LANG_IT;
            else out = LANG_EN;
        }
        setExit();
    }
    return out;
}

void saveAppState(const AppState& st) {
    mkdir("sdmc:/switch", 0777);
    mkdir(kDir, 0777);
    FILE* f = fopen(kStatePath, "w");
    if (!f) return;
    fprintf(f, "uiLang=%d\n", static_cast<int>(st.uiLang));
    fprintf(f, "translation=%s\n", st.translationCode.c_str());
    fprintf(f, "fontFamily=%d\nfont=%d\nchrome=%d\nguide=%d\npaper=%d\nlayout=%d\nspacing=%d\nsound=%d\n",
            st.fontFamily, st.fontIdx, st.chromeIdx, st.guideStyle, st.paper, st.layout, st.spacing, st.pageSound ? 1 : 0);
    fprintf(f, "book=%d\nchapter=%d\npage=%d\n", st.lastBook, st.lastChapter, st.lastPage);
    if (!st.completedDays.empty()) {
        fprintf(f, "plan=");
        bool first = true;
        for (int d : st.completedDays) {
            fprintf(f, "%s%d", first ? "" : ",", d);
            first = false;
        }
        fprintf(f, "\n");
    }
    for (const auto& bm : st.bookmarks) {
        std::string cleanEx = bm.excerpt;
        for (char& ch : cleanEx) if (ch == '\n' || ch == '\r' || ch == '|') ch = ' ';
        if (cleanEx.size() > 140) cleanEx.resize(140);
        fprintf(f, "bm=%d|%d|%d|%s|%s\n", bm.book, bm.chapter, bm.verse, bm.translation.c_str(), cleanEx.c_str());
    }
    fflush(f);
    fclose(f);
}

void loadAppState(AppState& st, const BibleDb& db) {
    st.uiLang = detectSwitchLanguage();
    st.translationCode = db.defaultTranslationFor(st.uiLang);

    FILE* f = fopen(kStatePath, "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char* k = line;
        const char* v = eq + 1;
        if (!strcmp(k, "uiLang")) st.uiLang = static_cast<UiLang>(std::clamp(atoi(v), 0, LANG_COUNT - 1));
        else if (!strcmp(k, "translation") && *v) st.translationCode = v;
        else if (!strcmp(k, "fontFamily")) st.fontFamily = std::clamp(atoi(v), 0, BFONT_COUNT - 1);
        else if (!strcmp(k, "font")) st.fontIdx = std::clamp(atoi(v), 0, 5);
        else if (!strcmp(k, "chrome")) st.chromeIdx = std::clamp(atoi(v), 0, 2);
        else if (!strcmp(k, "guide")) st.guideStyle = std::clamp(atoi(v), 0, G_COUNT - 1);
        else if (!strcmp(k, "paper")) st.paper = std::clamp(atoi(v), 0, 3);
        else if (!strcmp(k, "layout")) st.layout = std::clamp(atoi(v), 0, L_COUNT - 1);
        else if (!strcmp(k, "spacing")) st.spacing = std::clamp(atoi(v), 0, 2);
        else if (!strcmp(k, "sound")) st.pageSound = atoi(v) != 0;
        else if (!strcmp(k, "book")) st.lastBook = std::clamp(atoi(v), 1, 66);
        else if (!strcmp(k, "chapter")) st.lastChapter = std::max(1, atoi(v));
        else if (!strcmp(k, "page")) st.lastPage = std::max(0, atoi(v));
        else if (!strcmp(k, "plan")) {
            std::stringstream ss(v);
            std::string tok;
            while (std::getline(ss, tok, ',')) {
                int d = atoi(tok.c_str());
                if (d >= 1 && d <= 365) st.completedDays.insert(d);
            }
        } else if (!strcmp(k, "bm")) {
            std::stringstream ss(v);
            std::string bS, cS, vS, trS, exS;
            if (std::getline(ss, bS, '|') && std::getline(ss, cS, '|') &&
                std::getline(ss, vS, '|') && std::getline(ss, trS, '|')) {
                std::getline(ss, exS);
                Bookmark bm{std::clamp(atoi(bS.c_str()), 1, 66), std::max(1, atoi(cS.c_str())),
                            std::max(1, atoi(vS.c_str())), trS, exS};
                if (st.bookmarks.size() < 120) st.bookmarks.push_back(std::move(bm));
            }
        }
    }
    fclose(f);
}

}  // namespace hb
