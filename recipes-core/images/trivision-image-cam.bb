SUMMARY = "Bootable kernel, initramfs bundle and SquashFS rootfs targets for TriVision GM8136S"
LICENSE = "MIT"

inherit nopackages

DEPENDS = "virtual/kernel"

do_build[depends] += "virtual/kernel:do_deploy trivision-image-rootfs:do_image_complete"
