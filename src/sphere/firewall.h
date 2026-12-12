#pragma once
// The firewall: ufw, through two small root helpers that pkexec runs (session/velocity-firewall-status
// reads the rules, without a password for the person at the computer; session/velocity-firewall changes
// them, after polkit asks for an administrator). System Settings ▸ Firewall manages it, and the shell
// asks "Allow … to accept incoming network connections?" when an app starts listening on a port the
// rules keep closed.
//
// ufw filters by port and address, not by program: allowing an app opens its port for whatever listens
// there. The app is remembered with the answer (sphere::perms, kind "firewall") so it isn't asked again.
//
// Tests: VELOCITY_FAKE_FIREWALL=DIR keeps a made-up ufw in DIR/firewall (the status helper's format);
// nothing real is read or changed. The listening sockets are always the real ones (/proc/net).
#include <cstdint>
#include <sys/types.h>
#include <functional>
#include <string>
#include <vector>

namespace sphere::fw {

using Done = std::function<void(bool ok, const std::string& error)>;

struct Rule {
    std::string action;               // allow | deny | reject | limit
    std::vector<std::string> words;   // after the action, as `ufw show added` lists it
    std::string comment;              // the name it was given ("Python", "SSH")
    int port = 0, portTo = 0;         // a plain port rule: the port (and the end of a range); 0 otherwise
    std::string proto;                // tcp | udp | "" (both)
    bool v6only = false;
    std::string text() const;         // "8080/tcp", "from 192.168.1.0/24 to any port 22"
    bool simple() const { return port > 0; }
    bool removable() const;           // every word is one the helper takes back
};

struct State {
    bool read = false;                // refresh() has finished once
    bool installed = false;           // ufw is there
    bool enabled = false;
    std::string incoming = "deny";    // the default for incoming connections: allow | deny | reject
    bool rulesKnown = false;          // the rules could be read (no password needed for that)
    std::vector<Rule> rules;
    std::string error;
};

const State& state();
bool fake();
// Reads the state again in the background; done runs on the main loop (GLib) once it is in.
// Without interactive, the rules are read only when polkit lets them be read without a password.
void refresh(std::function<void()> done = {}, bool interactive = false);
// only what anyone can read (on / off, the default for incoming), at once; the rules stay as they were
void refreshQuick();
// whether the helpers' polkit actions are installed (scripts/install.sh): reading needs no password
bool policyInstalled();

void setEnabled(bool on, Done done);
void setIncoming(const std::string& policy, Done done);                 // allow | deny | reject
// PORT[:PORT][/tcp|/udp] ("8080/tcp"); name goes into the rule's comment
void add(const std::string& action, const std::string& port, const std::string& name, Done done);
void remove(const Rule& r, Done done);

// a connection to `port` would get in: the firewall is off, lets everything in, or a rule allows it
bool allows(int port, const std::string& proto);
// the rule that decides `port`, if any (allow / deny ...)
const Rule* ruleFor(int port, const std::string& proto);

// ---- what listens: TCP sockets in LISTEN and bound UDP sockets, from /proc/net/{tcp,tcp6,udp,udp6}
struct Listener {
    int port = 0;
    std::string proto;                // tcp | udp
    std::string addr;                 // "0.0.0.0", "::", "192.168.1.5"
    bool loopback = false;            // 127.0.0.0/8 or ::1: never reachable from outside
    uint64_t inode = 0;
    uid_t uid = 0;
    // filled in by owners(): the process, when it is this user's (other users' and the system's
    // processes can't be looked into)
    int pid = -1;
    std::string exe, comm, cmdline, appId;   // appId: from its systemd scope (app-…-<id>-….scope), or ""
};
std::vector<Listener> listeners(bool tcp = true, bool udp = false);
void owners(std::vector<Listener>& ls);   // finds each socket's process (only the ones not found yet)
// "ssh" for 22/tcp, from /etc/services ("" when unknown)
std::string serviceName(int port, const std::string& proto);

} // namespace sphere::fw
