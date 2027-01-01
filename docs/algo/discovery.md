# How Device Discovery Works in LANShare

LANShare finds nearby devices on the same Wi-Fi network without needing an internet connection or a central server. It does this using **mDNS / DNS-SD** (multicast DNS service discovery).

In LANShare, discovery is **one-way (Client → Host)**:
* **Receive (`Client` tab)**: Announces itself on the Wi-Fi (using the TCP port bound by `Transfer.listen()`) so Hosts can see it, and keeps its own device list empty.
* **Send (`Host` tab)**: Does not announce itself; it only listens for devices in **Client** mode and shows them in its list.

---

## The Big Picture

Think of it like a classroom:
1. When the app opens, the C++ transfer engine starts listening on a free TCP port (`Transfer.listen()`).
2. Devices on the **Client** tab wait until that `port` is ready (`!port` returns early) and then raise their hand: *"Hi, I'm a Client, and you can reach me at this IP and port."*
3. Devices on the **Host** tab look around for raised hands and list only the **Clients** they see.
4. Other **Host** devices don't raise their hand, so Hosts never see other Hosts, and Clients never see a list of devices.
5. When you leave the app (put it in the background), it stops announcing and listening so you are only visible while the app is open.

---

## Step-by-Step Walkthrough

### 1. Giving Your Device a Unique ID
The first time the app runs on Android, [DiscoveryModule.kt](file:///home/dev/Desktop/code/LANShare/new/LANShare/android/app/src/main/java/com/lanshare/discovery/DiscoveryModule.kt#L17-L21) creates a short random 8-character ID (like `a1b2c3d4`) and saves it in `SharedPreferences`.
* Your service name on the network becomes `LANShare-a1b2c3d4`.
* Because it is saved, your device keeps the same ID across app restarts.

### 2. Starting Discovery (`start(displayName, port, role, advertise, discover)`)
When the **Send** (`Host`) or **Receive** (`Client`) screen opens, [useDiscovery.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/useDiscovery.js) checks `if (advertise && !port) return;` so it never advertises port `0`. Once ready, it calls `Discovery.start(displayName, startPort, role, advertise, discover)`:

* **On the Client tab** ([client.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/ui/components/home/client.js)):
  `useDiscovery("Client", { port, role: "client", advertise: true, discover: false })`
  1. Registers `_lanshare._tcp` on mDNS with:
     * Service name: `LANShare-<your-id>`
     * Port: the real TCP port returned by `Transfer.listen()`
     * Extra attributes: `name = "Client"` and `role = "client"`
  2. Does **not** browse for peers, and renders `DeviceList` with `devices={[]}` so the Client tab stays empty.

* **On the Host tab** ([host.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/ui/components/home/host.js)):
  `useDiscovery("Host", { role: "host", advertise: false, discover: true })`
  1. Does **not** register on mDNS (`advertise = false`).
  2. Starts browsing for `_lanshare._tcp` services on the Wi-Fi (`discover = true`).

### 3. Finding & Filtering Clients (One at a Time)
When a **Host** device hears a service on the Wi-Fi:
1. **Filter out noise**:
   * If it's your own device (`serviceName == myName`) or doesn't start with `LANShare-`, ignore it.
2. **Queue it up**:
   * Finding a service only gives its name, not its IP address, port, or `role` attribute. To get those, Android has to **resolve** it.
   * Older Android versions can only resolve **one service at a time**—if you ask for two at once, one fails.
   * `DiscoveryModule` keeps a waiting line (`queue`) and a busy flag (`resolving`) so it resolves one service at a time.
3. **Check the role & send to UI**:
   * Once resolved, `DiscoveryModule` reads the `role` attribute from the service.
   * Only if `role == "client"` (and the device is still in `present`) does it send `{ id, name, host, port, role }` to JavaScript via `emitOnDeviceFound`.
   * [useDiscovery.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/useDiscovery.js) adds it to `devices`, and [DeviceList.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/ui/components/home/DeviceList.js) displays it as a tappable card on the Host tab.

### 4. File Helper Methods in `DiscoveryModule`
[DiscoveryModule.kt](file:///home/dev/Desktop/code/LANShare/new/LANShare/android/app/src/main/java/com/lanshare/discovery/DiscoveryModule.kt#L93-L103) also exposes two Android storage helpers to JavaScript:
* **`openFile(uri)`**: Opens a `content://` URI returned by `@react-native-documents/picker` using `ContentResolver` and detaches a readable native file descriptor (`fd`), which is passed to C++ as `"fd:<fd>"`.
* **`getDownloadDir()`**: Returns `Downloads/LANShare` on Android 11+ (where C++ can write directly) or the app's external files `LANShare` folder on Android 10 and older.

### 5. Losing a Peer & Pausing (`stop()`)
When a Client closes the app, switches tabs, or leaves the Wi-Fi, `NsdManager` fires `onServiceLost`, `DiscoveryModule` emits `onDeviceLost({ id })`, and `useDiscovery.js` deletes it from `devices`.

[useDiscovery.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/useDiscovery.js#L25-L34) also watches `AppState`:
* **App goes to background**: Calls `Discovery.stop()` and clears `devices`.
* **App comes back to foreground**: Calls `Discovery.start(...)` again.
* **Switching between Send and Receive**: Unmounts the previous component, unsubscribes listeners, and calls `Discovery.stop()`.

---

## How the Pieces Connect

```text
React Native UI
  ├── Host (host.js)    ── role: "host",   advertise: false, discover: true
  └── Client (client.js)── role: "client", advertise: true,  discover: false (waits for !port; UI list always [])
        │
        ▼
  useDiscovery.js        ── Guards !port, listens to AppState & manages `devices`
        │
        ▼
 NativeDiscovery.ts      ── TurboModule interface (start, stop, openFile, getDownloadDir, events)
        │
        ▼
 DiscoveryPackage.kt     ── Registers DiscoveryModule with React Native
        │
        ▼
 DiscoveryModule.kt      ── Android NsdManager + role=="client" filter + ContentResolver FD + Download dir
        │
        ▼
   Wi-Fi Network         ── mDNS / DNS-SD (_lanshare._tcp)
```
