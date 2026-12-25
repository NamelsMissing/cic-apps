/* testlib.h: winzige Testhilfe. */
#ifndef TESTLIB_H
#define TESTLIB_H

#include <stdio.h>
#include <string.h>

static int t_fail, t_count;

#define CHECK(cond) do { t_count++; if (!(cond)) { t_fail++; printf("FEHLER %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { long long _a = (long long)(a), _b = (long long)(b); t_count++; \
    if (_a != _b) { t_fail++; printf("FEHLER %s:%d: %s = %lld, erwartet %lld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)
#define CHECK_STR(a, b) do { const char *_a = (a), *_b = (b); t_count++; \
    if (strcmp(_a, _b)) { t_fail++; printf("FEHLER %s:%d: %s = \"%s\", erwartet \"%s\"\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)
#define CHECK_NEAR(a, b, tol) do { long long _a = (long long)(a), _b = (long long)(b); t_count++; \
    if (_a < _b - (tol) || _a > _b + (tol)) { t_fail++; printf("FEHLER %s:%d: %s = %lld, erwartet %lld +-%d\n", __FILE__, __LINE__, #a, _a, _b, (int)(tol)); } } while (0)
#define TEST_DONE() do { printf("%d Pruefungen, %d Fehler\n", t_count, t_fail); return t_fail ? 1 : 0; } while (0)

/* aus host_test.c */
void test_set_ms(unsigned ms);
void test_set_data_dir(const char *dir);
void test_set_enabled(const char *csv);
void test_set_path(int which, const char *p);

#endif
