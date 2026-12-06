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
 *   % bible -v kjv john 3:16    another version (default: dra; kjv since 2026-12-06)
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
 * own (dra: the Vulgate's Psalms, "The Lord ruleth me" is ps 22).
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

#define TEXT     "/n/pc/files"   // where the versions are (later: the board's own flash)
#define VERSION  "dra"           // the Douay-Rheims, 1899 American edition
#define WIDTH    79

typedef struct {
    const char *name;            // in the path
    const char *abbr;            // the usual short form
    const char *title;           // in the output
    const char *in_dra;          // a book the Douay-Rheims has inside another: where
} Book;

static const Book books[] = {
    {"genesis", "gen", "Genesis"}, {"exodus", "ex", "Exodus"}, {"leviticus", "lev", "Leviticus"},
    {"numbers", "num", "Numbers"}, {"deuteronomy", "deut", "Deuteronomy"}, {"joshua", "josh", "Joshua"},
    {"judges", "judg", "Judges"}, {"ruth", "ruth", "Ruth"}, {"1samuel", "1sam", "1 Samuel"},
    {"2samuel", "2sam", "2 Samuel"}, {"1kings", "1kgs", "1 Kings"}, {"2kings", "2kgs", "2 Kings"},
    {"1chronicles", "1chr", "1 Chronicles"}, {"2chronicles", "2chr", "2 Chronicles"},
    {"ezra", "ezra", "Ezra"}, {"nehemiah", "neh", "Nehemiah"}, {"tobit", "tob", "Tobit"},
    {"judith", "jdt", "Judith"}, {"esther", "esth", "Esther"},
    {"esthergreek", "addesth", "Esther (Greek)", "Esther 10:4-16:24"}, {"job", "job", "Job"},
    {"psalms", "ps", "Psalm"}, {"proverbs", "prov", "Proverbs"}, {"ecclesiastes", "eccl", "Ecclesiastes"},
    {"song", "song", "Song of Songs"}, {"wisdom", "wis", "Wisdom"}, {"sirach", "sir", "Sirach"},
    {"isaiah", "isa", "Isaiah"}, {"jeremiah", "jer", "Jeremiah"}, {"lamentations", "lam", "Lamentations"},
    {"baruch", "bar", "Baruch"}, {"ezekiel", "ezek", "Ezekiel"}, {"daniel", "dan", "Daniel"},
    {"azariah", "azar", "Prayer of Azariah", "Daniel 3:24-90"}, {"susanna", "sus", "Susanna", "Daniel 13"},
    {"bel", "bel", "Bel and the Dragon", "Daniel 14"},
    {"hosea", "hos", "Hosea"}, {"joel", "joel", "Joel"}, {"amos", "amos", "Amos"},
    {"obadiah", "obad", "Obadiah"}, {"jonah", "jonah", "Jonah"}, {"micah", "mic", "Micah"},
    {"nahum", "nah", "Nahum"}, {"habakkuk", "hab", "Habakkuk"}, {"zephaniah", "zeph", "Zephaniah"},
    {"haggai", "hag", "Haggai"}, {"zechariah", "zech", "Zechariah"}, {"malachi", "mal", "Malachi"},
    {"1maccabees", "1macc", "1 Maccabees"}, {"2maccabees", "2macc", "2 Maccabees"},
    // the rest of the KJV's Apocrypha (2026-12-06): not in the Douay-Rheims
    {"1esdras", "1esd", "1 Esdras"}, {"2esdras", "2esd", "2 Esdras"},
    {"manasseh", "prman", "Prayer of Manasseh"},
    {"matthew", "mt", "Matthew"}, {"mark", "mk", "Mark"}, {"luke", "lk", "Luke"}, {"john", "jn", "John"},
    {"acts", "acts", "Acts"}, {"romans", "rom", "Romans"}, {"1corinthians", "1cor", "1 Corinthians"},
    {"2corinthians", "2cor", "2 Corinthians"}, {"galatians", "gal", "Galatians"},
    {"ephesians", "eph", "Ephesians"}, {"philippians", "phil", "Philippians"},
    {"colossians", "col", "Colossians"}, {"1thessalonians", "1thess", "1 Thessalonians"},
    {"2thessalonians", "2thess", "2 Thessalonians"}, {"1timothy", "1tim", "1 Timothy"},
    {"2timothy", "2tim", "2 Timothy"}, {"titus", "titus", "Titus"}, {"philemon", "phlm", "Philemon"},
    {"hebrews", "heb", "Hebrews"}, {"james", "jas", "James"}, {"1peter", "1pet", "1 Peter"},
    {"2peter", "2pet", "2 Peter"}, {"1john", "1jn", "1 John"}, {"2john", "2jn", "2 John"},
    {"3john", "3jn", "3 John"}, {"jude", "jude", "Jude"}, {"revelation", "rev", "Revelation"},
};
#define NBOOKS ((int)(sizeof(books) / sizeof(books[0])))

// The book a word names: its full name, its short form, or a beginning
// that fits only one. 0, with the reason in errstr, if none or several.
static const Book *find_book(const char *w)
{
    for (int i = 0; i < NBOOKS; i++)
        if (!strcmp(w, books[i].name) || !strcmp(w, books[i].abbr)) return &books[i];
    const Book *found = 0;
    int n = 0, len = strlen(w);
    char some[80] = "";
    for (int i = 0; i < NBOOKS; i++) {
        if (strncmp(w, books[i].name, len)) continue;
        found = &books[i];
        if (n++ < 5) {
            int k = strlen(some);
            snprintf(some + k, sizeof(some) - k, "%s%s", k ? ", " : "", books[i].name);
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
    const char *version = VERSION;
    if (argc >= 2 && !strcmp(argv[0], "-v")) { version = argv[1]; argc -= 2; argv += 2; }
    if (argc < 2 || argc > 3) {
        return prog_usage("bible");
    }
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
            werrstr("%s: no such version in %s", version, TEXT);
        else if (snprintf(path, sizeof(path), "%s/%s/%s", TEXT, version, b->name),
                 fs_list(path, 0, nm, sizeof(nm), &size) < 0) {             // no folder: no book
            if (b->in_dra && !strcmp(version, "dra"))
                werrstr("%s: not in dra (%s there)", b->title, b->in_dra);
            else
                werrstr("%s: not in %s", b->title, version);
        } else if (read_verse(version, b, ch, 1, text, sizeof(text)) < 0)
            werrstr("%s %d: no such chapter", b->title, ch);
        else
            werrstr("%s %d:%d: no such verse", b->title, ch, from);
        return -1;
    }

    int n = 0;
    if (to == from) {                              // one verse: the reference in front
        char prefix[32];
        snprintf(prefix, sizeof(prefix), "%s %d:%d  ", b->title, ch, from);
        n = wrapped(out, outlen, prefix, text);
        return n < 0 ? 0 : n;
    }
    n = snprintf(out, outlen, "%s %d\n", b->title, ch);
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
            if (to) n += snprintf(out + n, outlen - n, "(more: bible %s %d:%d-%d)\n", b->abbr, ch, v, to);
            else    n += snprintf(out + n, outlen - n, "(more: bible %s %d:%d-)\n", b->abbr, ch, v);
            return n;
        }
        n += m;
    }
    return n;
}

static const program_t prog_bible = {"bible", bible_run, "bible [-v version] <book> <chapter>[:<verse>[-[<verse>]]]\nlook up the Bible (the text is on the PC, /n/pc): bible john 3:16,\nbible jn 3:16-18, bible ps 22 (a chapter), bible ps 118:50- (to its end).\nVersions: dra (the Douay-Rheims, the default), kjv: bible -v kjv ps 23"};

void prog_bible_register(void)
{
    prog_register(&prog_bible);
}
