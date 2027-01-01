# Data Flow Diagram

## 1. Peer Discovery Data Flow (Client → Host Only)

Only devices on the **Client** tab advertise on mDNS (`advertise = true, discover = false`) using the TCP port bound by `Transfer.listen()`. Only devices on the **Host** tab browse (`advertise = false, discover = true`), and `DiscoveryModule` filters resolved services so only peers with `role == "client"` are emitted to React Native.

```mermaid
flowchart LR
    LAN(("LAN mDNS<br/>_lanshare._tcp")) -->|"Service Found / Lost<br/>(Host tab only)"| NSD["NsdManager<br/>DiscoveryListener"]

    NSD -->|"onServiceFound(info)"| FILTER{"name != myName &&<br/>startsWith('LANShare-')?"}
    FILTER -->|"No (Ignore self / others)"| DROP["Discard"]
    FILTER -->|"Yes"| PRESENT_ADD["present.add(serviceName)<br/>queue.add(service)"]
    PRESENT_ADD --> RESOLVE["resolveNext()<br/>(1 at a time)"]
    RESOLVE -->|"nsd.resolveService()"| RESOLVED["onServiceResolved(info)"]

    RESOLVED --> ROLE_CHK{"TXT role == 'client'<br/>&& in present?"}
    ROLE_CHK -->|"No"| DROP
    ROLE_CHK -->|"Yes"| EMIT_FOUND["emitOnDeviceFound({<br/>id, name, host, port, role})"]

    NSD -->|"onServiceLost(info)"| PRESENT_REM{"present.remove(serviceName)?"}
    PRESENT_REM -->|"Yes"| EMIT_LOST["emitOnDeviceLost({ id })"]

    EMIT_FOUND -->|"Codegen EventEmitter"| HOOK_FOUND["useDiscovery.js<br/>setDevices(prev => ...[id]: device)"]
    EMIT_LOST -->|"Codegen EventEmitter"| HOOK_LOST["useDiscovery.js<br/>setDevices(prev => delete next[id])"]

    HOOK_FOUND --> DEVICES["Object.values(devices)"]
    HOOK_LOST --> DEVICES
    DEVICES -->|"devices prop (Host tab)"| LIST["DeviceList.js<br/>SectionList"]
```

## 2. AppState & Discovery Lifecycle Data Flow

`useDiscovery(displayName, { port = 0, role, advertise, discover })` waits until `port` is non-zero before advertising (`if (advertise && !port) return;`), and pauses discovery when the app goes to the background.

```mermaid
flowchart TD
    MOUNT(["useDiscovery(displayName, options) Mounts"]) --> CHK{"advertise && !port?"}
    CHK -->|Yes| WAIT(["Wait for Transfer.listen() port"])
    CHK -->|No| SUB["Subscribe to:<br/>onDeviceFound<br/>onDeviceLost<br/>AppState 'change'"]
    SUB --> START1["Discovery.start(displayName, port ?? 0, role, advertise, discover)"]

    START1 --> ACTIVE_STATE["App in Foreground<br/>(Client: Advertising | Host: Browsing)"]

    ACTIVE_STATE -->|"AppState -> 'background'"| BG["Discovery.stop()<br/>setDevices({})"]
    BG -->|"AppState -> 'active'"| START2["Discovery.start(displayName, port ?? 0, role, advertise, discover)"]
    START2 --> ACTIVE_STATE

    ACTIVE_STATE -->|"Component Unmount /<br/>Tab Switch / port changes"| CLEANUP["Remove listeners<br/>Discovery.stop()"]
    BG -->|"Component Unmount"| CLEANUP
```

## 3. File Offer & Byte Transfer Data Flow

```mermaid
flowchart LR
    TAP["Tap Client Row (host.js)"] --> PICK["pick() Document Picker"]
    PICK --> SIZE{"file.size != null?"}
    SIZE -->|No| ERR_SZ["Alert('Cannot read the file size')"]
    SIZE -->|Yes| OPEN["Discovery.openFile(file.uri)<br/>-> detached FD"]
    OPEN --> OFFER["Transfer.sendOffer(host, port,<br/>name, size, 'fd:' + fd)"]
    OFFER -->|"TCP HELLO -> OFFER"| RX_ALERT["Client Alert (App.js)<br/>Decline / Accept"]
    RX_ALERT -->|Accept| WRITE["Engine streams 256 KiB blocks<br/>+ 32B BLAKE3 digest"]
    WRITE --> SAVE["Client writes &lt;downloadDir&gt;/&lt;name&gt;.part<br/>verifies BLAKE3, renames, sends DONE"]
    SAVE --> DONE_ALERT["Both sides: Alert('Transfer', result)"]
```
