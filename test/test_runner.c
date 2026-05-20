#include "test.h"
#include "util/url_decode.h"
#include "util/file_mime.h"
#include "http/http_range.h"
#include "http/http_headers.h"

int tests_run, tests_passed, tests_failed;

/* test suites */
void test_url_decode(void);
void test_file_mime(void);
void test_range(void);
void test_headers(void);

int main(void)
{
	printf("=== HTTP File Server Unit Tests ===\n\n");

	RUN_TEST(test_url_decode);
	RUN_TEST(test_file_mime);
	RUN_TEST(test_range);
	RUN_TEST(test_headers);

	printf("=== Results: %d passed, %d failed, %d total ===\n",
		   tests_passed, tests_failed, tests_run);
	return tests_failed > 0 ? 1 : 0;
}
