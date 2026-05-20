#ifndef TEST_H
#define TEST_H

#include <stdio.h>
#include <string.h>

extern int tests_run;
extern int tests_passed;
extern int tests_failed;

#define ASSERT(cond) do { \
	tests_run++; \
	if (!(cond)) { \
		tests_failed++; \
		printf("  FAIL  %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		return; \
	} \
	tests_passed++; \
} while(0)

#define ASSERT_STR_EQ(expected, actual) do { \
	tests_run++; \
	if (strcmp((expected), (actual)) != 0) { \
		tests_failed++; \
		printf("  FAIL  %s:%d\n    expected: \"%s\"\n    actual:   \"%s\"\n", \
			   __FILE__, __LINE__, (expected), (actual)); \
		return; \
	} \
	tests_passed++; \
} while(0)

#define ASSERT_INT_EQ(expected, actual) do { \
	int _e = (expected), _a = (actual); \
	tests_run++; \
	if (_e != _a) { \
		tests_failed++; \
		printf("  FAIL  %s:%d: expected %d, got %d\n", \
			   __FILE__, __LINE__, _e, _a); \
		return; \
	} \
	tests_passed++; \
} while(0)

#define RUN_TEST(test) do { \
	printf("--- %s ---\n", #test); \
	test(); \
	printf("  PASS  %s\n\n", #test); \
} while(0)

#endif
