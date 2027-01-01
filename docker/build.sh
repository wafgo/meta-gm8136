#!/bin/bash
set -euo pipefail

LAYER_DIR="$(cd "$(dirname "$0")/.." && pwd)"
WORK_DIR="${WORK_DIR:-$LAYER_DIR/../yocto}"
IMAGE_TAG="gm8136-yocto-wrynose"

mkdir -p "$WORK_DIR"

[ -d "$WORK_DIR/openembedded-core" ] || \
    git clone --depth 1 -b wrynose https://git.openembedded.org/openembedded-core "$WORK_DIR/openembedded-core"
[ -d "$WORK_DIR/meta-yocto" ] || \
    git clone --depth 1 -b wrynose https://git.yoctoproject.org/meta-yocto "$WORK_DIR/meta-yocto"
[ -d "$WORK_DIR/bitbake" ] || \
    git clone --depth 1 -b 2.18 https://git.openembedded.org/bitbake "$WORK_DIR/bitbake"

docker build \
    --build-arg UID="$(id -u)" \
    --build-arg GID="$(id -g)" \
    -t "$IMAGE_TAG" \
    "$LAYER_DIR/docker"

docker run --rm \
    -v "$WORK_DIR:/work:z" \
    -v "$LAYER_DIR:/meta-gm8136:ro,z" \
    "$IMAGE_TAG" \
    bash -c '
set -eo pipefail
cd /work
export TEMPLATECONF=/work/openembedded-core/meta/conf/templates/default
source /work/openembedded-core/oe-init-build-env /work/build /work/bitbake

cat > conf/bblayers.conf <<EOF
POKY_BBLAYERS_CONF_VERSION = "2"
BBPATH = "\${TOPDIR}"
BBFILES ?= ""
BBLAYERS ?= " \
  /work/openembedded-core/meta \
  /work/meta-yocto/meta-poky \
  /meta-gm8136 \
"
EOF

cat > conf/local.conf <<EOF
MACHINE = "trivision-gm8136"
DISTRO = "poky"
TCLIBC = "musl"
DL_DIR = "/work/downloads"
SSTATE_DIR = "/work/sstate-cache"
BB_HASHSERVE_DB_DIR = "\${SSTATE_DIR}"
DISTRO_FEATURES:remove = "x11 wayland opengl vulkan ptest bluetooth nfc 3g pcmcia"
PACKAGE_CLASSES = "package_ipk"
EXTRA_IMAGE_FEATURES = ""
USER_CLASSES = ""
PATCHRESOLVE = "noop"
CONF_VERSION = "2"
EOF

bitbake trivision-image-cam
ls -lh tmp/deploy/images/trivision-gm8136/gm8136-zImage-dtb \
       tmp/deploy/images/trivision-gm8136/gm8136-zImage-dtb-flash \
       tmp/deploy/images/trivision-gm8136/trivision-image-rootfs-trivision-gm8136.squashfs-xz \
       tmp/deploy/images/trivision-gm8136/trivision-image-rootfs-trivision-gm8136.gm8136-mef \
       tmp/deploy/images/trivision-gm8136/trivision-image-rootfs-trivision-gm8136.gm8136-mfw
'
