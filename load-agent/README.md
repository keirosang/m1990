# Load Agent

A lightweight C++17 system load collector for Linux and Windows. The agent gathers
CPU, memory, and disk usage metrics, encodes them as Base64 JSON, and sends
them to a remote HTTP endpoint at a configurable interval.

## Features

- Cross-platform: Linux (libcurl) and Windows (WinHTTP)
- Collects CPU usage, memory consumption, and disk utilisation per volume
- Configurable reporting interval (default 10 seconds, minimum 2 seconds)
- Exponential backoff with retries for outbound HTTP requests
- Optional bearer token authentication and configurable TLS verification
- Configuration via `config.json` or `METRICS_CONFIG` environment variable override

## Build requirements

- CMake ≥ 3.16
- C++17 compiler (GCC, Clang, or MSVC)
- libcurl (Linux only)

The project vendors the header-only [`nlohmann/json`](https://github.com/nlohmann/json)
via CMake FetchContent.

### Linux

```bash
cmake -S load-agent -B build
cmake --build build -j
```

### Windows (MSVC)

```powershell
cmake -S load-agent -B build -A x64
cmake --build build -j
```

The resulting executable is placed in `build/` as `load-agent` on Linux or
`load-agent.exe` on Windows.

## Configuration

By default the agent reads configuration from `config.json` located alongside
the executable. This can be overridden by setting the `METRICS_CONFIG`
environment variable to an alternative path.

Example configuration (`load-agent/config.json`):

```json
{
  "serverUrl": "https://example.com/metrics",
  "authToken": "",
  "intervalSeconds": 10,
  "hostId": "",
  "verifyTLS": true,
  "diskInclude": [],
  "diskExcludeTypes": [
    "tmpfs",
    "devtmpfs",
    "proc",
    "sysfs",
    "overlay",
    "squashfs",
    "cgroup",
    "cgroup2",
    "autofs",
    "debugfs",
    "fusectl",
    "mqueue",
    "shm"
  ],
  "logLevel": "info"
}
```

- **serverUrl** *(required)*: Metrics endpoint accepting HTTPS POST with a JSON
  body of the form `{ "data": "<base64>" }`.
- **authToken** *(optional)*: Bearer token included as
  `Authorization: Bearer <token>` header when set.
- **intervalSeconds**: Reporting cadence. Values below 2 seconds are coerced to 2.
- **hostId** *(optional)*: Override host identifier. Defaults to the system hostname.
- **verifyTLS**: When `false`, TLS certificate errors are ignored.
- **diskInclude** *(optional)*: Whitelist of mount points (Linux) or drive letters
  (Windows, e.g. `"C:"`). Empty list collects all eligible disks.
- **diskExcludeTypes** (Linux): Filesystem types to omit.
- **logLevel**: `info`, `warn`, or `error`.

## Runtime behaviour

1. Collects CPU usage over a one-second sampling window each interval.
2. Reads memory and disk statistics (filtered according to configuration).
3. Serialises metrics using the schema described in the ticket, Base64 encodes
   the JSON payload, and submits it to the configured HTTP endpoint.
4. Retries failed HTTP submissions with exponential backoff (up to 5 retries).
5. Logs to standard output with timestamps and log levels.

If the configured endpoint is unreachable the agent logs the failure and
continues running, retrying on the next interval.
