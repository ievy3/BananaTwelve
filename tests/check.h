#pragma once
#include <cstdio>
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)
static int failed = 0, checks = 0;
