src_dir=./src
obj_dir=./obj
include_dir=./include

# 一级子目录下的全部 .c（app / config / event / http / util / stats）
src=$(wildcard $(src_dir)/*/*.c)
obj=$(patsubst $(src_dir)/%.c,$(obj_dir)/%.o,$(src))

ALL : server.out

server.out : ${obj}
	gcc $^ -o $@ -levent -g 

$(obj_dir)/%.o : $(src_dir)/%.c
	@mkdir -p $(dir $@)
	gcc -c $< -o $@ -I ${include_dir} -g 

TEST_SRC = src/util/url_decode.c src/util/file_mime.c src/http/http_range.c src/http/http_headers.c src/http/http_line_reader.c
TEST_OBJ = test/test_runner.c test/test_url_decode.c test/test_file_mime.c test/test_range.c test/test_headers.c

test.out : $(TEST_OBJ) $(TEST_SRC)
	gcc -I include -g $(TEST_OBJ) $(TEST_SRC) -o test.out -levent

test : test.out
	./test.out

.PHONY: clean test

clean:
	rm -rf $(obj_dir)
	rm -f server.out test.out
