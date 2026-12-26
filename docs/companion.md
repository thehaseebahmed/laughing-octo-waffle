# The companion app

Being built. Orlok on a phone, for one thing at first: what is copied on one device can be pasted on the others.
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

The app is Blood, as the launcher is: the screen, the protocol and the network.

- **The screen** is Blood's `ui.android`: `BloodView`, its Vulkan renderer and Android's own text, from API 28
  (Android 9). The same `view.Colors`, sizes and JetBrains Mono as the launcher.
- **The build** is `blood build android.main --emit cdylib --target android-arm64`, with the Android NDK. Blood builds
  only `arm64-v8a`, so it runs on real phones and on arm64 emulators, not on an x86 emulator image.
- **What Android insists is Java.** An Activity, a Service, a Quick Settings tile and the screens that take a share
  have to be Java classes named in the manifest, and so do `ui.android`'s own `BloodView` and editor. Orlok keeps that
  shell small: each class hands what happened to Blood and does what Blood answers. `ClipboardManager` is called from
  Blood through Blood's `jni` package, or from the shell where Android wants it on its main thread.
- **No cryptography of Blood's own.** `std.crypto` says that it is pre-alpha and not audited, and this repository uses
  each system's instead. Tailscale's WireGuard already encrypts every packet between the devices and knows which device
  sent it, so Orlok adds only what it lacks: which of the devices on the tailnet were paired. That takes an HMAC, from the
  system: the kernel's on Linux, CommonCrypto on a Mac, CNG on Windows and `javax.crypto` on Android.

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

- Each device makes a random id the first time. The id and the paired devices, each with its pair key, are in
  `peers.json`, which only its owner can read, beside `memory.json`.
- **Pairing.** The device that is asked shows a six-digit code, and the person types it on the device that asked. Three
  wrong codes end it. A right one gets a random 32-byte pair key back, which both keep. It goes over WireGuard, which
  nobody between the two can read.
- **Every later connection.** Both send a fresh nonce, and each proves that it holds the pair key with an HMAC-SHA256 of
  both ids and both nonces. A device whose proof is wrong, or that is not paired, is let go. Nothing is sent before that.

### What goes over

A frame is a 4-byte length and one JSON object. Every message is the same object, and a field that a kind does not use
stays empty, so an older device skips what a newer one adds.

| Message | Says |
|---|---|
| `hello` | the protocol's version, the device's id, name and system, and a fresh nonce |
| `proof` | the HMAC that shows it holds the pair key |
| `pair`, `ready`, `code`, `key`, `refused` | pairing |
| `clip` | `origin` (a device id), `seq` (that device's count), `at` (a hybrid logical clock), `kind`, `size`, `hash`, the text or the bytes |
| `note` | a notification from the phone: the app's name, its title and text, Android's key for it and when it came |
| `spots` | the paired devices it knows and where each was last reached, so a phone finds the computers |
| `ping` | every 30 seconds, so a dead connection is noticed |
| `bye` | why it ends |

Kinds:

- **Text** first, up to 256 KB, the launcher's own limit.
- **Pictures** (PNG, up to 10 MB) once the pictures part of #30 is in, as it decides how the launcher keeps them.
- **Files** are not synced: a path means nothing on another device. Sending a file's contents is a feature of its own.

### No echo, no loop

1. A clip is known by `(origin, seq)`. Each device keeps the highest count it heard from each origin and drops anything at
   or below it. A run starts counting at the clock in milliseconds, so it needs nothing written down to never repeat one.
2. A device that puts a synced clip on its own clipboard notes its hash, as the launcher already notes its own copies. When
   its watcher sees that same text, it is not a new copy, and it is not sent.
3. A device sends what was copied on it, and passes on what came from a peer to its other peers. With rule 1 that is
   enough for a phone paired with one computer to reach a second computer that the first is paired with.

### Two copies at once

The clipboard takes the clip with the later `at`; of two at the same moment, the one with the larger origin id. A
hybrid logical clock keeps the order right when a device's clock is wrong. Both still go into the launcher's history, so
nothing is lost. After being apart, two devices send each other their current clipboard only, never their history.

## In the launcher

- **Sync with your devices**, under Clipboard in the settings, is off until somebody turns it on. Its key in
  `settings.json` is `sync.enabled`.
- **Pair a Device** opens a screen in the launcher: the paired devices, each with whether it is connected, and the other
  devices that `tailscale status --json` says are online. Return pairs, and what is typed next is the code. Return on a
  paired device forgets it, after a question. When another device pairs with this one, the launcher opens on that screen
  with the code above the rows.
- The window loop drives `link.Node` itself. It never waits: the loop wakes it when one of its sockets is ready, and every
  five seconds while sync is on, for pings and redials. That is the one thing besides watching the clipboard that runs
  while the launcher is hidden, and only when sync is on. Windows' loop cannot wait on a socket, so there it looks four
  times a second.
- What this computer copies, and what Orlok copies itself, is sent. What a peer sends goes on the clipboard and into the
  history with the device's name as its app. Wayland lets only the window that has the keyboard write the clipboard, so
  there a synced copy goes into the history only.
- What a person leaves out of the history (`clipboard.disabledApps`) is not sent either.
- `core/devices.blood` has the screen's decisions, `app/sync.blood` the wiring, and `platform/sync.blood` the HMAC and
  Tailscale's status.

## Where the code goes

In this repository:

```text
sync/        the protocol: frames, the talk between two devices, clocks, repeats, peers, Tailscale's status. Pure, caps: []
link/        the protocol on TCP: listening, dialling, pairing, passing copies on. Never waits, so a window loop can drive it
phone/       the phone's screen and what it is told. Pure, tested everywhere
phone/app/   the Android app: the Blood library's exports, its C glue, the Java shell, the manifest
phone/build.sh  builds and signs the APK
```

`sync/` and `link/` are used by the launcher and the app alike. CI builds the APK on Linux with the NDK and keeps it with
the run, and runs the tests of `sync/`, `link/` and `phone/` on all three systems with the rest. No emulator on CI runs
arm64 code, so the app itself is tried on a phone.

`phone/app/android/`, `phone/app/java/org/` and the headers beside them are Blood's Android host, copied there by
`scripts/vendor-ui.sh`, because a package's C files must be inside it.

### How the app is put together

- **The screen** is a `BloodView` in `MainActivity`. Its four functions are in `phone/app/main.blood`, and keep their state
  in a `std.hot` box. It draws `phone.draw`. A press asks Java, through C, for what only Java can do: read the clipboard,
  write it, forget a device.
- **The sync** runs in `SyncService`, on a thread that calls `orlok_node_main` and stays in it. Orders come to it through a
  pipe, its news goes to `Hub`, which writes the clipboard for `use` and hands every line to the screen.
- **The HMAC** is `javax.crypto`'s, through JNI.

## Notification mirroring

The phone can show its notifications on the paired computers. It is off until the person turns it on, on the phone,
for all apps or only the apps they choose.

- **Android's permission.** Orlok reads notifications through a `NotificationListenerService`, which Android lets it use
  only after the person allows it on Android's own settings page. Choosing All apps or Chosen apps opens that page.
- **What goes.** The app's name, the title and the text, cut to 512 bytes and 4 KB. No pictures, no buttons. Ongoing
  notifications (music, navigation, downloads), group summaries and the quietest ones (importance MIN) stay on the
  phone. An app's notification that it hides on the lock screen goes only as "New notification". An update that says
  the same again is not sent.
- **Who gets them.** Every paired computer that is connected at that moment. A notification is not kept for a computer
  that comes later, and computers do not pass notifications on to each other.
- **One direction.** Phone to computers only. Clearing a notification on the phone does not clear it on the computer
  yet: `key` is in the message so that a later version can.
- **On the computer** they are the system's own notifications, so they stay in its list: Notification Center on a Mac,
  which asks once whether Orlok may show them, the notification list on Windows, through an icon of Orlok's own in the
  taskbar's corner that goes a minute after the last one, and the desktop's notification service on Linux, over D-Bus.
  The title is the notification's, the line under it the app and the phone, then the text. `platform/notes.blood`.
- **Choosing apps.** The list is the apps on the phone's home screen, by name. The choices live in Java's
  `SharedPreferences`; the screen shows them and asks Java to change them.

## Order of work

1. `sync/`: frames, the talk between two devices, clocks and repeats, with tests that run two of them against each other.
2. `orlok sync` and the Sync settings in the launcher, text only.
3. The Android app: the screen, the service, reading and writing the clipboard, pairing.
4. Pictures, once #30 has them.
