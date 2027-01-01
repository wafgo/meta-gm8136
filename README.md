# meta-gm8136

Yocto BSP layer (Yocto 6.0 LTS `wrynose`) for Grain Media GM8136 / GM8136S IP cameras (Faraday FA626TE, ARMv5TE soft-float), targeting the TriVision board (`trivision,camera`).

## Contents

- **Machine `trivision-gm8136`** (`conf/machine/trivision-gm8136.conf`) — `armv5te` soft-float, single-file `gm8136-zImage-dtb` (zImage + bundled initramfs + appended DTB).
- **Kernel `linux-gm8136_7.4.bb`** — Mainline Linux 7.4 plus GM8136 SoC, peripheral, IMX222 sensor, ISP328/VCAP300 capture, and FTMCP280 hardware H.264 V4L2 M2M encoder patches.
- **Userspace `trivision-camd`** — HTTP dashboard (`:80`), RTSP server (`:554`, hardware H.264 + MJPEG + G.711 PCMU audio), NDCP discovery (`UDP :33360`), auto-exposure, IR-Cut/night-vision, and SD AVI recording.
- **Initramfs `trivision-image-initramfs`** — `musl`, `busybox`, `dropbear` SSH, `wpa-supplicant`, `linux-firmware-mt7601u`, and `wireless-regdb`.

## Build

Using the included Ubuntu 24.04 Docker container:

```bash
chmod +x docker/build.sh
./docker/build.sh
```

Output images (`../yocto/build/tmp/deploy/images/trivision-gm8136/`):

- `gm8136-zImage-dtb` — single-file kernel + bundled initramfs + DTB (TFTP boot)
- `gm8136-zImage-dtb-flash` — standalone kernel + DTB without initramfs
- `trivision-image-rootfs-trivision-gm8136.squashfs-xz` — compressed SquashFS rootfs
- `trivision-image-rootfs-trivision-gm8136.gm8136-mef` — MyBoot `MEF` flash container (SPI-NOR offset `0x020000`)
- `trivision-image-rootfs-trivision-gm8136.gm8136-mfw` — `MFW` OTA container wrapping the `MEF` image

## Runtime configuration

Place an optional `cam.conf` on the SD card root (`/mnt/sd/cam.conf`):

```sh
WIFI_SSID="MyNetwork"
WIFI_PSK="MyPassphrase"
CAM_ARGS="-f 15 -q 60"
```

Optional SSH public keys can be placed in `/mnt/sd/authorized_keys` (when present, Dropbear disables password login).
