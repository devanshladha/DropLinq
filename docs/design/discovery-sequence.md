# Native Discovery Sequence Diagram

Detailed internal sequence of `DiscoveryModule.kt` on Android, showing conditional registration (`advertise`) vs. browsing (`discover`), TXT `role` filtering (`peerRole == "client"`), and the serialized `NsdManager` resolution queue (`resolving` lock + `ArrayDeque`).

```mermaid
sequenceDiagram
    autonumber
    participant Hook as useDiscovery.js
    participant Mod as DiscoveryModule.kt
    participant Sock as ServerSocket(0)
    participant NSD as Android NsdManager

    Hook->>Mod: start(displayName, role, advertise, discover)
    Mod->>Mod: stop() (clean up prior session)

    opt advertise == true (Client tab)
        Mod->>Sock: new ServerSocket(0)
        Sock-->>Mod: localPort (ephemeral port)
        Mod->>NSD: registerService(LANShare-&lt;id&gt;, _lanshare._tcp, localPort,<br/>TXT name=displayName, role=role)
    end

    opt discover == true (Host tab)
        Mod->>NSD: discoverServices(_lanshare._tcp, PROTOCOL_DNS_SD)
    end

    rect rgb(240, 248, 255)
        Note over Mod,NSD: Peer Discovered & Serialized Resolution (Host tab)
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
                    opt address != null && serviceName in present && peerRole == "client"
                        Mod-->>Hook: emitOnDeviceFound({ id, name, host, port, role })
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
        Mod->>NSD: unregisterService(registration) (if registered)
        Mod->>NSD: stopServiceDiscovery(discovery) (if discovering)
        Mod->>Sock: socket.close() (if open)
        Mod->>Mod: queue.clear(), present.clear()
    end
```
