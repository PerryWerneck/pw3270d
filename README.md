# pw3270d

Web-based TN3270 emulator. `pw3270d` is an HTTP and WebSocket daemon that hosts [lib3270](https://github.com/PerryWerneck/lib3270) sessions and serves a browser terminal from `htdocs/`.

[![License: LGPL v3](https://img.shields.io/badge/License-LGPL%20v3-blue.svg)](https://www.gnu.org/licenses/lgpl-3.0)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://isocpp.org/)

The browser opens a page, the daemon creates a session, and a WebSocket carries screen updates one way and keyboard input the other. JSON replies use [JSend](https://github.com/omniti-labs/jsend).

This is the web counterpart of the GTK [pw3270](https://github.com/PerryWerneck/pw3270) terminal.

## Features

- Embedded [CivetWeb](https://github.com/civetweb/civetweb) server with WebSocket support
- One lib3270 host session per browser client, identified by UUID
- Canvas terminal with a 3270 operator information area (OIA)
- Keyboard input, including IME / dead-key composition
- Optional TLS via OpenSSL
- Udjat system-service integration (`-d` daemon mode, logging, configuration)
- systemd unit (`pw3270d.service`, Type=notify) for start, stop, reload, and the watchdog
- firewalld service (`pw3270d.xml`) for TCP port 8370 when the listener is opened beyond loopback
- Apache configuration (`pw3270d.conf`) that serves `/pw3270d/` from `/srv/www/htdocs/pw3270d` and proxies `/pw3270/` (HTTP and WebSocket) to the daemon

Default listen address is `localhost:8370`. The daemon binds only to the loopback interface unless you change `listening-ports`.

## Architecture

```
Browser (htdocs/pw3270.js)
    POST /pw3270/session          → UUID
    WS   /pw3270/ws/{uuid}        → live terminal
         ↓
pw3270d  (CivetWeb + Udjat)
         ↓
lib3270 session  →  IBM host (TN3270 / TN3270E)
```

| Path | Role |
|------|------|
| `POST /pw3270/session` | Create a session; returns HTTP 201 and a UUID |
| `GET /pw3270/session/{uuid}` | Session status (not implemented yet) |
| `DELETE /pw3270/session/{uuid}` | Destroy a session (not implemented yet) |
| `WS /pw3270/ws/{uuid}` | Attach the live terminal |
| `/` | Static UI from the document root (`htdocs/`) |

Closing the WebSocket disconnects the host session.

## Requirements

- A C++17 compiler, Meson, Ninja, pkg-config, and gettext
- [glibmm-2.68](https://gtkmm.org/)
- OpenSSL
- json-c (`pkg-config json`)
- libuuid

[lib3270](https://github.com/PerryWerneck/lib3270) (v6), [libudjat](https://github.com/PerryWerneck/libudjat) (v3 or later), and CivetWeb (v1.16) are pulled as Meson wrap subprojects when they are not already installed.

## Building

```shell
git clone https://github.com/PerryWerneck/pw3270d.git
cd pw3270d
meson setup .build
meson compile -C .build
```

A debug build with console logging:

```shell
meson setup .build --buildtype=debug
meson compile -C .build
```

Install with `meson install -C .build`.

## Running

From the source tree, so the debug document root `./htdocs` resolves:

```shell
./.build/pw3270d -v
```

Then open [http://localhost:8370/](http://localhost:8370/). The page creates a session and connects the canvas over WebSocket.

Useful options (from Udjat):

| Option | Meaning |
|--------|---------|
| `-v`, `--verbose` | Console logging |
| `-q`, `--quiet` | Disable console logging |
| `-l`, `--logfile FILE` | Log to a file |
| `-L`, `--loglevel LEVEL` | Log verbosity |
| `-d`, `--daemon` | Run in the background |
| `-T`, `--timer SECONDS` | Exit after a timeout |

## Service

On Linux the binary leaves install and lifecycle to systemd. Meson installs `pw3270d.service` from `system/` when `pkg-config systemd` is available. libudjat has to be linked with libsystemd: the process stays in the foreground, sends `READY=1` when the main loop starts, and answers `WatchdogSec`. The unit starts that foreground process. `-d` forks and drops the readiness notification.

```shell
systemctl enable --now pw3270d.service
systemctl status pw3270d.service
systemctl reload pw3270d.service
systemctl restart pw3270d.service
systemctl stop pw3270d.service
journalctl -u pw3270d.service -f
```

| Piece | Behavior |
|-------|----------|
| `Type=notify` | systemd waits until libudjat reports ready |
| `WatchdogSec=120` | libudjat pings the watchdog while the loop is running |
| `Restart=on-failure` | restart after a crash, 10 seconds later |
| `ExecReload` | `SIGHUP` |
| `ExecStop` | `SIGTERM` |
| Install | `multi-user.target`, after `network-online.target` |

`systemctl reload` re-reads `pw3270d.conf` and the `pw3270d.conf.d` drop-ins. Keyboard mappings and new TN3270 sessions use the new values. The listen address, document root, and CivetWeb features are read at process start, so those changes need `systemctl restart`.

Logs go to syslog. On a system with journald, `journalctl -u pw3270d.service` shows them.

The unit is sandboxed (`ProtectSystem=full`, `ProtectHome`, `PrivateTmp`, `NoNewPrivileges`). The packaged data directory stays writable so a release build can create it. The listener stays on `localhost:8370` unless `listening-ports` says otherwise: [http://localhost:8370/](http://localhost:8370/).

Meson also installs the firewalld service `pw3270d.xml` from `system/`. Loopback traffic does not need it. After `listening-ports` is opened on a public address:

```shell
firewall-cmd --permanent --add-service=pw3270d
firewall-cmd --reload
```

### Apache reverse proxy

`system/pw3270d.conf` is installed as `/etc/apache2/conf.d/pw3270d.conf`. Apache serves the packaged pages from `/srv/www/htdocs/pw3270d` at `/pw3270d/` and proxies the session API and WebSocket (`/pw3270/session`, `/pw3270/ws/{uuid}`) to `http://127.0.0.1:8370`. The daemon can stay bound to loopback.

Enable `proxy`, `proxy_http`, and `proxy_wstunnel` (on openSUSE, add them to `APACHE_MODULES` in `/etc/sysconfig/apache2`) and reload Apache:

```shell
systemctl reload apache2
```

Then open [http://localhost/pw3270d/](http://localhost/pw3270d/). The page still posts to `/pw3270/session` and opens `ws://` or `wss://` `/pw3270/ws/{uuid}` on the same host.


## Configuration

Settings use libeconf-style files named after the binary (`pw3270d.conf` / `pw3270d.conf.d`). Typical locations:

- `/usr/lib/pw3270d.conf.d/`
- `/etc/pw3270d.conf` and `/etc/pw3270d.conf.d/`
- `~/.local/etc/pw3270d.conf.d/` when user configuration is enabled (debug builds)

`conf/00-defaults.conf` is installed as `/etc/pw3270d.conf.d/00-defaults.conf`.

### Host session (`[tn3270-session]`)

| Key | Default | Meaning |
|-----|---------|---------|
| `model` | `2` | 3270 model (model 2 is 24×80) |
| `host-charset` | `bracket` | Host (EBCDIC) charset |
| `url` | empty | Host URL passed to lib3270 (`tn3270://…` / `tn3270s://…`) |
| `connect-timeout` | `60` | Connect timeout in seconds |

The display charset is UTF-8. The session connects to the host when the WebSocket becomes ready.

### HTTP server (`[civetweb]`)

| Key | Default | Meaning |
|-----|---------|---------|
| `listening-ports` | `localhost:8370` | Bind address (CivetWeb syntax; `443s` enables TLS) |
| `request-timeout-ms` | `10000` | Request timeout |
| `document-root` | `./htdocs` (debug) or the packaged data dir | Static files |
| `index-files` | `index.html` | Directory index |
| `enable-directory-listing` | `no` | Directory listing |
| `ssl-cert-file` | `./certs/server.pem` (debug) | PEM certificate |
| `ssl-key-file` | `./certs/server.key` (debug) | PEM private key |

TLS is off until the `tls` CivetWeb feature is enabled and the certificate files are readable.

### CivetWeb features (`[civetweb-features]`)

WebSocket is always on. Other flags default as follows:

| Key | Default |
|-----|---------|
| `files` | `true` |
| `ipv6` | `true` |
| `cache` | `true` |
| `compression` | `true` |
| `tls` | `false` |
| `cgi`, `lua`, `ssjs`, `stats` | `false` |

### Keyboard (`[keyboard-mappings]`)

Browser `KeyboardEvent.code` values map to [lib3270 actions](https://github.com/PerryWerneck/lib3270/blob/master/docs/actions.md). The sample file maps `NumpadEnter` to `Enter` and `Escape` to `kybdreset`. Unmapped codes with a matching action name use that action; printable keys are sent as terminal input.

## Protocol

HTTP and WebSocket payloads are JSend:

```json
{"status":"success","data":{ ... }}
```

Failures put HTTP-style fields (`message`, `title`, `detail`) under `data`.

### Create a session

```http
POST /pw3270/session
Accept: application/json
```

```json
{"status":"success","data":{"uuid":"xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx"}}
```

Status `201 Created`.

### WebSocket events (server → browser)

After `WS /pw3270/ws/{uuid}` the first frame is `ready`. Later frames are lib3270 callbacks.

| `event` | Fields | Meaning |
|---------|--------|---------|
| `ready` | `rows`, `cols`, `message` | Terminal attached; host connect starts |
| `viewsize` | `rows`, `cols` | Alternate screen size |
| `screen_update` | `row`, `col`, `char`, `blink`, `underline`, `foreground`, `background` | One cell |
| `cursor_move` | `row`, `col`, plus the cell under the cursor | Cursor position |
| `erase` | | Clear the screen |
| `program_message` | `message` | OIA program message |
| `active_state` | `active`, `symbol` | OIA active / input inhibit |
| `control_unit_state` | `active`, `symbol` | OIA control-unit indicator |
| `session_ownership_state` | `state`, `symbol` | Connection / ownership |
| `luname` | `name` | Negotiated LU name |

Cell colors are CSS color names matching `lib3270_color` (for example `green`, `navy`, `turquoise`).

### WebSocket events (browser → server)

| `event` | Fields | Meaning |
|---------|--------|---------|
| `display` | `rows`, `cols` | Ask lib3270 to (re)send the screen |
| `keydown` | `key`, `code`, `location`, `repeat`, `ctrlKey`, `shiftKey`, `altKey`, `metaKey` | Special keys and mapped actions |
| `keypress` | same | Printable text, including composed characters |
| `keyup` | same | Key release (currently ignored) |

## Browser UI

`htdocs/` is a static page (`index.html`, `style.css`, `pw3270.js`). It:

1. `POST`s `/pw3270/session`
2. Opens `ws://` or `wss://` `/pw3270/ws/{uuid}`
3. Draws glyphs on `canvas#pw3270` in Roboto Mono
4. Updates the OIA (`#active_state`, `#control_unit_state`, `#session_ownership_state`, `#message`)
5. Forwards keyboard events, using a hidden textarea for IME composition
6. Sends `display` when the canvas size settles (ResizeObserver, coalesced to 1 s)

Default geometry is 24×80 until the `ready` frame arrives.

## Tests

With the daemon listening on port 8370:

```shell
# Create a session and print the HTTP response
./testscripts/test_session_creation.sh

# Create a session, attach the WebSocket, print frames
./testscripts/watch_session_events.py
./testscripts/watch_session_events.py --host localhost --port 8370
```

`watch_session_events.py` uses only the Python standard library.

## Layout

```
conf/            Sample configuration
htdocs/          Browser terminal
po/              Translations (pt_BR)
src/application/ Daemon, session, lib3270 glue, handlers
src/include/     Public headers for this tree
src/main.cpp     Entry point
system/          systemd unit, firewalld service, and Apache reverse proxy
subprojects/     Meson wraps (lib3270, libudjat, civetweb, uriparser)
testscripts/     Manual HTTP / WebSocket checks
```

## Related projects

- [pw3270](https://github.com/PerryWerneck/pw3270) — GTK TN3270 terminal
- [lib3270](https://github.com/PerryWerneck/lib3270) — TN3270 protocol library
- [libudjat](https://github.com/PerryWerneck/libudjat) — service, config, HTTP types, JSend
- [CivetWeb](https://github.com/civetweb/civetweb) — embedded HTTP / WebSocket server

## License

GNU Lesser General Public License v3 or later. See [LICENSE](LICENSE) and the SPDX headers in each source file.

Copyright (C) 2024–2026 Perry Werneck &lt;perry.werneck@gmail.com&gt;
