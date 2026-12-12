#pragma once
// The people who can log in: accounts in the user-ID range of /etc/login.defs (UID_MIN..UID_MAX,
// 1000..60000 by default) whose shell is a real one (not nologin / false), sorted by name.
#include <set>
#include <string>
#include <vector>

namespace greeter {

struct User {
    std::string name;      // login name
    std::string real;      // the full name (GECOS), else the login name
    std::string avatar;    // picture file the greeter can read, "" = initials
    unsigned uid = 0;
};

std::vector<User> loadUsers(const std::set<std::string>& hidden);
// "Ari Zkami" -> "AZ", "arizkami" -> "A"
std::string initials(const std::string& name);

} // namespace greeter
