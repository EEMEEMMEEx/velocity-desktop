#pragma once
#include <string>

namespace sysinfo {
std::string cpuModel();
std::string memoryTotal();
std::string kernel();
std::string hostname();
std::string username();
std::string homeDir();
int batteryPercent();            // -1 when there is no battery
bool batteryCharging();          // charging, full, or the charger is plugged in (externalPower)
int externalPower();             // a charger (mains, USB-C) is connected: 1 / 0, -1 when there is none to ask
// the kernel's power_supply events (a charger plugged in or out, the battery's state): true when one
// came since the last call. Cheap (a netlink socket, read without waiting): call it every tick.
bool powerEvent();
// the distribution's family from /etc/os-release: "ubuntu", "arch", ... (its ID, or the first of
// ID_LIKE we know for a derivative such as Pop!_OS or EndeavourOS); VELOCITY_DISTRO overrides
std::string distroFamily();
// Velocity OS itself (os-release ID=velocityos: the Arch-based full OS); false for Velocity Shell
// Desktop on another distribution. VELOCITY_DISTRO=velocityos fakes it.
bool isVelocityOS();
std::string runCommand(const std::string& cwd, const std::string& cmd, int timeoutSec = 3);
}
