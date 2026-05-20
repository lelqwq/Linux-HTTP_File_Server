# 待改进事项

## P1（影响范围较大的缺陷）

### 4. `content_length` 和文件大小使用 `int` 截断
- **位置**：`src/http/http_router.c:32`，`include/http/http_responder.h:9`
- **现象**：`int content_length = (int)(end - start + 1);` 对大文件（>2GB）溢出。`http_send_response_headers` 的 `int length` 参数同样问题。
- **方向**：改为 `off_t` 或 `size_t`，`Content-Length` 格式串改用 `%lld`。

### 5. `enable_directory_listing` 配置未生效
- **位置**：`src/http/http_router.c:40-42`
- **现象**：配置已解析但 `handle_get_request` 总是生成目录列表，无视配置值。
- **方向**：在生成目录列表前检查 `config.enable_directory_listing`，关闭时返回 403。

### 6. `smoke.sh` 就绪检查可能假通过
- **位置**：`.claude/skills/run-http-file-server/smoke.sh:74-80`
- **现象**：`for` 循环 20 次 curl 全部失败后不报错，只检查进程存活就继续后续测试。
- **方向**：添加就绪标志位，只有 `curl` 成功才标记为就绪，否则 `fail` 并退出。

## P2（健壮性 / 标准合规）

### 7. Range 头不支持后缀形式（suffix-byte-range）
- **位置**：`src/http/http_range.c`
- **现象**：只支持 `bytes=start-end`，不支持 `bytes=-500`（最后 500 字节），RFC 7233 要求支持。
- **方向**：检测 `-` 在开头的情况，计算 `start = file_size - suffix_length`。

### 8. 缓冲区尺寸硬编码散落各处
- **涉及文件**：`http_dispatch.c`、`http_range.c`、`http_directory_renderer.c`、`http_responder.c`
- **现象**：`http_line[4096]`、`fs_path[256]`、`range_copy[128]`、`href[1024]`、`html[1024]` 等散落各处，无统一定义，极端输入可能截断或溢出。
- **方向**：抽取为头文件中的命名常量；关键路径考虑动态分配。

### 9. `stats_timer` 为 0 时无保护
- **位置**：`src/app/main.c:66`
- **现象**：`struct timeval tv_stats_timer = {config.stats_timer, 0};` 若配置为 0，定时器即刻重复触发等同死循环。
- **方向**：启动前校验 `stats_timer > 0`，为 0 时跳过创建定时器。

### 10. 无 HTTP `Date` 响应头
- **位置**：`src/http/http_responder.c`
- **现象**：RFC 7231 推荐所有响应包含 `Date` 头，当前缺失。
- **方向**：在 `http_send_response_headers` 中增加 `Date: <rfc1123-date>`。

### 11. `.tar.gz` MIME 匹配分支是死代码
- **位置**：`src/util/file_mime.c:40-41`
- **现象**：`strrchr(filename, '.')` 返回最后一个 `.`，对 `file.tar.gz` 只会匹配 `.gz`，`.tar.gz` 分支永远命中不了。
- **方向**：改为先检查 `.tar.gz` 后缀再回退到单扩展名匹配，或直接用 `strstr`。

## P3（性能 / 工程质量）

### 12. `localtime()` 非线程安全
- **位置**：`src/http/http_directory_renderer.c:47,82`，`src/stats/server_stats.c:33`
- **现象**：`localtime()` 返回静态存储指针，当前单线程无问题，未来多线程会出 bug。
- **方向**：改用 `localtime_r()`。

