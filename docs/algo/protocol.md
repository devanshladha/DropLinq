# How the LANShare Control Protocol Works (`core/`)

The `core/` directory contains a C++20 library (`lanshare_core`) that defines how a **Host** and a **Client** talk to each other once they are connected over TCP.

---

## 1. Framing Messages Over TCP (`encodeFrame` & `FrameDecoder`)

TCP delivers a continuous stream of bytes—not neat, separate messages. One `recv()` might contain half a message, or two messages glued together.

To separate messages cleanly, LANShare wraps every JSON control message in a **frame**:

```text
+---------------------------+----------------------------------------+
| 4-byte Big-Endian Length  | UTF-8 JSON Payload (max 1 MiB)         |
+---------------------------+----------------------------------------+
```

* **Sending (`encodeFrame`)**: Converts a `Message` struct into JSON, checks that it fits within `kMaxFrame` (1 MiB), and prepends its 4-byte length.
* **Receiving (`FrameDecoder`)**:
  1. `feed(data, size)` appends incoming TCP bytes into an internal buffer.
  2. `next()` reads the first 4 bytes to find out how long the next message is.
  3. If the length is `0` or larger than `1 MiB`, `failed()` becomes `true` so the app knows to close the bad connection.
  4. Once enough bytes have arrived, `next()` extracts and returns the JSON payload.

---

## 2. Validating Messages (`parseMessage`)

Before accepting any JSON payload, [protocol.cpp](file:///home/dev/Desktop/code/LANShare/new/LANShare/core/src/protocol/protocol.cpp) checks:
* `type` is one of `HELLO`, `OFFER`, `ACCEPT`, `DECLINE`, `CANCEL`, `ERROR`, or `DONE`.
* All string fields are non-empty and at most `255` characters (`kMaxText`).
* In an `OFFER`, `files` has `1` to `1000` entries (`kMaxFiles`), each with an unsigned `size` and a **safe file name** (`safeName()`):
  * Rejects `"."`, `".."`, `/`, `\`, and null bytes (`\0`) so a sender can never write files outside the download folder.

---

## 3. The `Session` State Machine

Both the Host and the Client run a `Session` object and pass every sent or received message into `session.apply(message, from)`. If `apply()` returns `false`, the message arrived out of order or from the wrong side, and the connection should be closed.

1. **Handshake (`AwaitHostHello` → `AwaitClientHello` → `Ready`)**:
   * First, the **Host** must send `HELLO` with `version = 1`.
   * Next, the **Client** must send `HELLO` with `version = 1`.
   * Now both sides are `Ready`.
2. **Offering Files (`Ready` → `Offered`)**:
   * Only the **Host** can send an `OFFER` (with a `transferId` and list of files).
3. **Responding (`Offered` → `Accepted` or `Ready`)**:
   * The **Client** sends `ACCEPT` (moves to `Accepted`) or `DECLINE` (returns to `Ready`).
   * Either side can send `CANCEL` in `Offered` or `Accepted` to return to `Ready`.
4. **Completing a Transfer (`Accepted` → `Ready`)**:
   * Once the **Client** finishes writing the file and verifying its BLAKE3 hash, it sends `DONE` (matching `transferId_`), returning the session to `Ready`.
5. **Handling Race Conditions (`cancelledId_`)**:
   * If the Host sends `CANCEL` at the exact moment the Client sends `ACCEPT`, the `ACCEPT` arrives after the Host is already back in `Ready`.
   * `Session` remembers `cancelledId_` and safely ignores a late `ACCEPT`, `DECLINE`, or `CANCEL` for that ID instead of crashing the session.
6. **Errors (`Closed`)**:
   * Any `ERROR` message immediately moves the session to `Closed`.
