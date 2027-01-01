# How the Transfer Engine & CLI Work (`core/`)

While `protocol.cpp` defines the rules for control messages and states, **Asio** and **BLAKE3** in `core/src/transfer/engine.cpp` open TCP sockets, stream files in chunks without loading them into memory, verify data integrity, and manage timeouts.

---

## 1. The Async `Engine` (`core/src/transfer/engine.cpp`)

`Engine` runs all networking on **one dedicated background thread** (`asio::io_context`) so the UI thread never blocks waiting on disk or network I/O.

### What Each Method Does
* **`listen(port = 0)`**: Opens a TCP server socket on `port` (if `0`, the OS picks a free port) and starts accepting incoming Host connections (`Side::Client`).
* **`setDownloadDir(dir)`**: Sets the folder where accepted files are saved.
* **`sendOffer(ip, port, file, path = {})`**:
  1. Generates a random `transferId`.
  2. If `path` is provided, opens the file via `openSource()` (`fdopen` for Android `"fd:<num>"` descriptors, or `std::fopen` for regular paths).
  3. Connects to the Client at `ip:port` (**5-second** timeout), exchanges `HELLO`, and sends `OFFER` (**60-second** answer timeout).
* **`respond(transferId, accept)`**: Called on the Client to answer an incoming offer:
  * If declined, sends `DECLINE` and finishes.
  * If accepted (and `downloadDir` is set), sends `ACCEPT` and switches the connection into raw byte receiving mode (`startReceiving()`).
* **`stop()`**: Closes the listening socket and cancels all active connections.

### How File Transfer & BLAKE3 Verification Work
Once the Client sends `ACCEPT`:
1. **Sender (`startSending` / `sendBlock`)**:
   * Initializes a `blake3_hasher`.
   * Reads the file in **256 KiB blocks** (`std::fread`), updates the BLAKE3 hash for each block, and writes it to the TCP socket (restarting a **30-second** idle timer per block).
   * After all `file.size` bytes are sent, finalizes and sends the **32-byte BLAKE3 digest** (`BLAKE3_OUT_LEN`).
2. **Receiver (`startReceiving` / `consume`)**:
   * Opens `<downloadDir>/<fileName>.part` (if `<fileName>` already exists, uses `<transferId>-<fileName>` so existing files are never overwritten).
   * Streams incoming bytes straight to disk in chunks while updating its own `blake3_hasher` (also with a **30-second** idle timer).
   * Once `file.size` bytes + 32 trailing hash bytes arrive, compares the computed BLAKE3 digest against the trailing 32 bytes.
   * If they match, renames `.part` to the final filename, sends `DONE`, and reports `"completed"` to both sides.
   * If the connection fails or hashes mismatch before completion, deletes the unfinished `.part` file.

---

## 2. The `lanshare` CLI (`core/cli/main.cpp`)

The `lanshare` executable uses `lanshare::Engine` directly so you can test full file transfers between two terminals:
* **Receiver (`Client`)**:
  ```sh
  lanshare listen <port>
  ```
  Creates `received/`, listens on `<port>`, prompts `Accept? [y/n]` for incoming offers, and prints transfer speed in `MB/s` on completion.
* **Sender (`Host`)**:
  ```sh
  lanshare send <ip> <port> <file>
  ```
  Offers `<file>` with its size and path, streams the file if accepted, and prints the final result.

---

## 3. React Native Integration (`specs/NativeTransfer.ts`, `shared/`, `src/`)

* [NativeTransfer.ts](file:///home/dev/Desktop/code/LANShare/new/LANShare/specs/NativeTransfer.ts) defines the TurboModule interface (`listen`, `sendOffer`, `setDownloadDir`, `respond`, `stop`, `onOfferReceived`, `onOfferAnswered`).
* [NativeTransferModule.cpp](file:///home/dev/Desktop/code/LANShare/new/LANShare/shared/NativeTransferModule.cpp) implements it in C++ (`NativeTransferCxxSpec`), creating `lanshare::Engine` on the first `listen()` call.
* [App.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/App.js) starts `Transfer.listen()`, sets `Transfer.setDownloadDir(Discovery.getDownloadDir())` (`Downloads/LANShare` on Android 11+), and prompts the user with an Accept/Decline `Alert` when an offer arrives.
* [host.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/ui/components/home/host.js) picks a file with `@react-native-documents/picker`, verifies `file.size != null`, opens a native FD with `Discovery.openFile(file.uri)`, and calls `Transfer.sendOffer(..., "fd:" + fd)`.
