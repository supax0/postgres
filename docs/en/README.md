<div align="center">

<img src="https://raw.githubusercontent.com/sultan-language/sultanc-vscode/main/icons/sultanc-logo.svg" alt="SultanC" width="80">

# postgres

**PostgreSQL client with Arabic and English names**

<img src="https://img.shields.io/badge/license-MIT-blue" alt="MIT">

[العربية](../../README.md) · **English**

</div>

The package holds the official source of libpq, unmodified, and SultanC compiles it with the program, so neither the library nor a C compiler has to be installed. Every name of its interface has an Arabic name next to its original one, and the package adds no functions on top. One file is added next to it, which connects the TLS side of the library to the package [tls_ffi](https://github.com/supax0/tls_ffi).

## Features

- libpq of PostgreSQL 18.7, the official client library in C
- Commands sent directly, with parameters or prepared, with text or binary results
- Work without waiting, pipelines, and rows taken one by one or in chunks
- Bulk copies (`COPY`), large objects, notifications and canceling of commands
- Passwords with SCRAM-SHA-256 and MD5, and OAuth with a token the program obtains
- TLS 1.3 with a check of the server's certificate and name
- 282 names of the interface, each in its own spelling and in Arabic

## Installation

With [Supax](https://github.com/sultan-language/supax), in the project's directory:

```sh
supax add postgres
```

## Modules

| Module | Arabic name | Contents |
|---|---|---|
| `postgres.connection` | `بوستجري_إس_كيو_إل.اتصال` | Opening, checking and closing a connection |
| `postgres.command` | `بوستجري_إس_كيو_إل.أوامر` | Sending a command and waiting for its result |
| `postgres.result` | `بوستجري_إس_كيو_إل.نتائج` | Rows, columns and values of a result |
| `postgres.error` | `بوستجري_إس_كيو_إل.أخطاء` | Error texts and the fields of an error |
| `postgres.escape` | `بوستجري_إس_كيو_إل.تهريب` | Text and bytes made safe inside a command |
| `postgres.async` | `بوستجري_إس_كيو_إل.غير_متزامن` | Connecting, sending and canceling without waiting |
| `postgres.pipeline` | `بوستجري_إس_كيو_إل.أنبوب` | Many commands before their results |
| `postgres.copy` | `بوستجري_إس_كيو_إل.نسخ_بالجملة` | Bulk copies |
| `postgres.large_object` | `بوستجري_إس_كيو_إل.كائنات_كبيرة` | Large objects |
| `postgres.notification` | `بوستجري_إس_كيو_إل.إشعارات` | Notifications and server notices |
| `postgres.event` | `بوستجري_إس_كيو_إل.أحداث` | Procedures called at events of connections and results |
| `postgres.authentication` | `بوستجري_إس_كيو_إل.مصادقة` | Passwords and OAuth |
| `postgres.encoding` | `بوستجري_إس_كيو_إل.ترميز` | The encoding of texts |
| `postgres.trace` | `بوستجري_إس_كيو_إل.تتبع` | Recording the traffic with the server |
| `postgres.tls` | `بوستجري_إس_كيو_إل.تي_إل_إس` | TLS on a connection |
| `postgres.names` | `بوستجري_إس_كيو_إل.أسماء` | All names of the C headers |
| `postgres.source` | `بوستجري_إس_كيو_إل.مصدر` | The C files themselves |

## Notes

- Supported systems: Linux and macOS, on x86-64 and ARM64.
- Building needs the system's C headers: the `libc6-dev` package or its equivalent on Linux, the Xcode command line tools on macOS.
- The functions are the C functions themselves: they are called inside `unsafe` and follow the ownership and error rules of [libpq's documentation](https://www.postgresql.org/docs/18/libpq.html).
- For TLS, `enable_tls` is called once, before the first connection is opened. Without it, every connection that asks for `sslmode=require` or more fails, and `prefer` connects in plain text.
- Where the certificate is verified, the server's name is verified with it, under `sslmode=verify-ca` too. Without a file of roots, modes below `verify-ca` do not verify the server, as in libpq. `sslrootcert=system` uses the roots of the system.
- Client certificates, revocation lists and channel binding are not supported, and a connection that asks for them is refused with a clear message. GSSAPI and LDAP are not supported, and the default certificate `~/.postgresql/postgresql.crt` is not used.
- The TLS handshake waits until it is complete, on a connection opened without waiting too.
- Old functions that have been replaced have no Arabic names; they stay reachable by their own names in the module `names`.

## Dependencies

Installed automatically: [c_vectors](https://github.com/supax0/c_vectors) and [tls_ffi](https://github.com/supax0/tls_ffi)

## License

[MIT](../../LICENSE) for the package. libpq is under the PostgreSQL License; its text is in [src/postgresql/COPYRIGHT](../../src/postgresql/COPYRIGHT).
