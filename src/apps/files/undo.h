#pragma once
// Undo and Redo in Files: what was done to files (rename, new folder, Move to Trash, Put Back, moves and
// copies), kept in $XDG_RUNTIME_DIR, so every Files window undoes the latest, whichever window did it,
// until you log out.
#include <string>
#include <vector>

namespace files::undo {

// One thing done, as its items {a, b, c}:
//   rename:    a = the old path, b = the new
//   newfolder: b = the folder; c = where it is in the Trash while undone ("" if it was removed empty)
//   trash:     b = the item where it was; c = where it is in the Trash (while done)
//   putback:   b = the item where it is put back; c = where it is in the Trash (while undone)
//   move:      a = where it was, b = where it went
//   copy:      a = the original, b = the copy; c = where the copy is in the Trash (while undone)
//   duplicate, alias: as copy (alias: b = the link made)
// replaced: what a copy or move replaced {a = the path, c = where it is in the Trash (while done)}
struct Item { std::string a, b, c; };
struct Step {
    std::string kind;   // rename, newfolder, trash, putback, move, copy, duplicate
    std::vector<Item> items, replaced;
};

void push(const Step& s);   // done just now (Redo is forgotten)
// the step Undo (or Redo) would take; false if none
bool peek(bool redo, Step& s);
// "Undo Move of “a.txt”" / "Redo Rename"... (tr)
std::string label(const Step& s, bool redo);
// takes the step back (or again); error: why it couldn't (it stays where it was then); select: the paths to
// show selected afterwards
bool perform(bool redo, std::string& error, std::vector<std::string>& select);

} // namespace files::undo
