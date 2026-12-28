# UI Component Hierarchy & State Diagram

## 1. UI Component Tree

```mermaid
flowchart TD
    APP["App.js<br/>SafeAreaProvider + StatusBar + SafeAreaView"]
    HOME["screens/Home.js<br/>state: 'host' | 'client'"]
    NAV["Top Segmented Toggle<br/>'Send' | 'Receive'"]
    HOST["Host (host.js)<br/>useDiscovery('Host', { role: 'host', advertise: false, discover: true })"]
    CLIENT["Client (client.js)<br/>useDiscovery('Client', { role: 'client', advertise: true, discover: false })"]
    LIST_H["DeviceList.js (Host)<br/>devices={devices}"]
    LIST_C["DeviceList.js (Client)<br/>devices={[]} (always empty)"]
    CARD["Device Card<br/>item.name + item.host:item.port"]
    EMPTY_H["Empty State Card<br/>'Waiting for nearby devices...'"]
    EMPTY_C["Empty State Card<br/>'Visible to nearby devices...'"]

    APP --> HOME
    HOME --> NAV
    HOME -->|"state === 'host'"| HOST
    HOME -->|"state === 'client'"| CLIENT
    HOST --> LIST_H
    CLIENT --> LIST_C
    LIST_H -->|"devices.length > 0"| CARD
    LIST_H -->|"devices.length === 0"| EMPTY_H
    LIST_C --> EMPTY_C
```

## 2. Home Mode & Discovery State Machine

Switching between **Send** (`host`) and **Receive** (`client`) unmounts the previous view and mounts the new one, which triggers `useDiscovery` cleanup (`Discovery.stop()`) and starts the new role's behavior.

```mermaid
stateDiagram-v2
    [*] --> SendMode : Initial state = "host"

    state SendMode {
        [*] --> HostBrowsing : start("Host", "host", advertise=false, discover=true)
        HostBrowsing --> HostPaused : AppState = "background" -> stop(), clear devices
        HostPaused --> HostBrowsing : AppState = "active" -> start("Host", "host", false, true)
    }

    state ReceiveMode {
        [*] --> ClientAdvertising : start("Client", "client", advertise=true, discover=false)
        ClientAdvertising --> ClientPaused : AppState = "background" -> stop()
        ClientPaused --> ClientAdvertising : AppState = "active" -> start("Client", "client", true, false)
    }

    SendMode --> ReceiveMode : Press "Receive" (unmount Host, stop, mount Client)
    ReceiveMode --> SendMode : Press "Send" (unmount Client, stop, mount Host)
```
