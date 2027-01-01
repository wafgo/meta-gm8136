SUMMARY = "Camera daemon for TriVision GM8136S"
DESCRIPTION = "Lightweight RTSP (H.264/MJPEG + PCMU), HTTP dashboard, NDCP discovery, night-vision and SD AVI recorder for GM8136S."
LICENSE = "GPL-2.0-only"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/GPL-2.0-only;md5=801f80980d171dd6425610833a22dbe6"

SRC_URI = " \
    file://Makefile \
    file://sys.h \
    file://main.c \
    file://hw.h \
    file://hw.c \
    file://jpeg_enc.h \
    file://jpeg_enc.c \
    file://rec.h \
    file://rec.c \
    file://rtsp.h \
    file://rtsp.c \
    file://http_ndcp.h \
    file://http_ndcp.c \
"

S = "${UNPACKDIR}"

do_compile() {
    ${CC} -march=armv5te -msoft-float -O3 -Wall -Wextra -Wno-unused-function \
        -nostdlib -static -fno-builtin -fno-stack-protector -Wno-comment \
        -o trivision-camd \
        main.c jpeg_enc.c hw.c rec.c rtsp.c http_ndcp.c
}

do_install() {
    install -d ${D}${bindir}
    install -m 0755 ${B}/trivision-camd ${D}${bindir}/trivision-camd
}

INSANE_SKIP:${PN} = "ldflags already-stripped"
