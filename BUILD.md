# Build and Test Notes

## Dependencies

Ubuntu:

```sh
sudo apt update
sudo apt install -y --no-install-recommends \
  gcc-arm-none-eabi \
  libnewlib-arm-none-eabi \
  libstdc++-arm-none-eabi-newlib \
  srecord \
  cmake \
  make \
  build-essential
```

## Pico SDK

Use one of these approaches:

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
```

or keep `pico-sdk` checked out at the repository root.

PIO USB host support also needs Pico-PIO-USB at TinyUSB's expected path:

```sh
mkdir -p pico-sdk/lib/tinyusb/hw/mcu/raspberry_pi
git clone --depth 1 https://github.com/sekigon-gonnoc/Pico-PIO-USB.git \
  pico-sdk/lib/tinyusb/hw/mcu/raspberry_pi/Pico-PIO-USB
```

## Release Build

```sh
mkdir -p build
cd build
PICO_BOARD=feather_host cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)
```

The default build produces both gamepad backend variants:

- `build/feather_remapper_stadia.uf2`
- `build/feather_remapper_ds4.uf2`

LTO is disabled by default (`FEATHER_REMAPPER_ENABLE_LTO=OFF`) because `-flto` is incompatible with the pico-sdk's `--wrap` linker symbol mechanism.

The firmware supports KBM, gamepad, and hybrid keyboard+mouse+gamepad profiles by default. The optional gyro-stick profile can be enabled at configure time. The gamepad backend is selected by flashing either the Stadia Controller UF2 or the DualShock 4 UF2.

The optional gyro-stick profile is disabled by default. Enable it at configure time with `-DFEATHER_GYRO_STICK_PROFILE=ON`.

The vendor-defined Status HID interface is enabled by default and is included in every profile. It sends a 63-byte binary payload plus report ID at 60 Hz for overlays and local tools. Disable it with `-DFEATHER_STATUS_HID=OFF`, or change the rate with `-DFEATHER_STATUS_HID_RATE_HZ=30`. The exact report layout is documented in `README.md`.

Profile switching writes the selected profile to flash and reboots the board. On the next boot, USB re-enumerates with that profile's HID interface set. Empty or invalid flash storage falls back to KBM profile.

On macOS, use the Stadia backend for Hybrid profile testing. The DualShock 4 backend builds, but its mixed mouse+gamepad Hybrid profile currently does not work reliably on macOS.

## macOS Local Toolchain

Homebrew's `arm-none-eabi-gcc` formula does not include `nosys.specs` or the ARM newlib specs. Install the official ARM GNU Toolchain via the Homebrew cask and run the pkg installer:

```sh
brew install --cask gcc-arm-embedded
sudo installer -pkg /opt/homebrew/Caskroom/gcc-arm-embedded/15.2.rel1/arm-gnu-toolchain-15.2.rel1-darwin-arm64-arm-none-eabi.pkg -target /
```

Then prepend the toolchain to your PATH (add to `~/.zshrc` to make permanent):

```sh
export PATH="/Applications/ArmGNUToolchain/15.2.rel1/arm-none-eabi/bin:$PATH"
```

Build normally:

```sh
rm -rf build && mkdir build && cd build
PICO_BOARD=feather_host cmake ..
make -j$(sysctl -n hw.ncpu)
```

## Smoke Test

1. Flash `build/feather_remapper_stadia.uf2` or `build/feather_remapper_ds4.uf2`. Use the Stadia UF2 when testing Hybrid profile on macOS.
2. Connect the Feather device USB port to the PC.
3. Connect a wired DualSense or DualSense Edge to the Feather USB host Type-A port.
4. Confirm the PC sees keyboard, mouse, and the vendor-defined Status HID interface.
5. Press Cross for `F`, Circle for `V`, Square for `R`, Triangle for `T`.
6. Press L2 for right mouse button and R2 for left mouse button.
7. Touch the touchpad and move the controller to confirm gyro mouse movement.
8. Perform a left-to-right full-width touchpad swipe and confirm the board reboots and re-enumerates as the gamepad profile.
9. Perform another left-to-right full-width touchpad swipe and confirm the board reboots into the purple hybrid profile, sending gamepad input plus touch-activated gyro mouse. Press Mute and confirm it sends `F12`.
10. Perform a right-to-left full-width touchpad swipe and confirm the device switches back to gamepad profile.
11. If `FEATHER_GYRO_STICK_PROFILE=ON` was configured, switch forward to the green gyro-stick profile and confirm it sends gamepad input plus touch-activated gyro right-stick output.

## Linux HID Inspection

```sh
lsusb
lsusb -v -d 18d1:9400  # Stadia backend
lsusb -v -d 054c:09cc  # DualShock 4 backend
sudo usbhid-dump
sudo modprobe usbmon
sudo wireshark
```

For latency checks, use a Release build and keep UART debug disabled.

## Status Overlay Test

The WebHID status viewer includes the controller geometry in `tools/status_overlay.html`. It loads Three.js from jsDelivr and needs no external model files. Serve the repository locally and open the page in a Chromium-based browser:

```sh
python3 -m http.server 8000
```

Then open `http://localhost:8000/tools/status_overlay.html` and select the DualPakka device.

## OBS Status Overlay Bridge

OBS Browser Source cannot use WebHID directly. Use the local Go bridge to read the Status HID interface and stream reports to the HTML overlay through Server-Sent Events:

```sh
cd tools/status_bridge
go run .
```

Then add this URL as an OBS Browser Source:

```text
http://127.0.0.1:8765/tools/status_overlay.html?input=sse
```

The SSE overlay starts in fullscreen 3D mode with a transparent OBS background. Add `highlight=00ff00` or another six-digit hex color to override the default red highlight color.

The bridge only serves `status_overlay.html` and the `/events` SSE endpoint. Build a standalone bridge binary with:

```sh
cd tools/status_bridge
go build .
```

The macOS build uses native IOKit and opens the Status HID interface non-exclusively. Windows and Linux builds use HIDAPI. Build them on the target OS, or provide a matching cgo cross-toolchain. On Linux, add udev permissions for the DualPakka VID/PID if the bridge cannot open the HID interface as a normal user.
