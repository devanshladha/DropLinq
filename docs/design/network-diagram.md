# Network Diagram

## 1. Local Area Network (LAN) Topology

Both devices connect to the same local Wi-Fi / LAN subnet. Discovery uses **mDNS / DNS-SD** (`_lanshare._tcp`) over UDP multicast (`224.0.0.251:5353`), while the C++ `Engine` binds the TCP listening port (`Transfer.listen()`):
- **Client tab** (`advertise = true, discover = false`): Advertises `_lanshare._tcp` with the TCP port bound by `Transfer.listen()` and TXT attributes `name="Client"`, `role="client"`.
- **Host tab** (`advertise = false, discover = true`): Does **not** register on mDNS; it only browses `_lanshare._tcp`, displays peers whose TXT `role` is `"client"`, and connects directly over TCP when sending a file.

```mermaid
flowchart LR
    subgraph DEV_A["Device A (Host / Send Tab)"]
        A_APP["LANShare App<br/>role: 'host'<br/>advertise: false, discover: true"]
        A_NSD["NsdManager<br/>Browse _lanshare._tcp only"]
        A_ENG["C++ Engine (Side::Host)<br/>sendOffer(host, port, file, 'fd:N')"]
        A_APP --> A_NSD
        A_APP --> A_ENG
    end

    subgraph LAN["Local Wi-Fi / LAN Subnet"]
        ROUTER["Wi-Fi Router / AP<br/>(mDNS Multicast + Local Routing)"]
    end

    subgraph DEV_B["Device B (Client / Receive Tab)"]
        B_APP["LANShare App<br/>role: 'client'<br/>advertise: true, discover: false"]
        B_NSD["NsdManager<br/>Register: LANShare-&lt;idB&gt;._lanshare._tcp<br/>Port: &lt;portB&gt;, TXT: { name: 'Client', role: 'client' }"]
        B_ENG["C++ Engine (Side::Client)<br/>tcp::acceptor on port &lt;portB&gt;"]
        B_APP --> B_NSD
        B_APP --> B_ENG
    end

    A_NSD <-->|"mDNS Browse & Resolve<br/>UDP 5353 (Multicast)"| ROUTER
    B_NSD <-->|"mDNS Register<br/>UDP 5353 (Multicast)"| ROUTER
    A_ENG <-->|"Direct TCP (host:portB)<br/>Framed JSON + File Bytes + 32B BLAKE3"| B_ENG
```

## 2. Client → Host Discovery & File Transfer Protocol

```mermaid
sequenceDiagram
    autonumber
    participant Host as Device A (Host Tab)
    participant LAN as LAN mDNS (224.0.0.251:5353)
    participant Client as Device B (Client Tab)

    Note over Client: Transfer.listen() binds portB<br/>advertise = true, discover = false
    Client->>LAN: Register _lanshare._tcp<br/>Name: LANShare-idB, Port: portB<br/>TXT: { name: "Client", role: "client" }

    Note over Host: advertise = false, discover = true
    Host->>LAN: Browse _lanshare._tcp
    LAN-->>Host: PTR / SRV / TXT for LANShare-idB
    Host->>LAN: Resolve LANShare-idB
    LAN-->>Host: host = ipB, port = portB, TXT = { name: "Client", role: "client" }
    Note over Host: Host UI shows "Client" (ipB:portB)<br/>Client UI stays empty

    Note over Host,Client: User taps Client row and picks a file
    Host->>Client: TCP Connect (ipB:portB) -> HELLO -> OFFER
    Client->>Host: HELLO -> ACCEPT
    Host->>Client: Raw file bytes (256 KiB chunks) + 32-byte BLAKE3 digest
    Client->>Host: DONE { transferId }
```
