#ifndef URL_DECODE_H
#define URL_DECODE_H

#include <stddef.h>
#include <ctype.h>

/*
 * 将 src 中的百分号编码 (%XX) 和 + (空格) 解码到 dst。
 * dst_size 为目标缓冲区大小（含结尾 '\0'）。
 * 返回 0 成功；-1 输出被截断（dst 仍以 '\0' 结尾）。
 */
int url_decode(char *dst, const char *src, size_t dst_size);

#endif
