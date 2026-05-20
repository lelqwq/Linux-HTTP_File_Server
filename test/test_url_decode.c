#include "test.h"
#include "util/url_decode.h"

void test_url_decode(void)
{
	char dst[256];
	int ret;

	/* basic ASCII passthrough */
	ret = url_decode(dst, "hello", sizeof(dst));
	ASSERT_INT_EQ(0, ret);
	ASSERT_STR_EQ("hello", dst);

	/* percent-encoded space */
	ret = url_decode(dst, "hello%20world", sizeof(dst));
	ASSERT_INT_EQ(0, ret);
	ASSERT_STR_EQ("hello world", dst);

	/* plus as space */
	ret = url_decode(dst, "a+b+c", sizeof(dst));
	ASSERT_INT_EQ(0, ret);
	ASSERT_STR_EQ("a b c", dst);

	/* mixed: percent + plus */
	ret = url_decode(dst, "%2B+%2B", sizeof(dst));
	ASSERT_INT_EQ(0, ret);
	ASSERT_STR_EQ("+ +", dst);

	/* Chinese UTF-8: "中文" */
	ret = url_decode(dst, "%E4%B8%AD%E6%96%87", sizeof(dst));
	ASSERT_INT_EQ(0, ret);
	ASSERT_STR_EQ("\xE4\xB8\xAD\xE6\x96\x87", dst);

	/* empty string */
	ret = url_decode(dst, "", sizeof(dst));
	ASSERT_INT_EQ(0, ret);
	ASSERT_STR_EQ("", dst);

	/* dst_size == 0 */
	ret = url_decode(dst, "x", 0);
	ASSERT_INT_EQ(-1, ret);

	/* truncation: dst too small */
	ret = url_decode(dst, "hello", 3);
	ASSERT_INT_EQ(-1, ret);
	/* dst remains null-terminated with partial decode */
	ASSERT(dst[2] == '\0');

	/* single char buffer */
	ret = url_decode(dst, "ab", 1);
	ASSERT_INT_EQ(-1, ret);

	/* no special chars, exact fit */
	memset(dst, 0xFF, sizeof(dst));
	ret = url_decode(dst, "abc", 4);
	ASSERT_INT_EQ(0, ret);
	ASSERT_STR_EQ("abc", dst);
}
