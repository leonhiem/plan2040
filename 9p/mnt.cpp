/**
 * 9p/mnt.cpp — the 9P client: another board's files, or the PC's, as
 * /n/<name>; one import per link
 *
 *   import /dev/eia0            asks the other board its name: /n/beta
 *   import /dev/eia0 /n/bench   or a name of your own
 *   import /dev/usb9p /n/pc     the PC (tools/p9pc serves it)
 *   cat /n/beta/dev/rtc         walk + open + read + clunk, one burst
 *   echo on > /n/beta/dev/lamp  walk + open + write + clunk, one burst
 *
 * A mount (kernel/fs.h's mount_t) whose read and write become 9P. The
 * client picks the fids itself, so it sends all requests of an operation
 * at once and waits for all replies together: one round trip per `cat`,
 * ~2 ms at 1 Mbaud. While it waits it keeps answering the other board
 * (link_poll() runs the server too), except a request that would itself
 * need the client (a hop): that one is put aside until the wait is over
 * (9p/link.cpp).
 *
 * When the other board doesn't answer within MNT_TIMEOUT_MS, the link is
 * "down": reads and writes fail at once, in words, instead of each
 * waiting out the timeout (rule 1), and the "9p" task tries again every
 * second (Tversion, Tattach) without waiting for anything (rule 2). When
 * the other board answers again: "/n/beta: ok again" on the console. A
 * board that restarted forgets our fids; its "unknown fid" makes the
 * client attach again and repeat the operation once.
 *
 * Plan 9's equivalent is the mount driver (devmnt) plus import(4).
 *
 * Writing a file that isn't there creates it (Tcreate), as `>` does
 * locally; `rm` is Tremove; `mv` within a directory is a wstat of the
 * name; `ls /n/beta/dev` reads the directory (its entries are Dirs,
 * stat(5)); reads at an offset go over as such (`hexdump -s 0x1000
 * /n/beta/dev/fram`); `unmount /n/beta` undoes the import.
 *
 * One import per link (2026-12-02, step 6): /n/beta over the UART and
 * /n/pc over USB (import /dev/usb9p; the PC's tools/p9pc serves it) at
 * the same time.
 */
#include "9p/p9.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include "pico/time.h"
#include <cstdio>
#include <cstring>

#define MNT_TIMEOUT_MS 300
#define MNT_RETRY_MS   1000
#define MNT_NPEND      8          // requests in one burst
#define MNT_IOUNIT     (P9_MSIZE - IOHDRSZ)
#define MNT_MAXWRITE   (4 * MNT_IOUNIT)
#define ROOTFID        0

typedef struct {
    uint16_t tag;
    bool     done;
    uint8_t  type;               // the reply's
    char     err[ERRMAX];        // Rerror
    uint16_t nwqid;              // Rwalk
    char    *dest;               // Rread: where the data goes
    int      destlen;
    uint32_t count;              // Rread, Rwrite
    uint32_t msize;              // Rversion
    char     version[8];         // Rversion
} Pend;

static Pend pend[MNT_NPEND];
static int  npend;
static bool active;              // a burst is waiting: replies go to pend[]
static uint16_t nexttag = 1;
static uint32_t nextfid = 1;

static uint8_t cbuf[P9_MSIZE];   // a request being sent
static Fcall   t, rin;           // static: ~400 bytes each, kept off the stack

// One import per link (2026-12-02, step 6): /n/beta over the UART and
// /n/pc over USB at the same time. What belongs to one import is here;
// the burst above (pend[], the buffers) is shared, as only one client
// request runs at a time. I and L are the import (and its link) of the
// request being made: set by use(), from each import's own mount_t
// functions (at the end).
typedef struct {
    char prefix[20];             // "/n/beta"
    char remote[16];             // its name, for messages
    bool mounted, up;
    uint32_t down_since, next_try;
    int  ping;                   // retrying: 1 waits for Rversion, 2 for Rattach
    uint16_t ping_tag;
} Import;

static Import imports[NLINK];
static Import *I = &imports[0];
static int L = LINK_EIA;

static void use(int link) { L = link; I = &imports[link]; }

static uint32_t now_ms(void) { return to_ms_since_boot(get_absolute_time()); }
static void listings_forget(void);   // the kept directory listings (below)

static uint16_t newtag(void)
{
    uint16_t x = nexttag++;
    if (nexttag == NOTAG || nexttag == 0) nexttag = 1;
    return x;
}

static uint32_t newfid(void)
{
    uint32_t x = nextfid++;
    if (nextfid == NOFID || nextfid == 0) nextfid = 1;
    return x;
}

/* ── a burst: send all, wait for all ──────────────────────────────── */

static void begin(void)
{
    npend = 0;
    active = true;
}

// Send t (its type and fields filled in) as the next request of the burst.
static bool send(char *dest, int destlen)
{
    if (npend >= MNT_NPEND) { werrstr("too many requests at once"); return false; }
    t.tag = (t.type == Tversion) ? NOTAG : newtag();
    Pend *p = &pend[npend++];
    memset(p, 0, sizeof(*p));
    p->tag = t.tag;
    p->dest = dest;
    p->destlen = destlen;
    unsigned n = convS2M(&t, cbuf, sizeof(cbuf));
    if (!n) { werrstr("can't make a 9P message (type %d)", t.type); return false; }
    return link_send(L, cbuf, n);
}

static void went_down(void)
{
    listings_forget();
    if (!I->up) return;
    I->up = false;
    I->down_since = now_ms();
    I->next_try = I->down_since + MNT_RETRY_MS;
    I->ping = 0;
}

static bool wait_all(void)
{
    uint32_t until = now_ms() + MNT_TIMEOUT_MS;
    for (;;) {
        link_poll();
        bool all = true;
        for (int i = 0; i < npend; i++)
            if (!pend[i].done) all = false;
        if (all) { active = false; return true; }
        if ((int32_t)(now_ms() - until) >= 0) {
            active = false;
            werrstr("no answer from %s (%d ms); retrying every second",
                    I->remote, MNT_TIMEOUT_MS);
            went_down();
            return false;
        }
    }
}

// A send failed (the other board isn't taking bytes): the reason is in
// errstr already (drivers/eia: "CTS off: ...").
static bool send_failed(void)
{
    active = false;
    went_down();
    return false;
}

static bool usable(void)
{
    if (I->up) return true;
    werrstr("%s: no answer for %lu s; retrying every second", I->remote,
            (unsigned long)((now_ms() - I->down_since) / 1000));
    return false;
}

static void mnt_ping_reply(void);
static void mnt_burst_reply(void);

// A reply arrived on link `link`: for that import's background retry, or
// for the burst being waited for (only if it is on the same link).
void mnt_reply(int link, uint8_t *msg, unsigned n)
{
    if (link < 0 || link >= NLINK) return;
    if (convM2S(msg, n, &rin) != n) return;
    Import *was = I;
    int wasl = L;
    Import *im = &imports[link];
    if (im->ping && rin.tag == im->ping_tag) {         // the background retry
        use(link);
        mnt_ping_reply();
        I = was; L = wasl;
        return;
    }
    if (!active || link != L) return;                  // late, or not this burst's link
    mnt_burst_reply();
}

// The background retry's reply (I is its import).
static void mnt_ping_reply(void)
{
    if (I->ping == 1 && rin.type == Rversion) {
        memset(&t, 0, sizeof(t));
        t.type = Tattach;
        t.tag = I->ping_tag = newtag();
        t.fid = ROOTFID;
        t.afid = NOFID;
        char me[16];
        sysname_get(me, sizeof(me));
        t.uname = me;
        t.aname = "";
        unsigned m = convS2M(&t, cbuf, sizeof(cbuf));
        I->ping = (m && link_send(L, cbuf, m)) ? 2 : 0;
    } else if (I->ping == 2 && rin.type == Rattach) {
        I->ping = 0;
        I->up = true;
        printf("%s: ok again\n", I->prefix);
    } else {
        I->ping = 0;                                // try again in a second
    }
}

// A reply to the burst being waited for.
static void mnt_burst_reply(void)
{
    for (int i = 0; i < npend; i++) {
        Pend *p = &pend[i];
        if (p->done || p->tag != rin.tag) continue;
        p->done = true;
        p->type = rin.type;
        switch (rin.type) {
        case Rerror:
            snprintf(p->err, sizeof(p->err), "%s", rin.ename);
            break;
        case Rwalk:
            p->nwqid = rin.nwqid;
            break;
        case Rread:
            p->count = rin.count < (uint32_t)p->destlen ? rin.count : (uint32_t)p->destlen;
            if (p->count) memcpy(p->dest, rin.data, p->count);
            break;
        case Rwrite:
            p->count = rin.count;
            break;
        case Rversion:
            p->msize = rin.msize;
            snprintf(p->version, sizeof(p->version), "%s", rin.version);
            break;
        }
        return;
    }
}

// The error of reply i, if it is one: true and errstr set.
static bool is_error(int i)
{
    if (pend[i].type != Rerror) return false;
    werrstr("%s", pend[i].err);
    return true;
}

/* ── attaching ─────────────────────────────────────────────────────── */

static bool attach(void)
{
    begin();
    memset(&t, 0, sizeof(t));
    t.type = Tversion;
    t.msize = P9_MSIZE;
    t.version = P9_VERSION;
    if (!send(0, 0)) return send_failed();
    memset(&t, 0, sizeof(t));
    t.type = Tattach;
    t.fid = ROOTFID;
    t.afid = NOFID;
    char me[16];
    sysname_get(me, sizeof(me));
    t.uname = me;
    t.aname = "";
    if (!send(0, 0)) return send_failed();
    I->up = true;                       // so wait_all() can mark it down
    if (!wait_all()) return false;
    if (is_error(0)) return false;
    if (strcmp(pend[0].version, P9_VERSION) != 0) {
        werrstr("%s doesn't speak 9P2000 (says '%s')", I->remote, pend[0].version);
        return false;
    }
    if (is_error(1)) return false;
    return true;
}

/* ── the mount ─────────────────────────────────────────────────────── */

// "dev/rtc" -> "dev", "rtc", in tmp. Returns the number of names, or -1.
static int split(const char *name, char *tmp, int tmplen, const char **w)
{
    snprintf(tmp, tmplen, "%s", name);
    int n = 0;
    char *p = tmp;
    while (*p) {
        if (n == MAXWELEM) return -1;
        w[n++] = p;
        char *s = strchr(p, '/');
        if (!s) break;
        *s = '\0';
        p = s + 1;
    }
    return n;
}

static bool walk_ok(int nw, const char **w)
{
    if (is_error(0)) return false;
    if (pend[0].nwqid < nw) {
        werrstr("'%s': file does not exist", w[pend[0].nwqid]);
        return false;
    }
    return true;
}

static bool lost_session(void)
{
    return pend[0].type == Rerror && !strcmp(pend[0].err, "unknown fid");
}

// len 0: does it exist? (kernel/fs.cpp asks that before opening a file)
static int read_at(const char *name, char *buf, int len, uint32_t offset)
{
    for (int attempt = 0; attempt < 2; attempt++) {
        if (!usable()) return -1;
        char tmp[FS_NAME_MAX];
        const char *w[MAXWELEM];
        int nw = split(name, tmp, sizeof(tmp), w);
        if (nw < 0) { werrstr("more than %d names in the path", MAXWELEM); return -1; }
        uint32_t fid = newfid();

        begin();
        memset(&t, 0, sizeof(t));
        t.type = Twalk; t.fid = ROOTFID; t.newfid = fid; t.nwname = nw;
        for (int i = 0; i < nw; i++) t.wname[i] = w[i];
        if (!send(0, 0)) return send_failed(), -1;
        if (len > 0) {
            memset(&t, 0, sizeof(t));
            t.type = Topen; t.fid = fid; t.mode = OREAD;
            if (!send(0, 0)) return send_failed(), -1;
            memset(&t, 0, sizeof(t));
            t.type = Tread; t.fid = fid; t.offset = offset;
            t.count = len < MNT_IOUNIT ? len : MNT_IOUNIT;
            if (!send(buf, len)) return send_failed(), -1;
        }
        memset(&t, 0, sizeof(t));
        t.type = Tclunk; t.fid = fid;
        if (!send(0, 0)) return send_failed(), -1;
        if (!wait_all()) return -1;

        if (lost_session() && attempt == 0) {      // it restarted: attach again
            if (!attach()) return -1;
            continue;
        }
        if (!walk_ok(nw, w)) return -1;
        if (len == 0) return 0;
        if (is_error(1) || is_error(2)) return -1;
        return (int)pend[2].count;
    }
    return -1;
}

static int mnt_read(const char *name, char *buf, int len)
{
    return read_at(name, buf, len, 0);
}

// From an offset (hexdump -s of another board's /dev/fram): at most 1 KB
// a time, as the server sends; hexdump asks for 256.
static int mnt_pread(const char *name, char *buf, int len, uint32_t offset)
{
    if (len <= 0) return 0;
    return read_at(name, buf, len, offset);
}

// One burst: walk to w[0..nw), then open it (create == 0) or create the
// file `create` in it, write buf in up to 4 pieces, clunk. Returns the
// number of writes sent, or -1 (errstr says why).
static int write_burst(const char **w, int nw, const char *create,
                       const char *buf, int len, bool append)
{
    uint32_t fid = newfid();
    begin();
    memset(&t, 0, sizeof(t));
    t.type = Twalk; t.fid = ROOTFID; t.newfid = fid; t.nwname = nw;
    for (int i = 0; i < nw; i++) t.wname[i] = w[i];
    if (!send(0, 0)) return send_failed(), -1;
    memset(&t, 0, sizeof(t));
    if (create) {
        t.type = Tcreate; t.fid = fid; t.name = create; t.perm = 0664; t.mode = OWRITE;
    } else {
        t.type = Topen; t.fid = fid; t.mode = OWRITE | (append ? 0 : OTRUNC);
    }
    if (!send(0, 0)) return send_failed(), -1;
    int off = 0, nwrites = 0;
    do {                                        // at least one, even of 0 bytes
        int c = len - off < MNT_IOUNIT ? len - off : MNT_IOUNIT;
        memset(&t, 0, sizeof(t));
        t.type = Twrite; t.fid = fid; t.offset = off; t.count = c; t.data = buf + off;
        if (!send(0, 0)) return send_failed(), -1;
        off += c;
        nwrites++;
    } while (off < len);
    memset(&t, 0, sizeof(t));
    t.type = Tclunk; t.fid = fid;
    if (!send(0, 0)) return send_failed(), -1;
    if (!wait_all()) return -1;
    return nwrites;
}

static int write_total(int nwrites)
{
    if (is_error(1)) return -1;
    int total = 0;
    for (int i = 0; i < nwrites; i++) {
        if (is_error(2 + i)) return -1;
        total += pend[2 + i].count;
    }
    return total;
}

// `>` replaces (OTRUNC), `>>` adds; a file that isn't there yet is
// created (Tcreate) in the directory above it, as `>` does locally.
static int mnt_write(const char *name, const char *buf, int len, bool append)
{
    listings_forget();                             // a new file shows at once
    if (len > MNT_MAXWRITE) { werrstr("more than %d bytes in one write", MNT_MAXWRITE); return -1; }
    for (int attempt = 0; attempt < 2; attempt++) {
        if (!usable()) return -1;
        char tmp[FS_NAME_MAX];
        const char *w[MAXWELEM];
        int nw = split(name, tmp, sizeof(tmp), w);
        if (nw < 0) { werrstr("more than %d names in the path", MAXWELEM); return -1; }

        int nwrites = write_burst(w, nw, 0, buf, len, append);
        if (nwrites < 0) return -1;
        if (lost_session() && attempt == 0) {
            if (!attach()) return -1;
            continue;
        }
        if (nw >= 2 && pend[0].type == Rwalk && pend[0].nwqid == nw - 1) {
            nwrites = write_burst(w, nw - 1, w[nw - 1], buf, len, append);
            if (nwrites < 0) return -1;
            if (!walk_ok(nw - 1, w)) return -1;
            return write_total(nwrites);
        }
        if (!walk_ok(nw, w)) return -1;
        return write_total(nwrites);
    }
    return -1;
}

// rm: walk + remove in one burst (a remove also ends the fid).
static int mnt_remove(const char *name)
{
    listings_forget();
    for (int attempt = 0; attempt < 2; attempt++) {
        if (!usable()) return -1;
        char tmp[FS_NAME_MAX];
        const char *w[MAXWELEM];
        int nw = split(name, tmp, sizeof(tmp), w);
        if (nw < 0) { werrstr("more than %d names in the path", MAXWELEM); return -1; }
        uint32_t fid = newfid();
        begin();
        memset(&t, 0, sizeof(t));
        t.type = Twalk; t.fid = ROOTFID; t.newfid = fid; t.nwname = nw;
        for (int i = 0; i < nw; i++) t.wname[i] = w[i];
        if (!send(0, 0)) return send_failed(), -1;
        memset(&t, 0, sizeof(t));
        t.type = Tremove; t.fid = fid;
        if (!send(0, 0)) return send_failed(), -1;
        if (!wait_all()) return -1;
        if (lost_session() && attempt == 0) {
            if (!attach()) return -1;
            continue;
        }
        if (!walk_ok(nw, w)) return -1;
        if (is_error(1)) return -1;
        return 0;
    }
    return -1;
}

/* ── listing a directory ───────────────────────────────────────────── */

// The whole directory is read at index 0 (walk, open, reads until an
// empty one, clunk) and kept; ls then asks for entry 1, 2, ...
//
// The last two listings are kept for MNT_DIR_KEEP_MS (2026-12-04): the
// server serving a hop asks for them over and over, a listing of the
// parent to find each name it describes. Without this, `ls -l` of a
// 26-file directory through alpha made 1257 requests to beta (2.4 s on
// the PC, 1.9 s on the boards). Two, because a path inside an import
// needs its directory and that directory's parent, in turns. Any change
// made through the client (write, create, remove, rename) forgets them;
// a change made on the other board itself shows within half a second.
#define MNT_DIR_KEEP_MS 500    // ls sends its requests within milliseconds

typedef struct {
    int      link;               // whose listing (-1: none)
    char     dir[FS_NAME_MAX];   // of which directory ("" its top)
    uint32_t at;                 // fetched then (ms)
    unsigned len;
    uint8_t  buf[2048];
} Listing;

static Listing listings[2];
static int     listing_next;      // the slot a new listing goes to
static Listing *D;                // the one mnt_listdir() reads from

static void listings_forget(void)
{
    for (int i = 0; i < 2; i++) listings[i].link = -1;
}

static Listing *listing_kept(const char *dir)
{
    for (int i = 0; i < 2; i++) {
        Listing *l = &listings[i];
        if (l->link == L && !strcmp(l->dir, dir) && now_ms() - l->at < MNT_DIR_KEEP_MS) return l;
    }
    return 0;
}

// One request on its own, waited for.
static bool one(char *dest, int destlen)
{
    begin();
    if (!send(dest, destlen)) return send_failed();
    return wait_all();
}

static int fetch_dir(const char *dir, Listing *ls)
{
    char tmp[FS_NAME_MAX];
    const char *w[MAXWELEM];
    int nw = dir[0] ? split(dir, tmp, sizeof(tmp), w) : 0;
    if (nw < 0) { werrstr("more than %d names in the path", MAXWELEM); return -1; }
    for (int attempt = 0; attempt < 2; attempt++) {
        if (!usable()) return -1;
        uint32_t fid = newfid();
        ls->len = 0;
        begin();
        memset(&t, 0, sizeof(t));
        t.type = Twalk; t.fid = ROOTFID; t.newfid = fid; t.nwname = nw;
        for (int i = 0; i < nw; i++) t.wname[i] = w[i];
        if (!send(0, 0)) return send_failed(), -1;
        memset(&t, 0, sizeof(t));
        t.type = Topen; t.fid = fid; t.mode = OREAD;
        if (!send(0, 0)) return send_failed(), -1;
        if (!wait_all()) return -1;
        if (lost_session() && attempt == 0) {
            if (!attach()) return -1;
            continue;
        }
        if (!walk_ok(nw, w) || is_error(1)) return -1;
        bool ok = true;
        for (;;) {
            unsigned room = sizeof(ls->buf) - ls->len;
            if (room < STATFIXLEN) break;          // full: list what fits
            memset(&t, 0, sizeof(t));
            t.type = Tread; t.fid = fid; t.offset = ls->len;
            t.count = room < MNT_IOUNIT ? room : MNT_IOUNIT;
            if (!one((char *)ls->buf + ls->len, room)) return -1;
            if (is_error(0)) { ok = false; break; }
            if (pend[0].count == 0) break;
            ls->len += pend[0].count;
        }
        char why[ERRMAX];
        snprintf(why, sizeof(why), "%s", errstr());
        memset(&t, 0, sizeof(t));
        t.type = Tclunk; t.fid = fid;
        one(0, 0);                                 // its answer doesn't matter
        if (!ok) { werrstr("%s", why); return -1; }
        return 0;
    }
    return -1;
}

static int mnt_listdir(const char *dir, int index, char *name, int namelen, int *size)
{
    if (index == 0) {
        D = listing_kept(dir);
        if (!D) {
            D = &listings[listing_next];
            listing_next ^= 1;
            D->link = -1;
            if (strlen(dir) >= sizeof(D->dir) || fetch_dir(dir, D) < 0) { D = 0; return -1; }
            D->link = L;
            strcpy(D->dir, dir);
            D->at = now_ms();
        }
    }
    if (!D) return -1;
    unsigned off = 0;
    for (int i = 0; off < D->len; i++) {
        Dir d;
        char strs[96];
        unsigned n = convM2D(D->buf + off, D->len - off, &d, strs, sizeof(strs));
        if (n == 0) return -1;
        if (i == index) {
            snprintf(name, namelen, "%s%s", d.name, (d.mode & DMDIR) ? "/" : "");
            *size = (int)d.length;
            return 0;
        }
        off += n;
    }
    return -1;                                     // past the end
}

static int mnt_list(int index, char *name, int namelen, int *size)
{
    return mnt_listdir("", index, name, namelen, size);
}

// mv: 9P renames with a wstat that changes only the name, within one
// directory: walk + wstat + clunk in one burst.
static int mnt_rename(const char *from, const char *to)
{
    listings_forget();
    const char *fs = strrchr(from, '/'), *ts = strrchr(to, '/');
    int fd = fs ? (int)(fs - from) : 0, td = ts ? (int)(ts - to) : 0;
    if (fd != td || strncmp(from, to, fd) != 0) {
        werrstr("can only rename within one directory (9P)");
        return -1;
    }
    const char *newname = ts ? ts + 1 : to;
    for (int attempt = 0; attempt < 2; attempt++) {
        if (!usable()) return -1;
        char tmp[FS_NAME_MAX];
        const char *w[MAXWELEM];
        int nw = split(from, tmp, sizeof(tmp), w);
        if (nw < 0) { werrstr("more than %d names in the path", MAXWELEM); return -1; }

        Dir d;                                     // Plan 9's nulldir: touch nothing...
        memset(&d, 0xFF, sizeof(d));
        d.name = newname;                          // ...but the name
        d.uid = d.gid = d.muid = "";
        static uint8_t st[STATFIXLEN + FS_NAME_MAX];
        unsigned nst = convD2M(&d, st, sizeof(st));
        if (!nst) { werrstr("name too long"); return -1; }

        uint32_t fid = newfid();
        begin();
        memset(&t, 0, sizeof(t));
        t.type = Twalk; t.fid = ROOTFID; t.newfid = fid; t.nwname = nw;
        for (int i = 0; i < nw; i++) t.wname[i] = w[i];
        if (!send(0, 0)) return send_failed(), -1;
        memset(&t, 0, sizeof(t));
        t.type = Twstat; t.fid = fid; t.nstat = nst; t.stat = st;
        if (!send(0, 0)) return send_failed(), -1;
        memset(&t, 0, sizeof(t));
        t.type = Tclunk; t.fid = fid;
        if (!send(0, 0)) return send_failed(), -1;
        if (!wait_all()) return -1;
        if (lost_session() && attempt == 0) {
            if (!attach()) return -1;
            continue;
        }
        if (!walk_ok(nw, w) || is_error(1)) return -1;
        return 0;
    }
    return -1;
}

static int mnt_format(void)
{
    werrstr("another board's filesystem can't be formatted from here");
    return -1;
}

static int mnt_df(int *free_bytes, int *total_bytes)
{
    (void)free_bytes; (void)total_bytes;
    werrstr("df over 9P: not yet");
    return -1;
}

// Each import is a mount of its own (kernel/fs.h): its functions first
// pick the import (use()), then do the work above. A mount_t's functions
// get no pointer back to whose they are, hence one set per link.
#define IMPORT_FUNCS(k) \
    static int rd##k(const char *n, char *b, int l) { use(k); return mnt_read(n, b, l); } \
    static int wr##k(const char *n, const char *b, int l, bool a) { use(k); return mnt_write(n, b, l, a); } \
    static int rm##k(const char *n) { use(k); return mnt_remove(n); } \
    static int ls##k(int i, char *n, int nl, int *sz) { use(k); return mnt_list(i, n, nl, sz); } \
    static int mv##k(const char *f, const char *t2) { use(k); return mnt_rename(f, t2); } \
    static int ld##k(const char *d, int i, char *n, int nl, int *sz) { use(k); return mnt_listdir(d, i, n, nl, sz); } \
    static int pr##k(const char *n, char *b, int l, uint32_t o) { use(k); return mnt_pread(n, b, l, o); }
IMPORT_FUNCS(0)
IMPORT_FUNCS(1)
static_assert(NLINK == 2, "one IMPORT_FUNCS() per link");

#define MNT_HELP "another board's files, or the PC's, over 9P (import): ls, cat, echo >, cp,\n" \
                 "rm, mv work there as here. cpu <name> runs commands there. Undo: unmount"
static const mount_t mnts[NLINK] = {
    { imports[0].prefix, rd0, wr0, rm0, ls0, mnt_format, mnt_df, mv0, 0, ld0, pr0, MNT_HELP },
    { imports[1].prefix, rd1, wr1, rm1, ls1, mnt_format, mnt_df, mv1, 0, ld1, pr1, MNT_HELP },
};

/* ── import, the retry, status ─────────────────────────────────────── */

static void mnt_tick_one(void);

static bool valid_name(const char *s)
{
    int n = 0;
    for (; s[n]; n++) {
        char c = s[n];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-'))
            return false;
    }
    return n > 0 && n < (int)sizeof(I->remote);
}

int mnt_import(int link, const char *mountpoint, char *msg, int msglen)
{
    listings_forget();
    if (link < 0 || link >= NLINK) { snprintf(msg, msglen, "no such link"); return -1; }
    use(link);
    if (I->mounted) { snprintf(msg, msglen, "%s: already imported as %s", link_name(link), I->prefix); return -1; }
    snprintf(I->remote, sizeof(I->remote), "%s", link == LINK_USB ? "the PC" : "the other board");
    const char *given = 0;
    if (mountpoint) {
        if (strncmp(mountpoint, "/n/", 3) != 0 || !valid_name(mountpoint + 3)) {
            snprintf(msg, msglen, "%s: want /n/<name> (letters, digits, '-', at most 15)", mountpoint);
            return -1;
        }
        given = mountpoint + 3;
        snprintf(I->remote, sizeof(I->remote), "%s", given);
    }
    if (!link_start(link)) { snprintf(msg, msglen, "%s", errstr()); return -1; }
    bool ok = attach();
    char name[16];
    if (given) {
        snprintf(name, sizeof(name), "%s", given);
    } else {
        if (!ok) {
            if (!I->up) snprintf(msg, msglen, "no answer (%d ms): is %s on, and does it serve? (the PC: tools/p9pc)", MNT_TIMEOUT_MS, I->remote);
            else     snprintf(msg, msglen, "%s", errstr());
            I->up = false;
            return -1;
        }
        char v[32];
        int n = mnt_read("dev/sysname", v, sizeof(v) - 1);
        if (n <= 0) {
            snprintf(msg, msglen, "can't read its /dev/sysname: %s", n < 0 ? errstr() : "empty");
            return -1;
        }
        v[n] = '\0';
        int k = 0;
        while (k < n && v[k] != '\n' && v[k] != ' ' && k < (int)sizeof(name) - 1) { name[k] = v[k]; k++; }
        name[k] = '\0';
        if (!valid_name(name)) { snprintf(msg, msglen, "its name '%s' won't do for /n/", name); return -1; }
        snprintf(I->remote, sizeof(I->remote), "%s", name);
    }
    char want[20];
    snprintf(want, sizeof(want), "/n/%s", name);
    for (int k = 0; k < NLINK; k++)                 // two imports can't share a name
        if (k != link && imports[k].mounted && !strcmp(want, imports[k].prefix)) {
            snprintf(msg, msglen, "%s: already imported over %s", want, link_name(k));
            return -1;
        }
    snprintf(I->prefix, sizeof(I->prefix), "%s", want);
    fs_mount(&mnts[link]);
    I->mounted = true;
    if (ok) {
        snprintf(msg, msglen, "%s\n", I->prefix);
    } else {
        I->up = true;
        went_down();
        snprintf(msg, msglen, "%s: no answer yet; retrying every second\n", I->prefix);
    }
    return 0;
}

void mnt_tick(void)
{
    for (int k = 0; k < NLINK; k++) {
        use(k);
        mnt_tick_one();
    }
}

static void mnt_tick_one(void)
{
    if (!I->mounted || I->up) return;
    uint32_t now = now_ms();
    if ((int32_t)(now - I->next_try) < 0) return;
    I->next_try = now + MNT_RETRY_MS;
    memset(&t, 0, sizeof(t));                  // Tversion, then Tattach in mnt_reply
    t.type = Tversion;
    t.tag = I->ping_tag = NOTAG;
    t.msize = P9_MSIZE;
    t.version = P9_VERSION;
    unsigned m = convS2M(&t, cbuf, sizeof(cbuf));
    I->ping = (m && link_send(L, cbuf, m)) ? 1 : 0;
}

int mnt_unmount(const char *mountpoint, char *msg, int msglen)
{
    int link = -1;
    for (int k = 0; k < NLINK; k++)
        if (imports[k].mounted && !strcmp(mountpoint, imports[k].prefix)) link = k;
    if (link < 0) {
        int n = snprintf(msg, msglen, "%s: not imported", mountpoint);
        for (int k = 0; k < NLINK && n < msglen; k++)
            if (imports[k].mounted) n += snprintf(msg + n, msglen - n, "; imported: %s", imports[k].prefix);
        return -1;
    }
    use(link);
    if (I->up) {                                      // tell the server: the root fid goes
        memset(&t, 0, sizeof(t));
        t.type = Tclunk; t.fid = ROOTFID;
        one(0, 0);
    }
    fs_unmount(I->prefix);
    I->mounted = false;
    I->up = false;
    I->ping = 0;
    snprintf(msg, msglen, "%s unmounted\n", I->prefix);
    return 0;
}

int mnt_link_of(const char *path)
{
    for (int k = 0; k < NLINK; k++) {
        const Import *im = &imports[k];
        if (!im->mounted) continue;
        int n = strlen(im->prefix);
        if (!strncmp(path, im->prefix, n) && (path[n] == '\0' || path[n] == '/')) return k;
    }
    return -1;
}

int mnt_wait_link(void)
{
    return active ? L : -1;
}

bool mnt_import_state(int link, const char **prefix, bool *up)
{
    if (link < 0 || link >= NLINK || !imports[link].mounted) return false;
    *prefix = imports[link].prefix;
    *up = imports[link].up;
    return true;
}

int mnt_status(char *buf, int len)
{
    int n = 0;
    for (int k = 0; k < NLINK && n < len; k++) {
        Import *im = &imports[k];
        if (!im->mounted) continue;
        if (im->up) n += snprintf(buf + n, len - n, "import: %s up (%s)\n", im->prefix, link_name(k));
        else n += snprintf(buf + n, len - n, "import: %s down for %lu s, retrying every second (%s)\n",
                           im->prefix, (unsigned long)((now_ms() - im->down_since) / 1000), link_name(k));
    }
    if (n == 0) n = snprintf(buf, len, "import: nothing imported\n");
    return n < len ? n : len;
}
