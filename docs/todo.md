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

## 建议新增功能

按价值 / 实现复杂度排序。

**推荐实现顺序**：F3（ETag ✅）→ F10（HEAD）→ F2（文件上传）→ F1（HTTPS）→ F4（Access Log）→ F6（CORS）→ F5（Gzip）→ F7（Basic Auth）→ F9（热重载）→ F8（Web UI）

### F1. HTTPS/TLS 支持
- **价值**：文件传输涉及内容，中间人可读明文。OpenSSL + libevent `bufferevent_openssl` 集成简单。
- **方向**：配置加 `ssl_cert` / `ssl_key`；`cb_listener` 中创建 SSL bufferevent；重定向 HTTP → HTTPS（可选）。

### F2. 文件上传（PUT + POST multipart）
- **价值**：当前只读，功能减半。上传让项目从静态文件服务器变成文件管理服务器。
- **方向**：路由加 PUT handler，读请求体写入文件；POST multipart 解析稍复杂，可用第三方库。

### ~~F3. ETag / If-None-Match + If-Modified-Since~~ ✅ 已完成
- **改动**：`src/http/http_router.c:24-53` — `stat()` 后生成 ETag（inode-mtime），检查 `If-None-Match` 和 `If-Modified-Since`，命中则返回 304。
- **响应**：200/206 响应附加 `ETag` 头；新增 `http_send_304_response`。

### F4. Standard Access Log（combined 格式）
- **价值**：当前只有定时统计日志，缺少每请求访问日志，不利运维排障。
- **方向**：在 `http_dispatch_on_read` 末尾追加一行 combined 格式日志（IP、方法、路径、状态码、字节数、User-Agent）。

### F5. Gzip 压缩
- **价值**：文本文件（HTML/CSS/JS）体积减少 70-80%，传输更快。
- **方向**：用 zlib `deflate`，对 `Content-Type: text/*` 响应体压缩，调整 Content-Length + 加 `Content-Encoding: gzip`。

### F6. CORS 头支持
- **价值**：浏览器跨域请求文件时被同源策略阻止，前端无法 fetch 本服务器。
- **方向**：配置加 `allow_origin` 字段，响应加 `Access-Control-Allow-Origin` 头。

### F7. Basic Auth
- **价值**：文件服务器通常需要基础访问保护。
- **方向**：配置加 `auth_user` / `auth_password`；检查 `Authorization: Basic` 头，未认证返回 401。

### F8. 管理 Web UI
- **价值**：如果加了上传/删除，需要一个操作界面。
- **方向**：静态 HTML + JS 调用后端 API；目录列表页面增加上传和删除按钮。

### F9. 配置热重载（SIGHUP）
- **价值**：改端口、根目录等需重启进程，中断服务。
- **方向**：SIGHUP handler 重新加载配置、重建 listener。

### F10. HEAD 请求支持
- **价值**：RFC 7231 要求，监控工具依赖。
- **方向**：路由加 HEAD handler，逻辑同 GET 但不发送 body。

