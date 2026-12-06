/**
 * prog/bible.cpp — bible [-v version] <book> <chapter>[:<verse>[-[<verse>]]]
 * (2026-12-05, plan2040_ideas IDEAS.md 8.2)
 *
 *   % bible john 3:16
 *   John 3:16  For God so loved the world, as to give his only begotten Son;
 *              that whosoever believeth in him, may not perish, but may have
 *              life everlasting.
 *   % bible jn 3:1-3            a range, verse numbers in front
 *   % bible john 3              the whole chapter
 *   % bible ps 118:42-          from verse 42 to the end of the chapter
 *   % bible -v kjv john 3:16    another version (dra, kjv; the default can, the
 *                               Canisius, or the word in /fram/bible)
 *   % bible joh 3:16            Dutch names too: Johannes 3:16 in the Canisius
 *
 * A lookup program, as Plan 9's dict: the reference as people write it,
 * not a path. The text is a file per verse on the PC, made by tools/bible
 * (TEXT/<version>/<book>/<chapter>/<verse>): a chapter is read verse by
 * verse until one isn't there, so no directory listing is needed. The
 * output is wrapped at 79 columns. At most one pipe buffer (4 KB): a long
 * chapter stops at a whole verse and says where to go on:
 * "(more: bible ps 118:42-)".
 *
 * Books: the full name (john, 1samuel), the usual short form (jn, 1sam),
 * or any beginning that fits only one book (joh); "1 john" with a space
 * too. The names are the familiar ones in every version (tools/bible):
 * the Douay-Rheims' "1 Kings" is 1samuel. Verse numbers are the version's
 * own (dra: the Vulgate's Psalms, "The Lord ruleth me" is ps 22). Dutch
 * names work for every version (johannes, joh, 1kon, apk), and the
 * Canisius shows its own Dutch titles (2026-12-06).
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

#define TEXT     "/n/pc/files"   // where the versions are (later: the board's own flash)
#define VERSION  "can"           // the default: the Canisius (Leon's choice, 2026-12-06)
#define MYVERSION "/fram/bible"  // one word: another default (dra, kjv)
#define WIDTH    79

// Every book has its English names, and Dutch ones for the Canisius
// (2026-12-06; 0: as the English). Both kinds are understood whatever the
// version; the output uses the version's own language.
typedef struct {
    const char *name;            // in the path; typed
    const char *abbr;            // the usual short form; typed
    const char *title;           // in the output
    const char *nl, *nlabbr, *nltitle;   // the Dutch ones (the Canisius' own titles)
    const char *where;           // a book some versions have inside another: where
    const char *where_in;        // those versions
} Book;

static const Book books[] = {
    {"genesis", "gen", "Genesis"}, {"exodus", "ex", "Exodus"}, {"leviticus", "lev", "Leviticus"},
    {"numbers", "num", "Numbers", "numeri", 0, "Numeri"},
    {"deuteronomy", "deut", "Deuteronomy", "deuteronomium", 0, "Deuteronomium"},
    {"joshua", "josh", "Joshua", "jozua", "joz", "Jozua"},
    {"judges", "judg", "Judges", "rechters", "re", "Rechters"},
    {"ruth", "ruth", "Ruth", 0, "rut"}, {"1samuel", "1sam", "1 Samuel"}, {"2samuel", "2sam", "2 Samuel"},
    {"1kings", "1kgs", "1 Kings", "1koningen", "1kon", "1 Koningen"},
    {"2kings", "2kgs", "2 Kings", "2koningen", "2kon", "2 Koningen"},
    {"1chronicles", "1chr", "1 Chronicles", "1kronieken", "1kron", "1 Kronieken"},
    {"2chronicles", "2chr", "2 Chronicles", "2kronieken", "2kron", "2 Kronieken"},
    {"ezra", "ezra", "Ezra"}, {"nehemiah", "neh", "Nehemiah", "nehemia", 0, "Nehemia"},
    {"tobit", "tob", "Tobit"}, {"judith", "jdt", "Judith", "judit", 0, "Judit"},
    {"esther", "esth", "Esther", "ester", "est", "Ester"},
    {"esthergreek", "addesth", "Esther (Greek)", 0, 0, "Ester (Grieks)", "Esther 10:4-16:24", "dra"},
    {"job", "job", "Job"}, {"psalms", "ps", "Psalm", "psalmen"},
    {"proverbs", "prov", "Proverbs", "spreuken", "spr", "Spreuken"},
    {"ecclesiastes", "eccl", "Ecclesiastes", "prediker", "pred", "Prediker"},
    {"song", "song", "Song of Songs", "hooglied", "hgl", "Hooglied"},
    {"wisdom", "wis", "Wisdom", "wijsheid", "wijsh", "Wijsheid"},
    {"sirach", "sir", "Sirach", "jezussirach", 0, "Jezussirach"},
    {"isaiah", "isa", "Isaiah", "jesaja", "jes", "Jesaja"},
    {"jeremiah", "jer", "Jeremiah", "jeremia", 0, "Jeremia"},
    {"lamentations", "lam", "Lamentations", "klaagliederen", "klaagl", "Klaagliederen"},
    {"baruch", "bar", "Baruch"}, {"ezekiel", "ezek", "Ezekiel", "ezechiel", "ez", "Ezechiel"},
    {"daniel", "dan", "Daniel"},
    {"azariah", "azar", "Prayer of Azariah", 0, 0, "Gebed van Azarja", "Daniel 3:24-90", "dra"},
    {"susanna", "sus", "Susanna", 0, 0, 0, "Daniel 13", "dra can"},
    {"bel", "bel", "Bel and the Dragon", 0, 0, "Bel en de draak", "Daniel 14", "dra can"},
    {"hosea", "hos", "Hosea"}, {"joel", "joel", "Joel"}, {"amos", "amos", "Amos", 0, "am"},
    {"obadiah", "obad", "Obadiah", "obadja", "ob", "Obadja"},
    {"jonah", "jonah", "Jonah", "jonas", "jona", "Jonas"}, {"micah", "mic", "Micah", "micha", "mi", "Micha"},
    {"nahum", "nah", "Nahum"}, {"habakkuk", "hab", "Habakkuk", "habakuk", 0, "Habakuk"},
    {"zephaniah", "zeph", "Zephaniah", "sefanja", "sef", "Sefanja"}, {"haggai", "hag", "Haggai"},
    {"zechariah", "zech", "Zechariah", "zacharias", "zach", "Zacharias"},
    {"malachi", "mal", "Malachi", "maleachi", 0, "Maleachi"},
    {"1maccabees", "1macc", "1 Maccabees", "1makkabeeen", "1mak", "1 Makkabeeen"},
    {"2maccabees", "2macc", "2 Maccabees", "2makkabeeen", "2mak", "2 Makkabeeen"},
    // the rest of the KJV's Apocrypha (2026-12-06): not in the Douay-Rheims
    {"1esdras", "1esd", "1 Esdras"}, {"2esdras", "2esd", "2 Esdras"},
    {"manasseh", "prman", "Prayer of Manasseh", 0, 0, "Gebed van Manasse"},
    {"matthew", "mt", "Matthew", "matteus", "mat", "Matteus"}, {"mark", "mk", "Mark", "marcus", "mc", "Marcus"},
    {"luke", "lk", "Luke", "lucas", "lc", "Lucas"}, {"john", "jn", "John", "johannes", "joh", "Johannes"},
    {"acts", "acts", "Acts", "handelingen", "hand", "Handelingen"},
    {"romans", "rom", "Romans", "romeinen", 0, "Romeinen"},
    {"1corinthians", "1cor", "1 Corinthians", "1korintiers", "1kor", "1 Korintiers"},
    {"2corinthians", "2cor", "2 Corinthians", "2korintiers", "2kor", "2 Korintiers"},
    {"galatians", "gal", "Galatians", "galaten", 0, "Galaten"},
    {"ephesians", "eph", "Ephesians", "efesiers", "ef", "Efesiers"},
    {"philippians", "phil", "Philippians", "filippenzen", "fil", "Filippenzen"},
    {"colossians", "col", "Colossians", "kolossenzen", "kol", "Kolossenzen"},
    {"1thessalonians", "1thess", "1 Thessalonians", "1tessalonicenzen", "1tes", "1 Tessalonicenzen"},
    {"2thessalonians", "2thess", "2 Thessalonians", "2tessalonicenzen", "2tes", "2 Tessalonicenzen"},
    {"1timothy", "1tim", "1 Timothy", "1timoteus", 0, "1 Timoteus"},
    {"2timothy", "2tim", "2 Timothy", "2timoteus", 0, "2 Timoteus"},
    {"titus", "titus", "Titus", 0, "tit"}, {"philemon", "phlm", "Philemon", "filemon", "filem", "Filemon"},
    {"hebrews", "heb", "Hebrews", "hebreeen", 0, "Hebreeen"},
    {"james", "jas", "James", "jacobus", "jak", "Jacobus"},
    {"1peter", "1pet", "1 Peter", "1petrus", "1petr", "1 Petrus"},
    {"2peter", "2pet", "2 Peter", "2petrus", "2petr", "2 Petrus"},
    {"1john", "1jn", "1 John", "1johannes", "1joh", "1 Johannes"},
    {"2john", "2jn", "2 John", "2johannes", "2joh", "2 Johannes"},
    {"3john", "3jn", "3 John", "3johannes", "3joh", "3 Johannes"},
    {"jude", "jude", "Jude", "judas", "jud", "Judas"},
    {"revelation", "rev", "Revelation", "apokalyps", "apk", "Apokalyps"},
};
#define NBOOKS ((int)(sizeof(books) / sizeof(books[0])))

static bool dutch;                // the version is Dutch: Dutch titles

static const char *title(const Book *b) { return dutch && b->nltitle ? b->nltitle : b->title; }
static const char *abbr(const Book *b)  { return dutch && b->nlabbr ? b->nlabbr : b->abbr; }
static bool same(const char *w, const char *s) { return s && !strcmp(w, s); }
static bool starts(const char *w, int len, const char *s) { return s && !strncmp(w, s, len); }

// The book a word names, in English or Dutch: its full name, its short
// form, or a beginning that fits only one. 0, with the reason in errstr,
// if none or several.
static const Book *find_book(const char *w)
{
    for (int i = 0; i < NBOOKS; i++) {
        const Book *b = &books[i];
        if (same(w, b->name) || same(w, b->abbr) || same(w, b->nl) || same(w, b->nlabbr)) return b;
    }
    const Book *found = 0;
    int n = 0, len = strlen(w);
    char some[80] = "";
    for (int i = 0; i < NBOOKS; i++) {
        const Book *b = &books[i];
        if (!starts(w, len, b->name) && !starts(w, len, b->nl)) continue;
        found = b;
        if (n++ < 5) {
            int k = strlen(some);
            bool en = starts(w, len, b->name), nl = starts(w, len, b->nl);
            const char *nm = en && nl ? (dutch ? b->nl : b->name) : en ? b->name : b->nl;
            snprintf(some + k, sizeof(some) - k, "%s%s", k ? ", " : "", nm);
        }
    }
    if (n == 1) return found;
    if (n == 0) werrstr("'%s': not a book (genesis, gen, jn, 1john, ...)", w);
    else werrstr("'%s': %s%s?", w, some, n > 5 ? ", ..." : "");
    return 0;
}

// "3", "3:16", "3:16-18", "3:16-": the chapter and the verses (to = 0: to
// the end). False if it isn't one.
static bool parse_ref(const char *s, int *ch, int *from, int *to)
{
    char *e;
    *ch = (int)strtol(s, &e, 10);
    if (e == s || *ch <= 0) return false;
    *from = 1;
    *to = 0;
    if (*e == '\0') return true;
    if (*e != ':') return false;
    s = e + 1;
    *from = (int)strtol(s, &e, 10);
    if (e == s || *from <= 0) return false;
    if (*e == '\0') { *to = *from; return true; }
    if (*e != '-') return false;
    s = e + 1;
    if (*s == '\0') return true;                   // "16-": to the end
    *to = (int)strtol(s, &e, 10);
    return e != s && *e == '\0' && *to >= *from;
}

// One verse's text, without its newline. 0: not there (errstr says why:
// "does not exist" when the verse isn't there, anything else when the PC
// can't be reached).
static int read_verse(const char *version, const Book *b, int ch, int v, char *buf, int len)
{
    char path[64];
    snprintf(path, sizeof(path), "%s/%s/%s/%d/%d", TEXT, version, b->name, ch, v);
    int fd = fs_open(path);
    if (fd < 0) return -1;
    int n = fs_read(fd, buf, len - 1);
    fs_close(fd);
    if (n < 0) return -1;
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) n--;
    buf[n] = '\0';
    return n;
}

static bool missing(void) { return strstr(errstr(), "does not exist") != 0; }

// Is word v in the list "dra can"?
static bool listed(const char *list, const char *v)
{
    int len = strlen(v);
    for (const char *p = list; p && *p; ) {
        if (!strncmp(p, v, len) && (p[len] == ' ' || p[len] == '\0')) return true;
        p = strchr(p, ' ');
        if (p) p++;
    }
    return false;
}

// The default version: the word in /fram/bible if there is one, else VERSION.
static const char *my_version(void)
{
    static char word[16];
    int fd = fs_open(MYVERSION);
    if (fd < 0) return VERSION;
    int n = fs_read(fd, word, sizeof(word) - 1);
    fs_close(fd);
    if (n <= 0) return VERSION;
    word[n] = '\0';
    char *p = word;
    while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
    char *e = p;
    while (*e && *e != ' ' && *e != '\n' && *e != '\r' && *e != '\t') e++;
    *e = '\0';
    return *p ? p : VERSION;
}

// The text's mount (/n/pc) is there: else say how to get it.
static bool text_there(void)
{
    for (int i = 0; i < fs_mount_count(); i++)
        if (!strncmp(TEXT, fs_mount_name(i), strlen(fs_mount_name(i)))) return true;
    werrstr("the Bible is on the PC, %s: import /dev/usb9p /n/pc (and tools/p9pc on the PC)", TEXT);
    return false;
}

// Text wrapped at WIDTH after a prefix; following lines indented as far.
// Bytes written, or -1 if it doesn't fit in room.
static int wrapped(char *out, int room, const char *prefix, const char *text)
{
    int indent = strlen(prefix), n = 0, col = indent;
    if (indent >= room) return -1;
    memcpy(out, prefix, indent);
    n = indent;
    for (const char *p = text; *p;) {
        while (*p == ' ') p++;
        const char *w = p;
        while (*p && *p != ' ') p++;
        int len = (int)(p - w);
        if (len == 0) break;
        bool first = (col == indent);
        if (!first && col + 1 + len > WIDTH) {
            if (n + 1 + indent >= room) return -1;
            out[n++] = '\n';
            memset(out + n, ' ', indent);
            n += indent;
            col = indent;
            first = true;
        }
        if (n + len + 2 >= room) return -1;
        if (!first) { out[n++] = ' '; col++; }
        memcpy(out + n, w, len);
        n += len;
        col += len;
    }
    out[n++] = '\n';
    return n;
}

static int bible_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in; (void)inlen;
    const char *version = 0;
    if (argc >= 2 && !strcmp(argv[0], "-v")) { version = argv[1]; argc -= 2; argv += 2; }
    if (argc < 2 || argc > 3) {
        return prog_usage("bible");
    }
    bool chosen = version != 0;                    // -v: said again in "(more: ...)"
    if (!version) version = my_version();
    dutch = !strcmp(version, "can");
    // "1 john 3:16": a number alone first is part of the book's name.
    char name[24];
    if (argc == 3) snprintf(name, sizeof(name), "%s%s", argv[0], argv[1]);
    else snprintf(name, sizeof(name), "%s", argv[0]);
    for (char *p = name; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 'a' - 'A';
    const Book *b = find_book(name);
    if (!b) return -1;
    const char *ref = argv[argc - 1];
    int ch, from, to;
    if (!parse_ref(ref, &ch, &from, &to)) {
        werrstr("'%s': a chapter, chapter:verse or chapter:verse-verse (3, 3:16, 3:16-18)", ref);
        return -1;
    }

    if (!text_there()) return -1;
    static char text[1024];                        // one verse (the longest are ~600 bytes)
    int r = read_verse(version, b, ch, from, text, sizeof(text));
    if (r < 0) {
        if (!missing()) return -1;                 // the PC can't be reached: its words
        char path[48];
        snprintf(path, sizeof(path), "%s/%s", TEXT, version);
        int size;
        char nm[FS_NAME_MAX];
        if (fs_list(path, 0, nm, sizeof(nm), &size) < 0)
            werrstr("%s%s: no such version in %s", version, chosen || !strcmp(version, VERSION) ? ""
                    : " (the default, in " MYVERSION ")", TEXT);
        else if (snprintf(path, sizeof(path), "%s/%s/%s", TEXT, version, b->name),
                 fs_list(path, 0, nm, sizeof(nm), &size) < 0) {             // no folder: no book
            if (b->where && listed(b->where_in, version))
                werrstr("%s: not in %s (%s there)", title(b), version, b->where);
            else
                werrstr("%s: not in %s", title(b), version);
        } else if (read_verse(version, b, ch, 1, text, sizeof(text)) < 0)
            werrstr("%s %d: no such chapter", title(b), ch);
        else
            werrstr("%s %d:%d: no such verse", title(b), ch, from);
        return -1;
    }

    int n = 0;
    if (to == from) {                              // one verse: the reference in front
        char prefix[32];
        snprintf(prefix, sizeof(prefix), "%s %d:%d  ", title(b), ch, from);
        n = wrapped(out, outlen, prefix, text);
        return n < 0 ? 0 : n;
    }
    n = snprintf(out, outlen, "%s %d\n", title(b), ch);
    int numw = strcmp(b->name, "psalms") ? 2 : 3;  // Psalm 118 has 176 verses
    for (int v = from; to == 0 || v <= to; v++) {
        if (v > from && read_verse(version, b, ch, v, text, sizeof(text)) < 0) {
            if (missing()) break;                  // past the chapter's last verse
            return -1;
        }
        char prefix[8];
        snprintf(prefix, sizeof(prefix), "%*d  ", numw, v);
        // Straight into out, keeping room for a "(more: ...)" line after it;
        // a verse that doesn't fit isn't counted.
        int m = wrapped(out + n, outlen - n - 48, prefix, text);
        if (m < 0) {
            // where to go on, with the -v typed (else it would be the default)
            n += snprintf(out + n, outlen - n, "(more: bible %s%s%s%s %d:%d-", chosen ? "-v " : "",
                          chosen ? version : "", chosen ? " " : "", abbr(b), ch, v);
            if (to) n += snprintf(out + n, outlen - n, "%d", to);
            n += snprintf(out + n, outlen - n, ")\n");
            return n;
        }
        n += m;
    }
    return n;
}

static const program_t prog_bible = {"bible", bible_run, "bible [-v version] <book> <chapter>[:<verse>[-[<verse>]]]\nlook up the Bible (the text is on the PC, /n/pc): bible john 3:16,\nbible jn 3:16-18, bible ps 22 (a chapter), bible ps 118:50- (to its end);\nDutch names too: bible joh 3:16, bible 1kor 13. Versions: can (the\nCanisius, the default), dra (Douay-Rheims), kjv: bible -v kjv ps 23.\nAnother default: echo dra > /fram/bible"};

void prog_bible_register(void)
{
    prog_register(&prog_bible);
}
