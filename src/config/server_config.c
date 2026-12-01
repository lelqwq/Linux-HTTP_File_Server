#include "config/server_config.h"
#include "util/logging.h"

struct server_config config;

static void set_defaults(void)
{
	config.port = 8080;
	config.max_connections = 100;
	config.timeout_seconds = 60;
	config.enable_directory_listing = 1;
	config.enable_stats_logging = 0;
	config.stats_timer = 300;
	config.enable_connection_info = 1;
}

// 加载配置文件，返回 0 成功，-1 失败（调用方可决定是否继续）
int load_config(const char *config_file)
{
	set_defaults();

	FILE *file = fopen(config_file, "r");
	if (!file)
	{
		LOG_PERROR("Failed to open config file");
		return -1;
	}

	char line[256];
	while (fgets(line, sizeof(line), file))
	{
		char key[128], value[128];
		if (sscanf(line, "%127[^=]=%127s", key, value) == 2)
		{
			if (strcmp(key, "public_dir") == 0)
			{
				strncpy(config.public_dir, value, sizeof(config.public_dir) - 1);
			}
			else if (strcmp(key, "port") == 0)
			{
				config.port = atoi(value);
			}
			else if (strcmp(key, "max_connections") == 0)
			{
				config.max_connections = atoi(value);
			}
			else if (strcmp(key, "timeout_seconds") == 0)
			{
				config.timeout_seconds = atoi(value);
			}
			else if (strcmp(key, "enable_directory_listing") == 0)
			{
				config.enable_directory_listing = atoi(value);
			}
			else if (strcmp(key, "enable_stats_logging") == 0)
			{
				config.enable_stats_logging = atoi(value);
			}
			else if (strcmp(key, "log_file") == 0)
			{
				strncpy(config.log_file, value, sizeof(config.log_file) - 1);
			}
			else if (strcmp(key, "stats_timer") == 0)
			{
				config.stats_timer = atoi(value);
			}
			else if (strcmp(key, "enable_connection_info") == 0)
			{
				config.enable_connection_info = atoi(value);
			}
			else
			{
				LOG_WARN("Unknown configuration key: %s", key);
			}
		}
	}
	fclose(file);
	return 0;
}