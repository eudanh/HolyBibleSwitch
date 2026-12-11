#!/usr/bin/env python3
"""Build a rich 24-translation Evangelical Bible DB (with headings) for Switch romfs."""
import sqlite3, sys, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(ROOT), "BibliaPS5/data/biblia.sqlite")
OUT = os.path.join(ROOT, "romfs/biblia.sqlite")
KEEP = [
    # 13 Portuguese Evangelical translations
    "NVI", "ACF", "ARA", "ARC", "NAA", "A21", "AA", "NTLH", "VFL", "NVT", "KJA", "BLIVRE", "ONBV",
    # 7 English Evangelical translations
    "EN_NIV", "EN_ESV", "EN_KJV", "EN_NKJV", "EN_NASB", "EN_NLT", "EN_CSB",
    # Spanish, French, German, Italian
    "ES_RVR60", "FR_APEE", "DE_SCH51", "IT_IRB",
]
os.makedirs(os.path.dirname(OUT), exist_ok=True)
if os.path.exists(OUT): os.remove(OUT)
src = sqlite3.connect(SRC)
dst = sqlite3.connect(OUT)
dst.executescript("""
CREATE TABLE translations (
    code TEXT PRIMARY KEY,
    name TEXT NOT NULL,
    short_name TEXT NOT NULL,
    language_code TEXT NOT NULL,
    language_name TEXT NOT NULL,
    sort_order INTEGER NOT NULL
);
CREATE TABLE books (
    id INTEGER PRIMARY KEY,
    name TEXT NOT NULL,
    abbr TEXT NOT NULL,
    aliases TEXT NOT NULL,
    testament TEXT NOT NULL,
    chapters INTEGER NOT NULL
);
CREATE TABLE verses (
    translation TEXT NOT NULL,
    book INTEGER NOT NULL,
    chapter INTEGER NOT NULL,
    verse INTEGER NOT NULL,
    text TEXT NOT NULL,
    PRIMARY KEY (translation, book, chapter, verse)
) WITHOUT ROWID;
CREATE TABLE headings (
    translation TEXT NOT NULL,
    book INTEGER NOT NULL,
    chapter INTEGER NOT NULL,
    verse INTEGER NOT NULL,
    title TEXT NOT NULL,
    PRIMARY KEY (translation, book, chapter, verse)
) WITHOUT ROWID;
""")
kept = []
for i, code in enumerate(KEEP):
    r = src.execute("SELECT code,name,short_name,language_code,language_name FROM translations WHERE code=?", (code,)).fetchone()
    if r:
        dst.execute("INSERT INTO translations VALUES (?,?,?,?,?,?)", (*r, i))
        kept.append(code)
for r in src.execute("SELECT id,name,abbr,aliases,testament,chapters FROM books ORDER BY id"):
    dst.execute("INSERT INTO books VALUES (?,?,?,?,?,?)", r)
q = ",".join("?" * len(kept))
for r in src.execute(f"SELECT translation,book,chapter,verse,text FROM verses WHERE translation IN ({q})", kept):
    dst.execute("INSERT INTO verses VALUES (?,?,?,?,?)", r)
for r in src.execute(f"SELECT translation,book,chapter,verse,title FROM headings WHERE translation IN ({q})", kept):
    dst.execute("INSERT INTO headings VALUES (?,?,?,?,?)", r)
dst.commit()
dst.execute("VACUUM")
dst.close()
print(f"OK {OUT}: {len(kept)} translations, {os.path.getsize(OUT)/1048576:.1f} MiB")
