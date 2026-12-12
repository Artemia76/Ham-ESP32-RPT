#pragma once
#include <cstdio>
inline int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("%s:%d FAILED: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define DONE() do { printf("%s: %s\n", __FILE__, failures ? "FAILED" : "ok"); return failures != 0; } while (0)
