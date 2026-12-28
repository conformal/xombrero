/*
 * Copyright (c) 2026 Marco Peereboom <marco@peereboom.us>
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

/*
 * The test suite preloads this library into the browser.  It gives the
 * browser a private home folder and private host names:
 *
 * - The user database has one user.  Its home folder is XT_TEST_HOME.  The
 *   browser reads the home folder from there, not from HOME.
 * - Each host name below .test is 127.0.0.1.  Only localhost and numbers are
 *   other valid hosts, so no name goes to a name server.
 * - The certificates in the file XT_TEST_CA are the only system certificates.
 *
 * A process without XT_TEST_HOME ends immediately: it must never get the
 * home folder of the person who runs the tests.
 */

#define _GNU_SOURCE

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netdb.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#define USER_NAME	"tester"

/* the name of getpwuid() in the C library */
#ifdef __NetBSD__
#define GETPWUID	"__getpwuid50"
#else
#define GETPWUID	"getpwuid"
#endif

static const char *
home(void)
{
	const char		*dir;

	if ((dir = getenv("XT_TEST_HOME")) == NULL || *dir != '/') {
		fprintf(stderr, "isolate: XT_TEST_HOME is not set\n");
		_exit(1);
	}
	return (dir);
}

static int
fill(struct passwd *pw, char *buf, size_t len)
{
	int			n;

	n = snprintf(buf, len, "%s", home());
	if (n < 0 || (size_t)n >= len)
		return (ERANGE);

	memset(pw, 0, sizeof *pw);
	pw->pw_name = USER_NAME;
	pw->pw_passwd = "*";
	pw->pw_uid = getuid();
	pw->pw_gid = getgid();
	pw->pw_gecos = "Test User";
	pw->pw_dir = buf;
	pw->pw_shell = "/bin/sh";
#ifdef __OpenBSD__
	pw->pw_class = "";
#endif
	return (0);
}

struct passwd *
getpwuid(uid_t uid)
{
	static struct passwd	pw;
	static char		buf[PATH_MAX];

	if (uid != getuid() || fill(&pw, buf, sizeof buf))
		return (NULL);
	return (&pw);
}

struct passwd *
getpwnam(const char *name)
{
	return (strcmp(name, USER_NAME) ? NULL : getpwuid(getuid()));
}

int
getpwuid_r(uid_t uid, struct passwd *pw, char *buf, size_t len,
    struct passwd **result)
{
	int			rv;

	*result = NULL;
	if (uid != getuid())
		return (0);
	if ((rv = fill(pw, buf, len)) == 0)
		*result = pw;
	return (rv);
}

int
getpwnam_r(const char *name, struct passwd *pw, char *buf, size_t len,
    struct passwd **result)
{
	*result = NULL;
	return (strcmp(name, USER_NAME) ? 0 :
	    getpwuid_r(getuid(), pw, buf, len, result));
}

/*
 * Return the host for the real function, or NULL if the browser must not look
 * for it.
 */
static const char *
local_host(const char *host)
{
	unsigned char		addr[sizeof(struct in6_addr)];
	size_t			len = strlen(host);

	if (len > 5 && strcasecmp(host + len - 5, ".test") == 0)
		return ("127.0.0.1");
	if (strcasecmp(host, "localhost") == 0 ||
	    inet_pton(AF_INET, host, addr) == 1 ||
	    inet_pton(AF_INET6, host, addr) == 1)
		return (host);
	return (NULL);
}

int
getaddrinfo(const char *host, const char *service,
    const struct addrinfo *hints, struct addrinfo **result)
{
	static int		(*real)(const char *, const char *,
				    const struct addrinfo *,
				    struct addrinfo **);

	if (real == NULL)
		*(void **)&real = dlsym(RTLD_NEXT, "getaddrinfo");
	if (real == NULL)
		return (EAI_FAIL);

	if (host && (host = local_host(host)) == NULL)
		return (EAI_NONAME);
	return (real(host, service, hints, result));
}

struct hostent *
gethostbyname(const char *host)
{
	static struct hostent	*(*real)(const char *);

	if (real == NULL)
		*(void **)&real = dlsym(RTLD_NEXT, "gethostbyname");
	if (real == NULL || (host = local_host(host)) == NULL) {
		h_errno = HOST_NOT_FOUND;
		return (NULL);
	}
	return (real(host));
}

/*
 * GLib calls this GnuTLS function for the system certificates.  The types are
 * simple here, so the library needs no GnuTLS headers.  A module of GLib loads
 * GnuTLS, so only the caller can find the other GnuTLS functions.
 */
int
gnutls_x509_trust_list_add_system_trust(void *list, unsigned int tl_flags,
    unsigned int tl_vflags)
{
	int			(*add)(void *, const char *, const char *, int,
				    unsigned int, unsigned int);
	const char		*ca;
	Dl_info			info;
	void			*caller;

	if ((ca = getenv("XT_TEST_CA")) == NULL ||
	    dladdr(__builtin_return_address(0), &info) == 0 ||
	    (caller = dlopen(info.dli_fname, RTLD_LAZY)) == NULL)
		return (0);
	*(void **)&add = dlsym(caller, "gnutls_x509_trust_list_add_trust_file");
	if (add == NULL)
		return (0);
	return (add(list, ca, NULL, 1 /* PEM */, tl_flags, tl_vflags));
}

/*
 * Write the proof.  dlsym() finds the function that the program calls, so the
 * file holds the home folder that the program gets.
 */
__attribute__((constructor)) static void
prove(void)
{
	struct passwd		*(*lookup)(uid_t), *pw;
	char			file[PATH_MAX];
	const char		*dir;
	int			fd;

	dir = home();
	if (getenv("XT_TEST_PROOF") == NULL)
		return;

	*(void **)&lookup = dlsym(RTLD_DEFAULT, GETPWUID);
	if (lookup == NULL || (pw = lookup(getuid())) == NULL)
		return;
	snprintf(file, sizeof file, "%s/proof.%ld", dir, (long)getpid());
	if ((fd = open(file, O_WRONLY | O_CREAT | O_EXCL, 0600)) == -1)
		return;
	dprintf(fd, "%s", pw->pw_dir);
	close(fd);
}
