#pragma once
// Quick Look's Markdown view: the document as blocks (paragraphs, headings, list items, quotes and
// callouts, code blocks, rules, tables), each paragraph as styled pieces (bold, code, links, pictures'
// alt text). Not CommonMark: what READMEs and notes use, read line by line. HTML in the file is read
// for what it shows (headings, pictures' alt text); its other tags are left out.
#include <string>
#include <vector>

namespace finder::md {

enum Style { Plain = 0, Bold = 1, Code = 2, Link = 4, Strike = 8, Badge = 16 };   // bits

struct Span {
    std::string text;
    int style = Plain;
};
using Spans = std::vector<Span>;

enum Kind { Para, Heading, Item, Quote, CodeBlock, Rule, Table };
enum Callout { NoCallout, Note, Tip, Important, Warning, Caution };

struct Block {
    Kind kind = Para;
    int level = 0;          // heading 1-6; list nesting from 0
    Spans spans;            // the text (Para, Heading, Item, Quote)
    std::string marker;     // a list item's: "•", "3."
    int task = -1;          // a task list item: 0 open, 1 done
    bool tight = false;     // a list item right after another: no gap
    Callout callout = NoCallout;   // a quote that is a "> [!NOTE]" callout
    bool title = false;     // ... its title line
    int quoteRun = 0;       // quotes next to each other share their bar: the same number
    std::string lang;       // a code block's language ("cpp"), maybe empty
    std::vector<std::string> code;            // its lines
    std::vector<std::vector<Spans>> rows;     // a table's rows (the first: the header) of cells
    std::vector<int> align;                   // its columns: 0 left, 1 centre, 2 right
    int line = 0;           // where it starts in the file
};

std::vector<Block> parse(const std::vector<std::string>& lines);
Spans inlines(const std::string& s);   // **bold**, `code`, [links](...), ![alt](...), <tags>

} // namespace finder::md
