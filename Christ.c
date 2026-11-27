/* Christ.c — "Jesus Christ, The Light of the World"
 *
 * Linux/macOS:
 *   gcc Christ.c -o Christ -lm -O2
 *   ./Christ
 *
 * Windows MSVC:
 *   cl Christ.c
 *   Christ.exe
 */

#define _DEFAULT_SOURCE
#define _USE_MATH_DEFINES

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <signal.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#define sleep_ms(ms) Sleep(ms)
#else
#include <unistd.h>
#include <sys/ioctl.h>
#define sleep_ms(ms) usleep((ms) * 1000)
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MINROWS 20
#define MINCOLS 80

static int rows = 24, cols = 80;

static int crossTop, crossBottom, startRow;
static int cy, cx;
static int crossHeight, crossHalfW, rayMaxD;

static int *bri = NULL;
static int *gph = NULL;
static int *col = NULL;

static int *rx = NULL, *ry = NULL, *rd = NULL;
static int rayN = 0;

static volatile int resizeNeeded = 1;
static volatile int exitRequested = 0;

static const char *glyphs[7] = {
    " ",
    ".",
    ":",
    "+",
    "*",
    "#",
    "\xE2\x96\x88"  /* UTF-8 full block: █ */
};

static const char *LINES[] = {
    "Jesus Christ",
    "The Word became flesh and dwelt among us. - John 1:14",
    "I am the Way, the Truth, and the Life. - John 14:6",
    "I am the Light of the world. - John 8:12",
    "I am the Good Shepherd. - John 10:11",
    "King of kings, Lord of lords. - Rev 19:16",
    "Alpha and Omega, the Beginning and the End. - Rev 1:8, 22:13",
    "God is light, and in Him is no darkness at all. - 1 John 1:5",
    "                                                            ",
    "                                                            ",
    "                                                            "
};

static int NLINES = (int)(sizeof(LINES) / sizeof(LINES[0]));

static char *disp = NULL;
static int typed = 0;
static int totalChars = 0;
static int done = 0;

static char *out = NULL;
static size_t outCap = 0;

static int min_int(int a, int b) {
    return a < b ? a : b;
}

static int max_int(int a, int b) {
    return a > b ? a : b;
}

static void *xmalloc(size_t n) {
    void *p = malloc(n);
    if (!p) {
        fprintf(stderr, "Out of memory\n");
        exit(1);
    }
    return p;
}

static double now_ms(void) {
#ifdef _WIN32
    return (double)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
#endif
}

static int gIdx(int b) {
    if (b > 85) return 6;
    if (b > 60) return 5;
    if (b > 40) return 4;
    if (b > 22) return 3;
    if (b > 10) return 2;
    return 1;
}

static void paint(int x, int y, int gi, int r, int g, int b, int br) {
    if (br <= 0) return;
    if (x < 0 || x >= cols || y < 0 || y >= rows) return;

    int idx = y * cols + x;

    if (br > bri[idx]) {
        bri[idx] = br;
        gph[idx] = gi;
        col[3 * idx] = r;
        col[3 * idx + 1] = g;
        col[3 * idx + 2] = b;
    }
}

static void compute_layout(void) {
    int namesLines = NLINES;
    int gapRows = 3;

    int nameStart = rows - namesLines;

    int usable = nameStart - gapRows;
    if (usable < 0) usable = 0;

    int maxHRows = usable;

    int maxHCols = (2 * cols) / 3;

    crossHeight = min_int(maxHRows, maxHCols);

    if (crossHeight > 16) crossHeight = 16;
    if (crossHeight < 5) crossHeight = min_int(5, usable);
    if (crossHeight < 1) crossHeight = 1;

    crossTop = (usable - crossHeight) / 2;
    if (crossTop < 0) crossTop = 0;

    crossBottom = crossTop + crossHeight - 1;
    if (crossBottom < crossTop) crossBottom = crossTop;

    startRow = crossBottom + gapRows;
    if (startRow + namesLines > rows) startRow = rows - namesLines;

    int maxCrossBottom = startRow - gapRows - 1;

    if (crossBottom > maxCrossBottom) {
        crossBottom = maxCrossBottom;
        if (crossBottom < crossTop) crossBottom = crossTop;
    }

    if (crossTop < 0) crossTop = 0;
    if (crossBottom < crossTop) crossBottom = crossTop;

    int topArm = max_int(1, crossHeight / 4);
    cy = crossTop + topArm;
    if (cy > crossBottom) cy = crossBottom;

    cx = cols / 2;

    crossHalfW = (crossHeight * 3) / 4 - 3;
    if (crossHalfW > cx) crossHalfW = cx;
    if (crossHalfW < 2) crossHalfW = 2;

    rayMaxD = crossHalfW + 6;
    if (rayMaxD < 5) rayMaxD = 5;
}

static void allocate(void) {
    free(bri);
    free(gph);
    free(col);
    free(disp);
    free(rx);
    free(ry);
    free(rd);
    free(out);

    int ncells = rows * cols;

    bri = (int *)xmalloc((size_t)ncells * sizeof(int));
    gph = (int *)xmalloc((size_t)ncells * sizeof(int));
    col = (int *)xmalloc((size_t)ncells * 3 * sizeof(int));

    disp = (char *)xmalloc((size_t)NLINES * cols);

    int rayCap = 64 * rayMaxD + 1;

    rx = (int *)xmalloc((size_t)rayCap * sizeof(int));
    ry = (int *)xmalloc((size_t)rayCap * sizeof(int));
    rd = (int *)xmalloc((size_t)rayCap * sizeof(int));

    size_t est = (size_t)ncells * 30 + (size_t)rows * 8 + 32;

    out = (char *)xmalloc(est);
    outCap = est;

    rayN = 0;

    memset(bri, 0, (size_t)ncells * sizeof(int));
    memset(gph, 0, (size_t)ncells * sizeof(int));
    memset(col, 0, (size_t)ncells * 3 * sizeof(int));
    memset(disp, 0, (size_t)NLINES * cols);
}

static void terminal_size(int *r, int *c) {
    *r = 0;
    *c = 0;

#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO si;

    if (GetConsoleScreenBufferInfo(h, &si)) {
        *r = si.srWindow.Bottom - si.srWindow.Top + 1;
        *c = si.srWindow.Right - si.srWindow.Left + 1;
    }
#else
    struct winsize ws;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0) {
        *r = ws.ws_row;
        *c = ws.ws_col;
    }
#endif
}

static void precompute_rays(void) {
    rayN = 0;

    for (int fam = 0; fam < 2; fam++) {
        double base = fam * (M_PI / 32.0);

        for (int a = 0; a < 32; a++) {
            double ang = base + a * M_PI / 16.0;

            double dx = cos(ang) * 1.5;   /* width longer */
            double dy = sin(ang) * 1.0;   /* height as is */

            int vertical = (fabs(cos(ang)) < 0.3);

            for (int d = 1; d <= rayMaxD; d++) {
                if (vertical && (d % 2)) continue;  /* fewer vertical rays */

                int x = cx + (int)round(dx * d);
                int y = cy + (int)round(dy * d);

                if (x < 0 || x >= cols) continue;
                if (y < 0) continue;

                if (y > crossBottom) break;

                rx[rayN] = x;
                ry[rayN] = y;
                rd[rayN] = d;

                rayN++;
            }
        }
    }
}

static void update_names(void) {
    int rem = typed;

    for (int i = 0; i < NLINES; i++) {
        char *dest = disp + i * cols;

        int n = (int)strlen(LINES[i]);

        int take = min_int(n, cols);
        if (take > rem) take = rem;

        if (take > 0) memcpy(dest, LINES[i], take);
        dest[take] = 0;

        rem -= take;
    }

    if (typed >= totalChars) done = 1;
}

static void fill(double t) {
    memset(bri, 0, (size_t)rows * cols * sizeof(int));

    int starRadiusMax = max_int(crossHeight, crossHalfW);
    starRadiusMax = min_int(starRadiusMax, min_int(cols, rows) / 2);
    if (starRadiusMax < 3) starRadiusMax = 3;

    double g = t / 4.0;
    if (g > 1.0) g = 1.0;
    g = g * g * (3.0 - 2.0 * g);

    double starRadiusF = 1.0 + (double)(starRadiusMax - 1) * g;

    double starScale = 60.0 / (double)starRadiusMax;

    /* --- 1. STAR: taller start (vertical factor 2.0) --- */
    for (int y = 0; y <= crossBottom; y++) {
        for (int x = 0; x < cols; x++) {
            double d = hypot((double)(x - cx), (double)(y - cy) * 2.0);

            if (d < starRadiusF) {
                int b = (int)(60.0 - d * starScale);
                if (b > 0) paint(x, y, gIdx(b), 255, 240, 170, b);
            }
        }
    }

    /* --- 2. WAVES: circles from the cross intersection --- */
    double waveScale = 3.0 + (double)cols / 20.0;

    double R1 = (t - 4.0) * waveScale;
    double R2 = (t - 7.0) * waveScale;
    double R3 = (t - 10.0) * waveScale;

    for (int y = 0; y <= crossBottom; y++) {
        for (int x = 0; x < cols; x++) {
            double d = hypot((double)(x - cx), (double)(y - cy) * 2.0);

            double w = 0.0;

            if (R1 > 0) w += exp(-((d - R1) * (d - R1)) / 20.0);
            if (R2 > 0) w += exp(-((d - R2) * (d - R2)) / 20.0);
            if (R3 > 0) w += exp(-((d - R3) * (d - R3)) / 20.0);

            int b = (int)(w * 55.0);
            if (b > 0) paint(x, y, gIdx(b), 120, 170, 255, b);
        }
    }

    /* --- 3. THE PROPORTIONAL CROSS --- */
    double m = t < 4.0 ? 0.0 : (t - 4.0) / 2.0;
    if (m > 1.0) m = 1.0;

    int vTop = crossTop;
    int vBot = crossBottom;

    int hT = cy;
    int hB = cy + 1;

    int hL = cx - crossHalfW;
    int hR = cx + crossHalfW;

    for (int y = 0; y <= crossBottom; y++) {
        for (int x = 0; x < cols; x++) {
            int inV = (x >= cx - 1 && x <= cx + 1 && y >= vTop && y <= vBot);
            int inH = (y >= hT && y <= hB && x >= hL && x <= hR);

            if (inV || inH) {
                int b = (int)(95 * m);

                int r = 255, g2 = 215, bl = 90;

                if (x >= cx - 1 && x <= cx + 1 && y >= hT && y <= hB) {
                    r = 255; g2 = 255; bl = 255;
                }

                paint(x, y, 6, r, g2, bl, b);
            }
        }
    }

    /* --- 4. RAYS --- */
    if (t >= 10.0) {
        double rFade = (t - 10.0) / 3.0;
        if (rFade > 1.0) rFade = 1.0;

        double reach = (double)rayMaxD;

        for (int k = 0; k < rayN; k++) {
            double pulse = 55.0 + 30.0 * sin(t * 1.4 + k * 0.11);

            int b = (int)(pulse * rFade * (1.0 - (double)rd[k] / reach));

            if (b > 0) paint(rx[k], ry[k], gIdx(b), 255, 220, 90, b);
        }
    }

    /* --- 5. GREEN GRASS: linear 8s fade, dark -> lighter green --- */
    double gGrass = t / 8.0;
    if (gGrass > 1.0) gGrass = 1.0;

    int gTop = crossBottom + 1;
    int gBot = startRow - 1;

    for (int y = gTop; y <= gBot; y++) {
        for (int x = 0; x < cols; x++) {
            int v = (x * 11 + y * 23) % 31;

            int r = 20, g2 = 90, bl = 30;
            int gi = 1, b = 25;

            if (v < 4)       { gi = 4; b = 45; r = 40; g2 = 160; bl = 50; }
            else if (v < 9)  { gi = 3; b = 38; r = 30; g2 = 140; bl = 45; }
            else if (v < 20) { gi = 1; b = 25; }
            else             { gi = 2; b = 20; r = 20; g2 = 80; bl = 30; }

            b = b * (100 - (y - gTop) * 25) / 100;

            b = (int)(b * gGrass);

            if (b > 0) paint(x, y, gi, r, g2, bl, b);
        }
    }
}

static size_t appendStr(char *p, const char *s, size_t rem) {
    size_t n = strlen(s);
    if (n > rem) n = rem;
    memcpy(p, s, n);
    return n;
}

static size_t appendInt(char *p, int v, size_t rem) {
    char t[16];
    int n = snprintf(t, sizeof(t), "%d", v);
    if (n < 0) n = 0;
    if (n > rem) n = rem;
    memcpy(p, t, n);
    return n;
}

static size_t appendChar(char *p, int c, size_t rem) {
    if (rem < 1) return 0;
    p[0] = (char)c;
    return 1;
}

static void render(void) {
    size_t rem = outCap;
    char *p = out;
    size_t n;

    n = appendStr(p, "\033[H", rem);
    p += n;
    rem -= n;

    for (int y = 0; y < rows; y++) {
        int cur = -1;

        if (y < startRow) {
            for (int x = 0; x < cols; x++) {
                int idx = y * cols + x;

                if (bri[idx] > 0) {
                    int key = (col[3 * idx] << 16) |
                              (col[3 * idx + 1] << 8) | col[3 * idx + 2];

                    if (key != cur) {
                        n = appendStr(p, "\033[38;2;", rem);
                        p += n;
                        rem -= n;

                        n = appendInt(p, col[3 * idx], rem);
                        p += n;
                        rem -= n;

                        n = appendChar(p, ';', rem);
                        p += n;
                        rem -= n;

                        n = appendInt(p, col[3 * idx + 1], rem);
                        p += n;
                        rem -= n;

                        n = appendChar(p, ';', rem);
                        p += n;
                        rem -= n;

                        n = appendInt(p, col[3 * idx + 2], rem);
                        p += n;
                        rem -= n;

                        n = appendStr(p, "m", rem);
                        p += n;
                        rem -= n;

                        cur = key;
                    }

                    n = appendStr(p, glyphs[gph[idx]], rem);
                    p += n;
                    rem -= n;
                } else {
                    n = appendChar(p, ' ', rem);
                    p += n;
                    rem -= n;

                    cur = -1;
                }
            }

            if (cur != -1) {
                n = appendStr(p, "\033[0m", rem);
                p += n;
                rem -= n;
                cur = -1;
            }
        } else {
            int i = y - startRow;

            const char *line = (i >= 0 && i < NLINES) ? (disp + i * cols) : "";

            int len = (int)strlen(line);

            int pad = (cols - len) / 2;

            for (int k = 0; k < pad; k++) {
                n = appendChar(p, ' ', rem);
                p += n;
                rem -= n;
            }

            if (len > 0) {
                n = appendStr(p, "\033[1;33m", rem);
                p += n;
                rem -= n;

                n = appendStr(p, line, rem);
                p += n;
                rem -= n;

                n = appendStr(p, "\033[0m", rem);
                p += n;
                rem -= n;
            }

            int tail = cols - pad - len;
            for (int k = 0; k < tail; k++) {
                n = appendChar(p, ' ', rem);
                p += n;
                rem -= n;
            }
        }

        /*
           THE FIX: the last row must NOT emit a trailing newline.
           A '\n' on the bottom row of the alt screen scrolls the
           entire screen up one line — that scroll is the
           "jumping" you see. Every row is already painted to
           exactly `cols` columns, so the last row is complete.
        */
        if (y < rows - 1) {
            n = appendChar(p, '\n', rem);
            p += n;
            rem -= n;
        }
    }

    fwrite(out, (size_t)(p - out), 1, stdout);
    fflush(stdout);
}

static void handler(int sig) {
    (void)sig;
    exitRequested = 1;
}

#ifdef SIGWINCH
static void winch_handler(int sig) {
    (void)sig;
    resizeNeeded = 1;
}
#endif

static void enter_alt_screen(void) {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);

    DWORD mode = 0;

    if (GetConsoleMode(h, &mode)) {
        SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);

        printf("\033[?1049h\033[?25l\033[2J\033[H");
    } else {
        system("cls");
    }

    fflush(stdout);

    CONSOLE_CURSOR_INFO ci;

    if (GetConsoleCursorInfo(h, &ci)) {
        ci.bVisible = 0;
        ci.dwSize = 1;

        SetConsoleCursorInfo(h, &ci);
    }
#else
    printf("\033[?1049h\033[?25l\033[2J\033[H");
    fflush(stdout);
#endif
}

static void leave_alt_screen(void) {
    printf("\033[?1049l\033[?25h\n");
    fflush(stdout);

#ifdef _WIN32
    system("cls");
#endif
}

int main(void) {
    setvbuf(stdout, NULL, _IOFBF, 1 << 20);

    signal(SIGINT, handler);
    signal(SIGTERM, handler);

#ifdef SIGWINCH
    signal(SIGWINCH, winch_handler);
#endif

    int r, c;

    terminal_size(&r, &c);

    if (r < MINROWS || c < MINCOLS) {
        printf("Terminal too small. Minimum: %d rows, %d columns.\n",
               MINROWS, MINCOLS);

        fflush(stdout);

        return 1;
    }

    rows = r;
    cols = c;

    totalChars = 0;

    for (int i = 0; i < NLINES; i++) {
        totalChars += (int)strlen(LINES[i]);
    }

    compute_layout();
    allocate();
    precompute_rays();
    update_names();

    enter_alt_screen();

    double start = now_ms();
    int frame = 0;

    const double TARGET_FPS = 60.0;
    const double frameMs = 1000.0 / TARGET_FPS;

    int lingerLeft = 8000;

    for (;;) {
        if (exitRequested) {
            break;
        }

        double t = (now_ms() - start) / 1000.0;

#ifdef _WIN32
        int r2, c2;

        terminal_size(&r2, &c2);

        if (r2 > 0 && c2 > 0) {
            int newRows = max_int(r2, MINROWS);
            int newCols = max_int(c2, MINCOLS);

            if (newRows != rows || newCols != cols) {
                resizeNeeded = 1;
            }
        }
#endif

        if (resizeNeeded) {
            int r2, c2;

            terminal_size(&r2, &c2);

            if (r2 > 0 && c2 > 0) {
                int newRows = max_int(r2, MINROWS);
                int newCols = max_int(c2, MINCOLS);

                if (newRows != rows || newCols != cols) {
                    rows = newRows;
                    cols = newCols;

                    compute_layout();
                    allocate();
                    precompute_rays();

                    memset(disp, 0, (size_t)NLINES * cols);

                    update_names();

                    printf("\033[2J\033[H");
                    fflush(stdout);
                }
            }

            resizeNeeded = 0;
        }

        fill(t);

        if (t >= 12.0) {
            if (frame % 4 == 0) {
                typed++;
            }

            update_names();
        }

        render();

        frame++;

        if (done) {
            while (lingerLeft > 0) {
                int chunk = min_int(20, lingerLeft);

                sleep_ms(chunk);

                lingerLeft -= chunk;

                if (exitRequested) {
                    break;
                }

#ifdef _WIN32
                int r2, c2;

                terminal_size(&r2, &c2);

                if (r2 > 0 && c2 > 0) {
                    int newRows = max_int(r2, MINROWS);
                    int newCols = max_int(c2, MINCOLS);

                    if (newRows != rows || newCols != cols) {
                        resizeNeeded = 1;
                        break;
                    }
                }
#endif

                if (resizeNeeded) {
                    break;
                }
            }

            if (exitRequested) {
                break;
            }

            if (resizeNeeded) {
                continue;
            }

            if (lingerLeft <= 0) {
                break;
            }
        }

        double target = start + (frame + 1) * frameMs;

        double now = now_ms();

        if (target < now) {
            target = now + frameMs;
        }

        int frameSleepLeft = 0;

        double delta = target - now;

        if (delta > 0) {
            frameSleepLeft = (int)ceil(delta);
        }

        while (frameSleepLeft > 0) {
            int chunk = min_int(10, frameSleepLeft);

            sleep_ms(chunk);

            frameSleepLeft -= chunk;

            if (exitRequested) {
                break;
            }

#ifdef _WIN32
            int r2, c2;

            terminal_size(&r2, &c2);

            if (r2 > 0 && c2 > 0) {
                int newRows = max_int(r2, MINROWS);
                int newCols = max_int(c2, MINCOLS);

                if (newRows != rows || newCols != cols) {
                    resizeNeeded = 1;
                    break;
                }
            }
#endif

            if (resizeNeeded) {
                break;
            }
        }

        if (exitRequested) {
            break;
        }

        if (resizeNeeded) {
            continue;
        }
    }

    leave_alt_screen();

    free(bri);
    free(gph);
    free(col);
    free(disp);
    free(rx);
    free(ry);
    free(rd);
    free(out);

    return 0;
}
