#!/usr/bin/env bash
# Builds Velocity OS, an Arch Linux based live / install ISO with the Velocity OS desktop, on any Linux
# (no Arch host needed): an Arch bootstrap tree is downloaded once and everything Arch-specific
# (pacman, makepkg, mkarchiso) runs inside it, in a chroot.
#
#   sudo os/build.sh            # all of it: bootstrap, package, iso
#   sudo os/build.sh bootstrap  # the Arch build environment only (WORK/root)
#   sudo os/build.sh package    # the packages in os/pkg (wlroots0.19, velocity-shell-desktop) into the local repo
#   sudo os/build.sh iso        # the ISO from os/archiso (needs the package)
#   sudo os/build.sh shell      # a shell in the build environment
#   sudo os/build.sh clean      # unmount and delete WORK (the downloads are kept)
#
# WORK (default /var/lib/velocityos-build) holds the build environment, the package repo and mkarchiso's
# work tree; the ISO goes to os/out/, owned by whoever owns this checkout.
# Needs root (mounts and chroot), curl, zstd, tar and gpg; about 15 GB free in WORK.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-/var/lib/velocityos-build}"
MIRROR="${MIRROR:-https://geo.mirror.pkgbuild.com}"
CH="$WORK/root"                      # the Arch build environment
OUT="$ROOT/os/out"
OWNER="$(stat -c %u:%g "$ROOT")"     # the ISO and the logs are handed to the checkout's owner

say() { printf '\033[1m[velocityos-os]\033[0m %s\n' "$*"; }
die() { printf '\033[1;31m[velocityos-os]\033[0m %s\n' "$*" >&2; exit 1; }
[ "$(id -u)" = 0 ] || die "run as root (it mounts and chroots)"

# ------------------------------------------------------------------ mounts
# The chroot gets /proc, /sys, /dev and the host's DNS; the checkout is bind-mounted read-only at /src.
mounted() { mountpoint -q "$1"; }
mount_all() {
    mkdir -p "$CH/src" "$CH/work"
    mounted "$CH" || mount --bind "$CH" "$CH"   # pacman wants / to be a mount point
    mounted "$CH/proc" || mount -t proc proc "$CH/proc"
    # fresh sysfs / devtmpfs, as arch-chroot does: unmounting an rbind of the host's would propagate
    mounted "$CH/sys" || mount -t sysfs -o ro,nosuid,nodev,noexec sys "$CH/sys"
    mounted "$CH/dev" || mount -t devtmpfs -o mode=0755,nosuid udev "$CH/dev"
    mkdir -p "$CH/dev/pts" "$CH/dev/shm"
    mounted "$CH/dev/pts" || mount -t devpts -o mode=0620,gid=5,nosuid,noexec devpts "$CH/dev/pts"
    mounted "$CH/dev/shm" || mount -t tmpfs -o mode=1777,nosuid,nodev shm "$CH/dev/shm"
    mounted "$CH/run" || mount -t tmpfs tmpfs "$CH/run"
    mounted "$CH/tmp" || mount -t tmpfs -o size=8G tmpfs "$CH/tmp"
    mounted "$CH/src" || { mount --bind "$ROOT" "$CH/src"; mount -o remount,bind,ro "$CH/src"; }
    mounted "$CH/work" || mount --bind "$WORK/data" "$CH/work"
    cp -L /etc/resolv.conf "$CH/etc/resolv.conf"
}
umount_all() {
    [ -d "$CH" ] || return 0
    for m in work src tmp run dev/shm dev/pts dev sys proc; do
        if mounted "$CH/$m"; then umount "$CH/$m" 2>/dev/null || umount -l "$CH/$m"; fi
    done
    if mounted "$CH"; then umount "$CH" 2>/dev/null || umount -l "$CH"; fi
}
# rm -rf only when nothing is mounted below: it would go through into /dev or the checkout
safe_rm() {
    local d="$1"
    if grep -q " $d[/ ]" /proc/self/mounts || grep -q " $d$" /proc/self/mounts; then
        die "still mounted under $d: not deleting it"
    fi
    rm -rf --one-file-system "$d"
}
inch() { chroot "$CH" /usr/bin/env -i HOME=/root TERM="${TERM:-xterm}" PATH=/usr/local/sbin:/usr/local/bin:/usr/bin LANG=C.UTF-8 "$@"; }

# ------------------------------------------------------------------ bootstrap
bootstrap() {
    mkdir -p "$WORK/dl" "$WORK/data"
    if [ ! -x "$CH/usr/bin/pacman" ]; then
        local ver tar
        ver="$(curl -fsS "$MIRROR/iso/latest/" | grep -oE 'archlinux-bootstrap-[0-9.]+-x86_64\.tar\.zst' | head -1)"
        [ -n "$ver" ] || die "can't find the bootstrap tarball on $MIRROR"
        tar="$WORK/dl/$ver"
        if [ ! -f "$tar" ]; then
            say "downloading $ver"
            curl -fL --progress-bar -o "$tar.part" "$MIRROR/iso/latest/$ver"
            curl -fsS -o "$tar.sig" "$MIRROR/iso/latest/$ver.sig"
            mv "$tar.part" "$tar"
        fi
        # the release is signed by an Arch Linux master-key-certified release key (Web Key Directory)
        say "checking its signature"
        local gh; gh="$(mktemp -d)"
        GNUPGHOME="$gh" gpg -q --auto-key-locate clear,wkd --locate-keys pierre@archlinux.org >/dev/null 2>&1 ||
            die "can't fetch the Arch release key (pierre@archlinux.org) to check the download"
        # (and by that key: Pierre Schmitz's, as archlinux.org/download lists it)
        GNUPGHOME="$gh" gpg --status-fd 1 --verify "$tar.sig" "$tar" 2>"$WORK/dl/verify.log" |
            grep -q '^\[GNUPG:\] VALIDSIG 3E80CA1A8B89F69CBA57D98A76A5EF9054449A5C ' ||
            { cat "$WORK/dl/verify.log" >&2; rm -rf "$gh"; die "bad signature: $tar"; }
        rm -rf "$gh"
        say "unpacking into $CH"
        umount_all
        safe_rm "$CH"
        mkdir -p "$CH"
        tar -xf "$tar" --zstd -C "$CH" --strip-components=1 --numeric-owner
    fi
    mount_all
    if [ ! -f "$CH/etc/pacman.d/.velocityos-ready" ]; then
        say "setting up pacman in the build environment"
        echo "Server = $MIRROR/\$repo/os/\$arch" > "$CH/etc/pacman.d/mirrorlist"
        sed -i 's/^#\?ParallelDownloads.*/ParallelDownloads = 8/; s/^CheckSpace/#CheckSpace/' "$CH/etc/pacman.conf"
        inch pacman-key --init
        inch pacman-key --populate archlinux
        inch pacman -Syu --noconfirm --needed archiso base-devel git cmake ninja
        # makepkg refuses root: packages are built by an unprivileged account
        inch useradd -m builder 2>/dev/null || true
        echo 'builder ALL=(ALL) NOPASSWD: /usr/bin/pacman' > "$CH/etc/sudoers.d/builder"
        touch "$CH/etc/pacman.d/.velocityos-ready"
    fi
}

# ------------------------------------------------------------------ package
# os/pkg/<name>/PKGBUILD, in this order (each is installed in the build environment, for the next)
PACKAGES=(wlroots0.19 velocity-shell-desktop)
build_pkg() {
    local name="$1"
    say "building the $name package"
    rm -rf "$CH/home/builder/pkg"
    cp -r "$ROOT/os/pkg/$name" "$CH/home/builder/pkg"
    inch chown -R builder:builder /home/builder/pkg
    # release keys the PKGBUILD names (validpgpkeys), from the keyservers
    local keys; keys="$(sed -n "s/^validpgpkeys=(\(.*\)).*/\1/p" "$ROOT/os/pkg/$name/PKGBUILD" | tr -d "'\"")"
    if [ -n "$keys" ]; then
        inch su builder -c "gpg -q --keyserver hkps://keys.openpgp.org --recv-keys $keys" ||
            die "can't fetch the release key(s) $keys for $name"
    fi
    # the sources of velocity-shell-desktop are this checkout (/src); dependencies come from Arch's repos
    inch su builder -c 'cd ~/pkg && VELOCITYOS_SRC=/src makepkg --syncdeps --noconfirm --cleanbuild --force' \
        2>&1 | tee "$WORK/data/package-$name.log"
    [ "${PIPESTATUS[0]}" = 0 ] || die "$name failed to build (log: $WORK/data/package-$name.log)"
    mkdir -p "$WORK/data/repo"
    find "$WORK/data/repo" -maxdepth 1 -name "$name-[0-9]*.pkg.tar.zst" -delete
    cp "$CH"/home/builder/pkg/"$name"-[0-9]*.pkg.tar.zst "$WORK/data/repo/"
    inch sh -c "pacman -U --noconfirm /work/repo/$name-[0-9]*.pkg.tar.zst" >/dev/null
}
package() {
    bootstrap
    for p in "${PACKAGES[@]}"; do build_pkg "$p"; done
    inch sh -c 'cd /work/repo && rm -f velocityos.db* velocityos.files* && repo-add -q velocityos.db.tar.gz *.pkg.tar.zst'
    say "packages: $(cd "$WORK/data/repo" && echo *.pkg.tar.zst)"
}

# ------------------------------------------------------------------ iso
iso() {
    bootstrap
    ls "$WORK/data/repo"/velocity-shell-desktop-*.pkg.tar.zst >/dev/null 2>&1 || package
    say "building the ISO"
    safe_rm "$WORK/data/profile"; safe_rm "$WORK/data/iso-work"
    cp -r "$ROOT/os/archiso" "$WORK/data/profile"
    local A="$WORK/data/profile/airootfs"
    # the local repo: for building, and on the medium (/opt/velocityos-repo) for installing to a disk
    sed "s|@REPO@|file:///opt/velocityos-repo|" "$WORK/data/profile/pacman.conf" > "$A/etc/pacman.conf"
    sed -i 's|@REPO@|file:///work/repo|' "$WORK/data/profile/pacman.conf"
    mkdir -p "$A/opt/velocityos-repo" "$A/etc/velocityos"
    cp -a "$WORK/data/repo/." "$A/opt/velocityos-repo/"
    # the login screen's settings, as scripts/install.sh --greeter installs them
    install -m 644 "$ROOT/session/greetd/greeter.conf" "$A/etc/velocityos/greeter.conf"
    inch mkarchiso -v -r -w /work/iso-work -o /work/iso /work/profile 2>&1 | tee "$WORK/data/iso.log"
    [ "${PIPESTATUS[0]}" = 0 ] || die "mkarchiso failed (log: $WORK/data/iso.log)"
    mkdir -p "$OUT"
    local iso; iso="$(ls -t "$WORK/data/iso"/*.iso | head -1)"
    mv "$iso" "$OUT/"
    cp "$WORK/data"/*.log "$OUT/" 2>/dev/null || true
    chown -R "$OWNER" "$OUT"
    say "done: $OUT/$(basename "$iso")"
}

trap umount_all EXIT
case "${1:-all}" in
bootstrap) bootstrap ;;
package) package ;;
iso) iso ;;
all) package; iso ;;
shell) bootstrap; inch bash -l ;;
clean) umount_all; trap - EXIT; safe_rm "$CH"; safe_rm "$WORK/data"; say "cleaned (downloads kept in $WORK/dl)" ;;
*) die "unknown step: $1 (bootstrap, package, iso, all, shell, clean)" ;;
esac
