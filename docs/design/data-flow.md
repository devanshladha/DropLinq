# Data Flow Diagram

## 1. Peer Discovery Data Flow

Shows how peer announcements on the local network flow from `NsdManager` through the Android `DiscoveryModule` serialization queue, across the TurboModule EventEmitter, into `useDiscovery` React state, and finally to `DeviceList`.

```mermaid
flowchart LR
    LAN(("LAN mDNS<br/>_lanshare._tcp")) -->|"Service Found / Lost"| NSD["NsdManager<br/>DiscoveryListener"]

    NSD -->|"onServiceFound(info)"| FILTER{"name != myName &&<br/>startsWith('LANShare-')?"}
    FILTER -->|"No (Ignore self / others)"| DROP["Discard"]
    FILTER -->|"Yes"| PRESENT_ADD["present.add(serviceName)<br/>queue.add(service)"]
    PRESENT_ADD --> RESOLVE["resolveNext()<br/>(1 at a time)"]
    RESOLVE -->|"nsd.resolveService()"| RESOLVED["onServiceResolved(info)"]

    RESOLVED -->|"Extract id, attributes['name'],<br/>hostAddress, port"| EMIT_FOUND["emitOnDeviceFound({<br/>id, name, host, port})"]

    NSD -->|"onServiceLost(info)"| PRESENT_REM{"present.remove(serviceName)?"}
    PRESENT_REM -->|"Yes"| EMIT_LOST["emitOnDeviceLost({ id })"]

    EMIT_FOUND -->|"Codegen EventEmitter"| HOOK_FOUND["useDiscovery.js<br/>setDevices(prev => ...[id]: device)"]
    EMIT_LOST -->|"Codegen EventEmitter"| HOOK_LOST["useDiscovery.js<br/>setDevices(prev => delete next[id])"]

    HOOK_FOUND --> DEVICES["Object.values(devices)"]
    HOOK_LOST --> DEVICES
    DEVICES -->|"devices prop"| LIST["DeviceList.js<br/>SectionList"]
```

## 2. AppState & Discovery Lifecycle Data Flow

`useDiscovery(displayName)` ensures a device is only advertised and browsing while the app is active in the foreground.

```mermaid
flowchart TD
    MOUNT(["useDiscovery(displayName) Mounts"]) --> SUB["Subscribe to:<br/>onDeviceFound<br/>onDeviceLost<br/>AppState 'change'"]
    SUB --> START1["Discovery.start(displayName)"]

    START1 --> ACTIVE_STATE["App in Foreground<br/>(Advertising & Browsing)"]

    ACTIVE_STATE -->|"AppState -> 'background'"| BG["Discovery.stop()<br/>setDevices({})"]
    BG -->|"AppState -> 'active'"| START2["Discovery.start(displayName)"]
    START2 --> ACTIVE_STATE

    ACTIVE_STATE -->|"Component Unmount /<br/>displayName changes"| CLEANUP["Remove listeners<br/>Discovery.stop()"]
    BG -->|"Component Unmount"| CLEANUP
```
