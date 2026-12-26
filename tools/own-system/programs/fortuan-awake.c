// fortuan-awake: the few things a desktop would do, for a computer that never sleeps.
//   notes, pads and knobs of any controller count as use: they keep the screen on and bring it back
//   power button   opens the menu (never switches off by itself)
//   lid            closed = the inside screen goes dark, everything else goes on
//   battery        nearly empty AND the screen already dark from long disuse = switches off cleanly. While in use: never.
//   notice         a small pill in the top right corner: the charger is out, the sound card is unplugged, the processor
//                  is hot. What a desktop's status bar would say, and nothing else ever.
#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/dpms.h>
#include <X11/extensions/shape.h>
#include <cairo/cairo-xlib.h>
#include <math.h>
#include <alsa/asoundlib.h>
#include <dirent.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define LIB "/usr/lib/fortuan-system/"
enum { kEmpty = 4, kLow = 15 };  // percent: switches off (when nothing is in use); says so in red

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int readNum(const char* path, int none) {
  FILE* f = fopen(path, "r"); int v = none;
  if (f) { if (fscanf(f, "%d", &v) != 1) v = none; fclose(f); }
  return v;
}
static void run(const char* a, const char* b) {
  if (fork() == 0) { setsid(); execlp(a, a, b, (char*)NULL); _exit(127); }
}

static int screenDark(Display* d) {
  CARD16 level = DPMSModeOn; BOOL on = False;
  return DPMSInfo(d, &level, &on) && on && level != DPMSModeOn;
}
static void used(Display* d) {
  static double last = -10;
  if (now() - last < 1) return;
  last = now();
  XResetScreenSaver(d);
  if (screenDark(d)) DPMSForceLevel(d, DPMSModeOn);
  XFlush(d);
}

// ---- controllers: listens beside Fortuan, takes nothing away from it
static snd_seq_t* seq;
static int port;
static void listenTo(int client, int p) {
  snd_seq_client_info_t* ci; snd_seq_port_info_t* pi;
  snd_seq_client_info_alloca(&ci); snd_seq_port_info_alloca(&pi);
  if (client == SND_SEQ_CLIENT_SYSTEM || snd_seq_get_any_client_info(seq, client, ci) < 0 || snd_seq_client_info_get_type(ci) != SND_SEQ_KERNEL_CLIENT) return;
  if (snd_seq_get_any_port_info(seq, client, p, pi) < 0) return;
  const unsigned need = SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ;
  if ((snd_seq_port_info_get_capability(pi) & need) == need) snd_seq_connect_from(seq, port, client, p);
}
static void openControllers(void) {
  if (snd_seq_open(&seq, "default", SND_SEQ_OPEN_DUPLEX, SND_SEQ_NONBLOCK) < 0) { seq = NULL; return; }
  snd_seq_set_client_name(seq, "fortuan-awake");
  port = snd_seq_create_simple_port(seq, "in", SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_NO_EXPORT, SND_SEQ_PORT_TYPE_APPLICATION);
  snd_seq_connect_from(seq, port, SND_SEQ_CLIENT_SYSTEM, SND_SEQ_PORT_SYSTEM_ANNOUNCE);
  snd_seq_client_info_t* ci; snd_seq_port_info_t* pi;
  snd_seq_client_info_alloca(&ci); snd_seq_port_info_alloca(&pi);
  snd_seq_client_info_set_client(ci, -1);
  while (snd_seq_query_next_client(seq, ci) >= 0) {
    snd_seq_port_info_set_client(pi, snd_seq_client_info_get_client(ci));
    snd_seq_port_info_set_port(pi, -1);
    while (snd_seq_query_next_port(seq, pi) >= 0) listenTo(snd_seq_port_info_get_client(pi), snd_seq_port_info_get_port(pi));
  }
}
static void controllers(Display* d) {
  snd_seq_event_t* e;
  while (snd_seq_event_input(seq, &e) >= 0 && e)
    switch (e->type) {
      case SND_SEQ_EVENT_PORT_START: listenTo(e->data.addr.client, e->data.addr.port); break;
      case SND_SEQ_EVENT_NOTEON: case SND_SEQ_EVENT_NOTEOFF: case SND_SEQ_EVENT_KEYPRESS: case SND_SEQ_EVENT_CONTROLLER:
      case SND_SEQ_EVENT_PGMCHANGE: case SND_SEQ_EVENT_CHANPRESS: case SND_SEQ_EVENT_PITCHBEND: used(d); break;  // not the clock, not "I am here"
      default: break;
    }
}

// ---- lid and power button
static void lid(int closed) {  // the inside screen's light; the picture and the window stay as they are
  static int before[8];
  glob_t g;
  if (glob("/sys/class/backlight/*/brightness", 0, NULL, &g) == 0)
    for (size_t i = 0; i < g.gl_pathc && i < 8; ++i) {
      const int v = readNum(g.gl_pathv[i], -1);
      if (closed && v > 0) before[i] = v;
      FILE* f = fopen(g.gl_pathv[i], "w");
      if (f) { fprintf(f, "%d\n", closed ? 0 : before[i] > 0 ? before[i] : v); fclose(f); }
    }
  globfree(&g);
}
static int openKeys(struct pollfd* p, int most) {
  int n = 0;
  glob_t g;
  if (glob("/dev/input/event*", 0, NULL, &g)) return 0;
  for (size_t i = 0; i < g.gl_pathc && n < most; ++i) {
    const int fd = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    unsigned long key[KEY_MAX / (8 * sizeof(long)) + 1] = {0}, sw[1] = {0};
    const int bits = 8 * sizeof(long);
    if (fd < 0) continue;
    ioctl(fd, EVIOCGBIT(EV_KEY, sizeof key), key);
    ioctl(fd, EVIOCGBIT(EV_SW, sizeof sw), sw);
    if ((key[KEY_POWER / bits] >> (KEY_POWER % bits) & 1) || (sw[0] >> SW_LID & 1)) p[n++] = (struct pollfd){fd, POLLIN, 0};
    else close(fd);
  }
  globfree(&g);
  return n;
}

// ---- the notice. Clicks go through it. It is drawn again only when what it says changes or the screen asks for it.
static struct { Window w; int shown, level, wide, high; char text[200]; double k; } pill;
static void pillDraw(Display* d) {
  if (!pill.shown) return;
  cairo_surface_t* s = cairo_xlib_surface_create(d, pill.w, DefaultVisual(d, DefaultScreen(d)), pill.wide, pill.high);
  cairo_t* c = cairo_create(s);
  const double k = pill.k, h = pill.high, r = h / 2;
  cairo_set_source_rgb(c, 0.075, 0.082, 0.102); cairo_paint(c);
  cairo_new_sub_path(c);   // a fine lighter line around it, so that it stands out on a dark song
  cairo_arc(c, r, r, r - k * 0.5, M_PI / 2, M_PI * 1.5); cairo_arc(c, pill.wide - r, r, r - k * 0.5, -M_PI / 2, M_PI / 2); cairo_close_path(c);
  cairo_set_source_rgb(c, 0.27, 0.29, 0.34); cairo_set_line_width(c, k); cairo_stroke(c);
  if (pill.level > 1) cairo_set_source_rgb(c, 0.96, 0.33, 0.28); else cairo_set_source_rgb(c, 0.96, 0.74, 0.26);
  cairo_arc(c, 15 * k, r, 4 * k, 0, 2 * M_PI); cairo_fill(c);
  cairo_select_font_face(c, "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(c, 12.5 * k);
  cairo_font_extents_t f; cairo_font_extents(c, &f);
  cairo_set_source_rgb(c, 0.91, 0.92, 0.94); cairo_move_to(c, 26 * k, r + (f.ascent - f.descent) / 2); cairo_show_text(c, pill.text);
  cairo_destroy(c); cairo_surface_destroy(s);
}
static void pillSay(Display* d, const char* text, int level) {
  if (!strcmp(text, pill.text) && level == pill.level) return;
  snprintf(pill.text, sizeof pill.text, "%s", text); pill.level = level;
  char at[300]; const char* run = getenv("XDG_RUNTIME_DIR");   // for "About this system" and the check
  if (run) { snprintf(at, sizeof at, "%s/fortuan.notice", run); FILE* o = fopen(at, "w"); if (o) { fprintf(o, "%s\n", text); fclose(o); } }
  if (!*text) { if (pill.shown) { XUnmapWindow(d, pill.w); pill.shown = 0; XFlush(d); } return; }
  const int scr = DefaultScreen(d);
  if (!pill.w) {
    const char* dpi = XGetDefault(d, "Xft", "dpi");
    pill.k = dpi && atof(dpi) >= 48 ? atof(dpi) / 96 : 1;
    XSetWindowAttributes a = {.override_redirect = True, .background_pixel = BlackPixel(d, scr), .event_mask = ExposureMask | VisibilityChangeMask};
    pill.w = XCreateWindow(d, RootWindow(d, scr), 0, 0, 10, 10, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel | CWEventMask, &a);
    XStoreName(d, pill.w, "Fortuan notice");
    XShapeCombineRectangles(d, pill.w, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted);   // no place takes a click
  }
  const double k = pill.k;
  cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 1, 1); cairo_t* c = cairo_create(s);
  cairo_select_font_face(c, "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(c, 12.5 * k);
  cairo_text_extents_t e; cairo_text_extents(c, text, &e);
  cairo_destroy(c); cairo_surface_destroy(s);
  pill.high = (int)lround(28 * k); pill.wide = (int)lround(e.x_advance + 40 * k);
  XRectangle rows[256]; int n = 0;   // the round ends: one strip per line of the picture
  const double r = pill.high / 2.0;
  for (int y = 0; y < pill.high && n < 256; ++y) {
    const double dy = r - (y + 0.5), in = r - sqrt(r * r - dy * dy);
    rows[n++] = (XRectangle){(short)lround(in), (short)y, (unsigned short)(pill.wide - 2 * lround(in)), 1};
  }
  const int gap = (int)lround(12 * k);
  XMoveResizeWindow(d, pill.w, DisplayWidth(d, scr) - pill.wide - gap, gap, pill.wide, pill.high);
  XShapeCombineRectangles(d, pill.w, ShapeBounding, 0, 0, rows, n, ShapeSet, YSorted);
  XMapRaised(d, pill.w); pill.shown = 1;
  pillDraw(d); XFlush(d);
}
static void pillEvents(Display* d) {
  static double raised = -10;
  while (XPending(d)) {
    XEvent e; XNextEvent(d, &e);
    if (e.type == Expose && e.xexpose.count == 0) pillDraw(d);
    // Fortuan's window came in front of it: back on top, once a second at most (two windows must never fight over it)
    if (e.type == VisibilityNotify && e.xvisibility.state != VisibilityUnobscured && pill.shown && now() - raised > 1) { raised = now(); XRaiseWindow(d, pill.w); }
  }
  XFlush(d);
}
static int most(const char* pattern) {   // the largest number in the files of this pattern; -1: there are none
  glob_t g; int v = -1;
  if (glob(pattern, 0, NULL, &g) == 0) for (size_t i = 0; i < g.gl_pathc; ++i) { const int x = readNum(g.gl_pathv[i], -1); if (x > v) v = x; }
  globfree(&g);
  return v;
}

static void look(Display* d) {
  glob_t g;
  int left = -1, draining = 0;
  static int hadUsbSound, slowed = -1; static double out = -1, hot = -100;
  char text[200] = ""; int level = 0;
  #define ADD(lv, ...) do { const size_t n_ = strlen(text); snprintf(text + n_, sizeof text - n_, "%s", n_ ? "   \xc2\xb7   " : ""); const size_t m_ = strlen(text); snprintf(text + m_, sizeof text - m_, __VA_ARGS__); if (lv > level) level = lv; } while (0)
  // a sound card on USB that was there and is not now
  int usb = 0;
  if (glob("/proc/asound/card*/usbid", 0, NULL, &g) == 0) { usb = (int)g.gl_pathc; globfree(&g); }
  if (usb) hadUsbSound = 1; else if (hadUsbSound) ADD(2, "The USB sound card is unplugged");
  // the processor slowed down by heat within the last half minute
  const int count = most("/sys/devices/system/cpu/cpu*/thermal_throttle/core_throttle_count");
  if (slowed >= 0 && count > slowed) hot = now();
  slowed = count;
  if (now() - hot < 30) ADD(1, "Hot: the processor is slowed down");
  if (glob("/sys/class/power_supply/*/capacity", 0, NULL, &g)) { pillSay(d, text, level); return; }
  for (size_t i = 0; i < g.gl_pathc; ++i) {
    char at[512], s[32] = "";
    snprintf(at, sizeof at, "%.*s/scope", (int)(strrchr(g.gl_pathv[i], '/') - g.gl_pathv[i]), g.gl_pathv[i]);
    if (access(at, F_OK) == 0) continue;  // a mouse's or a keyboard's own battery
    snprintf(at, sizeof at, "%.*s/status", (int)(strrchr(g.gl_pathv[i], '/') - g.gl_pathv[i]), g.gl_pathv[i]);
    FILE* f = fopen(at, "r");
    if (f) { if (!fgets(s, sizeof s, f)) s[0] = 0; fclose(f); }
    if (!strncmp(s, "Discharging", 11)) { draining = 1; left = readNum(g.gl_pathv[i], -1); }
  }
  globfree(&g);
  if (!draining || left < 0) out = -1;
  else {   // said in full when the charger comes out, then a small sign that stays until it is back
    if (out < 0) out = now();
    if (left <= kLow) ADD(2, "Battery %d %%: plug in the charger", left);
    else if (now() - out < 10) ADD(1, "The charger is out, battery %d %%", left);
    else ADD(1, "Battery %d %%", left);
  }
  pillSay(d, text, level);
  if (draining && left >= 0 && left <= kEmpty && screenDark(d)) {
    fprintf(stderr, "battery at %d%% and nothing in use: switching off\n", left);
    run("systemctl", "poweroff");
  }
}

// "fortuan-awake wm": waits, 5 s at most, until a window manager has taken the screen. Fortuan's window must not open before it.
static int waitForWm(Display* d) {
  Atom check = XInternAtom(d, "_NET_SUPPORTING_WM_CHECK", False);
  for (int i = 0; i < 100; i++) {
    Atom type; int format; unsigned long n = 0, left; unsigned char* v = NULL;
    if (XGetWindowProperty(d, DefaultRootWindow(d), check, 0, 1, False, AnyPropertyType, &type, &format, &n, &left, &v) == Success && v) XFree(v);
    if (n) return 0;
    usleep(50000);
  }
  return 1;
}

int main(int argc, char** argv) {
  signal(SIGCHLD, SIG_IGN);
  Display* d = XOpenDisplay(NULL);
  if (!d) return 1;
  if (argc > 1 && !strcmp(argv[1], "wm")) return waitForWm(d);
  openControllers();
  struct pollfd p[25];
  int keys = openKeys(p, 16), found = seq != NULL;
  double nextLook = now() + 2, nextKeys = now() + 60;
  for (;;) {
    int n = keys;
    if (found) n += snd_seq_poll_descriptors(seq, p + keys, 8, POLLIN);
    p[n++] = (struct pollfd){ConnectionNumber(d), POLLIN, 0};
    poll(p, n, 2000);
    pillEvents(d);
    if (found) controllers(d);
    for (int i = 0; i < keys; ++i) {
      struct input_event e;
      ssize_t r;
      while ((r = read(p[i].fd, &e, sizeof e)) == sizeof e) {
        if (e.type == EV_KEY && e.code == KEY_POWER && e.value == 1) { used(d); run(LIB "menu", "button"); }
        if (e.type == EV_SW && e.code == SW_LID) lid(e.value);
      }
      if (p[i].revents & (POLLERR | POLLHUP)) nextKeys = 0;
    }
    if (now() >= nextLook) { nextLook = now() + 2; look(d); }
    if (now() >= nextKeys) {  // keyboards that came since
      for (int i = 0; i < keys; ++i) close(p[i].fd);
      keys = openKeys(p, 16);
      nextKeys = now() + 60;
    }
  }
}
