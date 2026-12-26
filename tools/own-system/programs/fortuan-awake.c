// fortuan-awake: the few things a desktop would do, for a computer that never sleeps.
//   notes, pads and knobs of any controller count as use: they keep the screen on and bring it back
//   power button   opens the menu (never switches off by itself)
//   lid            closed = the inside screen goes dark, everything else goes on
//   battery        nearly empty AND the screen already dark from long disuse = switches off cleanly. While in use: never.
#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <X11/extensions/dpms.h>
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
enum { kEmpty = 4 };  // percent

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

static void battery(Display* d) {
  glob_t g;
  if (glob("/sys/class/power_supply/*/capacity", 0, NULL, &g)) return;
  int left = -1, draining = 0;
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
  struct pollfd p[24];
  int keys = openKeys(p, 16), found = seq != NULL;
  double nextLook = now() + 5, nextKeys = now() + 60;
  for (;;) {
    int n = keys;
    if (found) n += snd_seq_poll_descriptors(seq, p + keys, 8, POLLIN);
    poll(p, n, 5000);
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
    if (now() >= nextLook) { nextLook = now() + 5; battery(d); }
    if (now() >= nextKeys) {  // keyboards that came since
      for (int i = 0; i < keys; ++i) close(p[i].fd);
      keys = openKeys(p, 16);
      nextKeys = now() + 60;
    }
  }
}
