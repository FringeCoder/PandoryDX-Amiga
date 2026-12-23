/* SPDX-License-Identifier: GPL-2.0-only
 * Copyright (C) 2026 FringeCoder */
/* Add-on between RetroArch and the Amiga emulator (PUAE) on the Pandora Box DX. Everything is passed on, except:
 *  - cabinet buttons (wired as keyboard letters) are not typed on the Amiga
 *  - a small settings menu: hold D and E together for about a second. Choices are kept per game on the stick.
 * Build options: BASE = emulator to use, A500 / LIGHT = other starting values. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef short s16; typedef unsigned long size_t_;
#define EXPORT __attribute__((visibility("default")))
extern void *dlopen(const char *, int); extern void *dlsym(void *, const char *); extern char *getenv(const char *);
extern int open(const char *, int, ...); extern long read(int, void *, unsigned long); extern long write(int, const void *, unsigned long);
extern int close(int); extern long lseek(int, long, int); extern int mkdir(const char *, unsigned); extern int rename(const char *, const char *);
extern int unlink(const char *); extern int fsync(int); extern int snprintf(char *, unsigned long, const char *, ...);
#ifndef BASE
#define BASE "puae"
#endif
static const char *env(const char *n, const char *d) { const char *v = getenv(n); return v && *v ? v : d; }
static void *core;
static void *sym(const char *n) { if (!core) core = dlopen(env("TB_CORE", "/mnt/sdcard/pandory/cores/" BASE "_libretro.so"), 1); return core ? dlsym(core, n) : 0; }
#define CALL(type, name) ((type)sym(name))
static int same(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

/* ---- settings ---- */
struct var { const char *key, *value; };
struct choice { const char *value, *text; };
struct item { const char *text, *key, *key2; int restart; struct choice c[7]; };
static const struct item items[] = {
    { "Amiga model *", "puae_model", 0, 1, { {"A1200","A1200"}, {"A1200OG","A1200, no extra memory"}, {"A500","A500"}, {"A500OG","A500, small memory"} } },
    { "TV system *", "puae_video_standard", 0, 1, { {"PAL auto","Europe (PAL)"}, {"NTSC","America (NTSC)"} } },
    { "Picture size", "puae_zoom_mode", "puae_crop", 0, { {"auto","Automatic"}, {"none","Full"}, {"small","Zoom small"}, {"medium","Zoom medium"}, {"large","Zoom large"}, {"maximum","Zoom maximum"} } },
    { "Screen updates", "puae_gfx_framerate", 0, 0, { {"disabled","Every frame"}, {"1","Every 2nd (faster)"}, {"2","Every 3rd (fastest)"} } },
    { "Drawing", "puae_immediate_blits", 0, 0, { {"waiting","Normal"}, {"immediate","Instant"}, {"false","Loose"} } },
    { "CPU accuracy *", "puae_cpu_compatibility", 0, 1, { {"normal","Normal"}, {"compatible","Better (slower)"}, {"exact","Exact (very slow)"} } },
    { "Sound quality", "puae_sound_interpol", 0, 0, { {"anti","Normal"}, {"none","Simple (faster)"}, {"sinc","Best (slower)"} } },
    { "Sound filter", "puae_sound_filter", 0, 0, { {"emulated","Like an Amiga"}, {"off","Off (faster)"}, {"on","Always on"} } },
    { "Disk speed", "puae_floppy_speed", 0, 0, { {"100","Normal"}, {"200","2x"}, {"400","4x"}, {"800","8x"} } },
    { "Disk noise", "puae_floppy_sound", 0, 0, { {"90","Quiet"}, {"100","Off"}, {"60","Loud"} } },
    { "Mouse speed", "puae_mouse_speed", 0, 0, { {"100","Normal"}, {"50","Slow"}, {"150","Fast"}, {"200","Very fast"} } },
    { "Buttons type letters", "puae_physical_keyboard_pass_through", 0, 0, { {"disabled","No"}, {"enabled","Yes"} } },
};
#define NI ((int)(sizeof items / sizeof *items))
#define ROWS (NI + 3)
static signed char pick[NI];              /* choice made in the menu, -1 = none */
static int picked, changed, dirty, need_restart;
static const char *const start_values[][2] = {
    { "puae_physical_keyboard_pass_through", "disabled" },
#ifdef LIGHT
    { "puae_gfx_framerate", "1" }, { "puae_sound_interpol", "none" }, { "puae_sound_filter", "off" },
#endif
#ifdef A500
    { "puae_model", "A500" },
#endif
};
typedef _Bool (*envf)(unsigned, void *); static envf real_env; static int pixfmt; /* 1 = 32 bit, 2 = 565 */
static const char *for_key(const struct item *it, const char *key, const char *v) {   /* the newer emulator calls "none" "disabled" */
    return it->key2 && same(key, it->key2) && same(v, "none") ? "disabled" : v;
}
static _Bool my_env(unsigned cmd, void *d) {
    unsigned i; struct var *v = d; _Bool ok;
    if (cmd == 15 && v && v->key) {
        for (i = 0; i < NI; i++)
            if (pick[i] >= 0 && picked && (same(v->key, items[i].key) || (items[i].key2 && same(v->key, items[i].key2)))) {
                v->value = for_key(&items[i], v->key, items[i].c[(int)pick[i]].value); return 1; }
        for (i = 0; i < sizeof start_values / sizeof *start_values; i++)
            if (same(v->key, start_values[i][0])) { v->value = start_values[i][1]; return 1; }
    }
    if (cmd == 17 && changed && d) { changed = 0; *(_Bool *)d = 1; return 1; }
    ok = real_env ? real_env(cmd, d) : 0;
    if (cmd == 10 && ok && d) pixfmt = *(int *)d;
    return ok;
}
static int current(int i) {               /* index of the value in use, -1 = something not in our list */
    struct var v = { items[i].key, 0 }; int k;
    if (pick[i] >= 0) return pick[i];
    if ((!my_env(15, &v) || !v.value) && items[i].key2) { v.key = items[i].key2; v.value = 0; my_env(15, &v); }
    if (!v.value) return 0;
    for (k = 0; k < 7 && items[i].c[k].value; k++) if (same(v.value, for_key(&items[i], v.key, items[i].c[k].value))) return k;
    return -1;
}

/* ---- per-game file: named after the size and last part of the game's zip ---- */
static char fname[200];
static const char *dir(void) { return env("TB_SET", "/media/usb0/pandory_config/amiga-settings"); }
static void find_name(const char *path) {
    static u8 b[4096]; u32 h = 2166136261u; long size, n, i; int f;
    fname[0] = 0;
    if (!path || (f = open(path, 0)) < 0) return;
    size = lseek(f, 0, 2); lseek(f, size > (long)sizeof b ? size - (long)sizeof b : 0, 0);
    n = read(f, b, sizeof b); close(f); if (n <= 0) return;
    for (i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
    snprintf(fname, sizeof fname, "%s/%08x-%ld.txt", dir(), h, size);
}
static void load_picks(void) {
    static char b[2048]; long n; int f, i, k; char *p, *eq, *e;
    for (i = 0; i < NI; i++) pick[i] = -1;
    picked = 1; if (!fname[0] || (f = open(fname, 0)) < 0) return;
    n = read(f, b, sizeof b - 1); close(f); if (n <= 0) return; b[n] = 0;
    for (p = b; *p; p = e) {
        for (eq = 0, e = p; *e && *e != '\n'; e++) if (*e == '=' && !eq) eq = e;
        if (*e) *e++ = 0;
        if (!eq || eq >= e) continue;
        *eq = 0;
        for (i = 0; i < NI; i++) if (same(p, items[i].key))
            for (k = 0; k < 7 && items[i].c[k].value; k++) if (same(eq + 1, items[i].c[k].value)) pick[i] = (signed char)k;
    }
}
static void save_picks(void) {
    static char b[2048], tmp[210]; int i, n = 0, f, ok;
    if (!dirty || !fname[0]) return;
    dirty = 0;
    for (i = 0; i < NI; i++) if (pick[i] >= 0) n += snprintf(b + n, sizeof b - (unsigned)n, "%s=%s\n", items[i].key, items[i].c[(int)pick[i]].value);
    if (!n) { unlink(fname); return; }
    mkdir(dir(), 0755); snprintf(tmp, sizeof tmp, "%s.tmp", fname);
    f = open(tmp, 01 | 0100 | 01000, 0644); if (f < 0) return;
    ok = write(f, b, (unsigned long)n) == n; fsync(f); close(f);
    if (ok) rename(tmp, fname); else unlink(tmp);
}

/* ---- drawing ---- */
#include "font.h"
typedef void (*vidf)(const void *, unsigned, unsigned, size_t_); static vidf real_video;
static const void *last; static unsigned lw, lh; static size_t_ lpitch;
#define BUF (1500 * 600 * 4)
static u32 buf[BUF / 4];
static void my_video(const void *d, unsigned w, unsigned h, size_t_ p) { if (d) { last = d; lw = w; lh = h; lpitch = p; } if (real_video) real_video(d, w, h, p); }
static void px(int x, int y, u32 rgb) {
    if (x < 0 || y < 0 || x >= (int)lw || y >= (int)lh) return;
    if (pixfmt == 1) buf[(unsigned)y * lw + (unsigned)x] = rgb;
    else ((u16 *)buf)[(unsigned)y * lw + (unsigned)x] = (u16)((rgb >> 8 & 0xf800) | (rgb >> 5 & 0x7e0) | (rgb >> 3 & 0x1f));
}
static int sx, sy;                         /* size of one letter dot */
static void box(int x, int y, int w, int h, u32 c) { int i, j; for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) px(i, j, c); }
static void text(int x, int y, const char *s, u32 c) {
    int r, k;
    for (; *s; s++, x += 6 * sx) if (*s >= 32 && *s < 127)
        for (r = 0; r < 11; r++) for (k = 0; k < 6; k++) if (font[*s - 32][r] >> (5 - k) & 1) box(x + k * sx, y + r * sy, sx, sy, c);
}
static int row;
static void draw_menu(void) {
    unsigned bpp = pixfmt == 1 ? 4 : 2, y; int w, h, x0, y0, i, n, top, line;
    if (!last || (size_t_)lw * lh * bpp > sizeof buf) return;
    for (y = 0; y < lh; y++) { const u8 *s = (const u8 *)last + y * lpitch; u8 *d = (u8 *)buf + y * lw * bpp; unsigned k; for (k = 0; k < lw * bpp; k++) d[k] = s[k]; }
    sx = lw >= 1200 ? 4 : lw >= 560 ? 2 : 1; sy = lh >= 400 ? 2 : 1; line = 11 * sy;
    n = ((int)lh - 34 * sy) / line; if (n > ROWS) n = ROWS;
    if (n < 1) n = 1;
    top = row - n / 2; if (top > ROWS - n) top = ROWS - n;
    if (top < 0) top = 0;
    w = 51 * 6 * sx; h = (n * 11 + 32) * sy; x0 = ((int)lw - w) / 2; y0 = ((int)lh - h) / 2;
    if (x0 < 0) x0 = 0;
    box(x0, y0, w, h, 0x10183c); box(x0, y0, w, 14 * sy, 0x2c4c9c);
    text(x0 + 6 * sx, y0 + 2 * sy, "AMIGA SETTINGS (this game only)", 0xffffff);
    for (i = 0; i < n; i++) {
        int r = top + i, yy = y0 + (16 + i * 11) * sy; u32 c = r == row ? 0xffe050 : 0xd0d8f0;
        if (r == row) box(x0, yy, w, line, 0x24367c);
        if (r < NI) {
            int k = current(r);
            text(x0 + 6 * sx, yy, items[r].text, c);
            text(x0 + 25 * 6 * sx, yy, k < 0 ? "(other)" : items[r].c[k].text, c);
        } else text(x0 + 6 * sx, yy, r == NI ? (need_restart ? "Restart game (needed for your * change)" : "Restart game") : r == NI + 1 ? "Back to standard settings" : "Close menu", c);
    }
    text(x0 + 6 * sx, y0 + (18 + n * 11) * sy, "Stick: choose/change  A: select  B: close", 0x90a0d0);
    if (real_video) real_video(buf, lw, lh, (size_t_)lw * bpp);
}

/* ---- controls and main loop ---- */
typedef void (*vfn)(void); typedef void (*vp)(void *); typedef s16 (*istate)(unsigned, unsigned, unsigned, unsigned); typedef size_t_ (*abatch)(const s16 *, size_t_);
static vfn real_poll; static istate real_state; static abatch real_audio;
static int is_open, mute, held, rep; static unsigned before;
static unsigned pads(void) { unsigned m = 0, i; for (i = 0; i < 12; i++) if (real_state && real_state(0, 1, 0, i)) m |= 1u << i; return m; }
static s16 my_state(unsigned p, unsigned dev, unsigned idx, unsigned id) { return mute || !real_state ? 0 : real_state(p, dev, idx, id); }
#define COMBO (1u << 8 | 1u << 10)         /* cabinet buttons D and E */
static void change(int dirn) {
    int n = 0, k;
    if (row >= NI) return;
    while (n < 7 && items[row].c[n].value) n++;
    k = current(row); k = k < 0 ? 0 : (k + dirn + n) % n;
    pick[row] = (signed char)k; dirty = changed = 1; if (items[row].restart) need_restart = 1;
}
static void close_menu(void) { is_open = 0; save_picks(); }
static void menu_frame(void) {
    static const s16 quiet[882 * 2]; unsigned now, hit; int i;
    if (real_poll) real_poll();
    now = pads(); hit = now & ~before;
    if (now == before && (now & 0xf0)) { if (++rep > 18 && rep % 5 == 0) hit = now & 0xf0; } else rep = 0;
    before = now;
    if (hit & 1u << 4) row = (row + ROWS - 1) % ROWS;
    if (hit & 1u << 5) row = (row + 1) % ROWS;
    if (hit & 1u << 6) change(-1);
    if (hit & 1u << 7) change(1);
    if (hit & 1u << 0) {
        if (row < NI) change(1);
        else if (row == NI) { vfn f = CALL(vfn, "retro_reset"); need_restart = 0; close_menu(); if (f) f(); }
        else if (row == NI + 1) { for (i = 0; i < NI; i++) { if (pick[i] >= 0 && items[i].restart) need_restart = 1; pick[i] = -1; } dirty = changed = 1; }
        else close_menu();
    }
    if (hit & 1u << 1) close_menu();
    draw_menu();
    if (real_audio) real_audio(quiet, 882);
}
EXPORT void retro_run(void) {
    static vfn f; unsigned now;
    if (is_open) { menu_frame(); return; }
    if (!f) f = CALL(vfn, "retro_run");
    if (f) f();
    now = pads();
    if (mute && !now) mute = 0;             /* the game gets the controls back once all buttons are released */
    held = !mute && (now & COMBO) == COMBO ? held + 1 : 0;
    if (held >= 40 && last) { held = 0; is_open = mute = 1; before = now; rep = 0; row = 0; }
}

/* ---- the rest of libretro ---- */
#define V0(n) EXPORT void n(void) { vfn f = CALL(vfn, #n); if (f) f(); }
#define V1(n) EXPORT void n(void *a) { vp f = CALL(vp, #n); if (f) f(a); }
V0(retro_reset) V0(retro_cheat_reset)
V1(retro_get_system_info) V1(retro_get_system_av_info) V1(retro_set_audio_sample)
static int started;                        /* the emulator reads its settings when it starts, so wait until the game is known */
EXPORT void retro_init(void) { started = 0; }
static void start_core(void) { vfn f = CALL(vfn, "retro_init"); if (!started && f) f(); started = 1; }
EXPORT void retro_deinit(void) { vfn f = CALL(vfn, "retro_deinit"); save_picks(); if (started && f) f(); started = 0; is_open = mute = held = 0; last = 0; }
EXPORT void retro_unload_game(void) { vfn f = CALL(vfn, "retro_unload_game"); save_picks(); if (started && f) f(); }
EXPORT void retro_set_environment(envf cb) { vp f = CALL(vp, "retro_set_environment"); real_env = cb; if (f) f((void *)my_env); }
EXPORT void retro_set_video_refresh(vidf cb) { vp f = CALL(vp, "retro_set_video_refresh"); real_video = cb; if (f) f((void *)my_video); }
EXPORT void retro_set_audio_sample_batch(abatch cb) { vp f = CALL(vp, "retro_set_audio_sample_batch"); real_audio = cb; if (f) f((void *)cb); }
EXPORT void retro_set_input_poll(vfn cb) { vp f = CALL(vp, "retro_set_input_poll"); real_poll = cb; if (f) f((void *)cb); }
EXPORT void retro_set_input_state(istate cb) { vp f = CALL(vp, "retro_set_input_state"); real_state = cb; if (f) f((void *)my_state); }
EXPORT unsigned retro_api_version(void) { unsigned (*f)(void) = sym("retro_api_version"); return f ? f() : 1; }
EXPORT unsigned retro_get_region(void) { unsigned (*f)(void) = sym("retro_get_region"); return f ? f() : 0; }
EXPORT void retro_set_controller_port_device(unsigned a, unsigned b) { void (*f)(unsigned, unsigned) = sym("retro_set_controller_port_device"); if (f) f(a, b); }
EXPORT size_t_ retro_serialize_size(void) { size_t_ (*f)(void) = sym("retro_serialize_size"); return f ? f() : 0; }
EXPORT _Bool retro_serialize(void *d, size_t_ n) { _Bool (*f)(void *, size_t_) = sym("retro_serialize"); return f ? f(d, n) : 0; }
EXPORT _Bool retro_unserialize(const void *d, size_t_ n) { _Bool (*f)(const void *, size_t_) = sym("retro_unserialize"); return f ? f(d, n) : 0; }
EXPORT void retro_cheat_set(unsigned a, _Bool b, const char *c) { void (*f)(unsigned, _Bool, const char *) = sym("retro_cheat_set"); if (f) f(a, b, c); }
EXPORT _Bool retro_load_game(const void *g) {
    _Bool (*f)(const void *) = sym("retro_load_game");
    find_name(g ? *(const char *const *)g : 0); load_picks(); start_core();
    return f ? f(g) : 0;
}
EXPORT _Bool retro_load_game_special(unsigned a, const void *g, size_t_ n) { _Bool (*f)(unsigned, const void *, size_t_) = sym("retro_load_game_special"); start_core(); return f ? f(a, g, n) : 0; }
EXPORT void *retro_get_memory_data(unsigned id) { void *(*f)(unsigned) = sym("retro_get_memory_data"); return f ? f(id) : 0; }
EXPORT size_t_ retro_get_memory_size(unsigned id) { size_t_ (*f)(unsigned) = sym("retro_get_memory_size"); return f ? f(id) : 0; }
