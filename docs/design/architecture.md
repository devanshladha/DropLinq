# Architecture Diagram

## 1. Layered System Architecture

LANShare is built on **React Native 0.89.1** with the **New Architecture (TurboModules + Codegen)** enabled, pairing an Android Kotlin **mDNS Discovery & File Helper** (`DiscoveryModule`) with a shared **C++20 `NativeTransferModule`** and **`core/` transfer engine** (`Asio` + `BLAKE3` + `nlohmann_json`).

```mermaid
flowchart TD
    subgraph JS["JavaScript / React Native Layer (src/)"]
        APP["App.js<br/>(Transfer.listen, setDownloadDir, Accept/Decline Alerts)"]
        HOME["screens/Home.js<br/>(Send / Receive Toggle, passes port)"]
        HOST["ui/components/home/host.js<br/>(Host View + Document Picker sendTo)"]
        CLIENT["ui/components/home/client.js<br/>(Client View, passes port)"]
        LIST["ui/components/home/DeviceList.js<br/>(Pressable SectionList)"]
        THEME["ui/theme/color.js<br/>(useColors Light/Dark)"]
        HOOK["useDiscovery.js<br/>(Waits for port when advertising, AppState)"]

        APP --> HOME
        APP --> THEME
        HOME --> HOST
        HOME --> CLIENT
        HOST --> LIST
        CLIENT --> LIST
        HOST --> HOOK
        CLIENT --> HOOK
        LIST --> THEME
    end

    subgraph BRIDGE["React Native New Architecture Specs (specs/)"]
        SPEC_DISC["NativeDiscovery.ts<br/>(start, stop, openFile, getDownloadDir)"]
        SPEC_TRANS["NativeTransfer.ts<br/>(listen, sendOffer, setDownloadDir, respond, stop)"]
    end

    subgraph SHARED["Shared C++ TurboModule (shared/)"]
        TRANS_MOD["NativeTransferModule.h / .cpp<br/>(NativeTransferCxxSpec -> Engine)"]
    end

    subgraph ANDROID["Android Native Layer (android/)"]
        MAINAPP["MainApplication.kt<br/>(Registers DiscoveryPackage)"]
        PKG["DiscoveryPackage.kt<br/>(BaseReactPackage)"]
        MOD["DiscoveryModule.kt<br/>(NsdManager, openFile FD, getDownloadDir)"]
        PREFS["SharedPreferences ('lanshare')<br/>(Persisted 8-char Device ID)"]
        NSD["Android NsdManager<br/>(PROTOCOL_DNS_SD)"]
        JNI["android/app/src/main/jni/<br/>(CMakeLists.txt + OnLoad.cpp -> appmodules)"]

        MAINAPP --> PKG
        PKG --> MOD
        MOD --> PREFS
        MOD --> NSD
        JNI -->|"links engine + compiles"| TRANS_MOD
    end

    subgraph CORE["C++20 Core Layer (core/)"]
        PROTO_LIB["protocol (src/protocol/protocol.*)<br/>encodeFrame, parseMessage, FrameDecoder, Session"]
        ENGINE["transfer/engine.*<br/>Asio async Engine, Connection, 256 KiB blocks"]
        CLI["cli/main.cpp (lanshare)<br/>Engine-backed listen / send CLI"]
        JSON_DEP["nlohmann_json v3.11.3"]
        ASIO_DEP["Asio 1.30.2"]
        BLAKE3_DEP["BLAKE3 v1.5.4"]
        GTEST["protocol_test (GoogleTest v1.15.2)"]

        PROTO_LIB --> JSON_DEP
        ENGINE --> PROTO_LIB
        ENGINE --> ASIO_DEP
        ENGINE --> BLAKE3_DEP
        CLI --> ENGINE
        GTEST --> PROTO_LIB
    end

    subgraph IOS["iOS Native Layer (ios/)"]
        IOS_SHELL["AppDelegate.swift / SceneDelegate.swift<br/>(RCTNewArchEnabled = true)"]
        IOS_NOTE["NativeDiscovery / NativeTransfer iOS Impl<br/>(Not yet implemented)"]
        IOS_SHELL -.-> IOS_NOTE
    end

    subgraph NET["Local Area Network"]
        MDNS(("mDNS / DNS-SD<br/>_lanshare._tcp"))
        TCP(("Direct TCP<br/>Control Frames + File Bytes + BLAKE3"))
    end

    HOST -->|"start('Host', 0, 'host', false, true)"| HOOK
    HOST -->|"openFile(uri)"| SPEC_DISC
    HOST -->|"sendOffer(..., fd:N)"| SPEC_TRANS
    CLIENT -->|"start('Client', port, 'client', true, false)"| HOOK
    HOOK -->|"start / stop / events"| SPEC_DISC
    APP -->|"listen / setDownloadDir / respond / stop"| SPEC_TRANS
    APP -->|"getDownloadDir"| SPEC_DISC
    SPEC_DISC -->|"JSI / Codegen"| MOD
    SPEC_TRANS -->|"JSI CxxTurboModule"| TRANS_MOD
    TRANS_MOD --> ENGINE
    NSD -->|"Client: Register | Host: Browse"| MDNS
    ENGINE --> TCP
    CLI --> TCP
```

## 2. Discovery, Transfer & Protocol Class Structure

```mermaid
classDiagram
    class NativeDiscoverySpec {
        <<TurboModule>>
        +start(displayName, port, role, advertise, discover) void
        +stop() void
        +openFile(uri: string) number
        +getDownloadDir() string
        +onDeviceFound: EventEmitter~Device~
        +onDeviceLost: EventEmitter~LostDevice~
    }

    class NativeTransferSpec {
        <<TurboModule>>
        +listen(deviceName: string) number
        +sendOffer(host, port, fileName, size, path) string
        +setDownloadDir(dir: string) void
        +respond(transferId: string, accept: boolean) void
        +stop() void
        +onOfferReceived: EventEmitter~Offer~
        +onOfferAnswered: EventEmitter~Answer~
    }

    class DiscoveryModule {
        -NsdManager nsd
        -String myName
        -ArrayDeque~NsdServiceInfo~ queue
        -MutableSet~String~ present
        -Boolean resolving
        +start(displayName, port, role, advertise, discover) void
        +stop() void
        +openFile(uri: String) Double
        +getDownloadDir() String
    }

    class NativeTransferModule {
        <<C++ shared/>>
        -unique_ptr~Engine~ engine_
        +listen(rt, deviceName) double
        +sendOffer(rt, host, port, fileName, size, path) string
        +setDownloadDir(rt, dir) void
        +respond(rt, transferId, accept) void
        +stop(rt) void
    }

    class Engine {
        <<C++ core/transfer>>
        -unique_ptr~Impl~ impl_
        +listen(port: uint16) uint16
        +sendOffer(ip, port, FileInfo, path) string
        +setDownloadDir(dir: string) void
        +respond(transferId, accept) void
        +stop() void
    }

    class Connection {
        <<C++ internal>>
        +tcp::socket socket
        +steady_timer timer
        +Side me
        +Session session
        +FrameDecoder decoder
        +FILE* in
        +ofstream out
        +blake3_hasher hasher
        +openSource() void
        +startSending() void
        +startReceiving() void
        +send(Message) void
    }

    class FrameDecoder {
        <<C++ core/protocol>>
        +feed(data, size) void
        +next() optional~string~
        +failed() bool
    }

    class Session {
        <<C++ core/protocol>>
        +apply(message: Message, from: Side) bool
        +state() State
    }

    NativeDiscoverySpec <|.. DiscoveryModule : implements
    NativeTransferSpec <|.. NativeTransferModule : implements
    NativeTransferModule *-- Engine : owns
    Engine *-- Connection : manages
    Connection *-- Session : validates state
    Connection *-- FrameDecoder : decodes TCP stream
```
