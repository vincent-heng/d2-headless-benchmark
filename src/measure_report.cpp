#include "measure_report.h"

#include <cstdio>

std::string formatReport(const MeasureResult& r) {
    char b[256];
    snprintf(b, sizeof b, "wall=%.3f user=%.3f sys=%.3f cpu=%.3f maxrss_kb=%ld exit=%d signal=%d timeout=%d", r.wall, r.user, r.sys,
             r.user + r.sys, r.maxRssKb, r.exitCode, r.signal, r.timedOut ? 1 : 0);
    return b;
}

int measureExitCode(const MeasureResult& r) {
    if (r.timedOut) return 124;
    if (r.signal) return 128 + r.signal;
    return r.exitCode;
}
