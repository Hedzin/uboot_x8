# U-Boot v2023.01 for the Allwinner F1C100s X8 handheld

Mainline U-Boot **v2023.01** (upstream commit
`62e2ad1ceafbfdf2c44d3dc1b6efc81e768a96b9`) with support for the X8 handheld
(Allwinner F1C100s / suniv), used by `Hedzin/MiyooCFW` `x8-port` (submodule
`uboot_x8`).

The base is imported as a single snapshot commit; upstream history is not
included. The annotated tag `v2023.01` points to the base commit.

## X8 support added on top of v2023.01

- **Console (UART2)**: TX on PE7, mux 3, 115200 8N1 (`CONFIG_CONS_INDEX=3`).
  SPL configures only PE7; PE8 is the LCD SPI SDO and is deliberately left
  alone. Added `SUNIV_GPE_UART2`, the pinctrl `uart2` function and
  `uart2_pe_pins`.
- **Boot SD slot (SDC1 / mmc1)**: PC0-PC2, 1-bit. `CONFIG_MMC_SUNXI_SLOT_EXTRA=1`,
  SPL pinmux in `arch/arm/mach-sunxi/board.c`, `mmc_pinmux_setup()` for
  `MACH_SUNIV` (`SUNIV_GPC_SDC1`) and `mmc1_pc_pins` in the DTS. The second
  slot (mmc0 on PF0-PF5) is also enabled in the X8 DTS.
- **LCD / video console**: `board/sunxi/x8_lcd.c` (+ `x8_lcd.h`,
  `x8_lcd_init.inc`) initialises the 480x800 RGB ILI9806E-like panel via
  9-bit SPI on PE8/PE9/PE10, sets up DE-BE/TCON0 and the RGB565 framebuffer
  at `0x80C00000`; backlight is on PE12. `board/sunxi/x8_video.c` wraps this
  in a `UCLASS_VIDEO` driver (`x8,lcd`, rotation 3) so the U-Boot boot log is
  drawn on the panel.
- **DTS / config / debug**: `arch/arm/dts/suniv-f1c100s-x8.dts`,
  `suniv-f1c100s.dtsi` additions; `configs/x8_defconfig` and
  `configs/x8_sd_defconfig`; `arch/arm/lib/bootm.c` contains `X8DBG` boot jump
  diagnostics used during bring-up.

## Configurations

- `configs/x8_sd_defconfig` — **SD production config**. Uses the default
  `bootcmd=run distro_bootcmd`, loading `zImage` and `suniv-f1c100s-x8.dtb`
  from the FAT boot partition via `extlinux/extlinux.conf`. This reproduces
  the verified SD payload
  `artifacts/uboot-sd-80c00000/u-boot-sunxi-with-spl-x8-sd.bin`
  (407,996 bytes, sha256 `b233d90ac8d1449775905e4e3631ae9438a70c3266ace20ba19f290aec60184a`).
- `configs/x8_defconfig` — **FEL / bring-up config** with a fixed-address
  `CONFIG_BOOTCOMMAND` (`bootz 0x81000000 - 0x816f0000`), used for
  `sunxi-fel uboot` experiments and debug output.

## Build

Build in Linux/WSL with an ARM cross compiler (Ubuntu
`gcc-arm-linux-gnueabi`, GCC 13.3):

```sh
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- x8_sd_defconfig
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- -j$(nproc)
```

Use `x8_defconfig` instead of `x8_sd_defconfig` for the FEL/debug variant.

Outputs:

- `u-boot-sunxi-with-spl.bin` — SPL + eGON header + U-Boot, written to the SD
  card at offset 8192 (8 KiB);
- `spl/u-boot-spl.bin` — raw SPL;
- `u-boot.bin` — U-Boot proper.

The verified SD payload is 407,996 bytes. Building the same X8 source with the
same toolchain at the tagged `v2023.01` base (dirty working tree, version
`2023.01-dirty`) yields the same 407,996-byte image and differs only in the
embedded build date/time digits and the resulting eGON checksum. Building
from a clean commit on branch `x8` appends `-00001-g<hash>` to the version
banner, which makes the image 20 bytes larger (408,016 bytes); the code,
configuration and payload are otherwise identical. The corresponding FEL
builds are 408,124 bytes from the dirty `v2023.01` base and 408,144 bytes
from a clean `x8` commit.

## Status

Verified on X8 hardware: FEL boot (SPL -> U-Boot -> UART2 console), SD boot
(SPL -> U-Boot -> `extlinux` -> Linux 6.12), LCD init and U-Boot video console
on the panel.