# Native Discovery Sequence Diagram

Detailed internal sequence of `DiscoveryModule.kt` on Android, including `ServerSocket(0)` allocation, `NsdManager` registration/discovery, and the serialized resolution queue (`resolving` lock + `ArrayDeque`) required for compatibility with older Android versions.

```mermaid
sequenceDiagram
    autonumber
    participant Hook as useDiscovery.js
    participant Mod as DiscoveryModule.kt
    participant Sock as ServerSocket(0)
    participant NSD as Android NsdManager

    Hook->>Mod: start(displayName)
    Mod->>Mod: stop() (clean up prior session)
    Mod->>Sock: new ServerSocket(0)
    Sock-->>Mod: localPort (ephemeral port)

    Mod->>NSD: registerService(info: LANShare-&lt;id&gt;, _lanshare._tcp, localPort, TXT name=displayName)
    Mod->>NSD: discoverServices(_lanshare._tcp, PROTOCOL_DNS_SD)

    rect rgb(240, 248, 255)
        Note over Mod,NSD: Peer Discovered & Serialized Resolution
        NSD-->>Mod: onServiceFound(service)
        Mod->>Mod: found(service)
        alt serviceName == myName OR !startsWith("LANShare-")
            Mod->>Mod: Ignore
        else Valid peer
            Mod->>Mod: present.add(serviceName)<br/>queue.add(service)
            Mod->>Mod: resolveNext()
            alt resolving == false
                Mod->>Mod: resolving = true
                Mod->>NSD: resolveService(next)
                alt Success
                    NSD-->>Mod: onServiceResolved(info)
                    Mod->>Mod: resolved(info): resolving = false
                    opt info.host.hostAddress != null && serviceName in present
                        Mod-->>Hook: emitOnDeviceFound({ id, name, host, port })
                    end
                else Failure
                    NSD-->>Mod: onResolveFailed(s, code)
                    Mod->>Mod: resolved(null): resolving = false
                end
                Mod->>Mod: resolveNext() (process next queued item)
            else resolving == true
                Note over Mod: Wait for active resolveService() to finish
            end
        end
    end

    rect rgb(255, 245, 245)
        Note over Mod,NSD: Peer Lost
        NSD-->>Mod: onServiceLost(service)
        Mod->>Mod: lost(service)
        opt present.remove(service.serviceName) == true
            Mod-->>Hook: emitOnDeviceLost({ id })
        end
    end

    rect rgb(245, 245, 245)
        Note over Hook,NSD: Teardown (Background or Unmount)
        Hook->>Mod: stop()
        Mod->>NSD: unregisterService(registration)
        Mod->>NSD: stopServiceDiscovery(discovery)
        Mod->>Sock: socket.close()
        Mod->>Mod: queue.clear(), present.clear()
    end
```
