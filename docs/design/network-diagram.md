# Network Diagram

## 1. Local Area Network (LAN) Topology

Both devices connect to the same local Wi-Fi / LAN subnet. Discovery uses **mDNS / DNS-SD** (`_lanshare._tcp`) over UDP multicast (`224.0.0.251:5353`):
- **Client tab** (`advertise = true, discover = false`): Binds an ephemeral TCP `ServerSocket(0)` and registers `_lanshare._tcp` with TXT attributes `name="Client"` and `role="client"`.
- **Host tab** (`advertise = false, discover = true`): Does **not** bind a `ServerSocket` or register on mDNS; it only browses `_lanshare._tcp` and displays peers whose TXT `role` is `"client"`.

```mermaid
flowchart LR
    subgraph DEV_A["Device A (Host / Send Tab)"]
        A_APP["LANShare App<br/>role: 'host'<br/>advertise: false, discover: true"]
        A_NSD["NsdManager<br/>Browse _lanshare._tcp only"]
        A_APP --> A_NSD
    end

    subgraph LAN["Local Wi-Fi / LAN Subnet"]
        ROUTER["Wi-Fi Router / AP<br/>(mDNS Multicast + Local Routing)"]
    end

    subgraph DEV_B["Device B (Client / Receive Tab)"]
        B_APP["LANShare App<br/>role: 'client'<br/>advertise: true, discover: false"]
        B_NSD["NsdManager<br/>Register: LANShare-&lt;idB&gt;._lanshare._tcp<br/>TXT: { name: 'Client', role: 'client' }"]
        B_SOCK["ServerSocket(0)<br/>TCP Port: &lt;portB&gt;"]
        B_APP --> B_NSD
        B_APP --> B_SOCK
    end

    A_NSD <-->|"mDNS Browse & Resolve<br/>UDP 5353 (Multicast)"| ROUTER
    B_NSD <-->|"mDNS Register<br/>UDP 5353 (Multicast)"| ROUTER
    A_APP -.->|"Future Direct TCP Transfer<br/>(host:portB)"| B_SOCK
```

## 2. Client → Host Discovery & Resolution Protocol

```mermaid
sequenceDiagram
    autonumber
    participant Host as Device A (Host Tab)
    participant LAN as LAN mDNS (224.0.0.251:5353)
    participant Client as Device B (Client Tab)

    Note over Host: advertise = false, discover = true<br/>(Does not open ServerSocket or register)
    Host->>LAN: Browse _lanshare._tcp

    Note over Client: advertise = true, discover = false<br/>ServerSocket(0) binds portB<br/>myName = "LANShare-" + idB
    Client->>LAN: Register _lanshare._tcp<br/>Name: LANShare-idB, Port: portB<br/>TXT: { name: "Client", role: "client" }

    LAN-->>Host: PTR / SRV / TXT for LANShare-idB
    Host->>Host: Filter: name != myName && startsWith("LANShare-")
    Host->>LAN: Resolve LANShare-idB (A/AAAA + SRV + TXT)
    LAN-->>Host: host = ipB, port = portB, TXT = { name: "Client", role: "client" }
    Host->>Host: Verify peerRole == "client"
    Note over Host: Host UI shows "Client" (ipB:portB)<br/>Client UI stays empty
```
