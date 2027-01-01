SUMMARY = "SquashFS rootfs image for TriVision GM8136S SPI-NOR flash"
LICENSE = "MIT"

PACKAGE_INSTALL = " \
    init-gm8136 \
    busybox \
    base-passwd \
    dropbear \
    wpa-supplicant \
    wpa-supplicant-passphrase \
    trivision-camd \
    mfw-flash \
    linux-firmware-mt7601u \
    wireless-regdb-static \
"

IMAGE_FEATURES = ""
IMAGE_LINGUAS = ""
IMAGE_NAME_SUFFIX = ""
PACKAGE_EXCLUDE = "kernel-image-*"

IMAGE_FSTYPES = "squashfs-xz gm8136-mef gm8136-mfw"
IMAGE_ROOTFS_SIZE = "16384"
IMAGE_ROOTFS_EXTRA_SPACE = "0"

inherit core-image
