#include <cstdio>

struct Failure {
    int value;
};

struct Trace {
    char events[6]{};
    unsigned count = 0;

    void add(char event) { events[count++] = event; }
};

struct Guard {
    Trace& trace;
    char event;

    ~Guard() { trace.add(event); }
};

[[gnu::noinline]] static void leaf(Trace& trace)
{
    Guard guard{trace, 'L'};
    throw Failure{17};
}

[[gnu::noinline]] static void intermediate(Trace& trace)
{
    Guard guard{trace, 'M'};
    leaf(trace);
}

[[gnu::noinline]] static void relay(Trace& trace)
{
    Guard guard{trace, 'R'};
    try {
        intermediate(trace);
    } catch (const Failure& failure) {
        trace.add(failure.value == 17 ? 'C' : 'X');
        throw;
    }
}

int main()
{
    Trace trace;
    std::puts("before exception chain");
    std::fflush(stdout);
    try {
        relay(trace);
    } catch (const Failure& failure) {
        std::printf("value=%d destruction-and-catch-order=%s\n", failure.value, trace.events);
        if (failure.value == 17 && trace.count == 4 &&
            trace.events[0] == 'L' && trace.events[1] == 'M' &&
            trace.events[2] == 'C' && trace.events[3] == 'R') {
            std::puts("cross-function unwind, rethrow and RAII passed");
            return 0;
        }
    }
    return 1;
}
