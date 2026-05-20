#include "test.h"
#include "http/http_headers.h"

void test_headers(void)
{
	http_request_t req;
	const char *val;

	/* empty headers */
	req.header_count = 0;
	val = get_header_value(&req, "Content-Type");
	ASSERT(val == NULL);

	/* single header */
	req.header_count = 1;
	strcpy(req.headers[0].name, "Content-Type");
	strcpy(req.headers[0].value, "text/html");
	val = get_header_value(&req, "Content-Type");
	ASSERT(val != NULL);
	ASSERT_STR_EQ("text/html", val);

	/* multiple headers */
	req.header_count = 3;
	strcpy(req.headers[0].name, "Accept");
	strcpy(req.headers[0].value, "*/*");
	strcpy(req.headers[1].name, "Host");
	strcpy(req.headers[1].value, "localhost");
	strcpy(req.headers[2].name, "User-Agent");
	strcpy(req.headers[2].value, "curl/8.0");
	val = get_header_value(&req, "Host");
	ASSERT(val != NULL);
	ASSERT_STR_EQ("localhost", val);

	/* case-insensitive lookup */
	val = get_header_value(&req, "host");
	ASSERT(val != NULL);
	ASSERT_STR_EQ("localhost", val);
	val = get_header_value(&req, "HOST");
	ASSERT(val != NULL);
	ASSERT_STR_EQ("localhost", val);

	/* missing key */
	val = get_header_value(&req, "Content-Length");
	ASSERT(val == NULL);
}
