#include "http/http_dispatch.h"
#include <linux/limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "http/http_line_reader.h"
#include "http/http_headers.h"
#include "http/http_router.h"
#include "http/http_responder.h"
#include "util/path_guard.h"
#include "util/url_decode.h"
#include "util/logging.h"
#include "stats/server_stats.h"

/*
 * parse_request_line — 手动解析 HTTP 请求行 method SP uri SP protocol CR。
 *
 * 返回 0 成功；-1 格式错误（缓冲区不足、缺少 method/uri、protocol 格式非法）。
 * protocol 为可选项，缺失时默认 "HTTP/1.0"。
 */
static int parse_request_line(const char *line, char *method, size_t method_sz,
							  char *uri, size_t uri_sz,
							  char *protocol, size_t proto_sz)
{
	const char *p = line, *end;

	/* 跳过前导空白 */
	while (*p == ' ' || *p == '\t')
		p++;

	/* method */
	end = p;
	while (*end && *end != ' ' && *end != '\t')
		end++;
	if (end == p || (size_t)(end - p) >= method_sz)
		return -1;
	memcpy(method, p, end - p);
	method[end - p] = '\0';

	/* request-target */
	p = end;
	while (*p == ' ' || *p == '\t')
		p++;
	if (!*p || *p == '\r' || *p == '\n')
		return -1;
	end = p;
	while (*end && *end != ' ' && *end != '\t' && *end != '\r' && *end != '\n')
		end++;
	if ((size_t)(end - p) >= uri_sz)
		return -1;
	memcpy(uri, p, end - p);
	uri[end - p] = '\0';

	/* protocol（可选项，缺失时兼容 HTTP/0.9 风格） */
	p = end;
	while (*p == ' ' || *p == '\t')
		p++;
	if (*p && *p != '\r' && *p != '\n')
	{
		end = p;
		while (*end && *end != '\r' && *end != '\n' && *end != ' ')
			end++;
		if ((size_t)(end - p) >= proto_sz)
			return -1;
		memcpy(protocol, p, end - p);
		protocol[end - p] = '\0';
		/* 验证 protocol 格式必须为 HTTP/x.y */
		if (strncmp(protocol, "HTTP/", 5) != 0)
			return -1;
	}
	else
	{
		memcpy(protocol, "HTTP/1.0", 9);
		protocol[9] = '\0';
	}

	return 0;
}

/*
 * http_set_keep_alive — 根据协议版本和 Connection 头决定是否保持连接。
 */
static void http_set_keep_alive(http_request_t *req, const char *protocol)
{
	const char *conn_hdr = get_header_value(req, "Connection");
	if (strcasecmp(protocol, "HTTP/1.1") == 0)
		req->keep_alive = !(conn_hdr && strcasecmp(conn_hdr, "close") == 0);
	else
		req->keep_alive = conn_hdr && strcasecmp(conn_hdr, "keep-alive") == 0;
}

/*
 * http_dispatch_on_read — bufferevent 读回调（有数据可读时由 libevent 调用）。
 *
 * 功能：读取请求行、解析方法、路径、协议；处理查询串；调用 path_guard_resolve_under_root 校验路径；
 *       解析请求头并交给 http_handle_request；累加请求数。
 *
 * 参数：p_bev 对应该客户端连接的 bufferevent。
 *
 * 返回值：无。
 */
void http_dispatch_on_read(struct bufferevent *p_bev)
{
	// 读取请求数据
	char http_line[4096];
	int ret = bufferevent_read_crlf_line(p_bev, http_line, sizeof(http_line));
	if (ret == -1)
	{
		LOG_WARN("No HTTP request");
		return;
	}
	// 解析请求行，获取方法、路径、协议
	char method[16], request_target[256], protocol[16];
	if (parse_request_line(http_line, method, sizeof(method),
						   request_target, sizeof(request_target),
						   protocol, sizeof(protocol)) != 0)
	{
		http_send_error_response(p_bev, "HTTP/1.1", 400, "Bad Request", 0);
		return;
	}

	// 先解析请求头，这样后续路径校验/路由中出错也能正确决定 keep-alive
	http_request_t req;
	parse_http_headers(p_bev, &req);
	http_set_keep_alive(&req, protocol);

	// 定位查询参数分隔符指针
	char *p_query_delim = strchr(request_target, '?');
	if (p_query_delim != NULL)
	{
		*p_query_delim = '\0';
	}

	char fs_path[256];// 文件系统路径
	char video_fs_path[256] = {0};// 视频文件的文件系统路径
	char url_path[256];// URL路径

	// 根据请求路径类型处理文件系统路径和URL路径
	if (strcmp(request_target, "/") == 0)// 请求的是根路径
	{
		strcpy(fs_path, ".");// 根路径的文件系统路径是当前目录
		strcpy(url_path, "/");// 根路径的URL路径是 /
	}
	else if (strstr(request_target, "video_player.html") && p_query_delim)// 请求的是视频播放页面且有查询参数
	{
		strcpy(fs_path, "video/video_player.html");// 视频播放页面的文件系统路径是 video/video_player.html
		strcpy(url_path, request_target);// 视频播放页面的URL路径是请求路径
		// 获取查询参数
		p_query_delim++;
		if (strncmp(p_query_delim, "video=", 6) == 0)// 查询参数是 video=
		{
			url_decode(video_fs_path, p_query_delim + 6, sizeof(video_fs_path));// 解码视频路径
		}
	}
	else// 请求的是其他路径
	{
		// 请求路径需要进行URL解码，把 %20、中文编码等还原为正常字符
		// 将请求路径进行URL解码放到path中
		url_decode(fs_path, request_target + 1, sizeof(fs_path));// 加 1 是把 URL 路径映射为相对资源根目录的本地路径
		strcpy(url_path, request_target);// 将请求路径放到url_path中
	}

	// 检测是否存在路径穿越，防止请求路径穿越到其他目录
	// server_root_abs_path 由 main.c 启动时计算，全局复用
	ret = path_guard_resolve_under_root(fs_path, server_root_abs_path);
	if (ret == -1)
	{
		http_send_error_response(p_bev, protocol, 403, "Forbidden", req.keep_alive);
		return;
	}
	if (ret == -2)
	{
		http_send_error_response(p_bev, protocol, 403, "Forbidden", req.keep_alive);
		return;
	}
	if (ret == -3)
	{
		http_send_error_response(p_bev, protocol, 404, "Not Found", req.keep_alive);
		return;
	}

	// 处理视频播放页面
	if (video_fs_path[0] != '\0')
	{
		ret = path_guard_resolve_under_root(video_fs_path, server_root_abs_path);
		if (ret == -3)
		{
			http_send_error_response(p_bev, protocol, 404, "Video file not found", req.keep_alive);
			return;
		}
		if (ret == -1 || ret == -2)
		{
			http_send_error_response(p_bev, protocol, 403, "Forbidden", req.keep_alive);
			return;
		}
	}

	atomic_fetch_add(&stats.total_requests, 1);
	http_handle_request(method, fs_path, url_path, protocol, p_bev, &req);
}
