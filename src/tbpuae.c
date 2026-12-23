/* SPDX-License-Identifier: GPL-2.0-only
 * Copyright (C) 2026 FringeCoder */
/* Trackball add-on for the Amiga emulator (PUAE) on the Pandora Box DX.
 * Sits between RetroArch and puae_libretro.so, asks the trackball board for movement once per frame
 * and hands the real distance to the emulator as a mouse. Everything else is passed on unchanged.
 * While a game runs, the serial port is hidden so the ball does not also act as joystick directions. */
typedef unsigned char u8; typedef unsigned long size_t_; typedef short s16;
#define EXPORT __attribute__((visibility("default")))
extern void *dlopen(const char *, int); extern void *dlsym(void *, const char *);
extern int open(const char *, int, ...); extern long read(int, void *, unsigned long); extern long write(int, const void *, unsigned long);
extern int close(int); extern int rename(const char *, const char *); extern int access(const char *, int);
extern int tcgetattr(int, void *); extern int tcsetattr(int, int, const void *); extern void cfmakeraw(void *);
extern char *getenv(const char *); extern int snprintf(char *, unsigned long, const char *, ...); extern unsigned long strlen(const char *);
#define O_RDWR 2
#define O_WRONLY 1
#define O_CREAT 0100
#define O_NOCTTY 0400
#define O_APPEND 02000
#define O_NONBLOCK 04000

static const char *env(const char *n, const char *d) { const char *v = getenv(n); return v && *v ? v : d; }
static void *core;
static void *sym(const char *n) {
    if (!core) core = dlopen(env("TB_CORE", "/mnt/sdcard/pandory/cores/puae_libretro.so"), 1 /* RTLD_LAZY */);
    return core ? dlsym(core, n) : 0;
}

/* ---- settings and log ---- */
static int speed = 100, flipx = 0, flipy = 0, slowwait = 6;
static int number_after(const char *s, const char *key, int def) {
    for (; *s; s++) {
        const char *a = s, *k = key;
        while (*k && *a == *k) { a++; k++; }
        if (!*k && *a == '=') { int v = 0, any = 0; a++; while (*a >= '0' && *a <= '9' && v < 10000) { v = v * 10 + (*a++ - '0'); any = 1; } return any ? v : def; }
    }
    return def;
}
static void load_settings(void) {
    char b[1024]; int f = open(env("TB_CONF", "/media/usb0/pandory_config/trackball.txt"), 0); long n;
    if (f < 0) return;
    n = read(f, b, sizeof b - 1); close(f); if (n <= 0) return; b[n] = 0;
    speed = number_after(b, "speed", 100); flipx = number_after(b, "flipx", 0); flipy = number_after(b, "flipy", 0);
    slowwait = number_after(b, "slowwait", 6);
    if (slowwait < 1) slowwait = 1;
    if (slowwait > 25) slowwait = 25;
    if (speed < 5) speed = 5;
    if (speed > 1000) speed = 1000;
}

/* ---- trackball ---- */
static int port = -1, hidden, asked, gap, countdown, remx, remy, spread; static unsigned frames, replies, zeros, smalls; static long sumx, sumy;
static u8 buf[6]; static int have; static int accx, accy, mx, my;
static char pname[128], hname[140];
static void unhide(void) { if (hidden) { rename(hname, pname); hidden = 0; } }
static void tb_open(void) {
    unsigned long t[64];
    if (port >= 0) return;
    snprintf(pname, sizeof pname, "%s", env("TB_PORT", "/dev/ttyUSB0"));
    snprintf(hname, sizeof hname, "%s.tb", pname);
    if (access(pname, 0) != 0 && access(hname, 0) == 0) rename(hname, pname);   /* left over from a crash */
    port = open(pname, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (port < 0) return;
    if (tcgetattr(port, t) == 0) { cfmakeraw(t); tcsetattr(port, 0, t); }
    if (rename(pname, hname) == 0) hidden = 1;
    have = accx = accy = mx = my = asked = countdown = remx = remy = spread = 0; gap = 1; frames = replies = zeros = smalls = 0; sumx = sumy = 0;
}
static void save_log(const char *when) {
    char b[240]; int f, n;
    n = snprintf(b, sizeof b, "%s: port=%s frames=%u replies=%u zero=%u small=%u total_x=%ld total_y=%ld speed=%d slowwait=%d core=%s\n", when,
                 port >= 0 ? "ok" : "NOT OPENED", frames, replies, zeros, smalls, sumx, sumy, speed, slowwait, core ? "ok" : "NOT LOADED");
    f = open(env("TB_LOG", "/media/usb0/pandory_config/trackball-log.txt"), O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (f >= 0) { if (n > 0 && write(f, b, strlen(b))) {} close(f); }
}
static void tb_close(void) {
    unhide();
    save_log("exit");
    if (port >= 0) { close(port); port = -1; }
}
__attribute__((destructor)) static void on_exit_(void) { unhide(); }
static int scale(int *acc, int v) { int o; *acc += v * speed; o = *acc / 100; *acc -= o * 100; return o; }
static int part(int *rem) { int o = spread > 1 ? *rem / spread : *rem; *rem -= o; return o; }
/* The board answers 0 for anything under 5 steps since the last question, so slow rolls vanish when it is
 * asked every frame. Ask less often while the ball is slow (up to slowwait frames) and every frame when it
 * is fast, and spread each slow step over the frames it covers so the pointer still glides. */
static void tb_poll(void) {
    static const u8 ask = 0xAA; u8 r[64]; long n, i; int got = 0;
    mx = my = 0;
    if (port < 0) return;
    if (++frames == 500 || frames == 3000) save_log("playing");
    while ((n = read(port, r, sizeof r)) > 0)
        for (i = 0; i < n; i++) {
            if (have == 0 && r[i] != 0x88) continue;
            buf[have++] = r[i];
            if (have == 6) {
                have = 0;
                if (buf[5] != 0x99) continue;
                { int x = (signed char)buf[1], y = -(int)(signed char)buf[2], ax, ay, m;
                  if (flipx) x = -x;
                  if (flipy) y = -y;
                  ax = x < 0 ? -x : x; ay = y < 0 ? -y : y; m = ax > ay ? ax : ay;
                  sumx += x; sumy += y; replies++; got = 1;
                  if (m == 0) zeros++;
                  else if (m < 15) smalls++;
                  remx += scale(&accx, x); remy += scale(&accy, y); spread = m ? gap : 1;
                  gap = m ? (15 * gap + m - 1) / m : slowwait;
                  if (gap > slowwait) gap = slowwait;
                  if (gap < 1) gap = 1; }
            }
        }
    if (got) { asked = 0; countdown = gap - 1; }
    else if (asked && ++asked > 6) { asked = 0; countdown = 0; }      /* answer got lost */
    if (!asked) { if (countdown > 0) countdown--; else if (write(port, &ask, 1) == 1) asked = 1; }
    mx = part(&remx); my = part(&remy);
    if (spread > 1) spread--;
}

/* ---- libretro ---- */
typedef void (*vfn)(void); typedef void (*vp)(void *); typedef s16 (*istate)(unsigned, unsigned, unsigned, unsigned);
static vfn real_poll; static istate real_state;
static void my_poll(void) { if (real_poll) real_poll(); tb_poll(); }
static s16 my_state(unsigned p, unsigned dev, unsigned idx, unsigned id) {
    if (p == 0 && (dev & 0xff) == 2 && port >= 0) { if (id == 0) return (s16)mx; if (id == 1) return (s16)my; }
    return real_state ? real_state(p, dev, idx, id) : 0;
}
#define CALL(type, name) ((type)sym(name))
#define V0(n) EXPORT void n(void) { vfn f = CALL(vfn, #n); if (f) f(); }
#define V1(n) EXPORT void n(void *a) { vp f = CALL(vp, #n); if (f) f(a); }
V0(retro_init) V0(retro_reset) V0(retro_cheat_reset)
V1(retro_get_system_info) V1(retro_get_system_av_info) V1(retro_set_environment) V1(retro_set_video_refresh)
V1(retro_set_audio_sample) V1(retro_set_audio_sample_batch)
EXPORT void retro_run(void) { static vfn f; if (!f) f = CALL(vfn, "retro_run"); if (f) f(); }
EXPORT void retro_deinit(void) { vfn f = CALL(vfn, "retro_deinit"); if (f) f(); unhide(); }
EXPORT void retro_set_input_poll(vfn cb) { vp f = CALL(vp, "retro_set_input_poll"); real_poll = cb; if (f) f((void *)my_poll); }
EXPORT void retro_set_input_state(istate cb) { vp f = CALL(vp, "retro_set_input_state"); real_state = cb; if (f) f((void *)my_state); }
EXPORT unsigned retro_api_version(void) { unsigned (*f)(void) = sym("retro_api_version"); return f ? f() : 1; }
EXPORT unsigned retro_get_region(void) { unsigned (*f)(void) = sym("retro_get_region"); return f ? f() : 0; }
EXPORT void retro_set_controller_port_device(unsigned a, unsigned b) { void (*f)(unsigned, unsigned) = sym("retro_set_controller_port_device"); if (f) f(a, b); }
EXPORT size_t_ retro_serialize_size(void) { size_t_ (*f)(void) = sym("retro_serialize_size"); return f ? f() : 0; }
EXPORT _Bool retro_serialize(void *d, size_t_ n) { _Bool (*f)(void *, size_t_) = sym("retro_serialize"); return f ? f(d, n) : 0; }
EXPORT _Bool retro_unserialize(const void *d, size_t_ n) { _Bool (*f)(const void *, size_t_) = sym("retro_unserialize"); return f ? f(d, n) : 0; }
EXPORT void retro_cheat_set(unsigned a, _Bool b, const char *c) { void (*f)(unsigned, _Bool, const char *) = sym("retro_cheat_set"); if (f) f(a, b, c); }
EXPORT _Bool retro_load_game(const void *g) { _Bool (*f)(const void *) = sym("retro_load_game"); _Bool ok; load_settings(); tb_open(); save_log("start"); ok = f ? f(g) : 0; if (!ok) { save_log("game did not load"); tb_close(); } return ok; }
EXPORT _Bool retro_load_game_special(unsigned a, const void *g, size_t_ n) { _Bool (*f)(unsigned, const void *, size_t_) = sym("retro_load_game_special"); return f ? f(a, g, n) : 0; }
EXPORT void retro_unload_game(void) { vfn f = CALL(vfn, "retro_unload_game"); tb_close(); if (f) f(); }
EXPORT void *retro_get_memory_data(unsigned a) { void *(*f)(unsigned) = sym("retro_get_memory_data"); return f ? f(a) : 0; }
EXPORT size_t_ retro_get_memory_size(unsigned a) { size_t_ (*f)(unsigned) = sym("retro_get_memory_size"); return f ? f(a) : 0; }
