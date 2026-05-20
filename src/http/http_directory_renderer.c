#include "http/http_directory_renderer.h"
#include "http/http_error.h"
#include "http/http_responder.h"
#include "util/logging.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

static void evbuffer_add_escaped_html(struct evbuffer *buf, const char *src)
{
	if (!buf || !src)
		return;
	while (*src)
	{
		switch (*src)
		{
		case '&':  evbuffer_add(buf, "&amp;", 5); break;
		case '<':  evbuffer_add(buf, "&lt;", 4); break;
		case '>':  evbuffer_add(buf, "&gt;", 4); break;
		case '"':  evbuffer_add(buf, "&quot;", 6); break;
		default:   evbuffer_add(buf, src, 1); break;
		}
		src++;
	}
}

void http_send_directory_listing(struct bufferevent *bev, const char *fs_path, const char *url_path, char *protocol, int keep_alive)
{
	DIR *dp = opendir(fs_path);
	if (!dp)
	{
		LOG_PERROR("opendir");
		http_send_error_response(bev, protocol, HTTP_INTERNAL_ERROR, "Internal Server Error", keep_alive);
		return;
	}
	struct evbuffer *body = evbuffer_new();
	if (!body)
	{
		closedir(dp);
		http_send_error_response(bev, protocol, HTTP_INTERNAL_ERROR, "Internal Server Error", keep_alive);
		return;
	}
	evbuffer_add_printf(body, "<html><head><title>Index of ");
	evbuffer_add_escaped_html(body, fs_path);
	evbuffer_add_printf(body, "</title></head>"
		"<body bgcolor=\"#ffffff\">"
		"<h1>Index of ");
	evbuffer_add_escaped_html(body, fs_path);
	evbuffer_add_printf(body, "</h1><hr><table>"
		"<tr><th>Type</th><th>Name</th><th>Size</th><th>Modified</th></tr>");

	struct dirent *entry;
	char full_path[1024];
	struct stat st;
	char modified_time[64];
	char href[1024];
	char clean_href[1024];
	const char *special_entries[] = {".", ".."};
	for (int i = 0; i < 2; ++i)
	{
		if (strcmp(url_path, "/") == 0 && strcmp(special_entries[i], "..") == 0)
			continue;
		snprintf(full_path, sizeof(full_path), "%s/%s", fs_path, special_entries[i]);
		if (stat(full_path, &st) == -1)
			continue;
		struct tm *mt = localtime(&st.st_mtime);
		strftime(modified_time, sizeof(modified_time), "%Y-%m-%d %H:%M:%S", mt);
		snprintf(href, sizeof(href), "%s/%s", url_path, special_entries[i]);
		int j = 0;
		for (int k = 0; href[k] && j < sizeof(clean_href) - 1; ++k)
		{
			if (href[k] == '/' && href[k + 1] == '/')
				continue;
			clean_href[j++] = href[k];
		}
		clean_href[j] = '\0';
		evbuffer_add_printf(body, "<tr><td>D</td><td><a href=\"");
		evbuffer_add_escaped_html(body, clean_href);
		evbuffer_add_printf(body, "\">%s</a></td><td>%lld</td><td>%s</td></tr>",
			special_entries[i], (long long)st.st_size, modified_time);
	}
	while ((entry = readdir(dp)) != NULL)
	{
		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;
		if (strcmp(entry->d_name, "video_player.html") == 0)
			continue;
		/*
		待添加功能
		若路径长度过长要进行处理
		*/
		snprintf(full_path, sizeof(full_path), "%s/%s", fs_path, entry->d_name);
		if (stat(full_path, &st) == -1)
		{
			LOG_PERROR("stat");
			continue;
		}
		char type_flag = S_ISDIR(st.st_mode) ? 'D' : S_ISREG(st.st_mode) ? '-'
																		 : '?';
		struct tm *mt = localtime(&st.st_mtime);
		strftime(modified_time, sizeof(modified_time), "%Y-%m-%d %H:%M:%S", mt);
		const char *ext = strrchr(entry->d_name, '.');
		if (ext && strcasecmp(ext, ".mp4") == 0)
		{
			char video_path[2048];
			if (url_path[0] == '/')
				snprintf(video_path, sizeof(video_path), "%s/%s", url_path + 1, entry->d_name);
			else
				snprintf(video_path, sizeof(video_path), "%s/%s", url_path, entry->d_name);

			snprintf(href, sizeof(href), "/video_player.html?video=%s", video_path);
		}
		else
		{
			snprintf(href, sizeof(href), "%s/%s", url_path, entry->d_name);
		}
		int j = 0;
		for (int i = 0; href[i] && j < sizeof(clean_href) - 1; ++i)
		{
			if (href[i] == '/' && href[i + 1] == '/')
				continue;
			clean_href[j++] = href[i];
		}
		clean_href[j] = '\0';

		evbuffer_add_printf(body, "<tr><td>%c</td><td><a href=\"", type_flag);
		evbuffer_add_escaped_html(body, clean_href);
		evbuffer_add_printf(body, "\">");
		evbuffer_add_escaped_html(body, entry->d_name);
		evbuffer_add_printf(body, "</a></td><td>%lld</td><td>%s</td></tr>",
			(long long)st.st_size, modified_time);
	}
	evbuffer_add(body, "</table><hr></body></html>", strlen("</table><hr></body></html>"));
	closedir(dp);

	struct evbuffer *out = bufferevent_get_output(bev);
	if (!out)
	{
		evbuffer_free(body);
		return;
	}

	size_t body_len = evbuffer_get_length(body);
	http_send_response_headers(bev, protocol, HTTP_OK, "OK", "text/html; charset=UTF-8", (int)body_len, 0, 0, 0, keep_alive, NULL);
	evbuffer_add_buffer(out, body);
	evbuffer_free(body);
}
