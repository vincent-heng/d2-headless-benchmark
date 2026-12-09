// Result line of the `measure` tool (src/measure.cpp), kept apart from it so that it is unit tested
// (tests/unit_tests.cpp). No engine access.
#pragma once
#include <string>

struct MeasureResult {
    double wall = 0;      // wall time of the child, seconds
    double user = 0;      // child user CPU time, seconds
    double sys = 0;       // child system CPU time, seconds
    long maxRssKb = 0;    // peak resident set of the child (ru_maxrss), kilobytes
    int exitCode = 0;     // exit code when the child exited by itself, else 0
    int signal = 0;       // signal that ended the child, else 0 (SIGKILL after a timeout)
    bool timedOut = false;  // the time limit was reached and the child was killed
};

// One line, no newline: "wall=12.345 user=1.200 sys=0.300 cpu=1.500 maxrss_kb=19456 exit=0 signal=0 timeout=0".
std::string formatReport(const MeasureResult& r);

// Exit code of `measure` itself: the child's own code, 128 + signal after a signal, 124 after a timeout.
int measureExitCode(const MeasureResult& r);
