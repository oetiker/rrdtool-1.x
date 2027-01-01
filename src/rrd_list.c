
#include <stdio.h>
#include <string.h>
#include "rrd_config.h"
#ifdef _MSC_VER
#include "win32-glob.h"    /* from https://sourceforge.net/projects/sox/ */
#include "dirent.h"        /* from https://github.com/tronkko/dirent */
#else
#if defined(__MINGW32__) && !defined(HAVE_GLOB_H)   /* MinGW has glob.h, MinGW-w64 not (yet?) */
#include "win32/win32-glob.h"    /* from https://sourceforge.net/projects/sox/ */
#else
#include <glob.h>
#endif
#include <dirent.h>
#endif
#include <sys/types.h>

#include "rrd_tool.h"
#include "rrd_client.h"
#include "rrd_snprintf.h"

#ifdef _WIN32
/* Native Windows builds have neither lstat() nor POSIX symbolic links. */
#define list_lstat(path, st) stat(path, st)
#define LIST_IS_LINK(mode) 0
#else
#define list_lstat(path, st) lstat(path, st)
#define LIST_IS_LINK(mode) S_ISLNK(mode)
#endif

static char *move_past_prefix(const char *prefix, const char *string)
{
	int index = 0;

	if (strlen(prefix) > strlen(string)) {
		return (char *)string;
	}

	while (prefix[index] != '\0') {
		if (prefix[index] != string[index]) {
			break;
		}
		index++;
	}

	return (char *)&(string[index]);
}

/* The name must end in ".rrd"; an earlier ".rrd" in it does not matter. */
static int has_rrd_suffix(const char *name)
{
	size_t len = strlen(name);

	return len >= 4 && strcmp(name + len - 4, ".rrd") == 0;
}

static char *rrd_list_rec(int recursive, const char *root, const char *dirname)
{
	struct stat st;
	struct dirent *entry;
	DIR *dir;
	char *out = NULL, *out_rec = NULL, *out_short, *next;
	char *current = NULL, *fullpath = NULL;
	int saved_errno;
	int is_link;

	dir = opendir(dirname);

	if (dir == NULL) {
		/* opendir sets errno */
		return NULL;
	}

	while ((entry = readdir(dir)) != NULL) {
		free(current);
		current = NULL;
		free(fullpath);
		fullpath = NULL;

		if ((strcmp(entry->d_name, ".") == 0) ||
		    (strcmp(entry->d_name, "..") == 0)) {
			continue;
		}

		if (strlen(dirname) + strlen(entry->d_name) + 1 >= PATH_MAX) {
			continue;
		}

		if (asprintf(&current, "%s/%s", dirname, entry->d_name) < 0) {
			current = NULL;
			goto oom;
		}

		if (list_lstat(current, &st) != 0) {
			continue;
		}
		is_link = LIST_IS_LINK(st.st_mode);

		/* A symbolic link is listed according to what it points to. */
		if (is_link && stat(current, &st) != 0) {
			continue;
		}

		if (S_ISDIR(st.st_mode) && recursive) {
			/* Do not descend into symlinked directories: a link
			 * to "." or to a parent would make the walk loop. */
			if (is_link) {
				continue;
			}
			if (asprintf(&fullpath, "%s/%s", dirname, entry->d_name) < 0) {
				fullpath = NULL;
				goto oom;
			}
			out_rec = rrd_list_rec(recursive, root, fullpath);

			if (out_rec == NULL) {
				/* Skip an empty or unreadable subdirectory, and
				 * one removed or replaced while we list. Any
				 * other failure, such as running out of memory,
				 * would leave the list incomplete. */
				if (errno == 0 || errno == EACCES ||
				    errno == EPERM || errno == ENOENT ||
				    errno == ENOTDIR) {
					continue;
				}
				goto fail;
			}

			if (asprintf(&next, "%s%s", out ? out : "",
				     out_rec) == -1) {
				goto oom;
			}
			free(out);
			out = next;
			free(out_rec);
			out_rec = NULL;

		} else {

			if (S_ISREG(st.st_mode)) {

				/* Non-rrd-suffixed regular files are skipped. */
				if (!has_rrd_suffix(entry->d_name)) {
					continue;
				}
			} else if (!S_ISDIR(st.st_mode)) {
				/* named pipes, sockets, devices */
				continue;
			}
			if (asprintf(&fullpath, "%s/%s", dirname, entry->d_name) < 0) {
				fullpath = NULL;
				goto oom;
			}
			out_short = move_past_prefix(root, fullpath);

			/* don't start output with a '/' */
			if (out_short[0] == '/') {
				out_short++;
			}

			if (asprintf(&next, "%s%s\n", out ? out : "",
				     out_short) == -1) {
				goto oom;
			}
			free(out);
			out = next;
		}
	}
	closedir(dir);
	free(current);
	free(fullpath);

	errno = 0;
	return out;

oom:
	errno = ENOMEM;
fail:
	/* asprintf leaves its target undefined on failure: free only
	   what we still own */
	saved_errno = errno;
	free(out);
	free(out_rec);
	free(current);
	free(fullpath);
	closedir(dir);
	errno = saved_errno;
	return NULL;
}

char *rrd_list_r(int recursive, const char *dirname)
{
	char *out = NULL, *next;
	glob_t buf;
	char *ptr;
	unsigned int i;
	struct stat st;

	/* Prevent moving up the directory tree */
	if (strstr(dirname, "..")) {
		errno = EACCES;
		return NULL;
	}

	/* if filename contains wildcards, then use glob() */
	if (strchr(dirname, '*') || strchr(dirname, '?')) {

		/* recursive list + globbing forbidden */
		if (recursive) {
			errno = EINVAL;
			return NULL;
		}

		if (glob(dirname, 0, NULL, &buf)) {
			globfree(&buf);
			errno = ENOENT;
			return NULL;
		}

		for (i = 0; i < buf.gl_pathc; i++) {
			ptr = strrchr(buf.gl_pathv[i], '/');

			if (ptr == NULL) {
				continue;
			}

			/* only directories and RRD files, as in the
			 * listing of a directory */
			if (stat(buf.gl_pathv[i], &st) != 0 ||
			    !(S_ISDIR(st.st_mode) ||
			      (S_ISREG(st.st_mode) &&
			       has_rrd_suffix(ptr + 1)))) {
				continue;
			}

			if (asprintf(&next, "%s%s\n", out ? out : "",
				     ptr + 1) == -1) {
				free(out);
				globfree(&buf);
				errno = ENOMEM;
				return NULL;
			}
			free(out);
			out = next;
		}
		globfree(&buf);

		if (out == NULL) {
			errno = ENOENT;
		}
		return out;
	}

	/* If 'dirname' matches an RRD file, then return it. */
	if (has_rrd_suffix(dirname)) {

		if (stat(dirname, &st)) {
			return NULL;
                }

		if (!S_ISREG(st.st_mode)) {
			/* Same errno as if you try to open() a named socket.
			 * This is less misleading than e.g. EISDIR */
			errno = ENXIO;
			return NULL;
		}

		ptr = strrchr(dirname, '/');

		if (ptr) {
			if (asprintf(&out, "%s\n", ptr + 1) == -1) {
				errno = ENOMEM;
				return NULL;
			}
		} else {
			errno = EINVAL;
		}
		return out;
	}

	/* Process directory */
	if (stat(dirname, &st) != 0) {
		return NULL;
	}

	if (!S_ISDIR(st.st_mode)) {
		errno = ENOTDIR;
		return NULL;
	}
	return rrd_list_rec(recursive, dirname, dirname);
}

char *rrd_list(int argc, const char **argv)
{
	char *opt_daemon = NULL;
	int status;
	int flushfirst = 1;
	int recursive = 0;
	char *list;

	static struct optparse_long long_options[] = {
		{"daemon", 'd', OPTPARSE_REQUIRED},
		{"noflush", 'F', OPTPARSE_NONE},
		{"recursive", 'r', OPTPARSE_NONE},
		{0},
	};
	struct optparse options;
	int    opt;

        optparse_init(&options, argc, argv);

        while ((opt = optparse_long(&options, long_options, NULL)) != -1) {

		switch (opt) {
		case 'd':
			if (opt_daemon != NULL) {
				free (opt_daemon);
			}
			opt_daemon = strdup (options.optarg);
			if (opt_daemon == NULL)
			{
				rrd_set_error ("strdup failed.");
				return NULL;
			}
			break;

		case 'F':
			flushfirst = 0;
			break;

		case 'r':
			recursive=1;
			break;

                case '?':
                        if (opt_daemon)
                        	free(opt_daemon);
                        rrd_set_error("%s", options.errmsg);
                        return NULL;
                        break;

		default:
			rrd_set_error ("Usage: rrdtool %s [--daemon <addr> [--noflush]] <file>",
				       argv[0]);
			if (opt_daemon != NULL) {
				free (opt_daemon);
			}

			return NULL;
			break;
		}

	}

	if ((argc - options.optind) != 1) {
		rrd_set_error ("Usage: rrdtool %s [--daemon <addr> [--noflush]] [--recursive] <directory>",
                argv[0]);

		if (opt_daemon != NULL) {
			free (opt_daemon);
		}

		return NULL;
	}

	/* a daemon was named but cannot be reached: no local data */
	if (rrdc_connect (opt_daemon) != 0) {
		if (opt_daemon != NULL) {
			free (opt_daemon);
		}

		return NULL;
	}

	if( flushfirst ) {
		status = rrdc_flushall_if_daemon(opt_daemon);

		if (status) {
			if (opt_daemon != NULL) {
				free (opt_daemon);
			}

			return NULL;
		}
	}

	if (rrdc_is_connected (opt_daemon)) {
		list = rrdc_list(recursive, argv[options.optind]);
		rrdc_disconnect();

	} else {
		if (opt_daemon) {
			fprintf(stderr, "Error connecting to rrdcached");
			if (rrd_test_error())
				fprintf(stderr, ": %s", rrd_get_error());
			fprintf(stderr, "\n");

			free(opt_daemon);
			return NULL;
		}
		list = rrd_list_r(recursive, argv[options.optind]);

		if (list == NULL) {
			if (errno == 0) {
				/* nothing to list: an empty string, as
				 * rrdc_list() returns it */
				list = calloc(1, 1);
			}
			if (list == NULL) {
				rrd_set_error("%s: %s", argv[options.optind],
					      rrd_strerror(errno));
			}
		}
	}

	if (opt_daemon != NULL) {
		free(opt_daemon);
	}

	return list;
}
