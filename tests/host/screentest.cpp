// screentest: the TFT terminal (dev/screen.cpp, 2026-12-21). What the
// panel shows is read back from its pixels with the font and compared.
#include "dev/screen.cpp"
#include <cstdlib>
#include <string>

static const device_t *dev[4]; static int ndev;
static task_fn_t task;
static stdio_driver_t *drv_on;
void fs_register(const device_t *d) { dev[ndev++] = d; }
void task_register(const char *, task_fn_t f, uint32_t) { task = f; }
void stdio_set_driver_enabled(stdio_driver_t *d, bool) { drv_on = d; }
uint32_t time_us_32(void) { return fake_us; }

static int fails;
#define CHECK(x) do { bool ok = (x); printf("%s %s\n", ok ? "ok  " : "FAIL", #x); if (!ok) fails++; } while (0)
static void out(const std::string &s) { drv_on->out_chars(s.data(), s.size()); }
static int settle(void) { int n = 0; do { task(); n++; } while (busy && n < 1000); return n; }

// A row as the panel shows it; the cursor's cell in { }.
static std::string row(int r)
{
    std::string s;
    uint16_t paper = light ? 0xffff : 0;
    for (int c = 0; c < 80; c++) {
        int found = -1;
        for (int inv = 0; inv < 2 && found < 0; inv++)
            for (int g = 0; g < 191 && found < 0; g++) {
                bool same = true;
                for (int y = 0; y < 10 && same; y++)
                    for (int x = 0; x < 6 && same; x++)
                        same = (panel[r * 10 + y][c * 6 + x] != paper) == (bool)(((font6x10[g][y] >> (7 - x)) & 1) ^ inv);
                if (same) found = g + inv * 1000;
            }
        if (found < 0) { s += "#BAD#"; continue; }
        int g = found % 1000, code = g < 95 ? g + 32 : g + 65;
        std::string ch = code < 128 ? std::string(1, (char)code) : std::string{(char)(0xc0 | code >> 6), (char)(0x80 | (code & 63))};
        s += found >= 1000 ? "{" + ch + "}" : ch;
    }
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}
static void show(const char *what, int a, int b)
{
    settle();
    printf("--- %s\n", what);
    for (int r = a; r <= b; r++) printf("%2d|%s\n", r, row(r).c_str());
}

int main()
{
    dev_screen_register();
    CHECK(ndev == 2 && task && drv_on && panel_lit);
    out("alpha% echo hello\r\nhello\r\nalpha% ");
    show("a prompt", 0, 3);
    out("abc\b \bd\tx");
    show("backspace, tab", 2, 2);
    out("\r\033[Kalpha% cal");
    show("the history's redraw", 2, 2);
    out("\033[H\033[2J");
    out(std::string(80, 'w'));
    show("80 characters: the cursor waits at the edge", 0, 1);
    out("\b \b");
    show("backspace there", 0, 1);
    out("yz1");
    show("81: on the next line", 0, 1);
    out("\033[H\033[2Jkoning Dani\xc3\xabl \xe2\x80\x9chier\xe2\x80\x9d \xe2\x80\x94 25 \xc2\xb0""C \xe2\x82\xac");
    show("UTF-8", 0, 0);
    out("\033[H\033[2J\0337\033[999;999H\033[6n\0338");
    char a[16]; int n = drv_on->in_chars(a, sizeof a);
    printf("size answer: ESC%.*s, then %d\n", n - 1, a + 1, drv_on->in_chars(a, 16));
    CHECK(cr == 0 && cc == 0);
    out("\033[?25l\033[5;10Hhere\033[?25h\033[2;1Hone\033[3;1Hxxxxxx\033[3;3H\033[K\033[35mred?\033[1Z");
    show("cursor moves, erase, codes skipped", 0, 5);
    out("\033[4;1H\033[J");
    show("erase below", 2, 5);
    out("\033[2J\033[H");
    for (int i = 1; i <= 100; i++) out("line " + std::to_string(i) + "\r\n");
    show("scrolled", 0, 2); show("the end", 29, 31);
    CHECK(dev[1]->write("dark\n", 5) == 5); settle();
    CHECK(panel[0][479] == 0 && row(0) == "line 70");
    CHECK(dev[1]->write("off", 3) == 3 && !panel_lit);
    CHECK(dev[1]->write("loud\n", 5) == -1); printf("%s\n", errstr());
    dev[1]->write("light", 5); dev[1]->write("on", 2); settle();

    printf("--- cost\n");
    char c[100]; dev[1]->read(c, sizeof c);
    sent = 0; out("x"); settle(); printf("a character typed: %ld bytes to the panel\n", sent);
    for (int i = 0; i < 32; i++) out("\r\n" + std::string(79, 'a' + i % 26));
    uint32_t worst = 0, all = fake_us; int turns = 0;
    do { uint32_t t = fake_us; task(); turns++; if (fake_us - t > worst) worst = fake_us - t; } while (busy);
    printf("a full page: %d turns, %u ms, the longest %u ms\n", turns, (fake_us - all) / 1000, worst / 1000);
    CHECK(worst <= DRAW_US + 2600);
    dev[1]->read(c, sizeof c); printf("%s", c);

    // anything at all: no write outside, and the panel ends as the text
    srand(1);
    static const char *bits[] = {"\033[", "\033", ";", "H", "J", "K", "6n", "\r\n", "\n", "\b", "\t", "1", "99", "?25l", "?25h", "\0337", "\0338", "A", "B", "C", "D", "text ", "\xc3\xa9", "\xe2\x80", "\xff"};
    for (int i = 0; i < 200000; i++) {
        if (rand() % 4) out(bits[rand() % 25]); else out(std::string(1, (char)(rand() % 256)));
        if (cr < 0 || cr >= ROWS || cc < 0 || cc > COLS) { printf("FAIL cursor %d %d\n", cr, cc); fails++; break; }
        if (i % 50 == 0) task();
        if (i % 5000 == 0) {
            settle(); settle();
            for (int r = 0; r < ROWS; r++) for (int x = 0; x < COLS; x++) if (cell[r][x] < ' ' || (cell[r][x] > 126 && cell[r][x] < 160)) { fails++; printf("FAIL cell %d\n", cell[r][x]); }
            if (memcmp(cell, shown, sizeof cell)) { fails++; printf("FAIL shown\n"); }
            for (int r = 0; r < ROWS; r++) if (row(r).find("#BAD#") != std::string::npos) { fails++; printf("FAIL pixels row %d\n", r); }
        }
    }
    printf("%d failures\n", fails);
    return fails != 0;
}
