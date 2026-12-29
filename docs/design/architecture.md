# Architecture Diagram

## 1. Layered System Architecture

LANShare is built on **React Native 0.89.1** with the **New Architecture (TurboModules + Codegen)** enabled. JavaScript UI components communicate with platform-native mDNS/DNS-SD discovery through the `NativeDiscovery` TurboModule specification (`specs/NativeDiscovery.ts`).

```mermaid
flowchart TD
    subgraph JS["JavaScript / React Native Layer (src/)"]
        APP["App.js<br/>(SafeAreaProvider, StatusBar, Theme)"]
        HOME["screens/Home.js<br/>(Send / Receive Toggle)"]
        HOST["ui/components/home/host.js<br/>(Host View)"]
        CLIENT["ui/components/home/client.js<br/>(Client View)"]
        LIST["ui/components/home/DeviceList.js<br/>(SectionList UI)"]
        THEME["ui/theme/color.js<br/>(useColors Light/Dark)"]
        HOOK["useDiscovery.js<br/>(Discovery & AppState Hook)"]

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

    subgraph BRIDGE["React Native New Architecture Bridge"]
        SPEC["specs/NativeDiscovery.ts<br/>(TurboModule Spec & Codegen)"]
    end

    subgraph ANDROID["Android Native Layer (android/)"]
        MAINAPP["MainApplication.kt<br/>(Registers DiscoveryPackage)"]
        PKG["DiscoveryPackage.kt<br/>(BaseReactPackage)"]
        MOD["DiscoveryModule.kt<br/>(NativeDiscoverySpec Impl)"]
        PREFS["SharedPreferences ('lanshare')<br/>(Persisted 8-char Device ID)"]
        SOCK["java.net.ServerSocket(0)<br/>(Ephemeral TCP Port Listener)"]
        NSD["Android NsdManager<br/>(PROTOCOL_DNS_SD)"]

        MAINAPP --> PKG
        PKG --> MOD
        MOD --> PREFS
        MOD --> SOCK
        MOD --> NSD
    end

    subgraph IOS["iOS Native Layer (ios/)"]
        IOS_SHELL["AppDelegate.swift / SceneDelegate.swift<br/>(RCTNewArchEnabled = true)"]
        IOS_NOTE["NativeDiscovery iOS Impl<br/>(Not yet implemented)"]
        IOS_SHELL -.-> IOS_NOTE
    end

    subgraph NET["Local Area Network"]
        MDNS(("mDNS / DNS-SD<br/>_lanshare._tcp"))
    end

    HOST -->|"start('Host', 'host', false, true)"| HOOK
    CLIENT -->|"start('Client', 'client', true, false)"| HOOK
    HOOK -->|"start / stop / events"| SPEC
    SPEC -->|"JSI / Codegen"| MOD
    NSD -->|"Client: Register | Host: Browse"| MDNS
```

## 2. Native & JS Class / Module Structure

```mermaid
classDiagram
    class NativeDiscoverySpec {
        <<TurboModule>>
        +start(displayName: string, role: string, advertise: boolean, discover: boolean) void
        +stop() void
        +onDeviceFound: EventEmitter~Device~
        +onDeviceLost: EventEmitter~LostDevice~
    }

    class Device {
        <<Type>>
        +string id
        +string name
        +string host
        +number port
        +string role
    }

    class LostDevice {
        <<Type>>
        +string id
    }

    class DiscoveryPackage {
        +getModule(name, reactContext) NativeModule?
        +getReactModuleInfoProvider() ReactModuleInfoProvider
    }

    class DiscoveryModule {
        -NsdManager nsd
        -String myName
        -ServerSocket? socket
        -RegistrationListener? registration
        -DiscoveryListener? discovery
        -ArrayDeque~NsdServiceInfo~ queue
        -MutableSet~String~ present
        -Boolean resolving
        +getName() String
        +start(displayName: String, role: String, advertise: Boolean, discover: Boolean) void
        +stop() void
        +invalidate() void
        -found(service: NsdServiceInfo) void
        -lost(service: NsdServiceInfo) void
        -resolveNext() void
        -resolved(info: NsdServiceInfo?) void
    }

    NativeDiscoverySpec <|.. DiscoveryModule : implements
    NativeDiscoverySpec ..> Device : emits
    NativeDiscoverySpec ..> LostDevice : emits
    DiscoveryPackage --> DiscoveryModule : instantiates
```
