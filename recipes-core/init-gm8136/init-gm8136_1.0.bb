SUMMARY = "Minimal init script and DHCP handler for TriVision GM8136S"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

SRC_URI = " \
    file://init \
    file://udhcpc.script \
"

S = "${UNPACKDIR}"

do_install() {
    install -d ${D}${sysconfdir} ${D}/mnt/sd ${D}/home/root ${D}/tmp ${D}/run
    install -m 0755 ${S}/init ${D}/init
    install -m 0755 ${S}/udhcpc.script ${D}${sysconfdir}/udhcpc.script
    ln -sf /tmp/resolv.conf ${D}${sysconfdir}/resolv.conf
}

FILES:${PN} = "/init /mnt/sd /home/root /tmp /run ${sysconfdir}/udhcpc.script ${sysconfdir}/resolv.conf"
RDEPENDS:${PN} = "busybox"
