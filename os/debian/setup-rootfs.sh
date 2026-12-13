#!/bin/sh
# Runs inside the Debian edition's live system as os/debian/build.sh makes it (after the packages and
# os/debian/rootfs are in): languages, the boot splash, services, and what velocityos-install needs later.
set -eu
export DEBIAN_FRONTEND=noninteractive

# English and Thai
sed -i 's/^# *\(en_US.UTF-8 UTF-8\)/\1/; s/^# *\(th_TH.UTF-8 UTF-8\)/\1/' /etc/locale.gen
grep -q '^en_US.UTF-8' /etc/locale.gen || echo 'en_US.UTF-8 UTF-8' >> /etc/locale.gen
grep -q '^th_TH.UTF-8' /etc/locale.gen || echo 'th_TH.UTF-8 UTF-8' >> /etc/locale.gen
locale-gen
update-locale LANG=en_US.UTF-8

# the system calls itself Velocity OS: our /etc/os-release in place of base-files' link (diverted, so
# an update of base-files leaves it alone)
if ! dpkg-divert --list /etc/os-release | grep -q velocityos; then
    cp /etc/os-release /tmp/os-release.velocityos
    rm -f /etc/os-release
    dpkg-divert --package velocityos --rename --divert /etc/os-release.debian --add /etc/os-release
    mv /tmp/os-release.velocityos /etc/os-release
fi

# keyboards: US and Thai (GNOME's input sources, which velocityos-session reads), the console US
cat > /etc/default/keyboard <<'KB'
XKBMODEL="pc105"
XKBLAYOUT="us,th"
XKBVARIANT=","
XKBOPTIONS=""
BACKSPACE="guess"
KB
install -d /etc/dconf/profile /etc/dconf/db/local.d
printf 'user-db:user\nsystem-db:local\n' > /etc/dconf/profile/user
printf "[org/gnome/desktop/input-sources]\nsources=[('xkb', 'us'), ('xkb', 'th')]\n" > /etc/dconf/db/local.d/00-velocityos-keyboard
dconf update

# the login screen, the network, Bluetooth, Energy Mode
systemctl enable greetd NetworkManager bluetooth power-profiles-daemon
systemctl set-default graphical.target
# (greetd's own VT: no login prompt there)
systemctl mask getty@tty1.service

# the boot loader package velocityos-install puts on the disk (UEFI only): the live system has only
# grub-efi-amd64-bin, so that installing it doesn't touch the computer it's tried on
install -d /opt/velocityos-pool
( cd /opt/velocityos-pool && apt-get download grub-efi-amd64 )

# the boot splash in the initramfs
plymouth-set-default-theme velocityos
update-initramfs -u -k all

# a machine id of its own for every boot (and every installed system)
: > /etc/machine-id
rm -f /var/lib/dbus/machine-id
apt-get clean
