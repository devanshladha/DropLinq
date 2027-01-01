# Transfer Engine & CLI Design

Documents `core/src/transfer/` (`engine.hpp`, `engine.cpp`), `core/cli/main.cpp`, and the C++ TurboModule bridge in `specs/NativeTransfer.ts` and `shared/NativeTransferModule.*`.

---

## 1. Async `Engine` Threading & `Connection` Architecture

`Engine` runs an `asio::io_context` on one dedicated background thread (`Impl::thread`) kept alive by `executor_work_guard`. Public methods (`listen`, `sendOffer`, `setDownloadDir`, `respond`, `stop`) marshal work onto that thread via `asio::dispatch` (`Impl::run`) or `asio::post`, while `onOffer` and `onAnswer` callbacks fire on the network thread.

```mermaid
flowchart TD
    CALLER["Caller (NativeTransferModule / CLI)"]
    API["Engine Public API<br/>listen / sendOffer / setDownloadDir / respond / stop"]

    subgraph IO_THREAD["Engine::Impl Network Thread (asio::io_context)"]
        ACC["tcp::acceptor<br/>async_accept() -> Side::Client"]
        CONN["Connection (shared_from_this)<br/>tcp::socket + steady_timer + outbox"]
        DEC["FrameDecoder + parseMessage()"]
        SESS["Session (Host / Client)"]
        HANDLE["Impl::handle(Connection, Message)"]
        SEND["startSending() / sendBlock()<br/>FILE* (fopen or fdopen), 256 KiB + BLAKE3"]
        RECV["startReceiving() / consume()<br/>ofstream (.part -> rename), 256 KiB + BLAKE3"]
    end

    CB_OFFER["onOffer({ transferId, from, files })"]
    CB_ANSWER["onAnswer({ transferId, result })"]

    CALLER --> API
    API -->|"run() / post()"| IO_THREAD
    ACC -->|"New peer"| CONN
    CONN -->|"receiving == false"| DEC
    CONN -->|"receiving == true"| RECV
    DEC -->|"Valid frame"| SESS
    SESS -->|"Allowed"| HANDLE
    HANDLE -->|"OFFER received"| CB_OFFER
    HANDLE -->|"ACCEPT & !path.empty()"| SEND
    HANDLE -->|"DECLINE / CANCEL / DONE / ERROR"| CB_ANSWER
    RECV -->|"Hash match -> DONE"| CB_ANSWER
    CONN -->|"Timeout / Disconnect"| CB_ANSWER
```

---

## 2. `Engine` Offer, File Transfer & Verification Sequence

```mermaid
sequenceDiagram
    autonumber
    participant H_App as Host Caller
    participant H_Eng as Host Engine (Side::Host)
    participant C_Eng as Client Engine (Side::Client)
    participant C_App as Client Caller

    H_App->>H_Eng: sendOffer(ip, port, file, path) -> returns transferId
    Note over H_Eng: openSource(): fopen(path) or fdopen(fd)
    H_Eng->>C_Eng: TCP connect (5s timeout)
    H_Eng->>C_Eng: HELLO { version: 1, deviceId, name }
    Note over C_Eng: 5s handshake timer
    C_Eng->>H_Eng: HELLO { version: 1, deviceId, name }
    Note over H_Eng: 60s offer timer
    H_Eng->>C_Eng: OFFER { transferId, files: [file] }
    Note over C_Eng: 60s user-response timer
    C_Eng-->>C_App: onOffer({ transferId, from, files })

    alt Client accepts within 60s (with downloadDir set)
        C_App->>C_Eng: respond(transferId, true)
        C_Eng->>H_Eng: ACCEPT { transferId }
        C_Eng->>C_Eng: startReceiving(): open &lt;downloadDir&gt;/&lt;name&gt;.part
        loop 256 KiB blocks (30s idle timer per block)
            H_Eng->>C_Eng: File chunk + update BLAKE3
        end
        H_Eng->>C_Eng: 32-byte BLAKE3 digest
        C_Eng->>C_Eng: Verify BLAKE3, rename .part -> target
        C_Eng->>H_Eng: DONE { transferId }
        C_Eng-->>C_App: onAnswer({ transferId, "completed" })
        H_Eng-->>H_App: onAnswer({ transferId, "completed" })
    else Client declines within 60s
        C_App->>C_Eng: respond(transferId, false)
        C_Eng->>H_Eng: DECLINE { transferId, reason }
        H_Eng-->>H_App: onAnswer({ transferId, "declined" })
    else 60s timeout expires on Host
        H_Eng->>C_Eng: CANCEL { transferId }
        H_Eng-->>H_App: onAnswer({ transferId, "timed out" })
        C_Eng-->>C_App: onAnswer({ transferId, "cancelled" })
    end
```

---

## 3. `NativeTransfer` C++ TurboModule & `lanshare` CLI

* **`specs/NativeTransfer.ts` & `shared/NativeTransferModule.h/.cpp`**: `NativeTransferModule` extends `NativeTransferCxxSpec<NativeTransferModule>`, lazily creates `lanshare::Engine` on the first `listen(deviceName)` call, forwards `sendOffer(..., path)` and `setDownloadDir(dir)` to `Engine`, emits `onOfferReceived` / `onOfferAnswered`, and is compiled into Android `appmodules` via `android/app/src/main/jni/CMakeLists.txt` and `OnLoad.cpp`.
* **`src/App.js` & `src/ui/components/home/host.js`**:
  * `App.js` calls `Transfer.listen(Platform.constants?.Model ?? 'Phone')`, configures `Transfer.setDownloadDir(Discovery.getDownloadDir())` (`Downloads/LANShare` on Android 11+), shows a `Decline` / `Accept` `Alert` on `onOfferReceived`, and displays results on `onOfferAnswered`.
  * `host.js` handles tapping a discovered Client via `@react-native-documents/picker` (`pick()`), validates `file.size != null`, opens a native FD via `Discovery.openFile(file.uri)`, and calls `Transfer.sendOffer(..., "fd:" + fd)`.
* **`core/cli/main.cpp` (`lanshare`)**: Built when `core/` is configured standalone (`CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR`); uses `lanshare::Engine` directly:
  * `lanshare listen <port>` — creates `received/`, sets `downloadDir`, queues offers via `std::mutex` + `std::condition_variable`, prompts `Accept? [y/n]`, and prints throughput in `MB/s` on `"completed"`.
  * `lanshare send <ip> <port> <file>` — sends an offer with the file's path and size and waits on `std::future<std::string>` for the result.
