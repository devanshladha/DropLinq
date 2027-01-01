# Core Protocol & Session State Diagram

Documents the C++20 protocol module in `core/src/protocol/` (`protocol.hpp`, `protocol.cpp`), which defines length-prefixed JSON framing and the `Session` state machine for Host ↔ Client control messages.

---

## 1. Wire Frame Format & `FrameDecoder` Flow

Every control message is serialized as UTF-8 JSON (`nlohmann::json`) and prefixed with a 4-byte big-endian unsigned length header (`kMaxFrame = 1 MiB`).

```mermaid
flowchart LR
    MSG["Message struct<br/>(HELLO / OFFER / ACCEPT /<br/>DECLINE / CANCEL / ERROR / DONE)"] -->|"encodeFrame()"| CHECK_SZ{"JSON size <= 1 MiB?"}
    CHECK_SZ -->|No| EMPTY["Return empty string"]
    CHECK_SZ -->|Yes| WIRE["4B Big-Endian Length + JSON Body"]

    WIRE -->|"TCP stream chunks"| FEED["FrameDecoder::feed(data, size)"]
    FEED --> NEXT["FrameDecoder::next()"]
    NEXT --> LEN{"4 bytes available?"}
    LEN -->|No| WAIT["Wait for more bytes"]
    LEN -->|Yes| VALID_LEN{"0 < length <= 1 MiB?"}
    VALID_LEN -->|No| FAIL["failed_ = true<br/>(Close connection)"]
    VALID_LEN -->|Yes| BODY{"buffer_.size() - 4 >= length?"}
    BODY -->|No| WAIT
    BODY -->|Yes| PARSE["parseMessage(payload)<br/>Validate types, lengths <= 255,<br/>1..1000 files, safeName()"]
```

---

## 2. `Session` State Machine (`core/src/protocol/protocol.cpp`)

Both Host and Client run a `Session` instance and feed every sent or received `Message` into `apply(message, from)`. Returning `false` means the message is invalid for the current state or sender, and the connection should be closed.

```mermaid
stateDiagram-v2
    [*] --> AwaitHostHello

    AwaitHostHello --> AwaitClientHello : HELLO from Host (version == 1)
    AwaitClientHello --> Ready : HELLO from Client (version == 1)

    Ready --> Offered : OFFER from Host (stores transferId_)
    Offered --> Accepted : ACCEPT from Client (matching transferId_)
    Offered --> Ready : DECLINE from Client (matching transferId_)

    Accepted --> Ready : DONE from Client (matching transferId_)

    Offered --> Ready : CANCEL from Host or Client (stores cancelledId_)
    Accepted --> Ready : CANCEL from Host or Client (stores cancelledId_)

    Ready --> Ready : ACCEPT / DECLINE / CANCEL matching cancelledId_ (late cross-over ignored)

    AwaitHostHello --> Closed : ERROR (from either side)
    AwaitClientHello --> Closed : ERROR (from either side)
    Ready --> Closed : ERROR (from either side)
    Offered --> Closed : ERROR (from either side)
    Accepted --> Closed : ERROR (from either side)
```

---

## 3. Control Handshake, File Transfer & Completion Sequence

```mermaid
sequenceDiagram
    autonumber
    participant H as Host (Side::Host)
    participant C as Client (Side::Client)

    Note over H,C: Both sessions start in AwaitHostHello
    H->>C: HELLO { version: 1, deviceId, name }
    Note over H,C: State -> AwaitClientHello
    C->>H: HELLO { version: 1, deviceId, name }
    Note over H,C: State -> Ready

    H->>C: OFFER { transferId, files: [{ name, size }] }
    Note over H,C: State -> Offered

    alt Client accepts
        C->>H: ACCEPT { transferId }
        Note over H,C: State -> Accepted
        H->>C: Raw file bytes (file.size) + 32-byte BLAKE3 hash
        C->>H: DONE { transferId }
        Note over H,C: State -> Ready
    else Client declines
        C->>H: DECLINE { transferId, reason }
        Note over H,C: State -> Ready
    else Either side cancels (even if crossing ACCEPT on wire)
        H->>C: CANCEL { transferId }
        Note over H,C: State -> Ready (cancelledId_ = transferId)
        C-->>H: Late ACCEPT { transferId }
        Note over H,C: Ignored safely (matches cancelledId_)
    end
```
