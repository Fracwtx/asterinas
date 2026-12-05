// SPDX-License-Identifier: MPL-2.0
// Reproducer for Asterinas v0.19.0:
//   panic: internal error: entered unreachable code: two distinct DirDentry's
//   with identical DentryKey at vfs/path/dentry.rs

#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int run_regression(void)
{
	const char *dir = "/tmp/repro_dentry_dup";

	rmdir(dir);
	if (mkdir(dir, 0755) < 0) {
		perror("mkdir 1");
		return 1;
	}
	if (chdir(dir) < 0) {
		perror("chdir");
		return 1;
	}
	if (rmdir(dir) < 0) {
		perror("rmdir");
		return 1;
	}
	if (mkdir(dir, 0755) < 0) {
		perror("mkdir 2");
		return 1;
	}

	int fd = open("/tmp/repro_dentry_dup/a", O_CREAT | O_RDWR, 0644);
	if (fd < 0) {
		perror("open a");
		return 1;
	}
	close(fd);

	/*
	 * Source parent `/tmp/repro_dentry_dup` resolves to the newly created
	 * DirDentry, while destination parent `.` (`cwd`) still holds the
	 * unlinked DirDentry with the exact same parent pointer and name ->
	 * two distinct DirDentry instances with identical DentryKey.
	 */
	if (rename("/tmp/repro_dentry_dup/a", "b") == 0) {
		fprintf(stderr, "rename unexpectedly succeeded\n");
		return 1;
	}
	if (errno != ENOENT) {
		perror("rename");
		return 1;
	}
	return 0;
}

static int check_rename(const char *old_path, const char *new_path)
{
	struct stat before, after;
	int fd = open(old_path, O_CREAT | O_EXCL | O_WRONLY, 0600);
	if (fd < 0) {
		perror("create a");
		return 1;
	}
	if (close(fd) < 0 || stat(old_path, &before) < 0) {
		perror("prepare a");
		return 1;
	}

	if (rename(old_path, new_path) < 0) {
		perror("rename a to b");
		return 1;
	}
	if (lstat(old_path, &after) == 0) {
		fprintf(stderr, "a still exists after rename\n");
		return 1;
	}
	if (errno != ENOENT) {
		perror("check a");
		return 1;
	}
	if (lstat(new_path, &after) < 0) {
		perror("check b");
		return 1;
	}
	if (before.st_dev != after.st_dev || before.st_ino != after.st_ino) {
		fprintf(stderr, "b does not refer to the original file\n");
		return 1;
	}
	return 0;
}

static int run_normal_rename(void)
{
	char dir[] = "/tmp/rename-normal-XXXXXX";
	char old_path[sizeof(dir) + 2], new_path[sizeof(dir) + 2];

	if (mkdtemp(dir) == NULL) {
		perror("mkdtemp");
		return 1;
	}
	snprintf(old_path, sizeof(old_path), "%s/a", dir);
	snprintf(new_path, sizeof(new_path), "%s/b", dir);

	int result = check_rename(old_path, new_path);
	unlink(old_path);
	unlink(new_path);
	if (rmdir(dir) < 0) {
		perror(dir);
		return 1;
	}
	if (result == 0)
		puts("PASS: a renamed to b");
	return result;
}

int main(int argc, char **argv)
{
	if (argc == 1)
		return run_regression();
	if (argc == 2 && strcmp(argv[1], "--normal") == 0)
		return run_normal_rename();

	fprintf(stderr, "Usage: %s [--normal]\n", argv[0]);
	return 2;
}
