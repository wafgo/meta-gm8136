SUMMARY = "Mainline Linux 7.4 kernel for Grain Media GM8136/GM8136S"
SECTION = "kernel"
LICENSE = "GPL-2.0-only"
LIC_FILES_CHKSUM = "file://COPYING;md5=6bc538ed5bd9a7fc9398086aedcd7e46"

inherit kernel

DEPENDS += "bc-native"

LINUX_VERSION = "7.4"
PV = "${LINUX_VERSION}"

SRC_URI = " \
    https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-${PV}.tar.xz \
    file://defconfig \
    file://0001-dt-bindings-vendor-prefixes-add-Grain-Media-and-TriV.patch \
    file://0002-dt-bindings-arm-add-Grain-Media-GM8136-platforms.patch \
    file://0003-dt-bindings-arm-cpus-document-Faraday-FA626TE.patch \
    file://0004-dt-bindings-interrupt-controller-add-Faraday-FTINTC0.patch \
    file://0005-irqchip-add-Faraday-FTINTC030-interrupt-controller.patch \
    file://0006-dt-bindings-timer-fttmr010-add-Grain-Media-GM8136-va.patch \
    file://0007-clocksource-drivers-fttmr010-add-Grain-Media-GM8136-.patch \
    file://0008-ARM-add-Faraday-FA626TE-processor-support.patch \
    file://0009-ARM-add-Grain-Media-GM8136-SoC-platform.patch \
    file://0010-ARM-dts-add-Grain-Media-GM8136-SoC-and-TriVision-boa.patch \
    file://0011-dt-bindings-pinctrl-add-Grain-Media-GM8136-pin-contr.patch \
    file://0012-dt-bindings-phy-add-Grain-Media-GM8136-USB-PHY.patch \
    file://0013-dt-bindings-mfd-add-Grain-Media-GM8136-PMU.patch \
    file://0014-clk-add-Grain-Media-GM8136-PMU-clock-and-reset-drive.patch \
    file://0015-pinctrl-add-Grain-Media-GM8136-pin-controller-driver.patch \
    file://0016-phy-add-Grain-Media-GM8136-USB-PHY-driver.patch \
    file://0017-dt-bindings-net-ftgmac100-add-Grain-Media-GM8136-com.patch \
    file://0018-net-ftgmac100-enable-optional-MAC-clock.patch \
    file://0019-net-ftgmac100-reset-the-MAC-for-GM8136-RMII.patch \
    file://0020-dt-bindings-i2c-add-Faraday-FTIIC010.patch \
    file://0021-i2c-add-Faraday-FTIIC010-I2C-controller-driver.patch \
    file://0022-dt-bindings-rtc-add-Faraday-FTRTC011.patch \
    file://0023-rtc-add-Faraday-FTRTC011-RTC-driver.patch \
    file://0024-dt-bindings-spi-add-Faraday-FTSPI020.patch \
    file://0025-spi-add-Faraday-FTSPI020-controller-driver.patch \
    file://0026-dt-bindings-mmc-add-Faraday-FTSDC021.patch \
    file://0027-mmc-host-add-Faraday-FTSDC021-SDHCI-driver.patch \
    file://0028-dt-bindings-usb-fotg210-add-Grain-Media-GM8136-compa.patch \
    file://0029-usb-fotg210-add-Grain-Media-GM8136-support.patch \
    file://0030-dt-bindings-watchdog-faraday-ftwdt010-add-Grain-Medi.patch \
    file://0031-dt-bindings-gpio-faraday-ftgpio010-add-Grain-Media-G.patch \
    file://0032-dt-bindings-iio-adc-add-Grain-Media-GM8136-SAR-ADC.patch \
    file://0033-iio-adc-add-Grain-Media-GM8136-SAR-ADC-driver.patch \
    file://0034-dt-bindings-sound-add-Grain-Media-GM8136-ADDA308-cod.patch \
    file://0035-ASoC-codecs-add-Grain-Media-GM8136-ADDA308-driver.patch \
    file://0036-dt-bindings-sound-add-Faraday-FTSSP010-I2S-controlle.patch \
    file://0037-ASoC-faraday-add-FTSSP010-I2S-audio-driver.patch \
    file://0038-ARM-dts-gm8136-add-peripheral-nodes.patch \
    file://0039-ARM-configs-add-gm8136_defconfig.patch \
    file://0040-media-i2c-add-Sony-IMX222-IMX323-sensor-driver-and-G.patch \
    file://0041-media-platform-add-GM8136-ISP328-VCAP300-V4L2-camera.patch \
    file://0042-media-platform-add-GM8136-FTMCP280-V4L2-M2M-hardware.patch \
    file://0043-ARM-dts-gm8136-allow-writes-to-firmware-MTD-partitio.patch \
"
SRC_URI[sha256sum] = "59e4a4492710120c2bbbb4308a230137d40e5c3addfda656ef443153f02c5db6"

S = "${UNPACKDIR}/linux-${PV}"

COMPATIBLE_MACHINE = "trivision-gm8136"
INSANE_SKIP:${PN}-src += "buildpaths"

do_deploy:append() {
    dtb="${B}/arch/arm/boot/dts/grainmedia/trivision-camera.dtb"
    zimg_plain="${B}/${KERNEL_OUTPUT_DIR}/zImage"
    zimg_bundle="${B}/${KERNEL_OUTPUT_DIR}/zImage.initramfs"
    if [ ! -f "$dtb" ]; then
        bbfatal "Missing DTB ($dtb)"
    fi
    if [ -f "$zimg_bundle" ]; then
        sz=$(stat -c%s "$zimg_bundle")
        edh=$(${NM} "${B}/arch/arm/boot/compressed/vmlinux" | awk '$3=="_edata"{print $1}')
        ed=$(printf "%d" "0x${edh}")
        if [ "$sz" != "$ed" ]; then
            bbfatal "zImage.initramfs size ($sz) != _edata ($ed)"
        fi
        cat "$zimg_bundle" "$dtb" > "${DEPLOYDIR}/gm8136-zImage-dtb"
    fi
    if [ -f "$zimg_plain" ]; then
        cat "$zimg_plain" "$dtb" > "${DEPLOYDIR}/gm8136-zImage-dtb-flash"
    fi
}
