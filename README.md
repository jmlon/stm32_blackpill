# stm32_blackpill

Demos with the blackpill board (STM32F411CEU6 microcontroller)

Memory: 512 KB Flash and 128 KB SRAM

## push buttons
KEY  : PA0 (USER_BTN), user defined
NRST : Reset the microcontroller
BOOT0: Holding BOOT0 during RST enters device firmware upgrade mode.

## Building and flashing

The `Makefile` builds sketches with `arduino-cli` and flashes them via ST-Link by default (`0x08000000`):

```sh
make                        # build every sketch
make <sketch>               # build one sketch into build/<sketch>/
make flash-<sketch>         # build, verify stack pointer, and flash via ST-Link
make UPLOAD=dfu flash-<sketch>  # build, verify, and flash via built-in USB DFU
make list                   # list discovered sketches and active UPLOAD mode
make probe                  # identify the attached ST-Link (or DFU devices with UPLOAD=dfu)
make clean                  # remove build/
```

## USB DFU Bootloader (built-in ROM)

Every STM32F411CE ships with STMicroelectronics' **System Memory DFU bootloader** permanently burned into ROM, so there is **no bootloader to download or install**:

- Cannot be accidentally erased or overwritten.
- Uses **0 KB** of user Flash (all 512 KB starting at `0x08000000` remain available for sketches).
- Uses the exact same compiled `.bin` files as ST-Link — no separate build directory or linker offset is needed, and switching between ST-Link and DFU is completely seamless.

### 1. Prerequisites (`dfu-util` and Linux udev rule)

Install `dfu-util`:

```sh
sudo apt install dfu-util    # Debian/Ubuntu
sudo dnf install dfu-util    # Fedora
brew install dfu-util        # macOS
```

On Linux, add a udev rule for ST's ROM DFU device (`0483:df11`) so `dfu-util` works without `sudo`:

```sh
echo 'SUBSYSTEM=="usb", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="df11", MODE="0666", TAG+="uaccess"' | sudo tee /etc/udev/rules.d/49-stm32-dfu.rules
sudo udevadm control --reload-rules
sudo udevadm trigger
```

### 2. Enter DFU mode

1. Connect the Black Pill via USB-C.
2. Hold **BOOT0**, press and release **NRST**, wait briefly (~0.5 s), then release **BOOT0**.
3. Verify the device enumerates as `0483:df11` (`@Internal Flash /0x08000000/...`):
   ```sh
   make UPLOAD=dfu probe    # runs dfu-util -l
   ```

### 3. Programming sketches via DFU

```sh
make UPLOAD=dfu flash-blink    # build, verify SP, and flash via USB DFU
make UPLOAD=dfu flash          # flash default sketch via USB DFU
```

Equivalent direct command:

```sh
dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D build/blink/blink.ino.bin
```

The `:leave` modifier exits DFU mode and immediately boots the newly flashed sketch.

To make DFU the default without passing `UPLOAD=dfu` every time, export `UPLOAD=dfu` in your shell (or change `UPLOAD ?= stlink` to `UPLOAD ?= dfu` in `Makefile`).

### Troubleshooting

- **`Cannot open DFU device 0483:df11`:** The udev rule is missing or has not been reloaded. Add the rule above, reload udev, and re-enter DFU mode.
- **`dfu-util: Error during download get_status` at the end:** Harmless STM32 `:leave` quirk — the MCU resets to run the sketch before replying to the final status query. If `File downloaded successfully` was printed, flashing succeeded.
- **`dfu-util -l` shows nothing:** Make sure you are using a USB-C *data* cable (not charge-only), retry the **BOOT0** + **NRST** sequence, and disconnect any external UART adapter from `PA9`/`PA10`.
- **No `/dev/ttyACM0` after flashing:** ST's ROM DFU `:leave` jumps straight to `0x08000000` without a full hardware reset, which can leave the USB peripheral in an unclean state. Press **NRST** once (or power-cycle the board) to reset cleanly into the sketch (`0483:5740`).


[Detailed Specs](https://stm32-base.org/boards/STM32F411CEU6-WeAct-Black-Pill-V2.0.html)
