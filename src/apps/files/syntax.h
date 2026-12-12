#pragma once
// Quick Look's code view: colours for source code, line by line. Not a parser: a small tokenizer per
// family of languages (comments, strings, numbers, keywords, types, preprocessor lines, markup tags),
// which is what a glance needs. Prose (plain text, Markdown) isn't coloured; it is set as text.
#include <string>
#include <vector>

namespace finder::syntax {

enum Kind { Plain, Comment, String, Number, Keyword, Type, Function, Preproc, Tag, Attr, Added, Removed, Heading };

struct Span {
    int from, to;   // bytes of the line
    Kind kind;
};

struct Lang;   // (syntax.cpp)

// The language of a file, from its name (extension, Makefile, Dockerfile...), its first line (#!) and
// its content type. nullptr: not code.
const Lang* detect(const std::string& path, const std::string& firstLine, const std::string& contentType);
const char* name(const Lang* l);
bool prose(const Lang* l);       // Markdown: set as text (headings), not as code
bool monospaced(const Lang* l);  // logs, CSV...: the monospaced grid, nothing coloured

// Spans covering every byte of every line (Plain between the coloured ones); comments and strings
// may run on over lines.
std::vector<std::vector<Span>> highlight(const Lang* l, const std::vector<std::string>& lines);

} // namespace finder::syntax
