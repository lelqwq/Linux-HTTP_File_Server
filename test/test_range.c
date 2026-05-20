#include "test.h"
#include "http/http_range.h"

void test_range(void)
{
	off_t start, end;
	int is_range;
	int ret;

	/* no Range header → whole file */
	ret = http_parse_range_header(NULL, 1000, &start, &end, &is_range);
	ASSERT_INT_EQ(0, ret);
	ASSERT_INT_EQ(0, is_range);
	ASSERT_INT_EQ(0, start);
	ASSERT_INT_EQ(999, end);

	/* normal range: bytes=0-499 */
	ret = http_parse_range_header("bytes=0-499", 1000, &start, &end, &is_range);
	ASSERT_INT_EQ(0, ret);
	ASSERT_INT_EQ(1, is_range);
	ASSERT_INT_EQ(0, start);
	ASSERT_INT_EQ(499, end);

	/* open-ended: bytes=500- */
	ret = http_parse_range_header("bytes=500-", 1000, &start, &end, &is_range);
	ASSERT_INT_EQ(0, ret);
	ASSERT_INT_EQ(1, is_range);
	ASSERT_INT_EQ(500, start);
	ASSERT_INT_EQ(999, end);

	/* end beyond file size → clamped */
	ret = http_parse_range_header("bytes=0-9999", 1000, &start, &end, &is_range);
	ASSERT_INT_EQ(0, ret);
	ASSERT_INT_EQ(1, is_range);
	ASSERT_INT_EQ(0, start);
	ASSERT_INT_EQ(999, end);

	/* single byte: bytes=42-42 */
	ret = http_parse_range_header("bytes=42-42", 100, &start, &end, &is_range);
	ASSERT_INT_EQ(0, ret);
	ASSERT_INT_EQ(1, is_range);
	ASSERT_INT_EQ(42, start);
	ASSERT_INT_EQ(42, end);

	/* invalid: start > end */
	ret = http_parse_range_header("bytes=10-5", 100, &start, &end, &is_range);
	ASSERT_INT_EQ(-1, ret);

	/* invalid: start >= file_size */
	ret = http_parse_range_header("bytes=100-200", 100, &start, &end, &is_range);
	ASSERT_INT_EQ(-1, ret);

	/* invalid prefix */
	ret = http_parse_range_header("not-bytes=0-5", 100, &start, &end, &is_range);
	ASSERT_INT_EQ(0, ret);
	ASSERT_INT_EQ(0, is_range);   /* not parsed as range */
}
