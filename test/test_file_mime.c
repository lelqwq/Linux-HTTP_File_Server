#include "test.h"
#include "util/file_mime.h"

void test_file_mime(void)
{
	/* common types */
	ASSERT_STR_EQ("text/plain; charset=UTF-8",      file_mime_lookup("readme.txt"));
	ASSERT_STR_EQ("text/html; charset=UTF-8",       file_mime_lookup("index.html"));
	ASSERT_STR_EQ("text/html; charset=UTF-8",       file_mime_lookup("page.htm"));
	ASSERT_STR_EQ("text/css; charset=UTF-8",        file_mime_lookup("style.css"));
	ASSERT_STR_EQ("application/javascript",          file_mime_lookup("app.js"));
	ASSERT_STR_EQ("application/json",                file_mime_lookup("data.json"));
	ASSERT_STR_EQ("image/png",                       file_mime_lookup("photo.png"));
	ASSERT_STR_EQ("image/jpeg",                      file_mime_lookup("photo.jpg"));
	ASSERT_STR_EQ("image/jpeg",                      file_mime_lookup("photo.jpeg"));
	ASSERT_STR_EQ("video/mp4",                       file_mime_lookup("video.mp4"));
	ASSERT_STR_EQ("application/zip",                 file_mime_lookup("archive.zip"));

	/* no extension */
	ASSERT_STR_EQ("application/octet-stream",        file_mime_lookup("Makefile"));

	/* unknown extension */
	ASSERT_STR_EQ("application/octet-stream",        file_mime_lookup("file.xyz"));

	/* double extension — strrchr matches .gz, .tar.gz branch is dead code */
	ASSERT_STR_EQ("application/octet-stream",        file_mime_lookup("archive.tar.gz"));
}
