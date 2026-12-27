# LANShare Design Diagrams

Index of Mermaid architecture, data-flow, network, sequence, and state diagrams for the **LANShare** React Native application.

> [!NOTE]
> These diagrams reflect the current codebase in `src/`, `specs/`, `android/`, and `ios/`. Where a capability is only implemented on Android (such as `DiscoveryModule`) or is a placeholder for future work (such as TCP file transfer on the bound `ServerSocket`), it is explicitly noted.

## Diagrams

| Document | Contents | Diagram Types |
| --- | --- | --- |
| [architecture.md](./architecture.md) | Layered system architecture (React Native New Architecture, TurboModule bridge, Android NSD) and module dependency graph | `flowchart TD`, `classDiagram` |
| [data-flow.md](./data-flow.md) | End-to-end discovery event flow, React state updates, and `AppState` lifecycle data flow | `flowchart LR`, `flowchart TD` |
| [network-diagram.md](./network-diagram.md) | LAN mDNS / DNS-SD (`_lanshare._tcp`) topology, service advertisement, and peer-to-peer discovery over local Wi-Fi | `flowchart LR`, `sequenceDiagram` |
| [discovery-sequence.md](./discovery-sequence.md) | Detailed `DiscoveryModule.kt` registration, serialized `NsdManager` resolution queue, and teardown sequence | `sequenceDiagram` |
| [ui-state-diagram.md](./ui-state-diagram.md) | UI component hierarchy, Send/Receive mode switching, `AppState` discovery lifecycle, and theme states | `flowchart TD`, `stateDiagram-v2` |
