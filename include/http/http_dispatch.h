#ifndef HTTP_DISPATCH_H
#define HTTP_DISPATCH_H

#include <linux/limits.h>

struct bufferevent;

/* 服务器根目录绝对路径，main.c 启动时初始化 */
extern char server_root_abs_path[PATH_MAX];

/* 客户端可读：读请求行、解析路径与根目录校验、读请求头并交给 http_handle_request */
void http_dispatch_on_read(struct bufferevent *bev);

#endif
