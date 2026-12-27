#pragma once
#include <stdio.h>
#include <stdlib.h>

// Keep checks active in release builds, including those using -DNDEBUG.
static unsigned checks;
#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr)) {                                                                             \
            fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, #expr);                      \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
        ++checks;                                                                                  \
    } while (0)
