// fortuan-stagecheck <seconds>: how steady this computer is, measured the way a sound thread lives. A real-time thread
// wants to wake every millisecond; the check notes how late the latest waking was, how hot the computer got and how often
// heat slowed the processor down. Run it while a song plays: Fortuan goes on beside it. One line of JSON at the end.
#define _GNU_SOURCE
#include <dirent.h>
#include <glob.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static long readNum(const char* path) { FILE* f = fopen(path, "r"); long v = -1; if (f) { if (fscanf(f, "%ld", &v) != 1) v = -1; fclose(f); } return v; }
static long most(const char* pattern, long under) {   // the highest number in the files that fit
    glob_t g; long best = -1;
    if (glob(pattern, 0, NULL, &g) == 0) { for (size_t i = 0; i < g.gl_pathc; i++) { long v = readNum(g.gl_pathv[i]); if (v > best && v < under) best = v; } globfree(&g); }
    return best;
}
static long hottest(void) {
    long a = most("/sys/class/thermal/thermal_zone*/temp", 150000), b = most("/sys/class/hwmon/hwmon*/temp*_input", 150000);
    return a > b ? a : b;
}
static long slowed(void) { long v = most("/sys/devices/system/cpu/cpu*/thermal_throttle/core_throttle_count", 1L << 60); return v < 0 ? 0 : v; }

static volatile int gStop = 0;
static long gWorst = 0, gOver = 0, gFar = 0, gWakes = 0; static int gRealtime = 0;
static void* ticker(void* unused) {
    (void)unused;
    struct sched_param sp = {.sched_priority = 70};
    gRealtime = pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) == 0;
    struct timespec next, now; clock_gettime(CLOCK_MONOTONIC, &next);
    while (!gStop) {
        next.tv_nsec += 1000000; if (next.tv_nsec >= 1000000000) { next.tv_nsec -= 1000000000; next.tv_sec++; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
        clock_gettime(CLOCK_MONOTONIC, &now);
        long late = (now.tv_sec - next.tv_sec) * 1000000 + (now.tv_nsec - next.tv_nsec) / 1000;   // microseconds
        if (late > gWorst) gWorst = late;
        if (late > 500) gOver++;      // half a millisecond: a third of the smallest sound buffer (64 samples)
        if (late > 2000) { gFar++; clock_gettime(CLOCK_MONOTONIC, &next); }   // so far behind that it starts counting anew
        gWakes++;
    }
    return NULL;
}

int main(int argc, char** argv) {
    int seconds = argc > 1 ? atoi(argv[1]) : 120; if (seconds < 1) seconds = 1;
    mlockall(MCL_CURRENT | MCL_FUTURE);
    long slow0 = slowed(), hot = hottest(), hot0 = hot, slowest = -1;
    pthread_t t; pthread_create(&t, NULL, ticker, NULL);
    for (int s = 0; s < seconds; s++) {
        sleep(1);
        long h = hottest(); if (h > hot) hot = h;
        long f = most("/sys/devices/system/cpu/cpu*/cpufreq/scaling_cur_freq", 1L << 40);   // the fastest core now; the lowest of that over time
        if (f > 0 && (slowest < 0 || f < slowest)) slowest = f;
        if (argc > 2) { printf("%d\n", (s + 1) * 100 / seconds); fflush(stdout); }           // a progress bar reads this
    }
    gStop = 1; pthread_join(t, NULL);
    printf("{\"seconds\":%d,\"realtime\":%s,\"wakes\":%ld,\"worst_us\":%ld,\"over_500us\":%ld,\"over_2ms\":%ld,\"hot_start\":%ld,\"hottest\":%ld,\"slowed_by_heat\":%ld,\"slowest_mhz\":%ld}\n",
        seconds, gRealtime ? "true" : "false", gWakes, gWorst, gOver, gFar, hot0 / 1000, hot / 1000, slowed() - slow0, slowest / 1000);
    return 0;
}
