#pragma once
// greetd's IPC (https://git.sr.ht/~kennylevinsen/greetd, greetd-ipc(7)): JSON messages over the Unix
// socket in $GREETD_SOCK, each one a 32-bit length in native byte order and then the JSON. Every
// request gets exactly one reply, in order:
//   create_session {username}              -> auth_message | success | error
//   post_auth_message_response {response?} -> auth_message | success | error
//   start_session {cmd, env}               -> success | error   (the session starts when we exit)
//   cancel_session                         -> success | error
#include <deque>
#include <string>
#include <vector>

namespace greeter {

struct Reply {
    std::string type;          // "success", "error", "auth_message"
    std::string errorType;     // error: "auth_error" (wrong password) or "error"
    std::string description;   // error: what went wrong
    std::string authType;      // auth_message: "visible", "secret", "info", "error"
    std::string authMessage;   // auth_message: PAM's prompt or message ("Password: ")
};

// What a request was, so its reply can be read in context.
enum class Req { Create, Respond, Start, Cancel };

class Greetd {
public:
    ~Greetd();
    bool connect(const std::string& path);
    bool connected() const { return fd_ >= 0; }
    int fd() const { return fd_; }

    bool createSession(const std::string& user);
    bool respond(const std::string* response);   // null: no response (after info / error messages)
    bool startSession(const std::vector<std::string>& cmd, const std::vector<std::string>& env);
    bool cancelSession();

    // Reads what has arrived (call when fd() is readable): the complete replies, each with the
    // request it answers. False when greetd closed the connection.
    bool read(std::vector<std::pair<Req, Reply>>& out);
    size_t pending() const { return sent_.size(); }

private:
    bool send(Req kind, const std::string& json);
    int fd_ = -1;
    std::string in_;
    std::deque<Req> sent_;
};

// JSON helpers (enough for greetd's flat objects)
std::string jsonQuote(const std::string& s);
bool parseReply(const std::string& json, Reply& r);

} // namespace greeter
