#!/bin/sh
# os/debian/build.sh's steps that run inside the Debian build environment (as its root):
#   inside.sh wlroots          wlroots 0.19's .deb (release tarball, checked) into /work/repo
#   inside.sh desktop VERSION  velocity-shell-desktop's .deb from /src (the checkout's files) into /work/repo
#   inside.sh iso NAME         the live ISO from /work/rootfs into /work/out/NAME
set -eu
export DEBIAN_FRONTEND=noninteractive
J="$(nproc)"
say() { printf '\033[1m[velocityos-debian]\033[0m %s\n' "$*"; }
mkdir -p /work/dl /work/build /work/repo /work/out

index() { (cd /work/repo && apt-ftparchive packages . > Packages); }

case "$1" in
wlroots)
    V=0.19.3
    SHA=5d02693175e5afd9af5f10e3e4976d6e9249dc39a90eb17d23fa5f54b125ccc5
    KEY=34FF9526CFEF0E97A340E2E40FDE7BE0E88F5E48   # Simon Ser, wlroots' release key
    URL="https://gitlab.freedesktop.org/wlroots/wlroots/-/releases/$V/downloads/wlroots-$V.tar.gz"
    T=/work/dl/wlroots-$V.tar.gz
    if [ ! -f "$T" ]; then
        say "downloading wlroots $V"
        curl -fL --progress-bar -o "$T.part" "$URL"
        curl -fsSL -o "$T.sig" "$URL.sig"
        mv "$T.part" "$T"
    fi
    echo "$SHA  $T" | sha256sum -c --quiet
    G="$(mktemp -d)"
    GNUPGHOME="$G" gpg -q --keyserver hkps://keys.openpgp.org --recv-keys "$KEY"
    GNUPGHOME="$G" gpg -q --status-fd 1 --verify "$T.sig" "$T" | grep -q "VALIDSIG $KEY" || { echo "bad signature: $T" >&2; exit 1; }
    rm -rf "$G"
    D=/work/build/wlroots0.19-$V
    rm -rf "$D" /work/build/wlroots0.19_*
    cp "$T" "/work/build/wlroots0.19_$V.orig.tar.gz"
    tar -xf "$T" -C /work/build
    mv "/work/build/wlroots-$V" "$D"
    cp -r /src/os/debian/pkg/wlroots0.19/debian "$D/"
    cd "$D"
    apt-get build-dep -y ./
    say "building wlroots0.19"
    dpkg-buildpackage -b -us -uc -j"$J"
    rm -f /work/repo/wlroots0.19_*.deb
    mv /work/build/wlroots0.19_*.deb /work/repo/
    apt-get install -y --reinstall /work/repo/wlroots0.19_*.deb
    index
    ;;
desktop)
    VER="$2"
    D=/work/build/velocity-shell-desktop-$VER
    rm -rf /work/build/velocity-shell-desktop*
    cp -a /src "$D"
    cp -r /src/os/debian/pkg/velocity-shell-desktop/debian "$D/"
    cat > "$D/debian/changelog" <<CL
velocity-shell-desktop ($VER) trixie; urgency=medium

  * Built from the Velocity OS checkout.

 -- Velocity OS <velocityos@users.noreply.github.com>  $(date -R)
CL
    cd "$D"
    apt-get install -y /work/repo/wlroots0.19_*.deb
    apt-get build-dep -y ./
    say "building velocity-shell-desktop $VER"
    dpkg-buildpackage -b -us -uc -j"$J"
    rm -f /work/repo/velocity-shell-desktop_*.deb
    mv /work/build/velocity-shell-desktop_*.deb /work/repo/
    rm -f /work/build/velocity-shell-desktop-dbgsym_* /work/build/*.buildinfo /work/build/*.changes
    index
    ;;
iso)
    NAME="$2"
    R=/work/rootfs
    T=/work/iso-tree
    rm -rf "$T"
    mkdir -p "$T/live" "$T/boot/grub"
    K="$(ls "$R"/boot/vmlinuz-* | sort -V | tail -1)"
    KV="${K##*/vmlinuz-}"
    install -m 644 "$K" "$T/live/vmlinuz"
    install -m 644 "$R/boot/initrd.img-$KV" "$T/live/initrd.img"
    say "squashing the live system"
    mksquashfs "$R" "$T/live/filesystem.squashfs" -noappend -comp zstd -Xcompression-level 15 -b 1M \
        -wildcards -e 'proc/*' 'sys/*' 'dev/*' 'run/*' 'tmp/*'
    du -sx --block-size=1 "$R" | cut -f1 > "$T/live/filesystem.size"
    install -m 644 /src/os/debian/grub.cfg "$T/boot/grub/grub.cfg"
    say "making the ISO (UEFI only)"
    # grub-mkrescue makes a medium for every GRUB platform installed: without grub-pc-bin, UEFI alone
    # (an environment bootstrapped before the edition went UEFI-only still has it)
    if dpkg -s grub-pc-bin >/dev/null 2>&1; then apt-get purge -y -q grub-pc-bin >/dev/null; fi
    rm -f "/work/out/$NAME"
    grub-mkrescue -o "/work/out/$NAME" "$T" -- -volid VELOCITYOS_DEB
    chmod 644 "/work/out/$NAME"
    ;;
*) echo "inside.sh: unknown step $1" >&2; exit 2 ;;
esac
