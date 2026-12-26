/* The TLS half of libpq (libpq-int.h, "=== SSL ===") over TLS functions that
 * the program gives at run time.
 *
 * Where a setting cannot be followed exactly, the connection fails with a
 * message or is checked more strictly, never less: a verified certificate is
 * always checked for the server's name too, also under verify-ca. */
#include "postgres_fe.h"

#include <limits.h>
#include <sys/stat.h>

#include "libpq-fe.h"
#include "libpq-int.h"
#include "libpq/pqcomm.h"

/* The layout of the package tls_ffi, module connection. */
struct PQtlsOptions
{
	const char *host;
	const char *ca_file;
	const char *ca_directory;
	const char *protocol;
	int32_t		timeout_ms;
	int32_t		verify;
	int32_t		nonblocking;
};

#define PQTLS_WOULD_BLOCK (-11)

typedef uint64_t (*PQtlsOpen) (int64_t, const struct PQtlsOptions *, int32_t *);
typedef int64_t (*PQtlsRead) (uint64_t, void *, uint64_t);
typedef uint64_t (*PQtlsPending) (uint64_t);
typedef int64_t (*PQtlsWrite) (uint64_t, const void *, uint64_t);
typedef void (*PQtlsClose) (uint64_t, int32_t);
typedef void (*PQtlsText) (uint64_t, char *, uint64_t);
typedef void (*PQtlsErrorText) (int32_t, char *, uint64_t);

static PQtlsOpen tls_open;
static PQtlsRead tls_read;
static PQtlsPending tls_pending;
static PQtlsWrite tls_write;
static PQtlsClose tls_close;
static PQtlsText tls_protocol;
static PQtlsText tls_cipher;
static PQtlsErrorText tls_error_text;

void
PQsetTLSFunctions(PQtlsOpen open_function, PQtlsRead read_function,
				  PQtlsPending pending_function, PQtlsWrite write_function,
				  PQtlsClose close_function, PQtlsText protocol_function,
				  PQtlsText cipher_function, PQtlsErrorText error_text_function)
{
	tls_open = open_function;
	tls_read = read_function;
	tls_pending = pending_function;
	tls_write = write_function;
	tls_close = close_function;
	tls_protocol = protocol_function;
	tls_cipher = cipher_function;
	tls_error_text = error_text_function;
}

/* PGconn has a field for a TLS session only when libpq is built with its own
 * library, so the sessions are kept here. */
typedef struct tls_session
{
	struct tls_session *next;
	const PGconn *conn;
	uint64_t	handle;
	char		cipher[48];
	char		alpn[32];
} tls_session;

static pthread_mutex_t sessions_lock = PTHREAD_MUTEX_INITIALIZER;
static tls_session *sessions;

static tls_session *
find_session(const PGconn *conn)
{
	tls_session *session;

	if (pthread_mutex_lock(&sessions_lock) != 0)
		return NULL;
	for (session = sessions; session != NULL; session = session->next)
	{
		if (session->conn == conn)
			break;
	}
	pthread_mutex_unlock(&sessions_lock);
	return session;
}

static bool
keep_session(tls_session *session)
{
	if (pthread_mutex_lock(&sessions_lock) != 0)
		return false;
	session->next = sessions;
	sessions = session;
	pthread_mutex_unlock(&sessions_lock);
	return true;
}

static tls_session *
take_session(const PGconn *conn)
{
	tls_session **place;
	tls_session *session;

	if (pthread_mutex_lock(&sessions_lock) != 0)
		return NULL;
	for (place = &sessions; *place != NULL; place = &(*place)->next)
	{
		if ((*place)->conn == conn)
			break;
	}
	session = *place;
	if (session != NULL)
		*place = session->next;
	pthread_mutex_unlock(&sessions_lock);
	return session;
}

static bool
is_given(const char *setting)
{
	return setting != NULL && setting[0] != '\0';
}

/* Settings this TLS cannot follow end the connection instead of being
 * passed over. */
static bool
check_settings(PGconn *conn)
{
	if (tls_open == NULL)
	{
		libpq_append_conn_error(conn, "SSL is not available: the program gave the library no TLS functions");
		return false;
	}
	if (conn->sslcertmode[0] != 'd' && (is_given(conn->sslcert) || is_given(conn->sslkey)))
	{
		libpq_append_conn_error(conn, "client certificates (sslcert, sslkey) are not supported");
		return false;
	}
	if (is_given(conn->sslcrl) || is_given(conn->sslcrldir))
	{
		libpq_append_conn_error(conn, "certificate revocation lists (sslcrl, sslcrldir) are not supported");
		return false;
	}
	if (is_given(conn->sslkeylogfile))
	{
		libpq_append_conn_error(conn, "\"%s\" is not supported", "sslkeylogfile");
		return false;
	}
	if (is_given(conn->ssl_max_protocol_version) &&
		pg_strcasecmp(conn->ssl_max_protocol_version, "TLSv1.3") != 0)
	{
		libpq_append_conn_error(conn, "only TLSv1.3 is supported, and \"%s\" is \"%s\"",
								"ssl_max_protocol_version", conn->ssl_max_protocol_version);
		return false;
	}
	if (conn->channel_binding[0] == 'r')	/* require */
	{
		libpq_append_conn_error(conn, "channel binding is required, but client does not support it");
		return false;
	}
	return true;
}

/* A file in the user's own configuration folder, or an empty name. */
static void
user_file(char *name, size_t size, const char *file)
{
	char		home[MAXPGPATH];

	name[0] = '\0';
	if (pqGetHomeDirectory(home, sizeof(home)))
		snprintf(name, size, "%s/%s", home, file);
}

/* Decides whether the server is verified, and against which roots; no file
 * with verification stands for the roots of the system. */
static bool
choose_roots(PGconn *conn, char *file, size_t size, bool *verify)
{
	char		crl_file[MAXPGPATH];
	struct stat info;

	*verify = true;
	if (is_given(conn->sslrootcert))
		strlcpy(file, conn->sslrootcert, size);
	else
		user_file(file, size, ROOT_CERT_FILE);

	if (strcmp(file, "system") == 0)
	{
		file[0] = '\0';
		return true;
	}
	if (file[0] == '\0' || stat(file, &info) != 0)
	{
		if (conn->sslmode[0] != 'v')	/* verify-ca, verify-full */
		{
			file[0] = '\0';
			*verify = false;
			return true;
		}
		libpq_append_conn_error(conn, "root certificate file \"%s\" does not exist\n"
								"Either provide the file, use the system's trusted roots with sslrootcert=system, or change sslmode to disable server certificate verification.",
								file);
		return false;
	}
	user_file(crl_file, sizeof(crl_file), ROOT_CRL_FILE);
	if (crl_file[0] != '\0' && stat(crl_file, &info) == 0)
	{
		libpq_append_conn_error(conn, "certificate revocation lists are not supported, and \"%s\" exists",
								crl_file);
		return false;
	}
	return true;
}

static bool
choose_host(PGconn *conn, bool verify, const char **host)
{
	*host = conn->connhost[conn->whichhost].host;
	if (!is_given(*host))
		*host = NULL;
	if (verify && *host == NULL)
	{
		libpq_append_conn_error(conn, "host name must be specified for a verified SSL connection");
		return false;
	}
	if (is_given(conn->sslsni) && conn->sslsni[0] == '1')
		return true;
	if (verify)
	{
		libpq_append_conn_error(conn, "\"%s\" cannot be turned off for a verified SSL connection", "sslsni");
		return false;
	}
	*host = NULL;
	return true;
}

static bool
choose_timeout(PGconn *conn, int32_t *timeout_ms)
{
	int			seconds = 0;

	if (conn->connect_timeout != NULL &&
		!pqParseIntParam(conn->connect_timeout, &seconds, conn, "connect_timeout"))
		return false;
	if (seconds < 0)
		seconds = 0;
	*timeout_ms = seconds > INT_MAX / 1000 ? INT_MAX : seconds * 1000;
	return true;
}

/* A server that speaks the protocol straight over TLS must say so
 * (pqcomm.h, PG_ALPN_PROTOCOL). */
static bool
check_alpn(PGconn *conn, const tls_session *session)
{
	if (session->alpn[0] == '\0' && conn->sslnegotiation[0] == 'd')
	{
		libpq_append_conn_error(conn, "direct SSL connection was established without ALPN protocol negotiation extension");
		return false;
	}
	if (session->alpn[0] != '\0' && strcmp(session->alpn, PG_ALPN_PROTOCOL) != 0)
	{
		libpq_append_conn_error(conn, "SSL connection was established with unexpected ALPN protocol");
		return false;
	}
	return true;
}

/* SCRAM must not offer the channel binding that needs the certificate. */
static bool
disable_channel_binding(PGconn *conn)
{
	char	   *setting = strdup("disable");

	if (setting == NULL)
	{
		libpq_append_conn_error(conn, "out of memory");
		return false;
	}
	free(conn->channel_binding);
	conn->channel_binding = setting;
	return true;
}

static bool
start_session(PGconn *conn, const struct PQtlsOptions *options)
{
	char		reason[96];
	int32_t		code = 0;
	tls_session *session = calloc(1, sizeof(*session));

	if (session == NULL)
	{
		libpq_append_conn_error(conn, "out of memory");
		return false;
	}
	session->conn = conn;
	session->handle = tls_open((int64_t) conn->sock, options, &code);
	if (session->handle == 0)
	{
		free(session);
		tls_error_text(code, reason, sizeof(reason));
		libpq_append_conn_error(conn, "SSL error: %s", reason);
		return false;
	}
	if (!keep_session(session))
	{
		tls_close(session->handle, 0);
		free(session);
		libpq_append_conn_error(conn, "could not lock the list of SSL connections");
		return false;
	}
	conn->ssl_in_use = true;
	tls_cipher(session->handle, session->cipher, sizeof(session->cipher));
	tls_protocol(session->handle, session->alpn, sizeof(session->alpn));
	return check_alpn(conn, session) && disable_channel_binding(conn);
}

/* The whole handshake happens in this one call. */
PostgresPollingStatusType
pgtls_open_client(PGconn *conn)
{
	struct PQtlsOptions options;
	char		root_file[MAXPGPATH];
	bool		verify;

	if (!check_settings(conn) ||
		!choose_roots(conn, root_file, sizeof(root_file), &verify) ||
		!choose_host(conn, verify, &options.host) ||
		!choose_timeout(conn, &options.timeout_ms))
		return PGRES_POLLING_FAILED;
	options.ca_file = root_file;
	options.ca_directory = NULL;
	options.protocol = PG_ALPN_PROTOCOL;
	options.verify = verify;
	options.nonblocking = 1;
	if (!start_session(conn, &options))
	{
		pgtls_close(conn);
		return PGRES_POLLING_FAILED;
	}
	return PGRES_POLLING_OK;
}

void
pgtls_close(PGconn *conn)
{
	tls_session *session = take_session(conn);

	if (session == NULL)
		return;
	tls_close(session->handle, 1);
	free(session);
	conn->ssl_in_use = false;
}

ssize_t
pgtls_read(PGconn *conn, void *ptr, size_t len)
{
	char		reason[96];
	tls_session *session = find_session(conn);
	int64_t		count = 0;

	if (session != NULL)
		count = tls_read(session->handle, ptr, len);
	if (count > 0)
	{
		SOCK_ERRNO_SET(0);
		return (ssize_t) count;
	}
	if (count == PQTLS_WOULD_BLOCK)
	{
		SOCK_ERRNO_SET(EAGAIN);
		return -1;
	}
	if (count == 0)
		libpq_append_conn_error(conn, "SSL connection has been closed unexpectedly");
	else
	{
		tls_error_text((int32_t) count, reason, sizeof(reason));
		libpq_append_conn_error(conn, "SSL error: %s", reason);
	}
	/* The connection cannot go on after either. */
	SOCK_ERRNO_SET(ECONNRESET);
	return -1;
}

ssize_t
pgtls_bytes_pending(PGconn *conn)
{
	tls_session *session = find_session(conn);

	return session != NULL ? (ssize_t) tls_pending(session->handle) : 0;
}

/* A failed write is kept for later, as pqsecure_raw_write does: the server may
 * have sent the reason, and it is still to be read. */
static ssize_t
keep_write_failure(PGconn *conn, int32_t code, size_t len)
{
	char		reason[96];
	char		message[160];

	tls_error_text(code, reason, sizeof(reason));
	snprintf(message, sizeof(message), libpq_gettext("could not send data to server: %s"), reason);
	strlcat(message, "\n", sizeof(message));
	conn->write_failed = true;
	conn->write_err_msg = strdup(message);
	SOCK_ERRNO_SET(0);
	return (ssize_t) len;
}

ssize_t
pgtls_write(PGconn *conn, const void *ptr, size_t len)
{
	tls_session *session = find_session(conn);
	int64_t		count;
	int			ready;

	if (conn->write_failed)
		return (ssize_t) len;
	if (session == NULL)
	{
		libpq_append_conn_error(conn, "SSL connection has been closed unexpectedly");
		SOCK_ERRNO_SET(ECONNRESET);
		return -1;
	}
	ready = pqWriteReady(conn);
	if (ready == 0)
		SOCK_ERRNO_SET(EAGAIN);
	if (ready <= 0)
		return -1;
	count = tls_write(session->handle, ptr, len);
	if (count < 0)
		return keep_write_failure(conn, (int32_t) count, len);
	SOCK_ERRNO_SET(0);
	return (ssize_t) count;
}

char *
pgtls_get_peer_certificate_hash(PGconn *conn, size_t *len)
{
	*len = 0;
	libpq_append_conn_error(conn, "channel binding is not supported by this build");
	return NULL;
}

/* There is no object of another TLS library to give. */
void *
PQgetssl(PGconn *conn)
{
	return NULL;
}

void *
PQsslStruct(PGconn *conn, const char *struct_name)
{
	return NULL;
}

const char *const *
PQsslAttributeNames(PGconn *conn)
{
	static const char *const names[] = {
		"library", "key_bits", "cipher", "compression", "protocol", "alpn", NULL
	};
	static const char *const none[] = {NULL};

	return conn == NULL || conn->ssl_in_use ? names : none;
}

const char *
PQsslAttribute(PGconn *conn, const char *attribute_name)
{
	tls_session *session = conn != NULL ? find_session(conn) : NULL;

	if (conn != NULL && session == NULL)
		return NULL;
	if (strcmp(attribute_name, "library") == 0)
		return "SultanC";
	if (session == NULL)
		return NULL;
	if (strcmp(attribute_name, "key_bits") == 0)
		return strstr(session->cipher, "AES_128") != NULL ? "128" : "256";
	if (strcmp(attribute_name, "cipher") == 0)
		return session->cipher;
	if (strcmp(attribute_name, "compression") == 0)
		return "off";
	if (strcmp(attribute_name, "protocol") == 0)
		return "TLSv1.3";
	if (strcmp(attribute_name, "alpn") == 0)
		return session->alpn;
	return NULL;
}
