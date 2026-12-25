# LANShare: Cross-Platform Build Guide

Prepared for Devansh Ladha · 25 December 2026

## 1. What we are building

LANShare sends large files between devices on the same local network, with no internet and no account. Open the app on two devices, they see each other, the sender picks one, the receiver accepts, and the file moves at close to the speed the Wi-Fi link allows.

**Goals**

- Run on Android, iOS, Windows, macOS and Linux from one codebase, with a browser fallback for devices without the app.
- Handle files of 10 GB and more without loading them into memory, and resume after a dropped connection.
- Reach at least 80% of the TCP throughput that `iperf3` measures on the same two devices.
- Encrypt every transfer and never save a file the receiver did not accept.

**Not in version 1:** internet transfer, cloud relay, accounts, chat, folder sync, and background transfer on iOS.

## 2. Tech stack

| Layer | Choice | Why |
| --- | --- | --- |
| UI and app logic | Flutter (Dart) | One UI for all five native platforms |
| Transfer engine | Rust with `tokio` | Fast, memory-safe, same code everywhere |
| Dart to Rust bridge | `flutter_rust_bridge` v2 | Generates the bindings for you |
| Discovery | `bonsoir` (mDNS / DNS-SD) | Supports Android, iOS, macOS, Windows and Linux |
| Encryption | `rustls` (TLS 1.3), `rcgen` for device certificates | No custom cryptography |
| Integrity | `blake3` | Fast enough to hash while transferring |
| State management | Riverpod | Testable and predictable |

React Native is a reasonable choice for phones only, but its desktop support is weaker, especially on Linux. Starting fresh for all platforms, Flutter is the safer base. The earlier Android app is still useful as a reference for the offer and accept flow.

## 3. Platform support and limits

| Platform | What you must set up | Main limit |
| --- | --- | --- |
| Android | Internet, Wi-Fi state, multicast and foreground service permissions. Apps targeting Android 17 (API 37) also need the `ACCESS_LOCAL_NETWORK` runtime permission | The system may stop background work without a foreground service |
| iOS | `NSLocalNetworkUsageDescription` and `NSBonjourServices` in `Info.plist`; a Mac to build | Keep the app open during transfers. Apps cannot create a hotspot. Raw multicast or broadcast needs a special entitlement from Apple |
| macOS | Network client and server entitlements, local network description | Sandbox rules apply to file access |
| Windows | Allow the app through the firewall | Public network profiles often block discovery |
| Linux | Avahi running, firewall port open | Behaviour varies between distributions |
| Browser | Nothing to install | Cannot discover devices; joins by link or QR code only |

## 4. Architecture

The app has four layers, and each one talks only to the layer directly below it.

- **UI:** screens and widgets. No networking and no file handling.
- **Application:** use cases such as start discovery, offer files, accept, cancel. Holds app state.
- **Platform services:** discovery, file picking, permissions, notifications, foreground service. Each sits behind a Dart interface.
- **Core engine (Rust):** protocol, TLS, sockets, disk reads and writes, hashing, resume. It knows nothing about Flutter.

The most important rule: **file bytes never cross into Dart.** Dart passes a file path or file descriptor to Rust, and Rust sends back progress events about four times a second.

On Android, a picked file is a content URI, not a path. A small Kotlin helper opens it and hands the file descriptor to Rust. On iOS and macOS, keep security-scoped access open until the transfer finishes.

```mermaid
flowchart TD
    UI["Flutter UI: screens and widgets"] --> APP["Application layer: use cases and state"]
    APP --> PLAT["Platform services: discovery, files, permissions"]
    APP --> BRIDGE["flutter_rust_bridge"]
    BRIDGE --> CORE
    subgraph CORE["Rust core engine"]
        PROTO[Protocol and state machine]
        TRANS[Transfer and resume]
        SEC[TLS and pairing]
        STORE[Storage]
        PROTO --> TRANS
        TRANS --> SEC
        TRANS --> STORE
    end
    PLAT --> OS["Operating system APIs"]
    STORE --> DISK[(Disk)]
    SEC --> NET((Local network))
```

## 5. Device discovery

While the app is open, each device advertises the service `_lanshare._tcp` and browses for others. The TXT record holds only:

| Key | Meaning |
| --- | --- |
| `v` | Protocol version |
| `id` | Random device ID, created at first launch |
| `name` | Display name the user chose |
| `os` | Platform, for the icon |
| `fp` | Start of the certificate fingerprint |

The port comes from the service record itself. Treat everything discovered as untrusted: it only helps you find a device, and identity is proven during the TLS handshake.

Some routers block mDNS, and many college or public networks block device-to-device traffic entirely. So always offer **Connect by QR code or IP address**, and suggest a hotspot when nothing shows up.

```mermaid
flowchart TD
    A([App opens]) --> B{Local network permission granted?}
    B -->|No| C[Explain why and offer QR or settings]
    B -->|Yes| D[Start listener on a free port]
    D --> E[Advertise _lanshare._tcp]
    E --> F[Browse for other devices]
    F --> G{Device found?}
    G -->|Yes| H[Resolve address and show in list]
    G -->|No, after a few seconds| I[Offer QR code, IP entry or hotspot help]
    H --> J([User picks a device])
    I --> J
```

## 6. Choosing the network path

Through a router, data crosses the air twice. A direct link crosses it once and can be close to twice as fast.

- **Same router, 5 or 6 GHz, or wired:** use it. It is the simplest path.
- **Slow or blocked router:** one device turns on a hotspot and the other joins it. In version 1 the user does this manually, with clear instructions.
- **Later, Android to Android:** automate it with Wi-Fi Direct or a local-only hotspot. This is platform-specific, so keep it behind the platform services interface.

```mermaid
flowchart TD
    A([Devices want to transfer]) --> B{Can they reach each other on the current network?}
    B -->|Yes| C{Is the speed good enough?}
    B -->|No| D[Create or join a hotspot]
    C -->|Yes| E[Transfer over the current network]
    C -->|No| D
    D --> F[Discover again on the direct link]
    F --> G[Transfer over the direct link]
```

## 7. Transfer protocol

Each transfer uses one **control connection** and one to four **data connections**, all over TLS.

Control messages are a 4-byte length followed by JSON, capped at 1 MiB.

| Message | Direction | Content |
| --- | --- | --- |
| `HELLO` | both | Version, device ID, name |
| `OFFER` | sender | Transfer ID, file names, sizes, block size |
| `ACCEPT` | receiver | One-time token, blocks already held |
| `DECLINE` | receiver | Reason |
| `CANCEL` | either | Transfer ID |
| `DONE` | receiver | All blocks verified and files saved |
| `ERROR` | either | Code and message |

Files are split into **8 MiB blocks**. A data connection first proves it belongs to the transfer by sending the token, then streams blocks. Each block is a small header (file index, block index, length), the bytes, and a BLAKE3 hash. The receiver writes each block at its offset in a `.part` file, checks the hash, and records it. It renames the file only after every block passes.

This one design gives you resume (skip blocks already held), integrity checking and parallel streams. Before resuming, confirm the source file’s size and modified time have not changed.

```mermaid
sequenceDiagram
    participant S as Sender
    participant R as Receiver
    S->>R: Open control connection with TLS
    S->>R: HELLO
    R->>S: HELLO
    S->>R: OFFER with files and sizes
    R->>R: Ask the user
    alt Accepted
        R->>S: ACCEPT with token and blocks already held
        S->>R: Open data connections and present token
        loop Each missing block
            S->>R: Header, bytes, BLAKE3 hash
            R->>R: Verify, write, record
        end
        R->>S: DONE
    else Declined
        R->>S: DECLINE
    end
```

## 8. Receiver states

Model each transfer as a state machine so that impossible cases cannot happen. Data is accepted only in the Receiving state. Every state has a timeout, and cancel works from any active state. An interrupted transfer keeps its `.part` file so it can resume, and the app offers to delete old ones.

```mermaid
stateDiagram-v2
    [*] --> Offered: OFFER received
    Offered --> Declined: user declines or timeout
    Offered --> Receiving: user accepts
    Receiving --> Verifying: all blocks received
    Receiving --> Interrupted: connection lost
    Receiving --> Cancelled: either side cancels
    Receiving --> Failed: disk full or repeated bad block
    Interrupted --> Receiving: same sender resumes
    Interrupted --> Cancelled: user discards
    Verifying --> Completed: files saved
    Verifying --> Failed: save error
    Completed --> [*]
    Declined --> [*]
    Cancelled --> [*]
    Failed --> [*]
```

## 9. Security

- Each device creates a self-signed certificate on first launch and keeps the private key in secure storage.
- Both sides present certificates. After first pairing, each remembers the other’s full fingerprint and warns if it changes.
- **First pairing:** scan a QR code containing the fingerprint. Without a camera, compare a 6-digit code on both screens. Derive that code from the TLS session plus random values that each side commits to before revealing, so an attacker cannot search for a matching code.
- Treat file names as hostile: keep only the base name, reject `..` and path separators, and never overwrite silently.
- Check free disk space before accepting, limit frame sizes, and limit pending offers from one device.
- **Browser mode** uses plain HTTP, so it is not private. Make it an explicit switch, use a long random link that expires, and show a warning.

## 10. Speed design

- Start with one stream and measure. Add parallel streams only if they are faster on real devices.
- Read and write in buffers of 256 KB to 1 MB, and tune by testing.
- Read from disk and write to the socket in separate tasks joined by a small bounded queue, so neither waits for the other and memory stays flat.
- Do not compress. Photos, videos and archives are already compressed.
- Keep encryption on. TLS 1.3 with hardware AES is usually much faster than Wi-Fi, but verify on your oldest phone. Zero-copy calls such as `sendfile` do not help once data is encrypted in the app.
- On Android, hold a wake lock and Wi-Fi lock during transfers only.
- Always benchmark release builds. Debug builds of Rust and Flutter are far slower.

## 11. Project structure

```text
lanshare/
  lib/
    ui/            screens, widgets, theme
    app/           use cases, state, models
    platform/      discovery, files, permissions, notifications
    bridge/        generated code (never edit)
  rust/
    src/
      api/         functions exposed to Dart
      protocol/    messages, framing, state machine
      transfer/    sender, receiver, blocks, resume
      security/    certificates, pairing, TLS config
      storage/     file reads, writes, partial files
  test/  integration_test/
  android/ ios/ macos/ windows/ linux/
  docs/            protocol.md, decisions/
  .github/workflows/
```

**First day setup**

```bash
flutter create --platforms=android,ios,windows,macos,linux lanshare
cd lanshare
cargo install flutter_rust_bridge_codegen
flutter_rust_bridge_codegen integrate
flutter run
```

## 12. Code rules

**Everywhere**

- One module has one job. Split a file once it passes about 300 lines.
- Names say what things are: `TransferSession`, not `Manager2`.
- Comments explain why, not what. Delete dead code.
- No secrets, keys or personal paths in the repository.
- Never log file contents, tokens or private keys.

**Dart**

- Use `dart format` and strict lints (`very_good_analysis` or `flutter_lints`), with zero warnings.
- Widgets only display state and send events.
- Prefer immutable models and `final`. Avoid `dynamic` and the `!` operator.
- Cancel stream subscriptions and dispose controllers.

**Rust**

- `cargo fmt` and `cargo clippy -- -D warnings` must pass.
- No `unwrap()`, `expect()` or `panic!` on anything that comes from the network or disk. Return typed errors with `thiserror`.
- No `unsafe` without a comment explaining why it is sound.
- Never block the async runtime with long disk or hashing work; use `spawn_blocking`.
- Every channel and buffer has a size limit.

**Errors the user sees** say what happened and what to do next, for example: “Connection lost. Keep both apps open and tap Resume.”

## 13. Git management

Use trunk-based development with short-lived branches. `main` is always releasable and protected: no direct pushes, and checks must pass before merging.

| Branch | Use |
| --- | --- |
| `feat/<topic>` | New feature, for example `feat/block-resume` |
| `fix/<topic>` | Bug fix |
| `chore/<topic>` | Tooling, dependencies, docs |

**Commits** follow Conventional Commits: `type(scope): message`, for example `feat(transfer): resume from verified blocks`. Keep each commit to one logical change.

**Pull requests** stay under about 400 changed lines, excluding generated code. Even working alone, open one and review your own diff with this checklist:

- What changed and why is written down.
- Tests cover the new behaviour.
- Tested on at least one phone and one desktop for networking changes.
- Protocol changes update `docs/protocol.md` and the version number.

**Releases** use semantic version tags such as `v0.3.0`, with a changelog. Commit `pubspec.lock` and `Cargo.lock`. Ignore build folders, and keep signing keys in GitHub Actions secrets.

```mermaid
flowchart TD
    A[Create branch from main] --> B[Small commits]
    B --> C[Push and open pull request]
    C --> D{CI passes?}
    D -->|No| B
    D -->|Yes| E{Self-review passes?}
    E -->|No| B
    E -->|Yes| F[Squash and merge to main]
    F --> G[Delete branch]
    G --> H{Ready to release?}
    H -->|Yes| I[Tag version and build installers]
    H -->|No| A
```

## 14. Testing and CI

- **Unit tests:** framing, state machine, file name cleaning, block and resume logic.
- **Integration tests:** sender and receiver on localhost, including killed connections, corrupt blocks, wrong tokens and a full disk.
- **Device tests:** every platform pair you claim to support, with 1 KB, 1 GB and 10 GB files.
- **Benchmarks:** record MB/s, CPU and memory in `docs/benchmarks.md` for each release.

On every pull request, GitHub Actions runs format, lint and tests for both languages. On a tag, it builds Android and Linux on Ubuntu, Windows on Windows, and iOS and macOS on a macOS runner.

## 15. Phases

Do not start a phase until the previous one meets its exit test. Times are rough, for one person working part-time.

| Phase | Build | Exit test | Rough time |
| --- | --- | --- | --- |
| 0. Spike | `iperf3` baseline, tiny Rust socket sender | You know the ceiling on your devices | 1 week |
| 1. Core engine | Rust command-line tool: framing, blocks, hashing | 10 GB copies between two computers, hashes match | 2–3 weeks |
| 2. Desktop app | Flutter UI, bridge, discovery, accept and decline | Two computers find each other and transfer | 2–3 weeks |
| 3. Android | File descriptors, permissions, foreground service | Phone and computer work both ways | 2 weeks |
| 4. Security and resume | TLS, pairing, resume | Pull the Wi-Fi mid-transfer, then resume successfully | 2–3 weeks |
| 5. Apple platforms | iOS and macOS permissions and file access | All five platforms interoperate | 2 weeks |
| 6. Speed | Buffer tuning, parallel streams, direct link guide | Reaches 80% of the `iperf3` baseline | 1–2 weeks |
| 7. Release | Browser mode, installers, icons, docs | A new user sends a file without help | 2 weeks |

```mermaid
flowchart TD
    P0[0. Spike and baseline] --> P1[1. Rust core engine]
    P1 --> P2[2. Desktop app]
    P2 --> P3[3. Android]
    P3 --> P4[4. Security and resume]
    P4 --> P5[5. iOS and macOS]
    P5 --> P6[6. Speed tuning]
    P6 --> P7([7. Release])
```

## 16. Main risks

| Risk | Response |
| --- | --- |
| Discovery fails on a network | QR or IP connect, hotspot instructions |
| iOS suspends the app mid-transfer | Keep the screen on, resume by blocks |
| Android file access is slow or awkward | Test content URIs and saving to Downloads in Phase 3 |
| Rust learning curve | Finish Phase 1 as a command-line tool before touching UI |
| Scope grows | Hold the version 1 list in section 1 |

**Start this week:** create the repository, protect `main`, add the CI checks, and run the Phase 0 baseline.
