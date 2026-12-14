#pragma once
// Which programs are using a file or anything in a folder: what Files asks before it changes them.
// Read from /proc (the user's own processes: others' can't be seen) and LibreOffice's lock files.
#include <string>
#include <vector>
#include <sys/types.h>

namespace files {

struct Use {
    enum How { Open, WorkingIn, Running, Locked };
    How how = Open;
    pid_t pid = 0;           // 0: known from a lock file only
    std::string program;     // as the user knows it: "Text Editor", "Terminal (less)", "python3"
    std::string item;        // the path asked about
    std::string file;        // what is used: item itself, or something in it
};

// Who uses `paths` (a folder: anything in it), but not this process or `except`. Takes a few
// tens of milliseconds: it reads every process's open files.
std::vector<Use> whoUses(const std::vector<std::string>& paths, const std::vector<pid_t>& except = {});

} // namespace files
