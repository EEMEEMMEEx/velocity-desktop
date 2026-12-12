#pragma once
// The clipboard's history (Super+V): the shell watches the seat's clipboard through
// wlr-data-control (velocity-compositor, labwc, sway...) and keeps what was copied, text and pictures,
// in memory only: nothing is written to the disk but the pictures' thumbnails, in the runtime folder
// (tmpfs, the user's alone), gone at logout. What password managers mark as secret
// (x-kde-passwordManagerHint) is never kept. When the app that owned the clipboard quits, the
// clipboard keeps what it held (the shell offers it again).
#include <wayland-client.h>

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct zwlr_data_control_manager_v1;
struct zwlr_data_control_device_v1;
struct zwlr_data_control_offer_v1;
struct zwlr_data_control_source_v1;

namespace shell {

class ClipHistory {
public:
    struct Item {
        uint64_t id = 0;
        bool image = false;
        std::string text;                         // text, or the picture's file (thumbnails, the panel)
        std::shared_ptr<std::vector<unsigned char>> png;
        int w = 0, h = 0;                         // the picture's size
        double time = 0;                          // when it was copied (steady seconds)
    };

    ~ClipHistory();
    // binds wlr-data-control on the shell's connection; false: the compositor has none
    bool start(wl_display* dpy);
    bool available() const { return mgr_ && device_; }

    // what was read since the last call went into items(); true: the list changed
    bool poll();
    const std::deque<Item>& items() const { return items_; }

    void copy(uint64_t id);   // onto the clipboard again (and to the top)
    void copyText(const std::string& s);
    void copyPng(std::shared_ptr<std::vector<unsigned char>> png);
    void remove(uint64_t id);
    void clear();             // the history, and the clipboard

    // (wayland callbacks)
    void onDataOffer(zwlr_data_control_offer_v1* o);
    void onOfferMime(zwlr_data_control_offer_v1* o, const char* mime);
    void onSelection(zwlr_data_control_offer_v1* o);
    void onPrimary(zwlr_data_control_offer_v1* o);
    void onFinished();
    void onSend(zwlr_data_control_source_v1* s, const char* mime, int fd);
    void onCancelled(zwlr_data_control_source_v1* s);
    void onGlobal(wl_registry* r, uint32_t name, const char* iface, uint32_t version);

private:
    struct Offer { zwlr_data_control_offer_v1* o; std::vector<std::string> mimes; };
    struct Source { zwlr_data_control_source_v1* s; bool image; std::string text; std::shared_ptr<std::vector<unsigned char>> png; };
    struct Read { bool image; std::string text; std::shared_ptr<std::vector<unsigned char>> png; };

    void offerItem(const Item& it);
    void add(Read r);
    std::string thumbDir();

    wl_display* dpy_ = nullptr;
    wl_registry* reg_ = nullptr;
    wl_seat* seat_ = nullptr;
    zwlr_data_control_manager_v1* mgr_ = nullptr;
    zwlr_data_control_device_v1* device_ = nullptr;
    std::vector<Offer> offers_;
    std::vector<Source> sources_;
    std::deque<Item> items_;
    uint64_t nextId_ = 1;
    bool selfSet_ = false;      // the next selection is ours (we just set it): nothing to read
    bool heldIsTop_ = false;    // the clipboard holds items_.front() (so it can be offered again)
    double emptySince_ = -1;    // since when nobody holds the clipboard
    struct Inbox { std::mutex m; std::vector<Read> reads; };
    std::shared_ptr<Inbox> inbox_ = std::make_shared<Inbox>();   // (read threads -> poll; outlives us)
};

} // namespace shell
