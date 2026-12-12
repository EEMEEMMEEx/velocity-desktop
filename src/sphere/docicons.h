#pragma once
// The glass-desktop icon set's files for kinds of document (data/appicons: "file pdf", "file audio"...),
// by content type: Files, the Dock's Downloads stack and anywhere else a file is shown.
#include <string>

namespace sphere {

// text, Markdown, HTML, code, scripts, JSON, PDF, music, films, pictures, fonts, packages, disc images,
// office documents; nullptr: none of its own
const char* docIcon(const std::string& type);
// docIcon, else "archive" for archives, "executable" for programs, else "file" (the blank page)
const char* fileIcon(const std::string& type);

} // namespace sphere
