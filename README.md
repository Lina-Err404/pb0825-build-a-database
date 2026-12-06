# Build Your Own Database

A persistent key-value store in C++17 that uses append-only storage. It reads
commands from STDIN, writes replies to STDOUT, and saves every write to
`data.db`. On startup it replays that log to rebuild its in-memory state.

## Build, run, test

```bash
make            # builds build/kvstore
./build/kvstore # starts the interactive prompt (no banner; type commands)
make test       # builds and runs all unit tests
```

Piped input works too:

```bash
printf 'SET a 1\nGET a\nEXIT\n' | ./build/kvstore
```

## Supported commands

| Group | Commands |
|---|---|
| Basic | `SET key value`, `GET key`, `EXIT` |
| Deletion / existence | `DEL key`, `EXISTS key` |
| Multi-key | `MSET k1 v1 k2 v2 ...`, `MGET k1 k2 ...` |
| Expiration | `EXPIRE key seconds`, `TTL key` |
| Range | `RANGE start end` (empty bound = unbounded) |
| Transactions | `BEGIN`, `COMMIT`, `ABORT` |
| Hashes | `HSET hash field value`, `HGET hash field`, `HGETALL hash` |
| Lists | `LPUSH key value`, `RPUSH key value`, `LRANGE key start stop`, `LPOP key`, `RPOP key` |
| Counters | `INCR key`, `DECR key` |
| Management | `FLUSHDB` |

Values containing spaces can be quoted: `SET name "John Doe"`.

## Reply formats

- `SET`, `MSET`, `FLUSHDB`, `BEGIN`, `COMMIT`, `ABORT` reply `OK`.
- `GET`, `HGET`, `LPOP`, `RPOP` on a missing key reply with an empty line.
- `DEL`, `EXISTS`, `EXPIRE` reply `1` or `0`.
- `TTL` replies the seconds left, `-1` for no expiry, `-2` for a missing key.
- `MGET` replies one line per key. `RANGE`, `HGETALL` and `LRANGE` reply
  one item per line followed by `END`.
- Errors start with `ERROR`.

## Design

| File | Purpose |
|---|---|
| `src/hashTable.h` | Hand-written hash table (separate chaining, FNV-1a, auto-resize). No `std::map` or `std::unordered_map`. |
| `src/value.h` | A stored value: string, hash, or list. |
| `src/appendLog.*` | Append-only `data.db` log: length-prefixed records, `fsync` on every write, replay on startup. |
| `src/store.h` | The database: in-memory index plus log, expiration, transactions. |
| `src/commandParser.*` | Splits input lines into tokens (handles quotes). |
| `src/commandHandler.*` | Runs a command and returns the reply text. |
| `src/main.cpp` | Reads lines from STDIN, prints replies, flushes. |

Notes:

- **Persistence:** every write is appended to `data.db` before it is
  acknowledged. A truncated final record (for example after a crash) is skipped
  during replay.
- **Expiration:** stored as an absolute timestamp, so it stays correct across
  restarts. Expired keys are removed lazily when accessed.
- **Transactions:** writes apply to memory immediately (so reads see them), but
  log records are held back until `COMMIT`. `ABORT` restores a snapshot taken at
  `BEGIN`.

## Testing and CI

Unit tests are in `tests/` and run with `make test`. GitHub Actions
(`.github/workflows/ci.yml`) runs `cppcheck` and `clang-format` checks, then
builds and runs the tests on every push.