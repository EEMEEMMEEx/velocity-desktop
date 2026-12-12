// One-line text fields: the text, the caret and the selection, and the editing keys.
// App::textKey adds the clipboard (⌘A / ⌘C / ⌘X / ⌘V), App::textMenu the right-click menu and
// App::drawTextField the field itself.
#pragma once

#include "platform/wayland.h"

#include <string>

namespace sphere {

struct TextEdit {
    std::string text;
    size_t caret = 0, anchor = 0;   // byte offsets; the selection is between them

    void set(const std::string& t, size_t selFrom, size_t selTo);
    void clear() { text.clear(); caret = anchor = 0; }
    size_t a() const { return caret < anchor ? caret : anchor; }
    size_t b() const { return caret < anchor ? anchor : caret; }
    bool hasSelection() const { return caret != anchor; }
    std::string selection() const { return text.substr(a(), b() - a()); }
    void selectAll() { anchor = 0; caret = text.size(); }
    size_t prev(size_t i) const;   // the previous / next character's offset (UTF-8)
    size_t next(size_t i) const;
    void replace(const std::string& s);          // the selection (or nothing, at the caret) by s
    bool key(const platform::InputEvent& e);     // editing keys and typing; true if it was one
};

// text for a one-line field: line breaks and tabs become spaces, other control characters go
std::string oneLine(const std::string& s);
std::string utf8Of(uint32_t c);

} // namespace sphere
