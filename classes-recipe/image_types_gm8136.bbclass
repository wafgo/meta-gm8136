inherit image_types

GM8136_MFW_TOOL = "${@bb.utils.which(d.getVar('BBPATH'), 'scripts/mk-gm8136-mfw.py')}"
GM8136_KERNEL_FLASH_IMAGE ?= "${DEPLOY_DIR_IMAGE}/gm8136-zImage-dtb-flash"
GM8136_FLASH_CMDLINE ?= "console=ttyS0,115200n8 root=/dev/ram0 rootfstype=squashfs rw init=/init"

IMAGE_TYPEDEP:gm8136-mef = "squashfs-xz"
IMAGE_TYPEDEP:gm8136-mfw = "gm8136-mef"

do_image_gm8136_mef[depends] += "virtual/kernel:do_deploy"

IMAGE_CMD:gm8136-mef() {
    python3 "${GM8136_MFW_TOOL}" \
        --kernel "${GM8136_KERNEL_FLASH_IMAGE}" \
        --rootfs "${IMGDEPLOYDIR}/${IMAGE_NAME}.squashfs-xz" \
        --cmdline "${GM8136_FLASH_CMDLINE}" \
        --mef-out "${IMGDEPLOYDIR}/${IMAGE_NAME}.gm8136-mef"
}

IMAGE_CMD:gm8136-mfw() {
    python3 "${GM8136_MFW_TOOL}" \
        --mef-in "${IMGDEPLOYDIR}/${IMAGE_NAME}.gm8136-mef" \
        --mfw-out "${IMGDEPLOYDIR}/${IMAGE_NAME}.gm8136-mfw"
}
