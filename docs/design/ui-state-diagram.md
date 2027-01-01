# UI Component Hierarchy & State Diagram

## 1. UI Component Tree

```mermaid
flowchart TD
    APP["App.js<br/>Transfer.listen() -> port state, setDownloadDir(),<br/>onOfferReceived Alert (Decline/Accept), onOfferAnswered Alert"]
    HOME["screens/Home.js<br/>state: 'host' | 'client', receives port"]
    NAV["Top Segmented Toggle<br/>'Send' | 'Receive'"]
    HOST["Host (host.js)<br/>useDiscovery('Host', { role: 'host', advertise: false, discover: true })<br/>onDevicePress -> pick() -> openFile() -> sendOffer()"]
    CLIENT["Client (client.js)<br/>useDiscovery('Client', { port, role: 'client', advertise: true, discover: false })"]
    LIST_H["DeviceList.js (Host)<br/>Pressable rows, devices={devices}"]
    LIST_C["DeviceList.js (Client)<br/>devices={[]} (always empty)"]
    CARD["Pressable Device Card<br/>item.name + item.host:item.port"]
    EMPTY_H["Empty State Card<br/>'Waiting for nearby devices...'"]
    EMPTY_C["Empty State Card<br/>'Visible to nearby devices...'"]

    APP --> HOME
    HOME --> NAV
    HOME -->|"state === 'host'"| HOST
    HOME -->|"state === 'client', passes port"| CLIENT
    HOST --> LIST_H
    CLIENT --> LIST_C
    LIST_H -->|"devices.length > 0"| CARD
    LIST_H -->|"devices.length === 0"| EMPTY_H
    LIST_C --> EMPTY_C
```

## 2. Home Mode & Discovery State Machine

Switching between **Send** (`host`) and **Receive** (`client`) unmounts the previous view and mounts the new one, which triggers `useDiscovery` cleanup (`Discovery.stop()`) and starts the new role's behavior. In **Receive** mode, advertising waits until `Transfer.listen()` provides a non-zero `port`.

```mermaid
stateDiagram-v2
    [*] --> SendMode : Initial state = "host"

    state SendMode {
        [*] --> HostBrowsing : start("Host", 0, "host", advertise=false, discover=true)
        HostBrowsing --> HostPaused : AppState = "background" -> stop(), clear devices
        HostPaused --> HostBrowsing : AppState = "active" -> start("Host", 0, "host", false, true)
    }

    state ReceiveMode {
        [*] --> WaitPort : port == null or 0 (if advertise && !port return)
        WaitPort --> ClientAdvertising : port ready -> start("Client", port, "client", true, false)
        ClientAdvertising --> ClientPaused : AppState = "background" -> stop()
        ClientPaused --> ClientAdvertising : AppState = "active" -> start("Client", port, "client", true, false)
    }

    SendMode --> ReceiveMode : Press "Receive" (unmount Host, stop, mount Client)
    ReceiveMode --> SendMode : Press "Send" (unmount Client, stop, mount Host)
```
