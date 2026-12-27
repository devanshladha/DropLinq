# Network Diagram

## 1. Local Area Network (LAN) Topology

Both devices connect to the same local Wi-Fi / LAN subnet. Discovery uses standard **mDNS / DNS-SD** (`_lanshare._tcp`) over UDP multicast (`224.0.0.251:5353`), while each device binds an ephemeral TCP `ServerSocket(0)` whose port is advertised in the DNS-SD SRV record for future file transfers.

```mermaid
flowchart LR
    subgraph DEV_A["Device A (e.g. Host / Send)"]
        A_APP["LANShare App<br/>displayName: 'Host'"]
        A_NSD["NsdManager<br/>Service: LANShare-&lt;idA&gt;._lanshare._tcp"]
        A_SOCK["ServerSocket(0)<br/>TCP Port: &lt;portA&gt;"]
        A_APP --> A_NSD
        A_APP --> A_SOCK
    end

    subgraph LAN["Local Wi-Fi / LAN Subnet"]
        ROUTER["Wi-Fi Router / AP<br/>(mDNS Multicast + Local Routing)"]
    end

    subgraph DEV_B["Device B (e.g. Client / Receive)"]
        B_APP["LANShare App<br/>displayName: 'Client'"]
        B_NSD["NsdManager<br/>Service: LANShare-&lt;idB&gt;._lanshare._tcp"]
        B_SOCK["ServerSocket(0)<br/>TCP Port: &lt;portB&gt;"]
        B_APP --> B_NSD
        B_APP --> B_SOCK
    end

    A_NSD <-->|"mDNS / DNS-SD<br/>UDP 5353 (Multicast)"| ROUTER
    B_NSD <-->|"mDNS / DNS-SD<br/>UDP 5353 (Multicast)"| ROUTER
    A_SOCK <-.->|"Future Direct TCP Transfer<br/>(host:port)"| B_SOCK
```

## 2. Two-Device Discovery & Resolution Protocol

```mermaid
sequenceDiagram
    autonumber
    participant A as Device A (DiscoveryModule)
    participant LAN as LAN mDNS (224.0.0.251:5353)
    participant B as Device B (DiscoveryModule)

    Note over A: ServerSocket(0) binds portA<br/>myName = "LANShare-" + idA
    A->>LAN: Register _lanshare._tcp<br/>Name: LANShare-idA, Port: portA, TXT: {name: "Host"}
    A->>LAN: Browse _lanshare._tcp

    Note over B: ServerSocket(0) binds portB<br/>myName = "LANShare-" + idB
    B->>LAN: Register _lanshare._tcp<br/>Name: LANShare-idB, Port: portB, TXT: {name: "Client"}
    B->>LAN: Browse _lanshare._tcp

    LAN-->>A: PTR / SRV / TXT for LANShare-idB
    A->>A: Filter: name != myName && startsWith("LANShare-")
    A->>LAN: Resolve LANShare-idB (A/AAAA + SRV + TXT)
    LAN-->>A: host = ipB, port = portB, TXT name = "Client"
    Note over A: UI shows "Client" (ipB:portB)

    LAN-->>B: PTR / SRV / TXT for LANShare-idA
    B->>B: Filter: name != myName && startsWith("LANShare-")
    B->>LAN: Resolve LANShare-idA (A/AAAA + SRV + TXT)
    LAN-->>B: host = ipA, port = portA, TXT name = "Host"
    Note over B: UI shows "Host" (ipA:portA)
```
