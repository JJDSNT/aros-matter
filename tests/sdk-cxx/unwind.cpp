#include <cstdio>

struct Cleanup {
    bool& ran;
    ~Cleanup() { ran = true; }
};

[[gnu::noinline]] static void raise(bool& cleaned)
{
    Cleanup cleanup{cleaned};
    throw 17;
}

int main()
{
    bool cleaned = false;
    std::puts("before throw");
    std::fflush(stdout);
    try {
        raise(cleaned);
    } catch (int value) {
        if (value == 17 && cleaned) {
            std::puts("typed catch and RAII passed");
            return 0;
        }
    }
    return 1;
}
