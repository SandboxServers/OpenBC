# GameSpy Protocol Specification

> **Revision 2026-05-29**: Multiple corrections from binary RE. Gamever is asymmetric (status=60, validate=1.6). Heartbeat is 5 minutes, 30s only while unanswered (corrected 2026-12-27). qr_t struct layout corrections. See STBC-Dedicated-Server companion `docs/networking/gamespy-discovery.md` for full evidence.

Bridge Commander uses the GameSpy Query & Reporting (QR1) protocol for server discovery, both on LAN and over the internet via master servers. GameSpy traffic shares the same UDP socket as game traffic but is transmitted in plaintext (not encrypted).

---

## 1. Traffic Discrimination

Game traffic and GameSpy traffic share a single UDP socket. They are distinguished by the first byte:

- **GameSpy**: First byte is `\` (0x5C) -- plaintext, NOT encrypted
- **Game**: First byte is `0x01`, `0x02`, or `0xFF` -- encrypted with AlbyRules cipher

The server peeks at the first byte of each incoming packet to route it to the correct handler.

---

## 2. LAN Discovery

### Client Query

The BC client discovers LAN servers by broadcasting a `\status\` query:

- **Target**: `255.255.255.255` (broadcast)
- **Port range**: UDP 22101 through 22201 (101 consecutive ports)
- **Payload**: `\status\` (8 bytes, ASCII)

Any server listening on a port in this range responds with its server information.

### Server Response

The server responds with a single unfragmented UDP packet containing backslash-delimited key-value pairs. The response includes fields from four callback categories assembled in this order:

**Verified field order** (from packet capture, 267 bytes):
```
\gamename\bcommander
\gamever\60
\location\1
\hostname\<server name>
\missionscript\<mission script path>
\mapname\<display name>
\numplayers\<N>
\maxplayers\<N>
\gamemode\<mode>
\timelimit\<N>
\fraglimit\<N>
\system\<star system>
\password\0
\player_0\<player name>
[...more \player_N\ entries for each connected player...]
\final\
\queryid\N.M
```

### Field Details

| Field | Values | Notes |
|-------|--------|-------|
| gamename | `bcommander` | Hardcoded, never changes |
| gamever (status response) | `60` | Numeric version used in `\status\` LAN/QR responses |
| gamever (validate response) | `1.6` | String version used in `\validate\` master-auth response (a literal in .rdata) |
| location | `1` | Region code; the original always says 1 (GameSpy basic query, and three lab runs) |
| hostname | string | Prefixed with `*` if password-protected |
| missionscript | string | e.g. `Multiplayer.Episode.Mission1.Mission1` |
| mapname | string | Human-readable display name |
| numplayers | integer | Currently connected players |
| maxplayers | integer | Server's player limit |
| gamemode | string | `openplaying` (in-game) or `settings` (lobby) |
| timelimit | integer | Minutes, -1 = no limit |
| fraglimit | integer | Kills, -2 = no limit |
| system | string | Star system script name |
| password | `0` or `1` | 0 = no password |
| player_N | string | Player name (one entry per connected player) |

### What list sites read

The original's own list asks `\status\` and shows `hostname`, `mapname` (in the column headed Type),
`numplayers`/`maxplayers` and the ping; its information panel reads `timelimit`, `fraglimit`, `system`
and `missionscript`. So `mapname` carries the mode's short name (`DM`, `TDM`, `UVN`, `DEF`), not a map.

List sites running 333networks' software ask `\info\` only, and show `gametype` and, as the map,
`maptitle`, or `mapname` where there is none. OpenBC adds both to the `\info\` part (DIFF-29):
`gametype` is the mode in words, `maptitle` the name of the star system being played.

The original's list reads `player_0` to `player_N` for N players, one name more than the count. OpenBC's own
captains are neither counted nor named, so people are numbered from 0.

### Response Termination

- `\final\` marks the end of response data
- `\queryid\N.M` follows immediately after `\final\` (no trailing backslash)
- The queryid echoes back whatever the client sent in its query, or defaults to `1.1`

### Query Types

The QR1 protocol supports 8 query types. BC clients typically send `\status\` which requests all fields, but the server should handle:

| Query | Fields Returned |
|-------|-----------------|
| `\basic\` | gamename, gamever, location |
| `\info\` | hostname, missionscript, mapname, numplayers, maxplayers, gamemode |
| `\rules\` | timelimit, fraglimit, system, password |
| `\players\` | player_0, player_1, ... |
| `\status\` | All of the above |
| `\packets\` | Not used by BC |
| `\echo\` | Echo query back |
| `\secure\` | Challenge-response (see Section 4) |

### Default Port

The default game port is **22101** (0x5655). The GameSpy query port is typically the game port (same socket).

---

## 3. Master Server Registration

### Overview

BC uses GameSpy master servers for internet server discovery. The original Activision master (`stbridgecmnd01.activision.com`) has been offline since ~2012. Community replacements (333networks and affiliates) speak the same protocol.

### Master Server Addresses

- Default master port: **UDP 27900** (heartbeat)
- Client browsing port: **TCP 28900** (server list retrieval)
- Override: `masterserver.txt` file in the game directory (one `host:port` per line)

### masterserver.txt Override Mechanism (Two-Symbol Design)

The original binary uses a two-symbol mutable/immutable design to support runtime master server replacement (e.g. for 333networks):

| Mutability | Role |
|------------|------|
| **Mutable** destination buffer | Active master hostname at runtime. `_strncpy` from `masterserver.txt` (or fallback) writes here. All heartbeat/validate code reads from this address. |
| **Immutable** canonical source | Hardcoded `stbridgecmnd01.activision.com` (offline since ~2012). Used as the fallback source when `masterserver.txt` is missing — the boot path `_strncpy`s from the immutable source to the mutable buffer. |

An implementation MAY use a single mutable string and skip the immutable canonical copy entirely. The two-symbol split exists only because the original binary preserved the hardcoded hostname as a recovery fallback.

### Heartbeat Protocol

The server registers with master servers by sending periodic heartbeats:

**Heartbeat** (at startup and periodically, no trailing backslash):
```
\heartbeat\<port>\gamename\bcommander
```

**Closing heartbeat** (once, when the host closes the game):
```
\heartbeat\<port>\gamename\bcommander\statechanged\1
```

The original sends **nothing when players join or leave**, and nothing at the end of a round. The player count and the game mode only travel in answers to queries.

Asked between rounds, the host answers `gamemode\debriefing`: from the end of a round until it takes new players again. Otherwise it answers `openplaying`.

The original writes port 0, because its game socket is shared with the query code. OpenBC writes its real game port.

### Master Server Handshake

```
1. Server  →  Master:27900   \heartbeat\<port>\gamename\bcommander\
2. Master  →  Server:game    \secure\<6-char challenge>
3. Server  →  Master         \gamename\bcommander\gamever\1.6\location\0\validate\<response>\final\\queryid\1.1
4. Master registers the server (may also send \status\ queries)
```

Note the gamever asymmetry: the `\status\` LAN response uses `gamever\60` (numeric), while the `\validate\` master-auth response uses `gamever\1.6` (string literal in .rdata).

### Heartbeat Timing

| Parameter | Value | Notes |
|-----------|-------|-------|
| Heartbeat interval | **5 minutes** | Counted from the last heartbeat sent |
| Retry while unanswered | **30 seconds** | Until the first query arrives |
| Retry cap | **10** | After that only the 5 minute heartbeat goes on |
| Startup probe timeout | 3 seconds | OpenBC only: wait for answers to the first heartbeat, nothing extra is sent |

The original has one master and stops retrying at the first query from anybody. OpenBC can have several and keeps this per master, so one master hears no more from OpenBC than it would from an original host.

---

## 4. Challenge-Response Crypto (gsmsalg)

When a master server receives a heartbeat, it sends back a `\secure\` challenge. The server must respond with a valid `\validate\` hash to complete registration.

### Secret Key

```
Key: "Nm3aZ9" (6 ASCII bytes)
```

This key is specific to Bridge Commander and is publicly known from open-source GameSpy reimplementations.

### Algorithm

The algorithm is a modified RC4 variant with base64 encoding:

**Step 1: Key Scheduling (standard RC4 KSA)**
```
Initialize S[0..255] = identity permutation
j = 0
For i = 0..255:
    j = (j + S[i] + key[i % key_length]) mod 256
    swap(S[i], S[j])
```

**Step 2: Stream Cipher (modified PRGA)**

The stream generation differs from standard RC4. The index advancement uses `challenge[n] + 1` instead of a simple counter:

```
a = 0, b = 0
For each challenge byte challenge[n]:
    a = (a + challenge[n] + 1) mod 256     <-- NOTE: +1, not standard RC4
    x = S[a]
    b = (b + x) mod 256
    y = S[b]
    swap(S[a], S[b])  →  S[b] = x, S[a] = y
    output[n] = challenge[n] XOR S[(x + y) mod 256]
```

**Step 3: Base64 Encoding (standard alphabet)**
```
Alphabet: A-Z a-z 0-9 + /
Pad output to multiple of 3 bytes with 0x00
Encode each 3-byte group into 4 base64 characters
```

### Input/Output

- **Challenge**: 6 random printable ASCII characters (from `\secure\` packet)
- **Response**: 8 base64 characters (from gsmsalg output)

### Wire Format

```
Master → Server:  \secure\ABCDEF
Server → Master:  \gamename\bcommander\gamever\1.6\location\0\validate\XyZ12345\final\\queryid\1.1
```

The validate response is embedded in a full GameSpy response packet including gamename, gamever, and location fields. Note: `\gamever\1.6\` on the validate path (string literal in .rdata), NOT `60` as used in the `\status\` response. See Section 2 field table.

---

## 5. Client Server Browsing (TCP)

For internet play, BC clients connect to the master server via TCP to retrieve the server list.

### Protocol Flow

```
1. Client  →  Master:28900   (TCP connect)
2. Master  →  Client         \basic\\secure\<challenge>
3. Client  →  Master         \gamename\bcommander\validate\<response>\final\\queryid\1.1\list\cmp\gamename\bcommander\final\
4. Master  →  Client         (binary server list)
5. Client closes connection
```

### Server List Binary Format

The server list response is binary (not backslash-delimited). Each entry is 6 bytes:

```
[ip:4 bytes, big-endian][port:2 bytes, big-endian]
```

The client iterates through the list and sends `\status\` queries directly to each server.

---

## 6. Implementation Notes

- GameSpy packets are never encrypted with the AlbyRules cipher
- The server must handle GameSpy queries arriving on the game port at any time (interleaved with game traffic)
- Multiple master servers can be registered simultaneously
- If DNS resolution fails for a master server, skip it (don't block startup)

### qr_t Internal Struct Notes (Reference)

For implementations cross-referencing the binary, the original `qr_t` struct (passed to QR1 dispatcher/heartbeat code) has these correctly-anchored fields (byte offsets from struct base):

| Byte Offset | Role | Notes |
|-------------|------|-------|
| `+0x04` | Socket handle | UDP socket shared with game traffic |
| `+0x08` | `gamename` string ptr | Points to `"bcommander"` |
| `+0x48` | Secret key | 6 bytes `"Nm3aZ9"` for RC4 KSA |
| `+0xD8` | Last heartbeat timestamp | `GetTickCount` at last send |
| `+0xDC` | Query sequence counter | Increments per inbound query (DWORD) |
| `+0xE0` | Fragment counter | Per-query fragment index (DWORD) |
| `+0xE4` | **Active flag AND heartbeat port number** | Dual-role field. Non-zero = active; `%d` argument when formatting heartbeat string. **NOT a packet counter** despite prior documentation. |
| `+0xE8` | Heartbeat repetition counter | Max 10 retries |

The `ServerList` broadcast socket is stored at byte offset **`+0x88`** in the ServerList struct (NOT `+0x22`; the prior `0x22` value was a DWORD index, byte offset = `0x22 * 4 = 0x88`). The same `+0x88` slot is also the TCP socket for master-server connect — it is a shared socket field.

---

## Related Documents

- **[protocol-reference.md](protocol-reference.md)** -- Section 9 contains observed GameSpy wire data
- **[join-flow.md](../network-flows/join-flow.md)** -- Connection lifecycle including GameSpy discrimination
