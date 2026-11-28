# ✝ Christ — "Jesus Christ, The Light of the World"

A single-file ANSI/UTF-8 terminal animation: a glowing cross rising over grass, light radiating from it, waves of light spreading outward, and Scripture lines typed in beneath. It runs on Linux, macOS, and Windows with no libraries beyond the C standard library.

https://github.com/user-attachments/assets/0ceb15dd-865a-4143-9a2d-246754aadc33

```
        .          ✚ rays of light fade out from the cross
      .:+*█*+:.    the cross is painted in gold, intersection in white
   .... Grass fades in below (dark → lighter green)

   Jesus Christ
   The Word became flesh and dwelt among us. - John 1:14
   I am the Way, the Truth, and the Life. - John 14:6
   ... lines type in one character at a time, centered, gold
```

## Build & run

**Linux / macOS**

```sh
gcc Christ.c -o Christ -lm -O2
./Christ
```

(`cc` works the same as `gcc`; clang is fine too.)

**Windows (MSVC)**

```bat
cl Christ.c
Christ.exe
```

**Windows (MinGW / MSYS2 / WSL)** — use the Linux command.

## Requirements

- A terminal at least **20 rows × 80 columns**. Smaller terminals print a message and exit.
- **Truecolor** support (`ESC[38;2;r;g;b` color codes) for full effect: modern GNOME Terminal, Konsole, Windows Terminal, iTerm2, Kitty, WezTerm all work. Terminals without truecolor show glyphs in default colors — the animation still runs.
- A UTF-8 locale so the full-block glyph `█` renders (Linux/macOS default; on MSVC set your console to UTF-8).

## What you'll see, second by second

| Time | Scene |
|------|-------|
| 0–4s | A star of light grows at the center of the screen. |
| 4–6s | The cross fades in — gold arms, white intersection. |
| 4–13s | Waves of light ripple outward from the cross, three pulses. |
| 4–8s | Grass fades in below the cross, dark green to lighter. |
| 10s+ | Rays of light stream out from the cross, pulsing. |
| 12s+ | The names and verses type in beneath, one character per quarter-second. |
| ~35s | All lines typed; the scene lingers for 8 seconds, then exits cleanly. |

Press **Ctrl-C** at any time — the terminal is restored to normal (the program leaves the alternate screen and shows the cursor).

## The Scripture lines

1. `Jesus Christ`
2. *The Word became flesh and dwelt among us.* — John 1:14
3. *I am the Way, the Truth, and the Life.* — John 14:6
4. *I am the Light of the world.* — John 8:12
5. *I am the Good Shepherd.* — John 10:11
6. *King of kings, Lord of lords.* — Revelation 19:16
7. *Alpha and Omega, the Beginning and the End.* — Revelation 1:8, 22:13
8. *God is light, and in Him is no darkness at all.* — 1 John 1:5

To change them, edit the `LINES[]` array near the top of `Christ.c`. Add or remove lines freely; the layout adapts automatically. The trailing blank lines add spacing between the grass and the text.

## How it works (brief)

- **Single file, no dependencies** beyond libc: `stdio`, `stdlib`, `math`, `signal`, `time`, plus `unistd`/`sys/ioctl.h` on Unix, `windows.h` on Windows.
- Runs in the **alternate screen buffer** (`ESC[?1049h`) so your scrollback is untouched; restores the cursor and main screen on exit.
- Each frame computes brightness for every cell (star, waves, cross, rays, grass), picks a glyph by brightness (` . : + * # █`), picks a color, then builds one big output buffer with truecolor codes — emitted in a single `fwrite` per frame at ~60 FPS.
- **Terminal resize** is handled live: layout recomputed, buffers reallocated (Unix via `SIGWINCH`; Windows by polling console size).
- The last row never emits a trailing newline — that's the fix for the "jumping screen" on small terminals.

## Troubleshooting

- **"Terminal too small"** → enlarge the window to ≥ 20×80, then run again.
- **Garbage characters / no colors** → your terminal lacks truecolor; try Windows Terminal, GNOME Terminal, iTerm2, Kitty, or WezTerm.
- **Block glyph `█` shows as `?`** → set a UTF-8 locale (Linux/macOS: `LANG=en_US.UTF-8`; MSVC: `chcp 65001`).
- **Build warnings on macOS with clang** → normal, harmless; the binary runs.
