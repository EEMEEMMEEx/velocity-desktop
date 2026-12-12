#include "engine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace calc {

namespace {

constexpr Num kPi = 3.14159265358979323846264338327950288L;

int precedence(Op op) {
    switch (op) {
    case Op::Add: case Op::Sub: return 1;
    case Op::Mul: case Op::Div: return 2;
    default: return 3;   // powers, roots and logarithms bind tightest
    }
}
// 2^3^2 is 2^9, as written in mathematics
bool rightAssoc(Op op) { return precedence(op) == 3; }

bool bad(Num v) { return !std::isfinite(v); }
bool isInteger(Num v) { return std::isfinite(v) && v == std::floor(v); }

// what a long double sum of decimal inputs leaves where the exact answer is 0 (0.1 + 0.2 - 0.3)
Num snapSum(Num r, Num a, Num b) {
    return std::fabs(r) < 1e-17L * std::max(std::fabs(a), std::fabs(b)) ? 0 : r;
}

Num factorial(Num x) {
    if (isInteger(x)) {
        if (x < 0) return NAN;
        if (x > 1760) return INFINITY;
        Num r = 1;
        for (int i = 2; i <= (int)x; i++) r *= i;
        return r;
    }
    return std::tgamma(x + 1);   // between the integers, Γ(x + 1)
}

std::string join(const std::vector<std::string>& v) {
    std::string s;
    for (auto& t : v) s += t;
    return s;
}

// "1234567" -> "1,234,567"
std::string group(const std::string& digits, bool separators) {
    if (!separators) return digits;
    std::string out;
    int n = (int)digits.size();
    for (int i = 0; i < n; i++) {
        if (i > 0 && (n - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return out;
}

void stripZeros(std::string& frac) {
    while (!frac.empty() && frac.back() == '0') frac.pop_back();
}

// "%Le" output -> its digits (no point) and exponent
void splitE(const char* buf, std::string& digits, int& exp) {
    digits.clear();
    const char* p = buf;
    for (; *p && *p != 'e'; p++)
        if (*p >= '0' && *p <= '9') digits += *p;
    exp = *p ? atoi(p + 1) : 0;
}

} // namespace

const char* opSymbol(Op op) {
    switch (op) {
    case Op::Add: return "+";
    case Op::Sub: return "−";
    case Op::Mul: return "×";
    case Op::Div: return "÷";
    case Op::Pow: return "^";
    case Op::PowRev: return " yˣ ";
    case Op::Root: return " ʸ√ ";
    case Op::LogBase: return " logᵧ ";
    default: return "";
    }
}

// ======================================================================= formatting

std::string format(Num v, int digits, bool separators) {
    if (bad(v)) return "";
    if (v == 0) return "0";
    digits = std::clamp(digits, 5, 18);
    std::string sign = v < 0 ? "-" : "";
    Num a = std::fabs(v);
    char buf[96];
    snprintf(buf, sizeof buf, "%.*Le", digits - 1, a);
    std::string md;
    int e;
    splitE(buf, md, e);
    stripZeros(md);
    int n = (int)md.size();

    auto plain = [&](const char* fixed) {   // "123.4500" -> grouped, without the trailing zeros
        std::string s = fixed, ip = s, fp;
        if (size_t dot = s.find('.'); dot != std::string::npos) {
            ip = s.substr(0, dot);
            fp = s.substr(dot + 1);
        }
        stripZeros(fp);
        return sign + group(ip, separators) + (fp.empty() ? "" : "." + fp);
    };
    if (e >= 0 && e < digits) {
        // rounded to `digits` significant digits already: print that many places after the point
        snprintf(buf, sizeof buf, "%.*Lf", std::max(0, n - e - 1), a);
        return plain(buf);
    }
    int lead = -e - 1;   // zeros between the point and the first digit
    if (e < 0 && e >= -9 && lead <= digits - 4) {
        snprintf(buf, sizeof buf, "%.*Lf", std::min(digits, lead + n), a);
        return plain(buf);
    }
    // scientific: the digits already rounded (a narrow display asks for fewer)
    std::string m = md.substr(0, 1);
    if (md.size() > 1) m += "." + md.substr(1);
    return sign + m + "e" + std::to_string(e);
}

std::string formatEntry(const std::string& entry, bool separators) {
    std::string s = entry, sign, exp;
    if (!s.empty() && s[0] == '-') {
        sign = "-";
        s.erase(0, 1);
    }
    if (size_t e = s.find('e'); e != std::string::npos) {
        exp = s.substr(e);
        s.erase(e);
        if (exp == "e" || exp == "e-") exp += "0";   // waiting for the exponent's digits
    }
    std::string ip = s, rest;
    if (size_t dot = s.find('.'); dot != std::string::npos) {
        ip = s.substr(0, dot);
        rest = s.substr(dot);
    }
    return sign + group(ip.empty() ? "0" : ip, separators) + rest + exp;
}

bool parse(const std::string& text, Num& out) {
    std::string s;
    for (size_t i = 0; i < text.size(); i++) {
        unsigned char c = (unsigned char)text[i];
        if (c == ' ' || c == ',' || c == '\t' || c == '\n' || c == '\r' || c == '_' || c == '\'') continue;
        if (text.compare(i, 3, "−") == 0) {   // − (minus sign)
            s += '-';
            i += 2;
            continue;
        }
        if (text.compare(i, 3, " ") == 0 || text.compare(i, 2, " ") == 0) {   // thin / no-break space
            i += text.compare(i, 3, " ") == 0 ? 2 : 1;
            continue;
        }
        s += (char)c;
    }
    if (!s.empty() && s[0] == '+') s.erase(0, 1);
    // [-]digits[.digits][e[+-]digits], nothing else (strtold would also take "inf", "0x1p3"...)
    size_t i = 0, mant = 0;
    if (i < s.size() && s[i] == '-') i++;
    while (i < s.size() && isdigit((unsigned char)s[i])) i++, mant++;
    if (i < s.size() && s[i] == '.') {
        i++;
        while (i < s.size() && isdigit((unsigned char)s[i])) i++, mant++;
    }
    if (mant == 0) return false;
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        i++;
        if (i < s.size() && (s[i] == '+' || s[i] == '-')) i++;
        size_t ed = 0;
        while (i < s.size() && isdigit((unsigned char)s[i])) i++, ed++;
        if (ed == 0) return false;
    }
    if (i != s.size()) return false;
    Num v = strtold(s.c_str(), nullptr);
    if (bad(v)) return false;
    out = v;
    return true;
}

// ======================================================================= the engine

Num Engine::operand() const { return typing_ ? strtold(entry_.c_str(), nullptr) : cur_; }

std::string Engine::operandDesc() const { return typing_ ? formatEntry(entry_, separators) : curDesc_; }

Num Engine::value() const { return error_ ? NAN : operand(); }

void Engine::pushOperand() {
    vals_.push_back(operand());
    expr_.push_back(operandDesc());
    typing_ = false;
}

void Engine::fail() {
    error_ = true;
    shownExpr_ = join(expr_);
    vals_.clear();
    ops_.clear();
    expr_.clear();
    typing_ = false;
    cur_ = 0;
    curDesc_ = "0";
    last_ = Last::None;
}

void Engine::startEntry() {
    entry_ = "0";
    typing_ = true;
}

Num Engine::apply(Num a, Op op, Num b) {
    switch (op) {
    case Op::Add: return snapSum(a + b, a, b);
    case Op::Sub: return snapSum(a - b, a, b);
    case Op::Mul: return a * b;
    case Op::Div: return b == 0 ? NAN : a / b;
    case Op::Pow: return std::pow(a, b);
    case Op::PowRev: return std::pow(b, a);
    case Op::Root:
        if (b == 0) return NAN;
        // odd roots of negative numbers are real: ³√-8 = -2
        if (a < 0 && isInteger(b) && std::fmod(std::fabs(b), 2.0L) == 1) return -std::pow(-a, 1 / b);
        return std::pow(a, 1 / b);
    case Op::LogBase:
        if (a <= 0 || b <= 0 || b == 1) return NAN;
        return std::log(a) / std::log(b);
    default: return NAN;
    }
}

void Engine::applyTop() {
    if (ops_.empty() || ops_.back() == Op::Paren || vals_.size() < 2) return;
    Op op = ops_.back();
    ops_.pop_back();
    Num b = vals_.back();
    vals_.pop_back();
    Num a = vals_.back();
    Num r = apply(a, op, b);
    if (bad(r)) {
        fail();
        return;
    }
    vals_.back() = r;
}

void Engine::reduce(int prec, bool right) {
    while (!ops_.empty() && ops_.back() != Op::Paren) {
        int p = precedence(ops_.back());
        if (p > prec || (p == prec && !right)) applyTop();
        else break;
        if (error_) return;
    }
}

void Engine::digit(int d) {
    if (error_) allClear();
    if (!typing_) startEntry();
    size_t e = entry_.find('e');
    if (e != std::string::npos) {
        size_t n = entry_.size() - e - 1 - (entry_.compare(e + 1, 1, "-") == 0 ? 1 : 0);
        if (n < 3) entry_ += (char)('0' + d);   // exponents up to 999
    } else {
        int n = (int)std::count_if(entry_.begin(), entry_.end(), [](char c) { return isdigit((unsigned char)c); });
        if (entry_ == "0") entry_ = std::string(1, (char)('0' + d));
        else if (entry_ == "-0") entry_ = "-" + std::string(1, (char)('0' + d));
        else if (n < 15) entry_ += (char)('0' + d);   // what the display can show exactly
    }
    last_ = Last::Digit;
}

void Engine::point() {
    if (error_) allClear();
    if (!typing_) startEntry();
    if (entry_.find_first_of(".e") == std::string::npos) entry_ += '.';
    last_ = Last::Digit;
}

void Engine::exponent() {
    if (error_) return;
    if (!typing_) {
        // EE after a result: that number times a power of ten; with nothing to go on, 1
        std::string v = format(cur_, 15, false);
        bool usable = (last_ == Last::Value || last_ == Last::Equals) && v.find('e') == std::string::npos;
        entry_ = usable ? v : "1";
        typing_ = true;
    }
    if (entry_.find('e') == std::string::npos) entry_ += 'e';
    last_ = Last::Digit;
}

void Engine::binary(Op op) {
    if (error_) return;
    if (last_ == Last::Operator && !ops_.empty() && ops_.back() != Op::Paren) {
        ops_.pop_back();   // a change of mind: the new operator replaces the last one
        expr_.pop_back();
    } else {
        pushOperand();
    }
    reduce(precedence(op), rightAssoc(op));
    if (error_) return;
    ops_.push_back(op);
    expr_.push_back(opSymbol(op));
    cur_ = vals_.back();   // what has been worked out so far: 2×3+ shows 6, 2+3× still 3
    curDesc_ = format(cur_, 15, separators);
    last_ = Last::Operator;
}

void Engine::equals() {
    if (error_) return;
    if (ops_.empty()) {
        // nothing pending: = repeats the last operation on the number shown (2+3==: 8; 2+3= 7=: 10)
        Num x = operand();
        std::string d = operandDesc();
        typing_ = false;
        if (lastOp_ == Op::None) {
            cur_ = x;
            shownExpr_ = d + "=";
        } else {
            Num r = apply(x, lastOp_, lastOperand_);
            shownExpr_ = d + opSymbol(lastOp_) + format(lastOperand_, 15, separators) + "=";
            if (bad(r)) {
                fail();
                return;
            }
            cur_ = r;
        }
        curDesc_ = format(cur_, 15, separators);
        last_ = Last::Equals;
        return;
    }
    // the right side: what was typed, or the number shown when = follows an operator (5+= is 5+5)
    if (last_ == Last::Operator) {
        vals_.push_back(cur_);
        expr_.push_back(format(cur_, 15, separators));
    } else {
        pushOperand();
    }
    // = again repeats the last operator typed with its right side (2+3×4= = is 14×4)
    if (ops_.back() != Op::Paren) {
        lastOp_ = ops_.back();
        lastOperand_ = vals_.back();
    } else {
        lastOp_ = Op::None;
    }
    while (!ops_.empty()) {   // the parentheses still open close here
        if (ops_.back() == Op::Paren) {
            ops_.pop_back();
            expr_.push_back(")");
            continue;
        }
        applyTop();
        if (error_) return;
    }
    shownExpr_ = join(expr_) + "=";
    cur_ = vals_.back();
    curDesc_ = format(cur_, 15, separators);
    vals_.clear();
    expr_.clear();
    typing_ = false;
    last_ = Last::Equals;
}

void Engine::percent() {
    if (error_) return;
    Num x = operand();
    Num r = x / 100;
    // after + or −, a percentage of what comes before (200+10% is 200+20)
    if (last_ != Last::Operator && !ops_.empty() && (ops_.back() == Op::Add || ops_.back() == Op::Sub))
        r = vals_.back() * x / 100;
    cur_ = r;
    curDesc_ = format(r, 15, separators);
    typing_ = false;
    last_ = Last::Value;
}

void Engine::negate() {
    if (error_) return;
    if (typing_) {
        size_t e = entry_.find('e');
        size_t at = e == std::string::npos ? 0 : e + 1;   // while typing an exponent, its sign
        if (at < entry_.size() && entry_[at] == '-') entry_.erase(at, 1);
        else entry_.insert(at, "-");
        return;
    }
    if (last_ == Last::Operator || last_ == Last::None || last_ == Last::Paren) {
        entry_ = "-0";   // the start of a negative number
        typing_ = true;
        last_ = Last::Digit;
        return;
    }
    cur_ = -cur_;
    curDesc_ = format(cur_, 15, separators);
    last_ = Last::Value;
}

bool Engine::showsClear() const { return !error_ && (typing_ || last_ == Last::Value); }

void Engine::clear() {
    if (!showsClear()) {
        allClear();
        return;
    }
    // C: only the number being entered; the calculation goes on
    typing_ = false;
    entry_.clear();
    cur_ = 0;
    curDesc_ = "0";
    if (ops_.empty()) last_ = Last::None;
    else last_ = ops_.back() == Op::Paren ? Last::Paren : Last::Operator;
}

void Engine::allClear() {
    vals_.clear();
    ops_.clear();
    expr_.clear();
    shownExpr_.clear();
    entry_.clear();
    typing_ = false;
    cur_ = 0;
    curDesc_ = "0";
    last_ = Last::None;
    error_ = false;
    lastOp_ = Op::None;
}

void Engine::backspace() {
    if (error_) {
        allClear();
        return;
    }
    if (!typing_) return;   // a result is not edited digit by digit
    entry_.pop_back();
    if (entry_.empty() || entry_ == "-") entry_ = "0";
}

void Engine::function(Fn f) {
    if (error_) return;
    Num x = operand();
    std::string d = operandDesc();
    auto angle = [&](Num v) { return degrees ? std::fmod(v, 360.0L) * kPi / 180 : v; };
    auto fromRad = [&](Num v) { return degrees ? v * 180 / kPi : v; };
    // what a long double π leaves where the answer is 0 (sin π)
    auto snap = [&](Num r) { return std::fabs(r) < 1e-17L && std::fabs(x) > 1e-3L ? 0 : r; };
    Num r = NAN;
    const char* pat = "%1";
    switch (f) {
    case Fn::Square: r = x * x; pat = "%1²"; break;
    case Fn::Cube: r = x * x * x; pat = "%1³"; break;
    case Fn::Exp: r = std::exp(x); pat = "e^%1"; break;
    case Fn::Exp10: r = std::pow(10.0L, x); pat = "10^%1"; break;
    case Fn::Exp2: r = std::exp2(x); pat = "2^%1"; break;
    case Fn::Recip: r = x == 0 ? NAN : 1 / x; pat = "1/%1"; break;
    case Fn::Sqrt: r = x < 0 ? NAN : std::sqrt(x); pat = "√%1"; break;
    case Fn::Cbrt: r = std::cbrt(x); pat = "∛%1"; break;
    case Fn::Ln: r = x <= 0 ? NAN : std::log(x); pat = "ln(%1)"; break;
    case Fn::Log10: r = x <= 0 ? NAN : std::log10(x); pat = "log₁₀(%1)"; break;
    case Fn::Log2: r = x <= 0 ? NAN : std::log2(x); pat = "log₂(%1)"; break;
    case Fn::Fact: r = factorial(x); pat = "%1!"; break;
    // in degrees, the angles where the answer is exactly 0 (or there is none) are caught before
    // rounding π could miss them; whole turns are taken off first so large angles stay exact
    case Fn::Sin:
        r = degrees && std::fmod(x, 180.0L) == 0 ? 0 : snap(std::sin(angle(x)));
        pat = "sin(%1)";
        break;
    case Fn::Cos:
        r = degrees && std::fmod(x - 90, 180.0L) == 0 ? 0 : snap(std::cos(angle(x)));
        pat = "cos(%1)";
        break;
    case Fn::Tan:
        if (degrees && std::fmod(x - 90, 180.0L) == 0) r = NAN;
        else if (degrees && std::fmod(x, 180.0L) == 0) r = 0;
        else r = snap(std::tan(angle(x)));
        pat = "tan(%1)";
        break;
    case Fn::Asin: r = std::fabs(x) > 1 ? NAN : fromRad(std::asin(x)); pat = "sin⁻¹(%1)"; break;
    case Fn::Acos: r = std::fabs(x) > 1 ? NAN : fromRad(std::acos(x)); pat = "cos⁻¹(%1)"; break;
    case Fn::Atan: r = fromRad(std::atan(x)); pat = "tan⁻¹(%1)"; break;
    case Fn::Sinh: r = std::sinh(x); pat = "sinh(%1)"; break;
    case Fn::Cosh: r = std::cosh(x); pat = "cosh(%1)"; break;
    case Fn::Tanh: r = std::tanh(x); pat = "tanh(%1)"; break;
    case Fn::Asinh: r = std::asinh(x); pat = "sinh⁻¹(%1)"; break;
    case Fn::Acosh: r = x < 1 ? NAN : std::acosh(x); pat = "cosh⁻¹(%1)"; break;
    case Fn::Atanh: r = std::fabs(x) >= 1 ? NAN : std::atanh(x); pat = "tanh⁻¹(%1)"; break;
    }
    std::string desc = pat;
    desc.replace(desc.find("%1"), 2, d);
    if (bad(r)) {
        expr_.push_back(desc);   // the expression line shows what failed
        fail();
        return;
    }
    cur_ = r;
    curDesc_ = desc;
    typing_ = false;
    last_ = Last::Value;
}

void Engine::constant(Num v, const std::string& name) {
    if (error_) allClear();
    cur_ = v;
    curDesc_ = name.empty() ? format(v, 15, separators) : name;
    typing_ = false;
    last_ = Last::Value;
}

void Engine::openParen() {
    if (error_) allClear();
    if (last_ == Last::Digit || last_ == Last::Value) binary(Op::Mul);   // 2(3+4) is 2×(3+4)
    ops_.push_back(Op::Paren);
    expr_.push_back("(");
    typing_ = false;
    cur_ = 0;
    curDesc_ = "0";
    last_ = Last::Paren;
}

void Engine::closeParen() {
    if (error_ || openParens() == 0) return;
    if (last_ == Last::Operator) {
        vals_.push_back(cur_);
        expr_.push_back(format(cur_, 15, separators));
    } else {
        pushOperand();   // "()" is 0
    }
    while (ops_.back() != Op::Paren) {
        applyTop();
        if (error_) return;
    }
    ops_.pop_back();
    // the group is one number now, and reads as one in the expression
    auto open = std::find(expr_.rbegin(), expr_.rend(), "(").base() - 1;
    std::vector<std::string> inner(open + 1, expr_.end());
    expr_.erase(open, expr_.end());
    cur_ = vals_.back();
    vals_.pop_back();
    curDesc_ = "(" + join(inner) + ")";
    typing_ = false;
    last_ = Last::Value;
}

int Engine::openParens() const { return (int)std::count(ops_.begin(), ops_.end(), Op::Paren); }

void Engine::memoryAdd() {
    if (error_) return;
    mem_ += operand();
    if (typing_) constant(operand(), operandDesc());
}

void Engine::memorySubtract() {
    if (error_) return;
    mem_ -= operand();
    if (typing_) constant(operand(), operandDesc());
}

bool Engine::paste(const std::string& text) {
    Num v;
    if (!parse(text, v)) return false;
    constant(v);
    return true;
}

Op Engine::pending() const {
    return last_ == Last::Operator && !ops_.empty() && ops_.back() != Op::Paren ? ops_.back() : Op::None;
}

std::string Engine::text(int digits) const {
    if (error_) return "";
    return typing_ ? formatEntry(entry_, separators) : format(cur_, digits, separators);
}

std::string Engine::copyText() const {
    if (error_) return "";
    return typing_ ? formatEntry(entry_, false) : format(cur_, 15, false);
}

std::string Engine::expression() const {
    if (error_ || last_ == Last::Equals) return shownExpr_;
    // a number on its own is already on the display: only a function of it says more ("√9")
    if (expr_.empty() && (typing_ || curDesc_ == format(cur_, 15, separators))) return "";
    std::string s = join(expr_);
    if (typing_ || last_ == Last::Value) s += operandDesc();
    return s;
}

} // namespace calc
