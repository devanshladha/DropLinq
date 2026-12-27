# How Device Discovery Works in LANShare

LANShare finds nearby devices on the same Wi-Fi network without needing an internet connection or a central server. It does this using **mDNS / DNS-SD** (multicast DNS service discovery), where devices announce themselves and listen for others on the local network.

---

## The Big Picture

Think of it like people in a room:
1. When you open the app, your phone **announces** itself: *"Hi, I'm `Host` (or `Client`), and you can reach me at this port."*
2. At the same time, your phone **listens** for other phones making the same announcement.
3. Whenever another phone appears or disappears, the list on your screen updates automatically.
4. When you leave the app (put it in the background), your phone stops announcing and listening so you are only visible while the app is open.

---

## Step-by-Step Walkthrough

### 1. Giving Your Device a Unique ID
The first time the app runs on Android, [DiscoveryModule.kt](file:///home/dev/Desktop/code/LANShare/new/LANShare/android/app/src/main/java/com/lanshare/discovery/DiscoveryModule.kt#L16-L20) creates a short random 8-character ID (like `a1b2c3d4`) and saves it in `SharedPreferences`.
* Your service name on the network becomes `LANShare-a1b2c3d4`.
* Because it is saved, your device keeps the same ID across app restarts.

### 2. Starting Discovery (`start(displayName)`)
When the **Send** (`"Host"`) or **Receive** (`"Client"`) screen opens, [useDiscovery.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/useDiscovery.js) calls `Discovery.start(displayName)`.

Inside [DiscoveryModule.kt](file:///home/dev/Desktop/code/LANShare/new/LANShare/android/app/src/main/java/com/lanshare/discovery/DiscoveryModule.kt#L38-L66):
1. **Clean up first**: Calls `stop()` to clear any previous session.
2. **Reserve a port**: Opens `ServerSocket(0)`. Passing `0` tells Android *"pick any free TCP port."* That port number is reserved for future file transfers.
3. **Announce this device**: Registers a service of type `_lanshare._tcp` with:
   * Service name: `LANShare-<your-id>`
   * Port: the free port from step 2
   * Extra attribute (`name`): your display name (`"Host"` or `"Client"`)
4. **Listen for others**: Starts browsing for any other devices advertising `_lanshare._tcp`.

### 3. Finding & Resolving Peers (One at a Time)
When Android's `NsdManager` hears another device on the Wi-Fi:
1. **Filter out noise**:
   * If it's your own device (`serviceName == myName`), ignore it.
   * If the name doesn't start with `LANShare-`, ignore it.
2. **Queue it up**:
   * Finding a service only gives its name, not its IP address or port. To get the IP and port, Android has to **resolve** it.
   * Older Android versions can only resolve **one service at a time**—if you ask for two at once, one fails.
   * To prevent this, `DiscoveryModule` keeps a waiting line (`queue`) and a busy flag (`resolving`). It resolves one device, waits for the answer, and only then moves to the next device in the line.
3. **Send to the UI**:
   * Once resolved, if the device is still around (`present`), `DiscoveryModule` sends `{ id, name, host, port }` to JavaScript via `emitOnDeviceFound`.
   * [useDiscovery.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/useDiscovery.js) adds it to the `devices` list, and [DeviceList.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/ui/components/home/DeviceList.js) displays it as a card.

### 4. Losing a Peer
When another device closes the app or leaves the Wi-Fi:
1. `NsdManager` triggers `onServiceLost`.
2. `DiscoveryModule` removes it from `present` and emits `onDeviceLost({ id })`.
3. `useDiscovery.js` deletes that `id` from `devices`, removing the card from the screen.

### 5. Pausing & Stopping (`stop()`)
[useDiscovery.js](file:///home/dev/Desktop/code/LANShare/new/LANShare/src/useDiscovery.js#L18-L26) watches Android's `AppState`:
* **App goes to background**: Calls `Discovery.stop()` and clears the device list.
* **App comes back to foreground**: Calls `Discovery.start(displayName)` again.
* **Screen unmounts** (e.g., switching between **Send** and **Receive**): Unsubscribes listeners and calls `Discovery.stop()`.

Calling `stop()` unregisters the network announcement, stops browsing, closes the `ServerSocket`, and clears the resolution queue.

---

## How the Pieces Connect

```text
React Native UI (Host / Client)
        │
        ▼
  useDiscovery.js        ── Listens to AppState & manages the `devices` map
        │
        ▼
 NativeDiscovery.ts      ── TurboModule interface (start, stop, events)
        │
        ▼
 DiscoveryPackage.kt     ── Registers DiscoveryModule with React Native
        │
        ▼
 DiscoveryModule.kt      ── Talks to Android NsdManager + ServerSocket(0)
        │
        ▼
   Wi-Fi Network         ── mDNS / DNS-SD (_lanshare._tcp)
```
