/**
 * 9p/srv.cpp — the 9P server: this board's files, for another board (over
 * the UART) and for the PC (over USB), each link a session of its own
 *
 * plan2040's namespace is flat: devices are whole names ("/dev/rtc",
 * "/dev/buttons/lamp"), mounts are prefixes ("/fram") with files below.
 * 9P walks one name at a time through directories, so the server makes
 * the directories up from the names: "/" holds "dev" and "fram", "/dev"
 * holds everything that starts with "/dev/". A fid is just the path it
 * stands for; walking joins names onto it, and the file layer
 * (kernel/fs.h) does the rest, exactly as for a local `cat`.
 *
 * Reading a device: most have no offset, a read gives a fresh value. A
 * read at offset 0 takes the value and remembers its length in the fid; a
 * read past that length is the end of the file (0 bytes). Plan 9's own
 * device files (/dev/time) work the same way, and it's what `cat` expects.
 * A device that is a range of bytes (/dev/fram, /dev/mem) is read at the
 * offset asked (fs_pread), so `hexdump -s` works from another board.
 *
 * Writing a file on /fram: opened with OTRUNC (`>`), the first write
 * replaces the file and later ones add to it; without OTRUNC (`>>`) every
 * write adds. A 1 KB file arrives in one Twrite (msize 1048 between
 * boards; the PC's is bigger but data stays at most 1 KB, the iounit), so
 * /fram's "old or new, never half" holds across the link.
 *
 * Errors in words: an Rerror carries the local errstr, without its own
 * path in front (the client puts the remote path there):
 *   cat: /n/beta/dev/rtc: RTC (0x51, local bus) not answering
 * "Does not exist" is Plan 9's exact "file does not exist": Linux's 9P
 * client turns only known texts into errors of its own.
 *
 * Creating (Tcreate) and removing (Tremove) work for files on a mount
 * (/fram) and inside an import. A mount can have directories of its own
 * (/proc/7/): its listing names them with a trailing '/' (kernel/fs.h,
 * listdir). A directory read returns its entries as Dirs (stat(5)): the
 * made-up directories, then a mount's files; Tstat describes one file.
 * Every file belongs to this board's name; devices have length 0, as in
 * Plan 9; no times yet. wstat renames a file on a mount (mv), and takes
 * what Linux sends before `>` (length 0, a new time).
 *
 * Hops (2026-12-04): this board's own imports are served too, so the PC
 * reads /n/beta/dev/rtc through alpha: the server asks beta itself, a
 * client wait inside link_poll() (9p/link.cpp: while it waits, other
 * requests are put aside). Not straight back: a request doesn't hop out
 * over the link it came in on (no loops: alpha -> beta -> alpha).
 * Not yet: serving only part of the tree (serve -r /dev).
 */
#include "9p/p9.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>

#define SRV_NFID   8
#define SRV_PATH   64
#define SRV_IOUNIT (P9_MSIZE - IOHDRSZ)   // 1024: data in one Tread/Twrite

typedef struct {
    bool     used;
    uint32_t fid;
    char     path[SRV_PATH];   // "" is the root
    bool     isdir;
    bool     open;
    uint8_t  mode;             // Topen's
    bool     wrote;            // a write happened on this open
    uint32_t vlen;             // length of the value read at offset 0
    bool     complete;         //   and it was shorter than asked: the whole value
    uint16_t diridx;           // a directory read: the next entry
    uint32_t diroff;           //   and the offset the next read must ask for
} Sfid;

// One session per link (2026-12-02): the other board over the UART, the
// PC over USB, served at the same time, each with its own fids, its own
// msize and its own serve line. srv_request() picks the link's session;
// its reply goes back on the same link.
typedef struct {
    Sfid     fids[SRV_NFID];
    int      serving;
    uint32_t msize;
} Session;

static Session sess[NLINK];
static Session *S = &sess[0];      // the session of the request being answered
static int cur;                     // and its link

static uint8_t rbuf[P9_MSIZE];      // the reply
// The request and the reply being made, static: an Fcall is ~400 bytes,
// and the server can run deep in the stack (inside a client's wait, see
// 9p/link.cpp). One request at a time: during a hop link_poll() runs
// inside the server, but then it only takes replies for the client and
// puts new requests aside (9p/link.cpp), so the server never nests.
static Fcall t_in, r;
static char    data[SRV_IOUNIT];    // a value read for a Tread

bool srv_serve(int link, int how)
{
    if (link < 0 || link >= NLINK) return false;
    if (how != SRV_OFF && !link_start(link)) return false;
    sess[link].serving = how;
    if (!sess[link].msize) sess[link].msize = P9_MSIZE;   // until a Tversion says
    return true;
}

int srv_serving(int link) { return (link >= 0 && link < NLINK) ? sess[link].serving : SRV_OFF; }

int srv_fids(int link)
{
    int n = 0;
    if (link < 0 || link >= NLINK) return 0;
    for (int i = 0; i < SRV_NFID; i++) n += sess[link].fids[i].used;
    return n;
}

/* ── the namespace, as directories ─────────────────────────────────── */

static bool starts_dir(const char *name, const char *dir)   // name is below dir
{
    int n = strlen(dir);
    return strncmp(name, dir, n) == 0 && name[n] == '/';
}

static bool is_device(const char *path)
{
    for (int i = 0; i < fs_count(); i++)
        if (!strcmp(fs_name(i), path)) return true;
    return false;
}

static bool is_mount(const char *path)
{
    for (int i = 0; i < fs_mount_count(); i++)
        if (!strcmp(fs_mount_name(i), path)) return true;
    return false;
}

// A made-up directory: some device or mount lies below it.
static bool has_below(const char *path)
{
    for (int i = 0; i < fs_count(); i++)
        if (starts_dir(fs_name(i), path)) return true;
    for (int i = 0; i < fs_mount_count(); i++)
        if (starts_dir(fs_mount_name(i), path)) return true;
    return false;
}

// Something inside a mount: "/fram/boot", or "/proc/7" and "/proc/7/ctl"
// (a mount with directories, kernel/fs.h listdir). It's found in its
// parent's listing, where a directory's name ends in '/'. 0: not there;
// 1: a file (its size in *size); 2: a directory.
static int mount_entry(const char *path, uint32_t *size)
{
    for (int i = 0; i < fs_mount_count(); i++) {
        if (!starts_dir(path, fs_mount_name(i))) continue;
        char parent[SRV_PATH];
        snprintf(parent, sizeof(parent), "%s", path);
        char *slash = strrchr(parent, '/');
        *slash = '\0';
        const char *leaf = slash + 1;
        char n[FS_NAME_MAX];
        int sz;
        for (int k = 0; fs_list(parent, k, n, sizeof(n), &sz) >= 0; k++) {
            int l = strlen(n);
            bool dir = l > 0 && n[l - 1] == '/';
            if (dir) n[l - 1] = '\0';
            if (strcmp(n, leaf) != 0) continue;
            if (size) *size = dir ? 0 : (uint32_t)sz;
            return dir ? 2 : 1;
        }
        return 0;
    }
    return 0;
}

// 0: nothing there; 1: a file; 2: a directory.
static int kind(const char *path)
{
    if (path[0] == '\0') return 2;
    if (is_device(path)) return 1;
    if (is_mount(path) || has_below(path)) return 2;
    return mount_entry(path, 0);
}

static Qid qidof(const char *path, bool dir)
{
    uint64_t h = 0xcbf29ce484222325ull;              // FNV-1a, 64 bits
    for (const char *p = path; *p; p++) { h ^= (uint8_t)*p; h *= 0x100000001b3ull; }
    Qid q;
    q.path = h;
    q.vers = 0;
    q.type = dir ? QTDIR : QTFILE;
    return q;
}

// The size of a file on a mount, 0 for anything else.
static uint32_t file_size(const char *path)
{
    uint32_t size = 0;
    return mount_entry(path, &size) == 1 ? size : 0;
}

// The first name below dir in full ("/dev/rtc/vl" below "/dev": "rtc"),
// its length in *len.
static const char *below(const char *full, const char *dir, int *len)
{
    const char *c = full + strlen(dir) + 1;
    const char *e = strchr(c, '/');
    *len = e ? (int)(e - c) : (int)strlen(c);
    return c;
}

// The k-th entry of directory dir: the names of devices and mounts below
// it (each once), then, for a mount or a directory inside one, what it
// lists (without a directory's trailing '/'). False past the end.
static bool child(const char *dir, int k, char *name, int namelen)
{
    int nd = fs_count(), nm = fs_mount_count();
    for (int i = 0; i < nd + nm; i++) {
        const char *full = i < nd ? fs_name(i) : fs_mount_name(i - nd);
        if (!starts_dir(full, dir)) continue;
        int len;
        const char *c = below(full, dir, &len);
        bool seen = false;
        for (int j = 0; j < i && !seen; j++) {
            const char *f2 = j < nd ? fs_name(j) : fs_mount_name(j - nd);
            if (!starts_dir(f2, dir)) continue;
            int l2;
            const char *c2 = below(f2, dir, &l2);
            seen = (l2 == len && !strncmp(c, c2, len));
        }
        if (seen) continue;
        if (k-- == 0) {
            snprintf(name, namelen, "%.*s", len, c);
            return true;
        }
    }
    if (is_mount(dir) || mount_entry(dir, 0) == 2) {
        int size;
        for (int j = 0; fs_list(dir, j, name, namelen, &size) >= 0; j++) {
            if (k-- > 0) continue;
            int l = strlen(name);
            if (l > 0 && name[l - 1] == '/') name[l - 1] = '\0';
            return true;
        }
    }
    return false;
}

// This board's name: uid, gid, muid of every file. It is a file on the
// FRAM, so it's read once per request, and only by a request that
// describes files (a listing describes dozens): a hop sends hundreds of
// small requests that describe nothing (2026-12-04).
static char owner[16];
static bool owner_read;          // in this request

// The Dir of path ("" is the root), named name.
static void dirof(const char *path, const char *name, Dir *d)
{
    bool dir = kind(path) == 2;
    if (!owner_read) { sysname_get(owner, sizeof(owner)); owner_read = true; }
    memset(d, 0, sizeof(*d));
    d->qid = qidof(path, dir);
    // A storage mount (/fram) served read-write is a directory files can
    // be made in and removed from: Linux checks these bits itself before
    // it asks (2026-12-02, step 4: `rm` said "Permission denied"). So is
    // one inside an import (/n/beta/fram): the board there decides, and
    // says why in words if it can't.
    int f, n;
    bool writable = dir && S->serving != SRV_RO &&
                    ((is_mount(path) && fs_df(path, &f, &n) == 0) || mnt_link_of(path) >= 0);
    d->mode = dir ? (DMDIR | (writable ? 0775 : 0555)) : (S->serving == SRV_RO ? 0444 : 0664);
    d->length = dir ? 0 : file_size(path);
    d->name = name;
    d->uid = d->gid = d->muid = owner;
}

/* ── replies ───────────────────────────────────────────────────────── */

// A reply begins: r emptied, its type and tag set; the caller fills in
// the rest and sends it with reply().
static Fcall *answer(uint8_t type, uint16_t tag)
{
    memset(&r, 0, sizeof(r));
    r.type = type;
    r.tag = tag;
    return &r;
}

static void reply(Fcall *f)
{
    unsigned n = convS2M(f, rbuf, sizeof(rbuf));
    if (n) link_send(cur, rbuf, n);
}

static void rerror(uint16_t tag, const char *why)
{
    answer(Rerror, tag)->ename = why;
    reply(&r);
}

// The local errstr without the local path in front ("/dev/rtc: RTC ...
// not answering" -> "RTC ... not answering").
static void rerror_errstr(uint16_t tag, const char *what)
{
    const char *e = errstr();
    if (e[0] == '/') {
        const char *c = strstr(e, ": ");
        if (c) e = c + 2;
    }
    rerror(tag, e[0] ? e : what);
}

static Sfid *findfid(uint32_t fid)
{
    for (int i = 0; i < SRV_NFID; i++)
        if (S->fids[i].used && S->fids[i].fid == fid) return &S->fids[i];
    return 0;
}

static Sfid *newfid(uint32_t fid)
{
    for (int i = 0; i < SRV_NFID; i++)
        if (!S->fids[i].used) {
            memset(&S->fids[i], 0, sizeof(S->fids[i]));
            S->fids[i].used = true;
            S->fids[i].fid = fid;
            return &S->fids[i];
        }
    return 0;
}

/* ── the requests ──────────────────────────────────────────────────── */

static void s_version(Fcall *t)
{
    memset(S->fids, 0, sizeof(S->fids));                    // a new session
    answer(Rversion, t->tag);
    // The client's msize, at most what this link takes in: P9_MSIZE from
    // another board, more from the PC (Linux wants at least 4096; we
    // still send at most iounit, 1 KB, of data: see link.cpp).
    uint32_t most = link_msize(cur);
    S->msize = t->msize < most ? t->msize : most;
    r.msize = S->msize;
    r.version = strncmp(t->version, "9P2000", 6) == 0 ? P9_VERSION : "unknown";
    reply(&r);
}

static void s_attach(Fcall *t)
{
    if (findfid(t->fid)) { rerror(t->tag, "fid in use"); return; }
    if (t->afid != NOFID) { rerror(t->tag, "no authentication required"); return; }
    Sfid *f = newfid(t->fid);
    if (!f) { rerror(t->tag, "too many open files (8)"); return; }
    f->path[0] = '\0';
    f->isdir = true;
    answer(Rattach, t->tag);
    r.qid = qidof("", true);
    reply(&r);
}

static void s_walk(Fcall *t)
{
    Sfid *f = findfid(t->fid);
    if (!f) { rerror(t->tag, "unknown fid"); return; }
    if (f->open) { rerror(t->tag, "walk from an open fid"); return; }
    Sfid *nf = 0;
    if (t->newfid != t->fid) {
        if (findfid(t->newfid)) { rerror(t->tag, "fid in use"); return; }
    }

    char path[SRV_PATH];
    strcpy(path, f->path);
    bool dir = f->isdir;
    answer(Rwalk, t->tag);
    const char *why = "file does not exist";
    for (int i = 0; i < t->nwname; i++) {
        const char *w = t->wname[i];
        char next[SRV_PATH];
        if (!strcmp(w, "..")) {
            strcpy(next, path);
            char *s = strrchr(next, '/');
            if (s) *s = '\0';
        } else {
            if (!w[0] || !strcmp(w, ".") || strchr(w, '/')) { why = "not a valid name"; break; }
            if (snprintf(next, sizeof(next), "%s/%s", path, w) >= (int)sizeof(next)) { why = "name too long"; break; }
        }
        int k = kind(next);
        if (k == 0) break;
        strcpy(path, next);
        dir = (k == 2);
        r.wqid[r.nwqid++] = qidof(path, dir);
    }
    if (r.nwqid == 0 && t->nwname > 0) {
        // Plan 9's own wording, exactly: Linux's 9P client turns it into
        // "no such file" (ENOENT) only then, which `cp` needs to create a
        // new file (2026-12-02, step 4); with the name in front it was
        // "Unknown error 526". Clients put the path in front themselves.
        rerror(t->tag, why);
        return;
    }
    if (r.nwqid == t->nwname) {               // all the way: the fid exists
        nf = (t->newfid == t->fid) ? f : newfid(t->newfid);
        if (!nf) { rerror(t->tag, "too many open files (8)"); return; }
        strcpy(nf->path, path);
        nf->isdir = dir;
    }
    reply(&r);   // fewer qids than names: the walk stopped there, no new fid
}

static void s_open(Fcall *t)
{
    Sfid *f = findfid(t->fid);
    if (!f) { rerror(t->tag, "unknown fid"); return; }
    if (f->open) { rerror(t->tag, "already open"); return; }
    int rw = t->mode & 3;
    bool writing = (rw == OWRITE || rw == ORDWR || (t->mode & OTRUNC));
    if (writing && f->isdir) { rerror(t->tag, "is a directory"); return; }
    if (writing && S->serving == SRV_RO) { rerror(t->tag, "read-only (serve -r)"); return; }
    f->open = true;
    f->mode = t->mode;
    f->wrote = false;
    f->vlen = 0;
    f->complete = false;
    answer(Ropen, t->tag);
    r.qid = qidof(f->path, f->isdir);
    r.iounit = SRV_IOUNIT;
    reply(&r);
}

static void s_read(Fcall *t)
{
    Sfid *f = findfid(t->fid);
    if (!f) { rerror(t->tag, "unknown fid"); return; }
    if (!f->open || (f->mode & 3) == OWRITE) { rerror(t->tag, "not open for reading"); return; }
    if (f->isdir) {                     // the entries as Dirs, back to back
        if (t->offset == 0) { f->diridx = 0; f->diroff = 0; }
        else if (t->offset != f->diroff) { rerror(t->tag, "directory read at a bad offset"); return; }
        uint32_t max = t->count < S->msize - IOHDRSZ ? t->count : S->msize - IOHDRSZ;
        if (max > sizeof(data)) max = sizeof(data);   // a big msize (the PC): still 1 KB
        uint32_t used = 0;
        char name[FS_NAME_MAX], path[SRV_PATH];
        while (child(f->path, f->diridx, name, sizeof(name))) {
            if (snprintf(path, sizeof(path), "%s/%s", f->path, name) >= (int)sizeof(path)) {
                f->diridx++;                  // a name too long to be a path: skip it
                continue;
            }
            Dir d;
            dirof(path, name, &d);
            unsigned m = convD2M(&d, (uint8_t *)data + used, max - used);
            if (m == 0) break;            // no room: the next read continues here
            used += m;
            f->diridx++;
        }
        if (used == 0 && child(f->path, f->diridx, name, sizeof(name))) {
            rerror(t->tag, "count too small for a directory entry");
            return;
        }
        f->diroff += used;
        answer(Rread, t->tag);
        r.count = used;
        r.data = data;
        reply(&r);
        return;
    }

    // A read at an offset reads there (fs_pread): another board's
    // /dev/fram or /dev/mem is read 256 bytes at a time by hexdump. But a
    // value read at offset 0 that came back shorter than asked is the whole
    // value: a read past it is the end, without reading the device again
    // (a read-and-clear device such as /dev/buttons would lose a press).
    uint32_t max = t->count < S->msize - IOHDRSZ ? t->count : S->msize - IOHDRSZ;
    if (max > sizeof(data)) max = sizeof(data);
    int n = 0;
    bool past_end = t->offset > 0xFFFFFFFFull ||
                    (t->offset > 0 && f->complete && t->offset >= f->vlen);
    if (!past_end) {
        int fd = fs_open(f->path);
        if (fd < 0) { rerror_errstr(t->tag, "can't open"); return; }
        n = fs_pread(fd, data, max, (uint32_t)t->offset);
        fs_close(fd);
        if (n < 0) { rerror_errstr(t->tag, "read failed"); return; }
        if (t->offset == 0) { f->vlen = n; f->complete = (uint32_t)n < max; }
    }
    answer(Rread, t->tag);
    r.count = n;
    r.data = data;
    reply(&r);
}

static void s_write(Fcall *t)
{
    Sfid *f = findfid(t->fid);
    if (!f) { rerror(t->tag, "unknown fid"); return; }
    if (!f->open || (f->mode & 3) == OREAD) { rerror(t->tag, "not open for writing"); return; }
    if (S->serving == SRV_RO) { rerror(t->tag, "read-only (serve -r)"); return; }
    int mode = FS_RDWR;                                   // devices ignore it
    if (!is_device(f->path))
        mode = ((f->mode & OTRUNC) && !f->wrote) ? FS_CREATE : FS_APPEND;
    int fd = fs_open(f->path, mode);
    if (fd < 0) { rerror_errstr(t->tag, "can't open"); return; }
    int n = fs_write(fd, t->data, t->count);
    fs_close(fd);
    if (n < 0) { rerror_errstr(t->tag, "write failed"); return; }
    f->wrote = true;
    answer(Rwrite, t->tag);
    r.count = n;
    reply(&r);
}

// Create a file on a mount ("/fram"): fid is the directory, and becomes
// the new file, open. An existing file is emptied, as Plan 9's create does.
static void s_create(Fcall *t)
{
    Sfid *f = findfid(t->fid);
    if (!f) { rerror(t->tag, "unknown fid"); return; }
    if (f->open) { rerror(t->tag, "already open"); return; }
    if (S->serving == SRV_RO) { rerror(t->tag, "read-only (serve -r)"); return; }
    if (!is_mount(f->path) && mnt_link_of(f->path) < 0) { rerror(t->tag, "files can only be made on a mount (/fram) or inside an import"); return; }
    if (t->perm & DMDIR) { rerror(t->tag, "no directories on a mount yet"); return; }
    const char *nm = t->name;
    if (!nm[0] || !strcmp(nm, ".") || !strcmp(nm, "..") || strchr(nm, '/')) { rerror(t->tag, "not a valid name"); return; }
    char path[SRV_PATH];
    if (snprintf(path, sizeof(path), "%s/%s", f->path, nm) >= (int)sizeof(path)) { rerror(t->tag, "name too long"); return; }
    int fd = fs_open(path, FS_CREATE);
    if (fd < 0) { rerror_errstr(t->tag, "can't create"); return; }
    int n = fs_write(fd, "", 0);
    fs_close(fd);
    if (n < 0) { rerror_errstr(t->tag, "can't create"); return; }
    strcpy(f->path, path);
    f->isdir = false;
    f->open = true;
    f->mode = t->mode | OTRUNC;        // the first write replaces, later ones add
    f->wrote = false;
    f->vlen = 0;
    f->complete = false;
    answer(Rcreate, t->tag);
    r.qid = qidof(path, false);
    r.iounit = SRV_IOUNIT;
    reply(&r);
}

static void s_stat(Fcall *t)
{
    Sfid *f = findfid(t->fid);
    if (!f) { rerror(t->tag, "unknown fid"); return; }
    const char *name = strrchr(f->path, '/');
    name = name ? name + 1 : "/";
    Dir d;
    dirof(f->path, name, &d);
    static uint8_t st[STATFIXLEN + 3 * 16 + SRV_PATH];
    unsigned n = convD2M(&d, st, sizeof(st));
    if (!n) { rerror(t->tag, "stat too big"); return; }
    answer(Rstat, t->tag);
    r.nstat = n;
    r.stat = st;
    reply(&r);
}

// Remove a file on a mount. The fid goes, whether it worked or not (9P).
static void s_remove(Fcall *t)
{
    Sfid *f = findfid(t->fid);
    if (!f) { rerror(t->tag, "unknown fid"); return; }
    f->used = false;
    if (S->serving == SRV_RO) { rerror(t->tag, "read-only (serve -r)"); return; }
    if (mount_entry(f->path, 0) != 1) {
        rerror(t->tag, is_device(f->path) ? "a device can't be removed" : "only files on a mount (/fram) can be removed");
        return;
    }
    if (fs_remove(f->path) < 0) { rerror_errstr(t->tag, "remove failed"); return; }
    answer(Rremove, t->tag);
    reply(&r);
}

// A file on a mount that stores files (/fram: it has free space to
// report), not /proc's job files.
static bool storage_file(const char *path)
{
    if (mount_entry(path, 0) != 1) return false;
    for (int i = 0; i < fs_mount_count(); i++) {
        const char *m = fs_mount_name(i);
        int f, t;
        if (starts_dir(path, m)) return fs_df(m, &f, &t) == 0;
    }
    return false;
}

// wstat: a new name for a file on a mount (mv; 9P renames within a
// directory, so the name has no '/'), and what Linux sends before `>` on
// an existing file (see below). Other fields must say "don't touch" (~0,
// or "" for strings), as Plan 9's nulldir.
static void s_wstat(Fcall *t)
{
    Sfid *f = findfid(t->fid);
    if (!f) { rerror(t->tag, "unknown fid"); return; }
    if (S->serving == SRV_RO) { rerror(t->tag, "read-only (serve -r)"); return; }
    Dir d;
    char strs[96];
    if (convM2D(t->stat, t->nstat, &d, strs, sizeof(strs)) == 0) { rerror(t->tag, "not a valid stat"); return; }
    // What Linux sends (2026-12-02, step 4): `echo x > file` on an
    // existing file is first a wstat of length 0 with a new mtime. Times:
    // none kept yet, so a new one is taken and ignored. Length 0 empties
    // a file on a storage mount (/fram); a device or a /proc file has no
    // length to change, so it's taken as is (the write that follows
    // replaces its value). Anything else is refused in words.
    if (d.mode != ~0u) { rerror(t->tag, "changing permissions: not supported"); return; }
    if ((d.uid && d.uid[0]) || (d.gid && d.gid[0])) { rerror(t->tag, "changing the owner: not supported"); return; }
    if (d.length != ~0ull) {
        if (d.length != 0) { rerror(t->tag, "changing a file's length: only to 0 (empty it)"); return; }
        if (f->isdir) { rerror(t->tag, "is a directory"); return; }
        if (storage_file(f->path)) {
            int fd = fs_open(f->path, FS_CREATE);
            if (fd < 0) { rerror_errstr(t->tag, "can't empty it"); return; }
            int n = fs_write(fd, "", 0);
            fs_close(fd);
            if (n < 0) { rerror_errstr(t->tag, "can't empty it"); return; }
        }
    }
    if (!d.name[0]) {                                      // nothing to rename
        answer(Rwstat, t->tag);
        reply(&r);
        return;
    }
    if (mount_entry(f->path, 0) != 1) {
        rerror(t->tag, is_device(f->path) ? "a device can't be renamed" : "only files on a mount (/fram) can be renamed");
        return;
    }
    if (strchr(d.name, '/') || !strcmp(d.name, ".") || !strcmp(d.name, "..")) {
        rerror(t->tag, "a new name, without '/' (9P renames within a directory)");
        return;
    }
    char to[SRV_PATH];
    const char *slash = strrchr(f->path, '/');
    int dirlen = (int)(slash - f->path);
    if (snprintf(to, sizeof(to), "%.*s/%s", dirlen, f->path, d.name) >= (int)sizeof(to)) { rerror(t->tag, "name too long"); return; }
    if (fs_rename(f->path, to) < 0) { rerror_errstr(t->tag, "rename failed"); return; }
    strcpy(f->path, to);
    answer(Rwstat, t->tag);
    reply(&r);
}

static void s_clunk(Fcall *t)
{
    Sfid *f = findfid(t->fid);
    if (!f) { rerror(t->tag, "unknown fid"); return; }
    f->used = false;
    answer(Rclunk, t->tag);
    reply(&r);
}

// The link of the import a path is inside of, or -1. The import's own
// name (/n/pc itself: ls asks its details) is this board's, not a hop.
static int hop_of(const char *path)
{
    int k = mnt_link_of(path);
    const char *prefix;
    bool up;
    if (k < 0 || !mnt_import_state(k, &prefix, &up)) return -1;
    return path[strlen(prefix)] == '/' ? k : -1;
}

// The import (its link) a request reaches, or -1: a walk's end, or the
// fid's path for what reads, writes or lists it.
static int hop_link(Fcall *t)
{
    if (t->type == Tversion || t->type == Tauth || t->type == Tattach ||
        t->type == Tflush || t->type == Tclunk) return -1;
    Sfid *f = findfid(t->fid);
    if (!f) return -1;
    if (t->type != Twalk) return hop_of(f->path);
    char path[SRV_PATH];
    int n = snprintf(path, sizeof(path), "%s", f->path);
    for (int i = 0; i < t->nwname && n < (int)sizeof(path); i++)
        n += snprintf(path + n, sizeof(path) - n, "/%s", t->wname[i]);
    return hop_of(path);
}

bool srv_request(int link, uint8_t *msg, unsigned n)
{
    if (link < 0 || link >= NLINK) return true;
    cur = link;
    S = &sess[link];
    Fcall *t = &t_in;
    if (convM2S(msg, n, t) != n) return true;   // not a valid message: no tag to answer
    int via = S->serving != SRV_OFF ? hop_link(t) : -1;
    if (via >= 0) {
        if (via == link) { rerror(t->tag, "not served: back over the link it came in on (a loop)"); return true; }
        if (mnt_wait_link() >= 0) return false;   // the client waits itself: put it aside
    }
    owner_read = false;
    if (S->serving == SRV_OFF) {
        char name[16], why[ERRMAX];
        sysname_get(name, sizeof(name));
        snprintf(why, sizeof(why), "%s doesn't serve (no serve line)", name);
        rerror(t->tag, why);
        return true;
    }
    switch (t->type) {
    case Tversion: s_version(t); break;
    case Tauth:    rerror(t->tag, "no authentication required"); break;
    case Tattach:  s_attach(t); break;
    case Tflush:                         // every request is answered at once
        answer(Rflush, t->tag);
        reply(&r);
        break;
    case Twalk:    s_walk(t); break;
    case Topen:    s_open(t); break;
    case Tread:    s_read(t); break;
    case Twrite:   s_write(t); break;
    case Tclunk:   s_clunk(t); break;
    case Tcreate:  s_create(t); break;
    case Tremove:  s_remove(t); break;
    case Tstat:    s_stat(t); break;
    case Twstat:   s_wstat(t); break;
    default:       rerror(t->tag, "not a request"); break;
    }
    return true;
}
