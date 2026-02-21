# Teletype Turbo HID Manual

## What this adds

This firmware patch adds a **Turbo HID bulk receive mode** for fast scene/script upload over the Teletype front USB host port.

- Enter receive mode: **Ctrl+Alt+F12**
- End + apply scene (RAM only): **Ctrl+Alt+F12**
- Abort receive mode: **Esc**

During Turbo receive, UI/metronome timers are paused to minimize interference, while USB host interrupts remain active.

---

## 1) Build custom firmware (macOS + Docker)

From the Teletype repo root:

```bash
./build_turbo_hex.sh
```

This produces:

- `module/teletype.hex`

If Docker is already configured, this is all you need.

---

## 2) Flash Teletype

Use your normal flashing flow from `module/`:

```bash
cd module
./flash.sh
```

(Use your existing programmer setup as usual.)

---

## 3) Build/flash Teensy bridge

Bridge sketch location:

- `tools/turbo_hid_bridge/teensy_turbo_hid_bridge.ino`

Teensy config:

- USB Type: **Keyboard + Serial**
- Serial: 115200

What it does:

1. Receives a scene text stream over serial.
2. Sends Ctrl+Alt+F12 to Teletype (start Turbo RX).
3. Types payload as keyboard input.
4. Sends Ctrl+Alt+F12 again (finish + deserialize).

---

## 4) Upload a scene instantly

1. Connect Teensy to your Mac over USB.
2. Connect Teensy USB keyboard output to Teletype front USB host port.
3. Send scene text file to Teensy serial:

```bash
cat tt00.txt > /dev/tty.usbmodemXXXX
```

Replace `tty.usbmodemXXXX` with your Teensy serial device.

Teletype loads directly into RAM (`scene_state` + `scene_text`) using `deserialize_scene`.

---

## Notes / limits

- Turbo buffer is fixed at `6144` bytes in firmware (`TURBO_BULK_BUFFER_SIZE`).
- Payload is **not auto-written to flash**. Save scene normally if you want persistence.
- Line endings: CRLF is normalized to LF by the bridge.
- Input is interpreted via HID key mapping; plain Teletype scene text format is expected.
