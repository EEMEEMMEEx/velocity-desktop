// Tests only: a window that opens one of the toolkit's dialogs (sphere/dialog.cpp), for headless screenshots.
//   velocity-dialog-demo progress|busy|text|problem|password [--screenshot OUT.png]
#include "sphere/app.h"

using namespace sphere;

namespace {

class DialogDemo : public App {
public:
    DialogDemo() : App(*findApp("files"), 640, 420) {}
    void build(ui::Node& root, bool) override {
        auto& L = layout();
        root.column().pad(24, 60).gap(8);
        root.add(L.label("Dialog demo", text::Bold, 20, kInk));
        root.add(L.label(last_.empty() ? "Nothing answered yet" : "Answer: " + last_, text::Regular, 13, fg(0.6f)));
    }
    void started(const std::vector<std::string>& args) override {
        std::string what = args.empty() ? "text" : args[0];
        if (what == "progress") {
            showProgress("Copying 12 items to “Backup”", "photo-0042.jpg — 1.2 GB of 2.9 GB", 0.42f, [] {});
        } else if (what == "busy") {
            showProgress("Connecting to “nas.local”…", "smb://nas.local/share");
        } else {
            TextQuestion q;
            q.title = what == "password" ? "Unlock “Data”" : "New Folder";
            q.message = what == "password" ? "Enter the passphrase to unlock this encrypted volume."
                                           : "The name of the folder to make in “Documents”.";
            q.ok = what == "password" ? "Unlock" : "Create";
            q.secure = what == "password";
            q.initial = what == "password" ? "secret" : what == "problem" ? "a/b" : "untitled folder";
            if (what == "password") q.error = "The passphrase is wrong.";
            q.check = [](const std::string& n) {
                return n.find('/') != std::string::npos ? std::string("A name can't contain “/”.") : std::string();
            };
            q.done = [this](const std::string& t) { last_ = t; redraw(); };
            q.cancelled = [this] { last_ = "(cancelled)"; redraw(); };
            askText(std::move(q));
        }
    }
private:
    std::string last_;
};

} // namespace

int main(int argc, char** argv) {
    DialogDemo app;
    return app.run(argc, argv);
}
