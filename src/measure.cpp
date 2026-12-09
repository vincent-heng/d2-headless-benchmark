// Runs a command and reports its wall time, CPU time and peak memory, as the kernel accounts them
// (wait4 resource usage). Used by scripts/run_kills.sh to measure the example bot of d2-headless-bot-api.
//   usage: measure <report-file> <timeout-seconds> <command> [args...]
// The command's output goes where measure's own output goes. The report (one line, see measure_report.h)
// is written to <report-file>. After the time limit the command gets SIGTERM, then SIGKILL 5 s later.
// Exit code: the command's own, 128 + signal after a signal, 124 after a timeout, 125 when measure
// itself cannot run (bad arguments, fork failure), 127 when the command cannot be executed.
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "measure_report.h"

namespace {

double nowSeconds() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

double seconds(const timeval& v) { return v.tv_sec + v.tv_usec / 1e6; }

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: measure <report-file> <timeout-seconds> <command> [args...]\n");
        return 125;
    }
    char* end = nullptr;
    const double limit = strtod(argv[2], &end);
    if (*argv[2] == 0 || *end || limit <= 0) {
        fprintf(stderr, "measure: <timeout-seconds> must be a positive number, got \"%s\"\n", argv[2]);
        return 125;
    }
    fflush(nullptr);
    const double t0 = nowSeconds();
    const pid_t pid = fork();
    if (pid < 0) {
        perror("measure: fork");
        return 125;
    }
    if (pid == 0) {
        execvp(argv[3], argv + 3);
        fprintf(stderr, "measure: cannot run %s: %s\n", argv[3], strerror(errno));
        _exit(127);
    }
    MeasureResult res;
    int status = 0;
    rusage ru = {};
    bool termSent = false;
    double termAt = 0;
    for (;;) {
        const pid_t w = wait4(pid, &status, WNOHANG, &ru);
        if (w == pid) break;
        if (w < 0 && errno != EINTR) {
            perror("measure: wait4");
            return 125;
        }
        const double t = nowSeconds() - t0;
        if (!termSent && t > limit) {
            res.timedOut = true;
            termSent = true;
            termAt = t;
            kill(pid, SIGTERM);
        } else if (termSent && t > termAt + 5) {
            kill(pid, SIGKILL);
            termAt = t + 1e9;  // once
        }
        usleep(20000);
    }
    res.wall = nowSeconds() - t0;
    res.user = seconds(ru.ru_utime);
    res.sys = seconds(ru.ru_stime);
    res.maxRssKb = ru.ru_maxrss;
    if (WIFEXITED(status)) res.exitCode = WEXITSTATUS(status);
    if (WIFSIGNALED(status)) res.signal = WTERMSIG(status);
    if (FILE* f = fopen(argv[1], "w")) {
        fprintf(f, "%s\n", formatReport(res).c_str());
        fclose(f);
    } else {
        fprintf(stderr, "measure: cannot write %s: %s\n", argv[1], strerror(errno));
        return 125;
    }
    return measureExitCode(res);
}
