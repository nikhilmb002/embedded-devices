#ifndef TEST_H
#define TEST_H
#include <stdio.h>

static int t_fail = 0, t_run = 0;
#define CHECK(cond) do { t_run++; if (!(cond)) { t_fail++; \
    printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define TEST_SUMMARY() (printf("%d checks, %d failed\n", t_run, t_fail), t_fail ? 1 : 0)
#endif