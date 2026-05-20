#include "util/url_decode.h"
#include <stdlib.h>

int url_decode(char *dst, const char *src, size_t dst_size)
{
	if (dst_size == 0)
		return -1;
	char *p_dst = dst;
	char *p_end = dst + dst_size - 1;
	while (*src && p_dst < p_end)
	{
		if (*src == '%' && isxdigit(*(src + 1)) && isxdigit(*(src + 2)))
		{
			char hex[3] = {*(src + 1), *(src + 2), '\0'};
			*p_dst++ = (char)strtol(hex, NULL, 16);
			src += 3;
		}
		else if (*src == '+')
		{
			*p_dst++ = ' ';
			src++;
		}
		else
		{
			*p_dst++ = *src++;
		}
	}
	*p_dst = '\0';
	if (*src != '\0')
		return -1;
	return 0;
}
