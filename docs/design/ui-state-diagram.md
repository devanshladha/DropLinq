# UI Component Hierarchy & State Diagram

## 1. UI Component Tree

```mermaid
flowchart TD
    APP["App.js<br/>SafeAreaProvider + StatusBar + SafeAreaView"]
    HOME["screens/Home.js<br/>state: 'host' | 'client'"]
    NAV["Top Segmented Toggle<br/>'Send' | 'Receive'"]
    HOST["Host (host.js)<br/>useDiscovery('Host')"]
    CLIENT["Client (client.js)<br/>useDiscovery('Client')"]
    LIST["DeviceList.js<br/>SectionList"]
    CARD["Device Card<br/>item.name + item.host:item.port"]
    EMPTY["Empty State Card<br/>'Waiting for nearby devices...' /<br/>'Searching for hosts...'"]

    APP --> HOME
    HOME --> NAV
    HOME -->|"state === 'host'"| HOST
    HOME -->|"state === 'client'"| CLIENT
    HOST --> LIST
    CLIENT --> LIST
    LIST -->|"devices.length > 0"| CARD
    LIST -->|"devices.length === 0"| EMPTY
```

## 2. Home Mode & Discovery State Machine

Switching between **Send** (`host`) and **Receive** (`client`) unmounts the previous view and mounts the new one, which triggers `useDiscovery` cleanup (`Discovery.stop()`) and restarts discovery with the new `displayName` (`"Host"` or `"Client"`).

```mermaid
stateDiagram-v2
    [*] --> SendMode : Initial state = "host"

    state SendMode {
        [*] --> HostActive : useDiscovery("Host") -> start("Host")
        HostActive --> HostPaused : AppState = "background" -> stop(), clear devices
        HostPaused --> HostActive : AppState = "active" -> start("Host")
    }

    state ReceiveMode {
        [*] --> ClientActive : useDiscovery("Client") -> start("Client")
        ClientActive --> ClientPaused : AppState = "background" -> stop(), clear devices
        ClientPaused --> ClientActive : AppState = "active" -> start("Client")
    }

    SendMode --> ReceiveMode : Press "Receive" (unmount Host, stop, mount Client)
    ReceiveMode --> SendMode : Press "Send" (unmount Client, stop, mount Host)
```
