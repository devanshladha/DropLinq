# LANShare Design Diagrams

Index of Mermaid architecture, data-flow, network, sequence, and state diagrams for the **LANShare** application.

> [!NOTE]
> These diagrams reflect the current codebase in `src/`, `specs/`, `shared/`, `android/`, `ios/`, and `core/`. `NativeDiscovery` is implemented in Kotlin on Android (`DiscoveryModule`), `NativeTransfer` is implemented in C++ (`shared/NativeTransferModule.*`) wrapping `core/`'s `Engine` (Asio + BLAKE3) and linked into Android JNI (`appmodules`), while iOS native implementations are not yet added.

## Diagrams

| Document | Contents | Diagram Types |
| --- | --- | --- |
| [architecture.md](./architecture.md) | Layered system architecture (React Native UI, `NativeDiscovery` & `NativeTransfer` C++ TurboModule, Android NSD/JNI, `core/` C++20 `protocol` & `Engine`) | `flowchart TD`, `classDiagram` |
| [data-flow.md](./data-flow.md) | End-to-end discovery event flow, React state updates, and `AppState` lifecycle data flow | `flowchart LR`, `flowchart TD` |
| [network-diagram.md](./network-diagram.md) | LAN mDNS / DNS-SD (`_lanshare._tcp`) topology, Client → Host discovery, and TCP control connection | `flowchart LR`, `sequenceDiagram` |
| [discovery-sequence.md](./discovery-sequence.md) | Detailed `DiscoveryModule.kt` registration, serialized `NsdManager` resolution queue, and teardown sequence | `sequenceDiagram` |
| [protocol-state-diagram.md](./protocol-state-diagram.md) | `core/` C++20 wire framing (`FrameDecoder`), `Session` state machine, and Host ↔ Client message sequences | `stateDiagram-v2`, `flowchart LR`, `sequenceDiagram` |
| [transfer-engine.md](./transfer-engine.md) | `core/src/transfer/engine.*` Asio async TCP `Engine`, 256 KiB + BLAKE3 streaming, `NativeTransferModule`, and `lanshare` CLI | `flowchart TD`, `sequenceDiagram` |
| [ui-state-diagram.md](./ui-state-diagram.md) | UI component hierarchy, Send/Receive mode switching, `AppState` discovery lifecycle, and theme states | `flowchart TD`, `stateDiagram-v2` |
