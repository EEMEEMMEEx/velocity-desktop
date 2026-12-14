#pragma once
// Shared by the windows of Files (velocity-files): the browser, Quick Look and Get Info.
#include "sphere/app.h"
#include "sphere/prefs.h"

#include <cstdint>
#include <string>
#include <vector>

namespace finder {

const std::string kAppsPlace = "applications:";   // Applications: the installed apps, not a folder
const std::string kNetPlace = "network:";         // the Network: computers and their shares (network.h)
const std::string kComputerPlace = "computer:";   // This Computer: the disks, the shares connected and the Network

struct FileEntry {
    std::string name, path, type;   // type: content type ("image/png", "inode/directory")
    bool dir = false;
    uintmax_t size = 0;
    long long mtime = 0;
    int app = -1;   // Applications: index into apps::all()
    bool program = false;   // a Linux program (an ELF executable, not a library)
    bool exec = false;      // ... that may be run (its execute permission is set): opening it runs it
    std::string icon;       // This Computer: an icon of its own ("drive ssd", "network")
    long long avail = -1;   // ... a disk mounted: its free space (size: how big it is)
    bool link = false;      // an alias (a symbolic link): dir, type, size are the original's
    bool broken = false;    // ... whose original can't be found
    std::string target;     // ... where it points, as written in the link
};
FileEntry entryFor(const std::string& path);   // one file, read from disk
// e.path a symbolic link: sets link, target and broken (a broken one: not a folder, no size, its
// type inode/symlink); a link to a file without an extension gets the type of its original's name
void readLink(FileEntry& e);
std::string kindOf(const FileEntry& e);   // the Kind column: "Alias" for links, else the type's name
// where an alias's original is (absolute, the links on the way resolved); "" when it can't be found
std::string originalOf(const std::string& path);
// Looks inside files without a known type (no extension, "application/octet-stream" and the like) for
// an ELF program header; sets program / exec, and the type to application/x-executable.
void sniffProgram(FileEntry& e);

std::string dateOf(long long t);                 // "Today at 11:12", "Dec 3, 2026 at 16:03"
std::string longDate(long long t);               // "Thursday, December 10, 2026 at 11:12"
std::string humanBytes(uintmax_t b);             // "443.6 KB", "12 bytes", "Zero bytes"
// What a folder is called on screen: the well-known places in the user's language ("Documents",
// "Trash", "Applications"), anything else by its name on disk. Never use it as a path.
std::string placeName(const std::string& path);
// a plural pattern with more than the count: %1 is n, %2... the rest (mark the patterns with N_)
template <class... A>
std::string trnf(std::string_view one, std::string_view many, long long n, const A&... a) {
    return trf(n == 1 ? one : many, n, a...);
}
std::string lower(std::string s);
std::string utf8(uint32_t c);
std::string tilde(const std::string& path);      // $HOME -> ~
bool isText(const FileEntry& e);                 // plain text / source code Quick Look can show

using sphere::TextEdit;   // one-line text fields (sphere/textedit.h)

// A Files window: knows how to draw a file's icon (theme folders, app icons, picture thumbnails,
// the icon theme's document icons).
class FilesApp : public sphere::App {
public:
    FilesApp(int w, int h);

protected:
    // big: icon view / previews (pictures show themselves); thumbs = false: never a thumbnail
    void drawIcon(const FileEntry& e, const Rect& f, bool big, bool thumbs = true);   // aliases: with their arrow
    void drawIconOf(const FileEntry& e, const Rect& f, bool big, bool thumbs);       // ... the icon alone
    void drawExecIcon(const Rect& f, bool big);   // a program that may run (FileEntry::exec)
    // `s` broken into lines no wider than maxW: at spaces (and after '/'), else between letters
    // (Thai has no spaces between words), never before a Thai vowel or tone mark
    std::vector<std::string> wrapText(text::Font f, float size, const std::string& s, float maxW);
};

int runQuickLook(int argc, char** argv);   // velocity-files --quicklook [--follow] PATH...
int runInfo(int argc, char** argv);        // velocity-files --info PATH
int runSettings(int argc, char** argv);    // velocity-files --settings [PANE]: Files' own settings (prefs.cpp)
// Files' settings (sphere/prefs.h): newWindow, restoreWindows, searchScope, foldersOnTop, warnEmptyTrash,
// sidebar.<place>; every Files window follows them as they change
sphere::AppPrefs& filesPrefs();
int runPortal(int argc, char** argv);      // velocity-files --portal: the xdg-desktop-portal FileChooser backend

} // namespace finder
