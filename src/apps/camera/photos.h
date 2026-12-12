#pragma once
// Where velocity-camera keeps its photos and how it writes them: PNG files in the user's Pictures
// folder (XDG user dirs), in a "Camera" folder of their own, written on a thread of their own so the
// preview never stops while a photo is compressed.
#include "capture.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace photos {

// <Pictures>/Camera: XDG_PICTURES_DIR from user-dirs.dirs (~/Pictures without one). Not created here.
std::string folder();
// The photos already in folder() (PNG / JPEG), newest first.
std::vector<std::string> list();
// A new file name in folder() for a photo taken now ("Photo 2026-12-11 at 14.03.22.png"): not on disk,
// nor one of `pending` (photos queued but not written yet: two in the same second).
std::string newPath(const std::vector<std::string>& pending);
// The frame (bottom-up RGBA) as an RGB PNG; written to "<path>.part" and renamed, so a half-written
// file never shows up in the folder.
bool savePng(const cam::Frame& f, const std::string& path, std::string& error);
// Into the Trash (freedesktop trash, through GIO).
bool trash(const std::string& path, std::string& error);

// Saves photos in order on one background thread. done() reports finished ones; fd() is readable
// when there are some. Waits for the last photo when destroyed (quitting never loses one).
class Saver {
public:
    Saver();
    ~Saver();
    int fd() const { return fd_; }
    void save(cam::Frame f, std::string path);
    struct Done {
        std::string path, error;
        bool ok = false;
    };
    std::vector<Done> done();   // also clears fd()
    bool busy();

private:
    void run();
    int fd_ = -1;
    std::mutex m_;
    std::condition_variable cv_;
    std::deque<std::pair<cam::Frame, std::string>> queue_;
    std::vector<Done> done_;
    bool quit_ = false, working_ = false;
    std::thread thread_;
};

} // namespace photos
