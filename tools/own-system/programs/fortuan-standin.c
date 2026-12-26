// fortuan-standin: stands where Fortuan will be until its Linux app is in the image, and checks the way there: one window
// over the whole screen, a quiet tone on the default sound card from a real-time thread, the screen held on meanwhile.
// Writes $XDG_RUNTIME_DIR/standin.json every second. Escape or SIGUSR1 stops and starts the tone.
#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/scrnsaver.h>
#include <alsa/asoundlib.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static atomic_int gQuit, gPlay = 1, gBlocks, gGaps, gOpen, gRt;
static atomic_uint gRate, gBuffer;
static void onTerm(int s) { (void)s; gQuit = 1; }
static void onUsr(int s) { (void)s; gPlay = !gPlay; }
static ino_t defaultCard(void) { struct stat st; return stat("/run/fortuan/asound.conf", &st) ? 0 : st.st_ino; }  // a new file when another card is the default

static void* sound(void* u) {
  (void)u;
  struct sched_param sp = {.sched_priority = 60};  // as Fortuan's own sound thread
  gRt = pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) == 0;
  double at = 0;
  while (!gQuit) {
    snd_pcm_t* h;
    if (!gPlay || snd_pcm_open(&h, "default", SND_PCM_STREAM_PLAYBACK, 0) < 0) { usleep(300000); continue; }
    if (snd_pcm_set_params(h, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, 48000, 1, 40000) < 0) { snd_pcm_close(h); usleep(300000); continue; }
    snd_pcm_uframes_t buf = 0, per = 0;
    snd_pcm_get_params(h, &buf, &per);
    gRate = 48000; gBuffer = (unsigned)buf; gOpen = 1;
    if (per > 4096) per = 4096;
    short out[8192];
    const ino_t card = defaultCard();
    int n = 0;
    while (!gQuit && gPlay) {
      for (snd_pcm_uframes_t i = 0; i < per; ++i, at += 2 * M_PI * 440 / 48000) out[2 * i] = out[2 * i + 1] = (short)(1200 * sin(at));
      snd_pcm_sframes_t r = snd_pcm_writei(h, out, per);
      if (r == -EPIPE) { ++gGaps; r = snd_pcm_prepare(h); }
      if (r < 0) break;  // the card is gone: open the default again
      ++gBlocks;
      if (++n % 50 == 0 && defaultCard() != card) break;  // the USB card is back
    }
    gOpen = 0;
    snd_pcm_close(h);
  }
  return NULL;
}

int main(void) {
  signal(SIGTERM, onTerm);
  signal(SIGUSR1, onUsr);
  Display* d = XOpenDisplay(NULL);
  if (!d) return 1;
  const int s = DefaultScreen(d);
  Window w = XCreateSimpleWindow(d, RootWindow(d, s), 0, 0, 800, 500, 0, 0, 0x0f133d);
  XClassHint ch = {(char*)"fortuan", (char*)"com.fortuan.Fortuan"};
  XSetClassHint(d, w, &ch);
  XStoreName(d, w, "Fortuan (stand-in)");
  XSelectInput(d, w, KeyPressMask | StructureNotifyMask | ExposureMask);
  Atom del = XInternAtom(d, "WM_DELETE_WINDOW", False);
  XSetWMProtocols(d, w, &del, 1);
  XMapWindow(d, w);
  XFontStruct* f = XLoadQueryFont(d, "-*-*-*-r-*-*-34-*-*-*-*-*-*-*");
  GC gc = XCreateGC(d, w, 0, NULL);
  if (f) XSetFont(d, gc, f->fid);
  pthread_t t;
  pthread_create(&t, NULL, sound, NULL);
  int width = 800, height = 500, frames = 0, held = 0;
  struct timespec t0;
  clock_gettime(CLOCK_MONOTONIC, &t0);
  for (int tick = 0; !gQuit; ++tick) {
    while (XPending(d)) {
      XEvent e;
      XNextEvent(d, &e);
      if (e.type == ConfigureNotify) { width = e.xconfigure.width; height = e.xconfigure.height; }
      if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) gPlay = !gPlay;
      if (e.type == ClientMessage) gQuit = 1;
    }
    if (held != gPlay) XScreenSaverSuspend(d, held = gPlay);  // as Fortuan's keepAwake
    XSetForeground(d, gc, 0x0f133d);
    XFillRectangle(d, w, gc, 0, 0, width, height);
    XSetForeground(d, gc, 0xffe391);
    const int bw = width / 34;
    for (int i = 0; i < 16; ++i) {
      const int h = (int)(height * 0.25 * (0.55 + 0.45 * sin(tick * 0.12 + i * 0.6)) * (gPlay ? 1 : 0.1));
      XFillRectangle(d, w, gc, bw + i * bw * 2, height / 2 - h / 2, bw, h);
    }
    XSetForeground(d, gc, 0xffffff);
    const char* say = "Fortuan goes here";
    XDrawString(d, w, gc, bw, height * 9 / 10, say, (int)strlen(say));
    XFlush(d);
    ++frames;
    if (tick % 30 == 0) {
      struct timespec n;
      clock_gettime(CLOCK_MONOTONIC, &n);
      char at[256], to[256];
      const char* r = getenv("XDG_RUNTIME_DIR");
      snprintf(at, sizeof at, "%s/standin.new", r ? r : "/tmp");
      snprintf(to, sizeof to, "%s/standin.json", r ? r : "/tmp");
      FILE* o = fopen(at, "w");
      if (o) {
        fprintf(o, "{\"seconds\":%ld,\"width\":%d,\"height\":%d,\"screen_width\":%d,\"screen_height\":%d,\"frames\":%d,\"sound_open\":%s,\"sound_blocks\":%d,"
                   "\"sound_gaps\":%d,\"sound_rate\":%u,\"sound_buffer\":%u,\"realtime\":%s,\"playing\":%s}\n",
                (long)(n.tv_sec - t0.tv_sec), width, height, DisplayWidth(d, s), DisplayHeight(d, s), frames, gOpen ? "true" : "false", gBlocks, gGaps, gRate, gBuffer,
                gRt ? "true" : "false", gPlay ? "true" : "false");
        fclose(o);
        rename(at, to);
      }
    }
    usleep(33000);
  }
  pthread_join(t, NULL);
  XCloseDisplay(d);
  return 0;
}
