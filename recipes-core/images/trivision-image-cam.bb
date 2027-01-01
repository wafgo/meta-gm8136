SUMMARY = "Bootable kernel + initramfs bundle target for TriVision GM8136S"
LICENSE = "MIT"

inherit nopackages

DEPENDS = "virtual/kernel"

do_build[depends] += "virtual/kernel:do_deploy"
