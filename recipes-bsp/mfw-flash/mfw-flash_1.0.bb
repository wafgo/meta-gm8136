SUMMARY = "Safe MFW/MEF SPI-NOR firmware flasher for GM8136S"
LICENSE = "GPL-2.0-only"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/GPL-2.0-only;md5=801f80980d171dd6425610833a22dbe6"

SRC_URI = " \
    file://Makefile \
    file://mfw-flash.c \
"

S = "${UNPACKDIR}"

do_compile() {
    oe_runmake
}

do_install() {
    install -d ${D}${sbindir}
    install -m 0755 ${B}/mfw-flash ${D}${sbindir}/mfw-flash
}
