#pragma once
// The camera side of velocity-camera: which cameras there are, and a capture thread that opens one,
// streams it and hands the newest picture to the UI thread.
//
// Real cameras are V4L2 devices (/dev/video*) streamed through mmap'd buffers in YUYV (4:2:2), which we
// convert to RGBA ourselves. MJPEG is not used: the only JPEG decoder Velocity OS links is gdk-pixbuf's,
// which here goes through glycin (a sandboxed loader process per image) — far too slow for 30 pictures
// a second, and it rejects the Huffman-table-less frames UVC cameras send.
//
// VELOCITY_CAMERA_TEST=1 adds a synthetic camera (a moving picture with a clock) that produces YUYV
// frames and goes through exactly the same conversion, mirroring and hand-over as a real one, so
// everything can be tested without a webcam. Other values make it fail the way real cameras do:
//   busy (EBUSY), noaccess (EACCES), privacy (the portal's permission store says no);
// VELOCITY_CAMERA_TEST_UNPLUG=N unplugs it after N seconds (ENODEV, as a pulled USB cable).
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace cam {

struct Device {
    std::string path;   // /dev/video0, or "test:" for the synthetic camera
    std::string name;   // VIDIOC_QUERYCAP's card ("Integrated Camera")
    std::string bus;    // bus_info, to tell two identical cameras apart
    bool test() const { return path.rfind("test:", 0) == 0; }
};

// The cameras that can capture video, the test camera first when VELOCITY_CAMERA_TEST is set.
// Opens each /dev/video* briefly (QUERYCAP): call it when the set may have changed, not every frame.
std::vector<Device> listDevices();
bool testMode();
// What /dev/video* are there and who may open them (names, device numbers, modes, owners): it changes
// when a camera comes or goes or udev sets its permissions, not when someone merely opens one.
std::string deviceSignature();

enum class State {
    Off,          // nothing started
    Opening,      // the thread is opening the device
    Streaming,    // pictures are coming
    Busy,         // EBUSY: another program is streaming from it
    NoAccess,     // EACCES / EPERM on the device node
    PrivacyOff,   // System Settings ▸ Privacy & Security ▸ Camera says no for this app
    Unplugged,    // the device went away (ENODEV), before or while streaming
    Unsupported,  // no YUYV format, or not a capture device
    Stalled,      // streaming, but no picture for 5 seconds (comes back to Streaming if one arrives)
    Failed,       // anything else (detail() says what)
};

// One picture as the UI draws it: RGBA, opaque, rows bottom-up (as gfx::Renderer's textures want them),
// already mirrored when mirroring is on. The same pixels are saved as the photo.
struct Frame {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    uint64_t seq = 0;
};

class Capture {
public:
    Capture();
    ~Capture();
    Capture(const Capture&) = delete;
    Capture& operator=(const Capture&) = delete;

    // Readable when there is a new frame or a new state: watch it (App::watchFd) and call wake().
    int fd() const { return wakeFd_; }
    void wake();   // clears fd()

    void start(const Device& d);   // stops what was running first
    void stop();
    void setMirror(bool on) { mirror_ = on; }

    // The newest frame since the last call, swapped into `out` (its old buffer is reused). False if none.
    bool take(Frame& out);
    State state() const;
    std::string detail() const;     // strerror() text for Failed, the format for Streaming
    const Device& device() const { return dev_; }

private:
    void run(Device d);
    void runV4l2(const Device& d);
    void runTest(const Device& d);
    void setState(State s, const std::string& detail = "");
    void publish();   // work_ -> latest_, wakes the UI
    bool stopping() const { return stop_.load(); }
    bool sleepFor(int ms);   // false when asked to stop meanwhile

    int wakeFd_ = -1, stopFd_ = -1;
    std::thread thread_;
    std::atomic<bool> stop_{false}, mirror_{true};
    Device dev_;

    mutable std::mutex m_;
    State state_ = State::Off;
    std::string detail_;
    Frame latest_, work_;
    bool fresh_ = false;
    uint64_t seq_ = 0;
};

// YUYV (Y0 U Y1 V per two pixels, BT.601 limited range, as UVC cameras send it) to the Frame layout.
// `stride` is the source's bytes per line. Exposed for the test camera, which makes YUYV too.
void yuyvToFrame(const uint8_t* src, int w, int h, int stride, bool mirror, Frame& out);

} // namespace cam
