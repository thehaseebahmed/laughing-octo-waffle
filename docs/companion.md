# The companion app

A design, not built yet. Orlok on a phone, for one thing at first: what is copied on one device can be pasted on the others.
Android and the launcher on macOS, Windows and Linux. Every device is a peer, and there is no server. The devices are on
one [Tailscale](https://tailscale.com) network, so they can reach each other wherever they are.

## What a person sees

- **On the computer.** Settings has a Sync section: on or off (off until somebody turns it on), this device's name, and
  the paired devices, each with a dot when it is reachable and a way to remove it. `Pair a Device` in the launcher lists the
  devices on the tailnet that answer, and pairing one shows a six-digit code.
- **On the phone.** One screen, in Orlok's colours and type: whether the tailnet is there, the paired devices, the last
  twenty things that came or went, and a big **Send Clipboard** button. Tapping an entry puts it on the clipboard.
- **Pairing.** Both devices show the same six digits. A person checks that they match and presses Pair on both. Nothing
  is sent to a device that was never paired, and nothing from one is taken.
- **Copying.** What is copied on a computer is on the phone's clipboard a moment later, and the other way round, within
  what Android lets an app do (below). The launcher's clipboard history shows a synced entry with the device's name as
  its app.

## Android's limits, and how the app lives with them

Since Android 10 an app may read the clipboard only while it is in front (or is the keyboard). Writing is allowed at any
time. So:

| Direction | How |
|---|---|
| Computer to phone | Always. A foreground service with a quiet notification keeps the connection and writes what comes. |
| Phone to computer | When Orlok comes to the front it reads the clipboard and sends it if it is new. Besides that: **Send Clipboard** on the notification and as a Quick Settings tile (each opens an invisible screen for a moment, reads, sends, closes), **Share → Orlok** for text and pictures, and **Orlok** in the menu over selected text. |

Android 12 and later show "Orlok pasted from your clipboard" whenever it reads. That is Android's, and honest.

Other limits:

- The service is of the `connectedDevice` kind. `dataSync` would be cut off after six hours a day on Android 15.
- In Doze, Android pauses the network of apps. Sync comes back when the phone wakes. Taking Orlok out of battery
  optimisation keeps it awake for it; the app offers that once and explains why.
- Something marked sensitive (`ClipDescription.EXTRA_IS_SENSITIVE`, Android 13) is never sent, as a password on a computer
  is never read.

## In Blood

The app is Blood, as the launcher is: the screen, the protocol, the crypto and the network.

- **The screen** is Blood's `ui.android`: `BloodView`, its Vulkan renderer and Android's own text, from API 28
  (Android 9). The same `view.Colors`, sizes and JetBrains Mono as the launcher.
- **The build** is `blood build android.main --emit cdylib --target android-arm64`, with the Android NDK. Blood builds
  only `arm64-v8a`, so it runs on real phones and on arm64 emulators, not on an x86 emulator image.
- **What Android insists is Java.** An Activity, a Service, a Quick Settings tile and the screens that take a share
  have to be Java classes named in the manifest, and so do `ui.android`'s own `BloodView` and editor. Orlok keeps that
  shell small: each class hands what happened to Blood and does what Blood answers. `ClipboardManager` is called from
  Blood through Blood's `jni` package, or from the shell where Android wants it on its main thread.
- **std.crypto** has X25519, Ed25519, ChaCha20-Poly1305 and BLAKE2b, and says itself that it is pre-alpha and not
  audited. Tailscale's WireGuard already encrypts and authenticates every packet between the devices, so Orlok's own layer
  is a second lock and the check of who is who, not the only one.

## The protocol

### Finding each other

- Every device listens on TCP port **47800** (a setting), on its Tailscale address only, and drops a connection from any
  address outside Tailscale's ranges (`100.64.0.0/10`, `fd7a:115c:a1e0::/48`).
- A computer asks `tailscale status --json` for the peers that are online, and tries the paired ones by their MagicDNS
  name, then their address. Where the command is not there, a person types a name or an address.
- A phone cannot ask Tailscale for its peers: Android gives other apps no way to. It learns where its peers are when it
  pairs, when a computer connects to it, and from the peers it is connected to, which tell each other where the others
  were last seen.

### Who is who

- Each device makes one X25519 key the first time. Its id is the first 16 bytes of the key's BLAKE2b hash. Keys and the
  list of paired devices are in `peers.json`, which only its owner can read, beside `memory.json`.
- **Pairing** is a Noise XX handshake with a short code. The two devices swap their keys and fresh ones, and both work out
  the same hash of everything that was said. Six digits of it are the code. A device in the middle would have to put its
  own keys in, and the codes would differ. The first device sends only a hash of its fresh key until it has seen the
  other's, so nobody can try keys until the codes happen to match. When a person presses Pair on both, each keeps the other's key.
- **Every later connection** is a Noise KK handshake: each side must prove it holds a key the other has paired with. A
  connection from any other key ends at once. New keys each time, so a key that leaks later does not open old traffic.
- After the handshake every frame is sealed with ChaCha20-Poly1305, a key per direction and a counter as the nonce.

### What goes over

A frame is a 4-byte length and a sealed body. A body is one JSON line, and for a picture its bytes after it.

| Message | Says |
|---|---|
| `hello` | the protocol's version, the device's name and system, what kinds it takes |
| `clip` | `origin` (a device id), `seq` (that device's count), `at` (a hybrid logical clock), `kind`, `size`, `hash`, the text or the bytes |
| `peers` | the paired devices it knows and where each was last reached, so a phone finds the computers |
| `ping` | every 30 seconds, so a dead connection is noticed |

Kinds:

- **Text** first, up to 256 KB, the launcher's own limit.
- **Pictures** (PNG, up to 10 MB) once the pictures part of #30 is in, as it decides how the launcher keeps them.
- **Files** are not synced: a path means nothing on another device. Sending a file's contents is a feature of its own.

### No echo, no loop

1. A clip is known by `(origin, seq)`. Each device keeps the last ones it saw from each origin and drops a repeat.
2. A device that puts a synced clip on its own clipboard notes its hash, as the launcher already notes its own copies. When
   its watcher sees that same text, it is not a new copy, and it is not sent.
3. A device sends what was copied on it, and passes on what came from a peer to its other peers. With rule 1 that is
   enough for a phone paired with one computer to reach a second computer that the first is paired with.

### Two copies at once

The clipboard takes the clip with the later `at`; of two at the same moment, the one with the larger origin id. A
hybrid logical clock keeps the order right when a device's clock is wrong. Both still go into the launcher's history, so
nothing is lost. After being apart, two devices send each other their current clipboard only, never their history.

## In the launcher

- `orlok sync`, a child process like `orlok index`, does the network and the crypto, so the window never waits on it.
  It starts when Sync is on. It sends a clip that came to the window the way a second launch sends a command now, and the
  window hands it what was copied here.
- `core/` gets the decisions, pure as ever: which clip wins, what is a repeat, which peers to try.
- `platform/` gets running `tailscale status --json`.
- What a person leaves out of the history (`clipboard.disabledApps`) is not sent either.

## Where the code goes

In this repository:

```text
sync/      the protocol: frames, handshakes, clocks, repeats, the six digits. Pure, caps: [], tested everywhere
android/   the app: its Blood package, the Java shell, the manifest, the icon, and a script that builds the APK
```

`sync/` is used by the launcher and the app alike. CI builds the APK on Linux with the NDK, and runs the `sync/` tests on all three
systems with the rest.

## Order of work

1. `sync/`: frames, the two handshakes, clocks and repeats, with tests that run two peers against each other in memory.
2. `orlok sync` and the Sync settings in the launcher, text only.
3. The Android app: the screen, the service, reading and writing the clipboard, pairing.
4. Pictures, once #30 has them.
