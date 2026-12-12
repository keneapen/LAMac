#pragma once

#include <cstdio>

// Do not use assert(): Release builds define NDEBUG and compile assert() out.
namespace lanoire::test {

inline int& failure_count() {
    static int failures = 0;
    return failures;
}

} // namespace lanoire::test

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::fprintf(stderr, "CHECK failed: %s (%s:%d)\n", #cond,          \
                         __FILE__, __LINE__);                                  \
            ++::lanoire::test::failure_count();                                \
        }                                                                      \
    } while (0)

#define TEST_EXIT_CODE() (::lanoire::test::failure_count() == 0 ? 0 : 1)
