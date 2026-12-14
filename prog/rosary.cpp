/**
 * prog/rosary.cpp — rosary: de rozenkrans (2026-12-14, TODO.md 12)
 *
 *   % rosary                de geheimen van vandaag (the weekday from /dev/rtc)
 *   % rosary 3              het derde geheim van vandaag, met zijn Bijbeltekst (bible)
 *   % rosary blijde         een reeks bij naam: blijde, lichtende, droevige, glorierijke
 *   % rosary droevige 2     een geheim uit een reeks, met de tekst
 *   % rosary gebeden        de gebeden (a file on the PC)
 *
 * The weekday plan of John Paul II (Rosarium Virginis Mariae, 2002):
 * joyful (blijde) Monday and Saturday, luminous (lichtende) Thursday,
 * sorrowful (droevige) Tuesday and Friday, glorious (glorierijke)
 * Wednesday and Sunday; no seasonal customs (Leon). In Dutch (Leon);
 * help and errors in English, as everywhere.
 *
 * The 20 titles and their Bible passages are here (our own wording; the
 * passages read by `bible`, as `readings` does). The prayers' Dutch texts
 * are NOT in this repository: they are in a plain text file on the PC,
 * /n/pc/files/rosary/gebeden (~/plan2040-pc/rosary/gebeden), Leon's own
 * (the texts prayed in Dutch churches have their rights; see
 * man rosary). Lines starting with # in it are not shown. No static RAM.
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include "drivers/pcf8563.h"     // rtc_parse(), rtc_weekday_of(): pure functions
#include <cstdio>
#include <cstring>

#define PRAYERS "/n/pc/files/rosary/gebeden"

typedef struct {
    const char *name;            // blijde ...
    const char *days;            // its weekdays, in words
    const char *title[5];
    const char *ref[5];          // bible's words; 0: no single passage
} set_t;

static const set_t SETS[4] = {
    { "blijde", "maandag en zaterdag",
      { "De aankondiging van de geboorte van de Heer",
        "Het bezoek van Maria aan Elisabet",
        "De geboorte van Jezus in Betlehem",
        "De opdracht van Jezus in de tempel",
        "Het terugvinden van Jezus in de tempel" },
      { "lc 1:26-38", "lc 1:39-56", "lc 2:1-20", "lc 2:22-40", "lc 2:41-52" } },
    { "lichtende", "donderdag",
      { "Het doopsel van Jezus in de Jordaan",
        "De bruiloft van Kana",
        "De verkondiging van het Rijk Gods en de oproep tot bekering",
        "De gedaanteverandering van Jezus op de berg",
        "De instelling van de eucharistie" },
      { "mat 3:13-17", "joh 2:1-12", "mc 1:14-15", "mat 17:1-8", "lc 22:14-20" } },
    { "droevige", "dinsdag en vrijdag",
      { "De doodsangst van Jezus in de Hof van Olijven",
        "De geseling van Jezus",
        "De kroning met doornen",
        "Jezus draagt het kruis naar Golgota",
        "De kruisiging en de dood van Jezus" },
      { "lc 22:39-46", "mc 15:6-15", "mat 27:27-31", "lc 23:26-32", "lc 23:33-46" } },
    { "glorierijke", "woensdag en zondag",
      { "De verrijzenis van Jezus",
        "De hemelvaart van Jezus",
        "De komst van de Heilige Geest",
        "De tenhemelopneming van Maria",
        "De kroning van Maria in de hemel" },
      { "mat 28:1-10", "hand 1:6-11", "hand 2:1-13", 0, "apk 12:1" } },
};

static const char *const DAY[7] = { "zondag", "maandag", "dinsdag", "woensdag",
                                    "donderdag", "vrijdag", "zaterdag" };
static const int SET_OF_DAY[7] = { 3, 0, 2, 3, 1, 2, 0 };   // zondag: glorierijke ...
static const char *const NTH[5] = { "eerste", "tweede", "derde", "vierde", "vijfde" };

static int set_of(const char *a)             // by name, Dutch or English; -1 if not
{
    static const char *const EN[4] = { "joyful", "luminous", "sorrowful", "glorious" };
    for (int i = 0; i < 4; i++)
        if (!strcmp(a, SETS[i].name) || !strcmp(a, EN[i])) return i;
    return -1;
}

static int today(void)                       // the weekday (0 zondag), or -1: no clock
{
    char buf[32];
    rtc_time t;
    int fd = fs_open("/dev/rtc");
    int n = fd < 0 ? -1 : fs_read(fd, buf, sizeof(buf) - 1);
    if (fd >= 0) fs_close(fd);
    if (n <= 0 || (buf[n] = '\0', !rtc_parse(buf, &t))) return -1;
    return rtc_weekday_of(t.year, t.month, t.day);
}

static int show_set(int s, int wd, char *out, int outlen)
{
    const set_t *z = &SETS[s];
    int n = wd >= 0 ? snprintf(out, outlen, "%c%s: de %s geheimen\n", DAY[wd][0] - 32, DAY[wd] + 1, z->name)
                    : snprintf(out, outlen, "De %s geheimen (%s)\n", z->name, z->days);
    for (int i = 0; i < 5 && n < outlen; i++)
        n += snprintf(out + n, outlen - n, "  %d  %-13s %s\n", i + 1, z->ref[i] ? z->ref[i] : "", z->title[i]);
    if (n < outlen)
        n += snprintf(out + n, outlen - n, "(rosary %s<1-5>: een geheim met de tekst; rosary gebeden: de gebeden)\n",
                      wd >= 0 ? "" : "<reeks> ");
    return n < outlen ? n : outlen - 1;
}

static int show_one(int s, int k, char *out, int outlen)
{
    const set_t *z = &SETS[s];
    int n = snprintf(out, outlen, "Het %s %s geheim: %s\n", NTH[k], z->name, z->title[k]);
    if (!z->ref[k]) {
        n += snprintf(out + n, outlen - n, "(geen Bijbeltekst: de overlevering van de Kerk)\n");
        return n;
    }
    const program_t *bible = prog_find("bible");
    if (!bible) { werrstr("needs bible, not in this firmware: %s", z->ref[k]); return -1; }
    char line[24];
    snprintf(line, sizeof(line), "%s", z->ref[k]);
    char *args[3];
    int na = 0;
    for (char *t = strtok(line, " "); t && na < 3; t = strtok(0, " ")) args[na++] = t;
    int r = bible->run("", 0, na, args, out + n, outlen - n);
    if (r >= 0) return n + r;
    // the title still, and why the text isn't there (the PC away): rule 2
    n += snprintf(out + n, outlen - n, "(%s: %s)\n", z->ref[k], errstr());
    return n < outlen ? n : outlen - 1;
}

// The prayers' file, as it is, without its # lines.
static int prayers(char *out, int outlen)
{
    int fd = fs_open(PRAYERS);
    if (fd < 0) {
        werrstr("the prayers are in a file on the PC, %s (~/plan2040-pc/rosary/gebeden; "
                "import /dev/usb9p /n/pc first): %s", PRAYERS, errstr());
        return -1;
    }
    int n = 0, k;
    while (n < outlen - 1 && (k = fs_pread(fd, out + n, outlen - 1 - n, n)) > 0) n += k;
    fs_close(fd);
    if (k < 0) return -1;
    int w = 0;                                   // drop the # lines, in place
    for (int r = 0; r < n; ) {
        int e = r;
        while (e < n && out[e] != '\n') e++;
        if (out[r] != '#') {
            memmove(out + w, out + r, e - r + (e < n));
            w += e - r + (e < n);
        }
        r = e + 1;
    }
    return w;
}

static int rosary_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in; (void)inlen;
    if (argc > 2) return prog_usage("rosary");
    if (argc == 1 && !strcmp(argv[0], "gebeden")) return prayers(out, outlen);
    int s = -1, k = -1, wd = -1;
    for (int i = 0; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] >= '1' && a[0] <= '5' && !a[1] && k < 0) k = a[0] - '1';
        else if (set_of(a) >= 0 && s < 0 && i == 0) s = set_of(a);
        else if (a[0] >= '0' && a[0] <= '9') {
            werrstr("'%s': a mystery is 1-5", a);
            return -1;
        } else {
            werrstr("'%s': not a set of mysteries (blijde, lichtende, droevige, glorierijke) or gebeden", a);
            return -1;
        }
    }
    if (s < 0) {
        wd = today();
        if (wd < 0) {
            werrstr("which day? /dev/rtc gives no date: rosary blijde (or lichtende, droevige, "
                    "glorierijke), or set the clock (help /dev/rtc)");
            return -1;
        }
        s = SET_OF_DAY[wd];
    }
    return k < 0 ? show_set(s, wd, out, outlen) : show_one(s, k, out, outlen);
}

static const program_t prog_rosary = {"rosary", rosary_run, "rosary [blijde|lichtende|droevige|glorierijke] [1-5]      rosary gebeden\nthe Rosary, in Dutch: rosary (today's mysteries, by the weekday),\nrosary 3 (today's third, with its Bible text), rosary blijde (a set),\nrosary gebeden (the prayers: a file on the PC, /n/pc/files/rosary)"};

void prog_rosary_register(void)
{
    prog_register(&prog_rosary);
}
