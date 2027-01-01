SUMMARY = "Initramfs image for TriVision GM8136S IP camera"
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

IMAGE_FSTYPES = "${INITRAMFS_FSTYPES}"
IMAGE_ROOTFS_SIZE = "16384"
IMAGE_ROOTFS_EXTRA_SPACE = "0"

inherit core-image
