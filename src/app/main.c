#include <stdio.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <linux/limits.h>
#include <signal.h>
#include "event/event_callbacks.h"
#include "config/server_config.h"
#include "stats/server_stats.h"
#include "util/logging.h"

// 服务器根目录绝对路径，启动时计算一次，各模块复用
char public_abs_path[PATH_MAX];

// 定时器回调函数，输出服务器统计信息
static void cb_print_stats(evutil_socket_t, short, void *)
{
	print_server_stats();
}

// 开启服务器统计信息打印
static struct event *start_stats_print(struct event_base *p_evbase)
{
	// 计时间隔
	struct timeval tv_stats_timer = {config.stats_timer, 0};
	// 服务器日志打印事件（-1 表示只能由超时或手动触发）
	struct event *p_ev_print_stats = event_new(p_evbase, -1, EV_PERSIST, cb_print_stats, NULL);
	// 开始事件计时
	event_add(p_ev_print_stats, &tv_stats_timer);
	return p_ev_print_stats;
}

int main(int argc, char *argv[])
{
	// 目前没有使用到argc和argv
	(void)argc;
	(void)argv;

	// 忽略SIGPIPE信号，防止向已经关闭的socket写入数据时发生SIGPIPE信号导致进程退出
	signal(SIGPIPE, SIG_IGN);

	// 当前进程绝对路径，作为启动时目录
	char cwd[PATH_MAX];
	if (getcwd(cwd, sizeof(cwd)) == NULL)
	{
		LOG_PERROR("getcwd");
		return -1;
	}

	// 初始化服务器统计信息
	init_server_stats();

	// 加载配置文件（失败时使用默认配置继续运行）
	if (load_config("server.conf") != 0)
	{
		LOG_WARN("Using default configuration");
	}

	// 如果日志文件路径不是绝对路径，则拼接当前工作目录和日志文件路径，放到根目录下
	if (config.log_file[0] != '/')
	{
		char full_log_path[PATH_MAX];
		snprintf(full_log_path, sizeof(full_log_path), "%s/%s", cwd, config.log_file);
		strncpy(config.log_file, full_log_path, sizeof(config.log_file) - 1);
		config.log_file[sizeof(config.log_file) - 1] = '\0';
	}

	// 切换到文件目录
	if (chdir(config.public_dir) == -1)
	{
		LOG_PERROR("chdir");
		return -1;
	}

	// 计算文件目录绝对路径
	if (realpath(".", public_abs_path) == NULL)
	{
		LOG_PERROR("realpath");
		return -1;
	}

	// 服务器地址
	struct sockaddr_in server_addr;
	server_addr.sin_addr.s_addr = INADDR_ANY;
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(config.port);

	// 创建event_base
	struct event_base *p_evbase = event_base_new();

	// 开启服务器统计信息打印
	struct event *p_ev_print_stats = start_stats_print(p_evbase);

	// TCP 监听 + 回调（evconnlistener_new_bind是 TCP 连接事件专用函数）
	struct evconnlistener *p_ev_listener = evconnlistener_new_bind(p_evbase, cb_TCP_connection, (void *)p_evbase, LEV_OPT_CLOSE_ON_FREE | LEV_OPT_REUSEABLE, -1, (const struct sockaddr *)&server_addr, sizeof(server_addr));
	
	// 启动事件循环
	event_base_dispatch(p_evbase);

	// 清理资源
	evconnlistener_free(p_ev_listener);
	event_base_free(p_evbase);
	event_free(p_ev_print_stats);
	return 0;
}
