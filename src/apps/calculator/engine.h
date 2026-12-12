#pragma once
// Calculator's arithmetic, kept apart from the window so it can be tested on its own: the keys as
// a desk calculator handles them (× and ÷ before + and −, repeated =, %, ±, C / AC, parentheses, the
// scientific functions, memory) and the display's number formatting.
//
// Numbers are long doubles (64-bit mantissa, about 19 digits) and are shown rounded to 15
// significant digits, so binary fractions never show (0.1 + 0.2 is 0.3).
#include <string>
#include <vector>

namespace calc {

using Num = long double;

// Binary operators. Pow: x^y, PowRev: y^x (the first number is the exponent),
// Root: the y-th root of x, LogBase: log base y of x.
enum class Op { None, Add, Sub, Mul, Div, Pow, PowRev, Root, LogBase, Paren };

enum class Fn {
    Square, Cube, Exp, Exp10, Exp2, Recip, Sqrt, Cbrt, Ln, Log10, Log2, Fact,
    Sin, Cos, Tan, Asin, Acos, Atan, Sinh, Cosh, Tanh, Asinh, Acosh, Atanh,
};

class Engine {
public:
    // ---- keys
    void digit(int d);
    void point();
    void exponent();             // EE: what follows is a power of ten
    void binary(Op op);
    void equals();
    void percent();
    void negate();               // ±
    void clear();                // the C / AC key: the entry first, everything when there is none
    void allClear();
    void backspace();
    void function(Fn f);
    void constant(Num v, const std::string& name = "");   // π, e, Rand
    void openParen();
    void closeParen();
    void memoryClear() { mem_ = 0; }
    void memoryAdd();
    void memorySubtract();
    void memoryRecall() { constant(mem_); }
    bool paste(const std::string& text);   // false: not a number
    bool degrees = true;         // trigonometry in degrees (else radians)
    bool separators = true;      // 1,234,567 on the display and in the expression

    // ---- what shows
    bool showsClear() const;     // the key reads "C" (else "AC")
    Op pending() const;          // the operator waiting for its right side (highlighted), None if none
    bool error() const { return error_; }
    // the big number: `digits` significant digits at most, "" in error (the window shows "Error")
    std::string text(int digits = 15) const;
    std::string copyText() const;   // the number without separators, "" in error
    // the calculation so far, small above the number ("2+3×4"); "2+3×4=" after =
    std::string expression() const;
    Num value() const;           // the number on the display
    Num memory() const { return mem_; }
    int openParens() const;

private:
    enum class Last { None, Digit, Operator, Paren, Value, Equals };

    Num operand() const;         // the current number: the entry, or the value shown
    std::string operandDesc() const;
    void pushOperand();
    void reduce(int prec, bool rightAssoc);
    void applyTop();
    Num apply(Num a, Op op, Num b);
    void fail();
    void startEntry();

    std::vector<Num> vals_;
    std::vector<Op> ops_;
    std::vector<std::string> expr_;   // the tokens of the calculation so far
    std::string shownExpr_;           // what the expression line keeps after =
    std::string entry_;               // what is being typed ("12.5", "-0.", "3e-4")
    bool typing_ = false;
    Num cur_ = 0;                     // the value shown when nothing is being typed
    std::string curDesc_ = "0";       // how cur_ reads in the expression ("√9", "(2+3)")
    Last last_ = Last::None;
    bool error_ = false;
    Op lastOp_ = Op::None;            // repeated =: the last operation and its right side
    Num lastOperand_ = 0;
    Num mem_ = 0;
};

// `v` in at most `digits` significant digits, in scientific notation (1.5e20) when plain digits
// would not fit; separators: 1,234,567.5. Not finite: "".
std::string format(Num v, int digits = 15, bool separators = false);
// the entry as typed, with separators in its whole part
std::string formatEntry(const std::string& entry, bool separators);
// a pasted number: separators, spaces and a leading + are ignored; false if it is not one
bool parse(const std::string& text, Num& out);
// the symbol of an operator in the expression line
const char* opSymbol(Op op);

} // namespace calc
