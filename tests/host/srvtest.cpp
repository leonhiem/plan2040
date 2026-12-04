// tests/host/srvtest.cpp — the 9P server (9p/srv.cpp) on the PC: real
// requests in, the replies it sends checked, against the real file layer
// (kernel/fs.cpp) with a few fake devices and /fram on a simulated FRAM.
// (2026-11-26)
#include <stdint.h>
uint64_t fake_now = 0;   // fs/framfs.cpp retries a mount at most once a second
#include "9p/p9.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include "fs/framfs.h"
#include <cstdio>
#include <cstring>

static int fails = 0;
#define CHECK(c) do{ if(!(c)){ printf("FAIL line %d: %s\n",__LINE__,#c); fails++; } }while(0)

// The link, faked: whatever the server sends lands here.
static uint8_t sent[P9_MSIZE + 64];
static unsigned nsent;
static int sent_link = -1;   // which link the reply went to
bool link_send(int link, const uint8_t *msg, unsigned n) { memcpy(sent, msg, n); nsent = n; sent_link = link; return true; }
bool link_start(int) { return true; }
unsigned link_msize(int link) { return link == LINK_USB ? P9_MSIZE_PC : P9_MSIZE; }
int mnt_link_of(const char *) { return -1; }     // no imports here
int mnt_wait_link(void) { return -1; }
bool mnt_import_state(int, const char **, bool *) { return false; }
int sysname_get(char *buf, int len) { return snprintf(buf, len, "beta"); }

// Fake devices.
static char lamp[8] = "off\n";
static int rtc_read(char *b, int len) { return snprintf(b, len, "2026-11-26 10:00:00\n"); }
static int vl_read(char *b, int len) { return snprintf(b, len, "off\n"); }
static int lamp_read(char *b, int len) { return snprintf(b, len, "%s", lamp); }
static int lamp_write(const char *b, int len) { snprintf(lamp, sizeof lamp, "%.*s", len, b); return len; }
static int bad_read(char *b, int len) { (void)b; (void)len; werrstr("ADS1115 (0x48, header bus) not answering"); return -1; }
static const device_t d_rtc  = {"/dev/rtc", 0, 0, rtc_read, 0};
static const device_t d_vl   = {"/dev/rtc/vl", 0, 0, vl_read, 0};
static const device_t d_lamp = {"/dev/lamp", 0, 0, lamp_read, lamp_write};
static const device_t d_bad  = {"/dev/skintemp", 0, 0, bad_read, 0};
// A range of bytes, as /dev/fram: 8 KB, byte i = i & 0xff, read at an offset.
static int range_pread(char *b, int len, uint32_t off)
{
    int n = 0;
    while (n < len && off + n < 8192) { b[n] = (char)((off + n) & 0xff); n++; }
    return n;
}
static int range_read(char *b, int len) { return range_pread(b, len, 0); }
static const device_t d_range = {"/dev/range", 0, 0, range_read, 0, range_pread};
static int presses = 3;   // a read-and-clear device, as /dev/buttons
static int btn_read(char *b, int len) { int n = snprintf(b, len, "%d\n", presses); presses = 0; return n; }
static const device_t d_btn = {"/dev/btn", 0, 0, btn_read, 0};
void dev_fram_register(void);

// A mount with a directory of its own, as /proc (2026-12-01): "clone"
// (every read at offset 0 hands out a number, as /proc/clone) and "7/"
// with "ctl" and "status". Directories end in '/' in a listing.
static int clones = 0;
static char box_ctl[32] = "";
static int box_pread(const char *name, char *b, int len, uint32_t off)
{
    if (!strcmp(name, "clone")) { if (len == 0 || off > 0) return 0; return snprintf(b, len, "%d\n", 7 + clones++); }
    const char *v = !strcmp(name, "7/ctl") ? "7\n" : !strcmp(name, "7/status") ? "running\n" : 0;
    if (!v) { werrstr(!strcmp(name, "7") ? "is a directory" : "no such file"); return -1; }
    int n = strlen(v);
    if (off >= (uint32_t)n) return 0;
    n -= off; if (n > len) n = len;
    memcpy(b, v + off, n);
    return n;
}
static int box_read(const char *name, char *b, int len) { return box_pread(name, b, len, 0); }
static int box_write(const char *name, const char *b, int len, bool) {
    if (strcmp(name, "7/ctl")) { werrstr("read-only"); return -1; }
    snprintf(box_ctl, sizeof box_ctl, "%.*s", len, b); return len;
}
static int box_remove(const char *) { werrstr("no"); return -1; }
static int box_list(int i, char *name, int nl, int *size) {
    *size = 0; if (i == 0) { snprintf(name, nl, "clone"); return 0; } if (i == 1) { snprintf(name, nl, "7/"); return 0; } return -1;
}
static int box_listdir(const char *dir, int i, char *name, int nl, int *size) {
    if (strcmp(dir, "7")) return -1;
    *size = 0; if (i == 0) { snprintf(name, nl, "ctl"); return 0; } if (i == 1) { snprintf(name, nl, "status"); return 0; } return -1;
}
static int box_format(void) { return -1; }
static int box_df(int *, int *) { return -1; }
static const mount_t m_box = { "/box", box_read, box_write, box_remove, box_list, box_format, box_df, 0, 0, box_listdir, box_pread };

// Send one request, return the reply in words (and keep it in r).
static Fcall r;
static char words[600];
static int on = LINK_EIA;   // the link requests arrive on
static const char *ask(Fcall *t)
{
    static uint8_t m[P9_MSIZE + 64];
    unsigned n = convS2M(t, m, sizeof m);
    nsent = 0;
    srv_request(on, m, n);
    if (!nsent || convM2S(sent, nsent, &r) != nsent) return "(no reply)";
    fcallfmt(words, sizeof words, &r);
    return words;
}

static Fcall q(int type, int tag) { Fcall f; memset(&f, 0, sizeof f); f.type = type; f.tag = tag; return f; }

static const char *walk(uint32_t fid, uint32_t nf, const char *a, const char *b = 0, const char *c = 0)
{
    Fcall t = q(Twalk, 10); t.fid = fid; t.newfid = nf;
    if (a) t.wname[t.nwname++] = a;
    if (b) t.wname[t.nwname++] = b;
    if (c) t.wname[t.nwname++] = c;
    return ask(&t);
}
static const char *open_(uint32_t fid, int mode) { Fcall t = q(Topen, 11); t.fid = fid; t.mode = mode; return ask(&t); }
static const char *read_(uint32_t fid, uint64_t off) { Fcall t = q(Tread, 12); t.fid = fid; t.offset = off; t.count = 1024; return ask(&t); }
static const char *write_(uint32_t fid, const char *s) { Fcall t = q(Twrite, 13); t.fid = fid; t.count = strlen(s); t.data = s; return ask(&t); }
static const char *clunk(uint32_t fid) { Fcall t = q(Tclunk, 14); t.fid = fid; return ask(&t); }
static const char *data(void) { static char d[1100]; snprintf(d, sizeof d, "%.*s", (int)r.count, r.data); return d; }

int main()
{
    fs_register(&d_rtc); fs_register(&d_vl); fs_register(&d_lamp); fs_register(&d_bad); fs_register(&d_range); fs_register(&d_btn);
    dev_fram_register();
    CHECK(fs_format("/fram") >= 0 || true);
    framfs_mkfs(); framfs_mount();
    int fd = fs_open("/fram/boot", FS_CREATE); fs_write(fd, "date\n", 5); fs_close(fd);

    Fcall t;
    printf("-- not serving yet\n");
    t = q(Tversion, NOTAG); t.msize = 8192; t.version = "9P2000";
    printf("%s\n", ask(&t)); CHECK(r.type == Rerror && !strcmp(r.ename, "beta doesn't serve (no serve line)"));

    srv_serve(LINK_EIA, SRV_RW);
    printf("-- version, attach\n");
    printf("%s\n", ask(&t)); CHECK(r.type == Rversion && r.msize == P9_MSIZE && !strcmp(r.version, "9P2000"));
    t = q(Tauth, 1); t.afid = 9; t.uname = "alpha"; t.aname = "";
    printf("%s\n", ask(&t)); CHECK(r.type == Rerror);
    t = q(Tattach, 2); t.fid = 0; t.afid = NOFID; t.uname = "alpha"; t.aname = "";
    printf("%s\n", ask(&t)); CHECK(r.type == Rattach && r.qid.type == QTDIR);
    printf("%s\n", ask(&t)); CHECK(r.type == Rerror && !strcmp(r.ename, "fid in use"));

    printf("-- walk\n");
    printf("%s\n", walk(0, 1, "dev", "rtc")); CHECK(r.type == Rwalk && r.nwqid == 2 && r.wqid[0].type == QTDIR && r.wqid[1].type == QTFILE);
    printf("%s\n", walk(0, 2, "dev", "nope")); CHECK(r.type == Rwalk && r.nwqid == 1);   // stops: no fid 2
    printf("%s\n", clunk(2)); CHECK(r.type == Rerror && !strcmp(r.ename, "unknown fid"));
    printf("%s\n", walk(0, 2, "nope")); CHECK(r.type == Rerror && !strcmp(r.ename, "file does not exist"));   // Plan 9's words exactly: Linux knows them
    printf("%s\n", walk(0, 2, "dev", "rtc", "vl")); CHECK(r.type == Rwalk && r.nwqid == 3);
    printf("%s\n", walk(0, 3, "fram", "boot")); CHECK(r.type == Rwalk && r.nwqid == 2 && r.wqid[1].type == QTFILE);
    printf("%s\n", walk(0, 4, "n")); CHECK(r.type == Rerror);
    printf("%s\n", walk(1, 1, "..")); CHECK(r.type == Rwalk && r.nwqid == 1 && r.wqid[0].type == QTDIR);   // fid 1 is /dev now
    printf("%s\n", walk(1, 1, "rtc")); CHECK(r.type == Rwalk && r.nwqid == 1);
    printf("%s\n", walk(0, 1, "dev")); CHECK(r.type == Rerror && !strcmp(r.ename, "fid in use"));

    printf("-- read\n");
    printf("%s\n", open_(1, OREAD)); CHECK(r.type == Ropen && r.iounit == 1024);
    printf("%s", read_(1, 0)); printf(" '%s'\n", data()); CHECK(r.type == Rread && !strcmp(data(), "2026-11-26 10:00:00\n"));
    printf("%s\n", read_(1, 20)); CHECK(r.type == Rread && r.count == 0);   // end of the value
    printf("%s\n", clunk(1)); CHECK(r.type == Rclunk);
    open_(2, OREAD); printf("%s", read_(2, 0)); printf(" '%s'\n", data()); CHECK(!strcmp(data(), "off\n"));
    clunk(2);
    open_(3, OREAD); printf("%s", read_(3, 0)); printf(" '%s'\n", data()); CHECK(!strcmp(data(), "date\n"));
    clunk(3);
    walk(0, 5, "dev", "skintemp"); open_(5, OREAD);
    printf("%s\n", read_(5, 0)); CHECK(r.type == Rerror && !strcmp(r.ename, "ADS1115 (0x48, header bus) not answering"));
    clunk(5);
    walk(0, 6, "dev"); open_(6, OREAD);
    printf("%s\n", read_(6, 0)); CHECK(r.type == Rread && r.count > 0);   // a directory: its entries
    printf("%s\n", open_(6, OWRITE)); CHECK(r.type == Rerror && !strcmp(r.ename, "already open"));
    clunk(6);

    printf("-- write\n");
    walk(0, 7, "dev", "lamp");
    printf("%s\n", open_(7, OWRITE | OTRUNC)); CHECK(r.type == Ropen);
    printf("%s\n", write_(7, "on\n")); CHECK(r.type == Rwrite && r.count == 3 && !strcmp(lamp, "on\n"));
    printf("%s\n", read_(7, 0)); CHECK(r.type == Rerror && !strcmp(r.ename, "not open for reading"));
    clunk(7);
    walk(0, 8, "fram", "boot"); open_(8, OWRITE | OTRUNC);
    write_(8, "uptime\n"); printf("%s\n", write_(8, "date\n")); CHECK(r.type == Rwrite);   // replace, then add
    clunk(8);
    char b[64]; fd = fs_open("/fram/boot"); int n = fs_read(fd, b, sizeof b - 1); fs_close(fd); b[n > 0 ? n : 0] = 0;
    printf("/fram/boot now: '%s'\n", b); CHECK(!strcmp(b, "uptime\ndate\n"));
    walk(0, 8, "fram", "boot"); open_(8, OWRITE);
    write_(8, "ls\n"); clunk(8);                                                      // without OTRUNC: adds
    fd = fs_open("/fram/boot"); n = fs_read(fd, b, sizeof b - 1); fs_close(fd); b[n > 0 ? n : 0] = 0;
    printf("/fram/boot now: '%s'\n", b); CHECK(!strcmp(b, "uptime\ndate\nls\n"));

    printf("-- create\n");
    walk(0, 10, "fram");
    t = q(Tcreate, 15); t.fid = 10; t.name = "leon"; t.perm = 0664; t.mode = OWRITE;
    printf("%s\n", ask(&t)); CHECK(r.type == Rcreate && r.qid.type == QTFILE);
    printf("%s\n", write_(10, "leon hiemstra\n")); CHECK(r.type == Rwrite && r.count == 14);
    clunk(10);
    fd = fs_open("/fram/leon"); n = fs_read(fd, b, sizeof b - 1); fs_close(fd); b[n > 0 ? n : 0] = 0;
    printf("/fram/leon: '%s'\n", b); CHECK(!strcmp(b, "leon hiemstra\n"));
    walk(0, 10, "fram"); t = q(Tcreate, 15); t.fid = 10; t.name = "leon"; t.mode = OWRITE;
    printf("%s\n", ask(&t)); CHECK(r.type == Rcreate);                 // again: emptied
    clunk(10);
    fd = fs_open("/fram/leon"); CHECK(fs_read(fd, b, sizeof b) == 0); fs_close(fd);
    walk(0, 10, "dev"); t = q(Tcreate, 15); t.fid = 10; t.name = "x"; t.mode = OWRITE;
    printf("%s\n", ask(&t)); CHECK(r.type == Rerror);                  // not on a mount
    clunk(10);
    walk(0, 10, "fram"); t = q(Tcreate, 15); t.fid = 10; t.name = "a/b"; t.mode = OWRITE;
    printf("%s\n", ask(&t)); CHECK(r.type == Rerror);
    clunk(10);

    printf("-- stat, directories, remove\n");
    {
        Fcall t2 = q(Tstat, 30); t2.fid = 0;
        printf("%s\n", ask(&t2)); CHECK(r.type == Rstat);
        Dir d; char strs[128];
        CHECK(convM2D(r.stat, r.nstat, &d, strs, sizeof strs) == r.nstat);
        printf("  root: name '%s' mode %lo uid '%s'\n", d.name, (unsigned long)d.mode, d.uid);
        CHECK(!strcmp(d.name, "/") && (d.mode & DMDIR) && !strcmp(d.uid, "beta"));
        // List a directory: read until an empty read, small counts so it takes several.
        const char *dirs_[] = { "", "dev", "fram" };
        for (int k = 0; k < 3; k++) {
            if (dirs_[k][0]) walk(0, 20, dirs_[k]); else walk(0, 20, 0);
            open_(20, OREAD);
            printf("  ls /%s:", dirs_[k]);
            uint64_t off = 0; int entries = 0;
            for (;;) {
                Fcall rd = q(Tread, 31); rd.fid = 20; rd.offset = off; rd.count = 100;
                ask(&rd);
                if (r.type != Rread) { printf(" [%s]", words); fails++; break; }
                if (r.count == 0) break;
                unsigned o = 0;
                static uint8_t chunk[1100]; memcpy(chunk, r.data, r.count);
                while (o < r.count) {
                    unsigned m = convM2D(chunk + o, r.count - o, &d, strs, sizeof strs);
                    if (!m) { printf(" [bad entry]"); fails++; break; }
                    printf(" %s%s(%llu)", d.name, (d.mode & DMDIR) ? "/" : "", (unsigned long long)d.length);
                    o += m; entries++;
                }
                off += r.count;
            }
            printf("\n");
            CHECK(entries > 0);
            clunk(20);
        }
        walk(0, 20, "dev"); open_(20, OREAD);
        Fcall rd = q(Tread, 32); rd.fid = 20; rd.offset = 0; rd.count = 100; ask(&rd);
        rd.offset = 7; printf("%s\n", ask(&rd)); CHECK(r.type == Rerror);           // not where it left off
        rd.offset = 0; rd.count = 10; printf("%s\n", ask(&rd)); CHECK(r.type == Rerror); // too small for one
        clunk(20);
        // remove
        walk(0, 21, "fram", "leon");
        t2 = q(Tremove, 33); t2.fid = 21;
        printf("%s\n", ask(&t2)); CHECK(r.type == Rremove && fs_open("/fram/leon") < 0);
        printf("%s\n", clunk(21)); CHECK(r.type == Rerror);                          // remove ended the fid
        walk(0, 21, "dev", "lamp"); t2 = q(Tremove, 33); t2.fid = 21;
        printf("%s\n", ask(&t2)); CHECK(r.type == Rerror && !strcmp(r.ename, "a device can't be removed"));
        walk(0, 21, "fram"); t2 = q(Tremove, 33); t2.fid = 21;
        printf("%s\n", ask(&t2)); CHECK(r.type == Rerror);
        CHECK(srv_fids(LINK_EIA) == 1);
    }

    printf("-- reading at an offset, rename\n");
    {
        walk(0, 22, "dev", "range"); open_(22, OREAD);
        Fcall rd = q(Tread, 40); rd.fid = 22; rd.offset = 0x1000; rd.count = 256;
        printf("%s\n", ask(&rd)); CHECK(r.type == Rread && r.count == 256 && (uint8_t)r.data[0] == 0x00 && (uint8_t)r.data[255] == 0xff);
        rd.offset = 8192 - 10;
        printf("%s\n", ask(&rd)); CHECK(r.type == Rread && r.count == 10);
        rd.offset = 8192;
        printf("%s\n", ask(&rd)); CHECK(r.type == Rread && r.count == 0);
        rd.offset = 0; rd.count = 1024;
        printf("%s\n", ask(&rd)); CHECK(r.count == 1024);      // a full read: not the whole value
        rd.offset = 1024;
        printf("%s\n", ask(&rd)); CHECK(r.count == 1024 && (uint8_t)r.data[0] == 0x00);
        clunk(22);
        // read-and-clear: a read past a short value doesn't read it again
        walk(0, 23, "dev", "btn"); open_(23, OREAD);
        printf("%s", read_(23, 0)); printf(" '%.*s'\n", (int)r.count, r.data); CHECK(r.count == 2);
        printf("%s\n", read_(23, 2)); CHECK(r.count == 0);
        presses = 5;
        printf("%s\n", read_(23, 2)); CHECK(r.count == 0 && presses == 5);  // not consumed
        clunk(23);
        // rename
        fd = fs_open("/fram/old", FS_CREATE); fs_write(fd, "x\n", 2); fs_close(fd);
        walk(0, 24, "fram", "old");
        Dir d; memset(&d, 0xFF, sizeof d); d.name = "new"; d.uid = d.gid = d.muid = "";
        static uint8_t st[128]; unsigned nst = convD2M(&d, st, sizeof st);
        Fcall ws = q(Twstat, 41); ws.fid = 24; ws.nstat = nst; ws.stat = st;
        printf("%s\n", ask(&ws)); CHECK(r.type == Rwstat && fs_open("/fram/old") < 0);
        fd = fs_open("/fram/new"); CHECK(fd >= 0); fs_close(fd);
        clunk(24);
        walk(0, 24, "dev", "lamp"); ws.fid = 24;
        printf("%s\n", ask(&ws)); CHECK(r.type == Rerror && !strcmp(r.ename, "a device can't be renamed"));
        clunk(24);
        walk(0, 24, "fram", "new"); d.name = "a/b"; nst = convD2M(&d, st, sizeof st); ws.fid = 24; ws.nstat = nst;
        printf("%s\n", ask(&ws)); CHECK(r.type == Rerror);
        d.name = ""; d.length = 3; nst = convD2M(&d, st, sizeof st); ws.nstat = nst;
        printf("%s\n", ask(&ws)); CHECK(r.type == Rerror);     // a new length (not 0): refused
        clunk(24);
        CHECK(srv_fids(LINK_EIA) == 1);
    }


    printf("-- a mount with directories (/proc): walk, list, clone once\n");
    {
        fs_mount(&m_box);
        printf("%s\n", walk(0, 30, "box", "7", "ctl"));
        CHECK(r.type == Rwalk && r.nwqid == 3 && r.wqid[0].type == QTDIR && r.wqid[1].type == QTDIR && r.wqid[2].type == QTFILE);
        open_(30, OWRITE | OTRUNC);
        printf("%s\n", write_(30, "run cat /dev/lamp\n")); CHECK(r.type == Rwrite && !strcmp(box_ctl, "run cat /dev/lamp\n"));
        clunk(30);
        printf("%s\n", walk(0, 30, "box", "8")); CHECK(r.type == Rwalk && r.nwqid == 1);   // stops after box
        printf("%s\n", walk(0, 30, "box", "7", "nope")); CHECK(r.type == Rwalk && r.nwqid == 2);
        Dir d; char strs[128];
        const char *dirs_[] = { "box", "box/7" };
        for (int k = 0; k < 2; k++) {
            if (k == 0) walk(0, 31, "box"); else walk(0, 31, "box", "7");
            open_(31, OREAD);
            read_(31, 0);
            printf("  ls /%s:", dirs_[k]);
            unsigned o = 0; int entries = 0;
            static uint8_t chunk[1100]; memcpy(chunk, r.data, r.count);
            while (o < r.count) {
                unsigned m = convM2D(chunk + o, r.count - o, &d, strs, sizeof strs);
                if (!m) { printf(" [bad entry]"); fails++; break; }
                printf(" %s%s", d.name, (d.mode & DMDIR) ? "/" : "");
                o += m; entries++;
            }
            printf("\n");
            CHECK(entries == 2);
            clunk(31);
        }
        // clone: the server reads it once; a read past the short value is the end
        walk(0, 32, "box", "clone"); open_(32, OREAD);
        printf("%s", read_(32, 0)); printf(" '%.*s'\n", (int)r.count - 1, r.data); CHECK(r.count == 2 && !strcmp(data(), "7\n"));
        printf("%s\n", read_(32, 2)); CHECK(r.count == 0);
        printf("clones handed out: %d\n", clones); CHECK(clones == 1);
        clunk(32);
        Fcall st = q(Tstat, 33); st.fid = 0; walk(0, 32, "box", "7"); st.fid = 32;
        printf("%s\n", ask(&st)); CHECK(r.type == Rstat && clones == 1);
        clunk(32);
        fs_unmount("/box");
    }

    srv_serve(LINK_EIA, SRV_RO);
    walk(0, 9, "dev", "lamp");
    printf("%s\n", open_(9, OWRITE)); CHECK(r.type == Rerror && !strcmp(r.ename, "read-only (serve -r)"));
    printf("%s\n", open_(9, OREAD)); CHECK(r.type == Ropen);
    clunk(9);
    walk(0, 10, "fram"); t = q(Tcreate, 15); t.fid = 10; t.name = "no"; t.mode = OWRITE;
    printf("%s\n", ask(&t)); CHECK(r.type == Rerror && !strcmp(r.ename, "read-only (serve -r)"));
    clunk(10);
    printf("%s\n", (t = q(Tstat, 20), t.fid = 0, ask(&t))); CHECK(r.type == Rstat);
    printf("%s\n", (t = q(Tflush, 21), t.oldtag = 20, ask(&t))); CHECK(r.type == Rflush);
    printf("fids in use: %d\n", srv_fids(LINK_EIA)); CHECK(srv_fids(LINK_EIA) == 1);   // only the root
    t = q(Tversion, NOTAG); t.msize = 512; t.version = "9P2000";
    printf("%s\n", ask(&t)); CHECK(r.msize == 512 && srv_fids(LINK_EIA) == 0);   // a new session forgets fids

    printf("-- wstat as Linux sends it (2026-12-02): length 0 and a new time\n");
    {
        srv_serve(LINK_EIA, SRV_RW);
        Fcall at = q(Tattach, 59); at.fid = 70; at.afid = NOFID; at.uname = "leon"; at.aname = "";
        ask(&at); CHECK(r.type == Rattach);
        fd = fs_open("/fram/t", FS_CREATE); fs_write(fd, "hello\n", 6); fs_close(fd);
        static uint8_t st[128];
        Dir d; Fcall ws;
        walk(70, 40, "fram", "t");
        memset(&d, 0xFF, sizeof d); d.name = d.uid = d.gid = d.muid = ""; d.length = 0; d.mtime = 1764600000;
        ws = q(Twstat, 60); ws.fid = 40; ws.stat = st; ws.nstat = convD2M(&d, st, sizeof st);
        printf("%s\n", ask(&ws)); CHECK(r.type == Rwstat);
        char v[16]; fd = fs_open("/fram/t"); int n = fs_read(fd, v, sizeof v); fs_close(fd);
        printf("  /fram/t is now %d bytes\n", n); CHECK(n == 0);
        memset(&d, 0xFF, sizeof d); d.name = d.uid = d.gid = d.muid = ""; d.mtime = 1764600000;
        ws.tag = 61; ws.nstat = convD2M(&d, st, sizeof st);
        printf("%s\n", ask(&ws)); CHECK(r.type == Rwstat);          // a time alone: taken, ignored
        d.length = 5; ws.tag = 62; ws.nstat = convD2M(&d, st, sizeof st);
        printf("%s\n", ask(&ws)); CHECK(r.type == Rerror);
        memset(&d, 0xFF, sizeof d); d.name = d.uid = d.gid = d.muid = ""; d.mode = 0600;
        ws.tag = 63; ws.nstat = convD2M(&d, st, sizeof st);
        printf("%s\n", ask(&ws)); CHECK(r.type == Rerror);
        clunk(40);
        walk(70, 41, "dev", "lamp");
        char before[8]; strcpy(before, lamp);
        memset(&d, 0xFF, sizeof d); d.name = d.uid = d.gid = d.muid = ""; d.length = 0; d.mtime = 1764600000;
        ws = q(Twstat, 64); ws.fid = 41; ws.stat = st; ws.nstat = convD2M(&d, st, sizeof st);
        printf("%s '%s'\n", ask(&ws), lamp); CHECK(r.type == Rwstat && !strcmp(lamp, before));   // a device: as is
        clunk(41);
        // Directory bits as Linux checks them: /fram writable, /dev not.
        const char *dn[] = { "fram", "dev" };
        for (int k = 0; k < 2; k++) {
            walk(70, 42, dn[k]);
            Fcall ts = q(Tstat, 65); ts.fid = 42; ask(&ts);
            char strs2[128]; Dir dd; convM2D(r.stat, r.nstat, &dd, strs2, sizeof strs2);
            printf("  /%s: mode %lo\n", dn[k], (unsigned long)(dd.mode & 0777));
            CHECK((dd.mode & 0777) == (k == 0 ? 0775u : 0555u));
            clunk(42);
        }
        clunk(70);
        fs_remove("/fram/t");
    }

    printf("-- a second link, the PC over USB (2026-12-02): its own session\n");
    {
        on = LINK_USB;
        t = q(Tversion, NOTAG); t.msize = 8192; t.version = "9P2000";
        printf("%s\n", ask(&t)); CHECK(r.type == Rerror && sent_link == LINK_USB);   // no serve line for USB yet
        srv_serve(LINK_USB, SRV_RW);
        printf("%s\n", ask(&t)); CHECK(r.type == Rversion && r.msize == P9_MSIZE_PC && sent_link == LINK_USB);   // Linux wants >= 4096
        t = q(Tattach, 2); t.fid = 0; t.afid = NOFID; t.uname = "leon"; t.aname = "";
        printf("%s\n", ask(&t)); CHECK(r.type == Rattach);       // fid 0 again: another session
        walk(0, 1, "dev"); open_(1, OREAD);
        Fcall rd = q(Tread, 50); rd.fid = 1; rd.offset = 0; rd.count = 4096;
        printf("%s\n", ask(&rd)); CHECK(r.type == Rread && r.count > 0 && r.count <= 1024);   // still at most 1 KB
        clunk(1);
        walk(0, 2, "dev", "range"); open_(2, OREAD);
        rd.fid = 2; rd.count = 4096;
        printf("%s\n", ask(&rd)); CHECK(r.type == Rread && r.count == 1024);
        clunk(2);
        printf("fids: eia %d, usb %d\n", srv_fids(LINK_EIA), srv_fids(LINK_USB));
        CHECK(srv_fids(LINK_USB) == 1);
        on = LINK_EIA;
        t = q(Tversion, NOTAG); t.msize = 8192; t.version = "9P2000";
        printf("%s\n", ask(&t)); CHECK(r.msize == P9_MSIZE && sent_link == LINK_EIA);   // another board: 1048
        CHECK(srv_fids(LINK_USB) == 1);                          // the PC's session untouched
    }

    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
