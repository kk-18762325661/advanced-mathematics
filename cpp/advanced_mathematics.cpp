// =============================================================================
// Advanced Symbolic Mathematics Calculator - Self-contained C++ prototype
// =============================================================================
// 这是 Python 原型 (advanced mathematics.py) 的 C++ 参考实现。
//
// 设计目标：
//   * 完整移植 Python 版的 Unicode 数学输入归一化管线 (normalize)，
//     让 √、∛、ⁿ、∑、∫、°、≤ 等符号输入方式保持一致。
//   * 用一个零依赖的表达式解析 + 符号运算引擎替代 SymPy，
//     覆盖算术、化简、求导、多项式积分、有限求和/求积、极限、方程求解。
//   * 保持与 Python 版相同的交互体验 (REPL / help / examples / 退出)。
//
// 编译 (Dev C++ / MinGW-w64 g++ 4.9.2 或更高)：
//   g++ -std=c++11 -O2 advanced_mathematics.cpp -o advanced_mathematics.exe
//
// 已知限制见同目录 README.md。
// =============================================================================

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// -----------------------------------------------------------------------------
// 工具函数
// -----------------------------------------------------------------------------
static long long gcdll(long long a, long long b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) { long long t = a % b; a = b; b = t; }
    return a ? a : 1;
}

static std::string trim(const std::string &s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

static bool startsWith(const std::string &s, size_t pos, const std::string &p) {
    return pos + p.size() <= s.size() && s.compare(pos, p.size(), p) == 0;
}

// 有理数 ----------------------------------------------------------------------
struct Rational {
    long long n, d;
    Rational(long long nn = 0, long long dd = 1) : n(nn), d(dd) {
        if (d == 0) throw std::runtime_error("division by zero");
        if (d < 0) { n = -n; d = -d; }
        long long g = gcdll(n, d);
        n /= g; d /= g;
    }
    // 用 __int128 做中间计算，溢出时抛异常而不是静默给错值
    Rational operator+(const Rational &o) const {
        __int128 nn = (__int128)n * o.d + (__int128)o.n * d;
        __int128 dd = (__int128)d * o.d;
        if (nn > LLONG_MAX || nn < LLONG_MIN || dd > LLONG_MAX) throw std::runtime_error("integer overflow");
        return Rational((long long)nn, (long long)dd);
    }
    Rational operator-(const Rational &o) const {
        __int128 nn = (__int128)n * o.d - (__int128)o.n * d;
        __int128 dd = (__int128)d * o.d;
        if (nn > LLONG_MAX || nn < LLONG_MIN || dd > LLONG_MAX) throw std::runtime_error("integer overflow");
        return Rational((long long)nn, (long long)dd);
    }
    Rational operator*(const Rational &o) const {
        __int128 nn = (__int128)n * o.n, dd = (__int128)d * o.d;
        if (nn > LLONG_MAX || nn < LLONG_MIN || dd > LLONG_MAX) throw std::runtime_error("integer overflow");
        return Rational((long long)nn, (long long)dd);
    }
    Rational operator/(const Rational &o) const {
        if (o.n == 0) throw std::runtime_error("division by zero");
        __int128 nn = (__int128)n * o.d, dd = (__int128)d * o.n;
        if (nn > LLONG_MAX || nn < LLONG_MIN || dd > LLONG_MAX || dd < LLONG_MIN) throw std::runtime_error("integer overflow");
        return Rational((long long)nn, (long long)dd);
    }
    Rational operator-() const { return Rational(-n, d); }
    bool isInteger() const { return d == 1; }
    double toDouble() const { return double(n) / double(d); }
    std::string str() const {
        std::ostringstream os;
        os << n;
        if (d != 1) os << "/" << d;
        return os.str();
    }
};

// =============================================================================
// 第一部分：Unicode 归一化管线（移植自 Python 版 normalize 及相关函数）
// =============================================================================

static const std::vector<std::pair<std::string, std::string> > SUPERSCRIPTS = {
    {"⁰","0"},{"¹","1"},{"²","2"},{"³","3"},{"⁴","4"},
    {"⁵","5"},{"⁶","6"},{"⁷","7"},{"⁸","8"},{"⁹","9"},
    {"⁺","+"},{"⁻","-"},{"⁽","("},{"⁾",")"},{"ⁿ","n"},{"ⁱ","i"}
};
static const std::vector<std::pair<std::string, std::string> > SUBSCRIPTS = {
    {"₀","0"},{"₁","1"},{"₂","2"},{"₃","3"},{"₄","4"},
    {"₅","5"},{"₆","6"},{"₇","7"},{"₈","8"},{"₉","9"},
    {"₊","+"},{"₋","-"},{"₌","="},{"₍","("},{"₎",")"},
    {"ₐ","a"},{"ₑ","e"},{"ₕ","h"},{"ᵢ","i"},{"ⱼ","j"},
    {"ₖ","k"},{"ₗ","l"},{"ₘ","m"},{"ₙ","n"},{"ₒ","o"},
    {"ₚ","p"},{"ᵣ","r"},{"ₛ","s"},{"ₜ","t"},{"ᵤ","u"},
    {"ᵥ","v"},{"ₓ","x"}
};
static const std::vector<std::pair<std::string, std::string> > SYMBOL_TRANSLATION = {
    {"−","-"},{"–","-"},{"—","-"},
    {"×","*"},{"✕","*"},{"✖","*"},{"⋅","*"},{"·","*"},
    {"÷","/"},{"≤","<="},{"≥",">="},{"≠","!="},
    {"【","("},{"】",")"},{"［","["},{"］","]"},
    {"，",","},{"＝","="},{"＋","+"},{"－","-"},
    {"∞","oo"}
};

static std::string replaceAll(const std::string &s, const std::string &from, const std::string &to) {
    if (from.empty()) return s;
    std::string out;
    size_t pos = 0;
    while (true) {
        size_t p = s.find(from, pos);
        if (p == std::string::npos) { out += s.substr(pos); break; }
        out += s.substr(pos, p - pos);
        out += to;
        pos = p + from.size();
    }
    return out;
}

// 找出与 start 处左括号匹配的右括号下标；找不到抛异常
static size_t matchingParenthesis(const std::string &s, size_t start) {
    int depth = 0;
    for (size_t i = start; i < s.size(); ++i) {
        if (s[i] == '(') ++depth;
        else if (s[i] == ')') {
            --depth;
            if (depth == 0) return i;
        }
    }
    throw std::runtime_error("Unmatched parentheses");
}

// 按顶层逗号切分（考虑 () [] {} 嵌套）
static std::vector<std::string> splitTopLevel(const std::string &s, char delim = ',') {
    std::vector<std::string> parts;
    int par = 0, brk = 0, brc = 0;
    size_t start = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '(') ++par;
        else if (c == ')') --par;
        else if (c == '[') ++brk;
        else if (c == ']') --brk;
        else if (c == '{') ++brc;
        else if (c == '}') --brc;
        else if (c == delim && par == 0 && brk == 0 && brc == 0) {
            parts.push_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    parts.push_back(s.substr(start));
    return parts;
}

static std::string mapLookup(const std::vector<std::pair<std::string, std::string> > &table,
                             const std::string &key, bool &found) {
    for (size_t i = 0; i < table.size(); ++i) {
        if (table[i].first == key) { found = true; return table[i].second; }
    }
    found = false;
    return "";
}

// 紧凑上下标求和：∑ᵢ₌₁¹⁰  ->  ∑_(i)^(10)
static std::string replaceCompactBounds(const std::string &expr) {
    std::string out;
    size_t i = 0;
    while (i < expr.size()) {
        bool isSum = startsWith(expr, i, u8"∑");
        bool isProd = startsWith(expr, i, u8"∏");
        if (!isSum && !isProd) { out += expr[i]; ++i; continue; }
        out += (isSum ? u8"∑" : u8"∏");
        i += strlen(u8"∑");  // 两者 UTF-8 长度相同
        // 收集下标字符
        std::string lower;
        while (i < expr.size()) {
            bool f = false;
            std::string ch;
            for (size_t k = 0; k < SUBSCRIPTS.size(); ++k) {
                if (startsWith(expr, i, SUBSCRIPTS[k].first)) { ch = SUBSCRIPTS[k].first; f = true; break; }
            }
            if (!f) break;
            bool ok; std::string v = mapLookup(SUBSCRIPTS, ch, ok);
            lower += v;
            i += ch.size();
        }
        // 收集上标字符
        std::string upper;
        while (i < expr.size()) {
            bool f = false;
            std::string ch;
            for (size_t k = 0; k < SUPERSCRIPTS.size(); ++k) {
                if (startsWith(expr, i, SUPERSCRIPTS[k].first)) { ch = SUPERSCRIPTS[k].first; f = true; break; }
            }
            if (!f) break;
            bool ok; std::string v = mapLookup(SUPERSCRIPTS, ch, ok);
            upper += v;
            i += ch.size();
        }
        if (!lower.empty() && !upper.empty()) out += "_(" + lower + ")^(" + upper + ")";
        else {
            // 没匹配成紧凑形式，原样补回已消费的字符
            out += lower + upper;
        }
    }
    return out;
}

static std::string convertSuperscripts(const std::string &expr) {
    std::string out;
    size_t i = 0;
    while (i < expr.size()) {
        bool matched = false;
        std::string ch;
        for (size_t k = 0; k < SUPERSCRIPTS.size(); ++k) {
            if (startsWith(expr, i, SUPERSCRIPTS[k].first)) { ch = SUPERSCRIPTS[k].first; matched = true; break; }
        }
        if (!matched) { out += expr[i]; ++i; continue; }
        std::string exponent;
        while (i < expr.size()) {
            matched = false; ch.clear();
            for (size_t k = 0; k < SUPERSCRIPTS.size(); ++k) {
                if (startsWith(expr, i, SUPERSCRIPTS[k].first)) { ch = SUPERSCRIPTS[k].first; matched = true; break; }
            }
            if (!matched) break;
            bool ok; exponent += mapLookup(SUPERSCRIPTS, ch, ok);
            i += ch.size();
        }
        out += "^(" + exponent + ")";
    }
    return out;
}

static bool isWordChar(unsigned char c) { return std::isalnum(c) || c == '_' || c >= 0x80; }

static std::string convertSubscripts(const std::string &expr) {
    // 把紧跟在标识符后的下标字符序列转成 _xxx
    std::string out;
    size_t i = 0;
    while (i < expr.size()) {
        if (i > 0 && isWordChar((unsigned char)expr[i - 1])) {
            std::string suffix;
            size_t j = i;
            while (j < expr.size()) {
                bool matched = false; std::string ch;
                for (size_t k = 0; k < SUBSCRIPTS.size(); ++k) {
                    if (startsWith(expr, j, SUBSCRIPTS[k].first)) { ch = SUBSCRIPTS[k].first; matched = true; break; }
                }
                if (!matched) break;
                bool ok; suffix += mapLookup(SUBSCRIPTS, ch, ok);
                j += ch.size();
            }
            if (!suffix.empty()) { out += "_" + suffix; i = j; continue; }
        }
        out += expr[i]; ++i;
    }
    return out;
}

static bool isIdentifierCharAt(const std::string &s, size_t i, size_t &len) {
    len = 0;
    if (i >= s.size()) return false;
    unsigned char c = (unsigned char)s[i];
    if (std::isalpha(c) || c == '_' || c >= 0x80) {
        // UTF-8 多字节字符整体作为一个字符
        len = 1;
        if (c >= 0xF0) len = 4; else if (c >= 0xE0) len = 3; else if (c >= 0xC0) len = 2;
        return true;
    }
    return false;
}

static std::string replaceRoots(const std::string &input) {
    std::string expr = input;
    while (true) {
        size_t pos = std::string::npos;
        std::string sym;
        const char *roots[] = {u8"√", u8"∛", u8"∜"};
        for (int r = 0; r < 3; ++r) {
            size_t p = expr.rfind(roots[r]);
            if (p != std::string::npos && (pos == std::string::npos || p > pos)) { pos = p; sym = roots[r]; }
        }
        if (pos == std::string::npos) return expr;
        int degree = (sym == u8"√") ? 2 : (sym == u8"∛") ? 3 : 4;
        size_t start = pos + sym.size();
        while (start < expr.size() && std::isspace((unsigned char)expr[start])) ++start;
        if (start >= expr.size()) throw std::runtime_error("A root symbol must be followed by an expression");
        size_t end;
        if (expr[start] == '(') {
            end = matchingParenthesis(expr, start) + 1;
        } else {
            // 匹配一个原子操作数（数字或标识符，可带括号调用/幂）
            size_t i = start;
            if (i < expr.size() && (expr[i] == '+' || expr[i] == '-')) ++i;
            if (i >= expr.size()) throw std::runtime_error("Cannot determine the operand of root");
            if (std::isdigit((unsigned char)expr[i]) || expr[i] == '.') {
                while (i < expr.size() && (std::isdigit((unsigned char)expr[i]) || expr[i] == '.')) ++i;
            } else {
                size_t len;
                if (!isIdentifierCharAt(expr, i, len)) throw std::runtime_error("Cannot determine the operand of root");
                i += len;
                while (i < expr.size() && isWordChar((unsigned char)expr[i])) {
                    size_t l; if (!isIdentifierCharAt(expr, i, l)) break; i += l;
                }
                if (i < expr.size() && expr[i] == '(') i = matchingParenthesis(expr, i) + 1;
            }
            if (startsWith(expr, i, "^(")) i = matchingParenthesis(expr, i + 1) + 1;
            else if (i < expr.size() && expr[i] == '^') {
                ++i;
                while (i < expr.size() && (isWordChar((unsigned char)expr[i]) || expr[i] == '.')) ++i;
            }
            end = i;
        }
        std::string operand = expr.substr(start, end - start);
        std::ostringstream rep; rep << "root(" << operand << "," << degree << ")";
        expr = expr.substr(0, pos) + rep.str() + expr.substr(end);
    }
}

static std::string replaceAbsoluteValues(const std::string &input) {
    std::string expr = input;
    while (true) {
        // 收集所有 | 的位置，取最内层（相邻一对且中间非空）
        std::vector<size_t> bars;
        for (size_t i = 0; i < expr.size(); ++i) if (expr[i] == '|') bars.push_back(i);
        if (bars.size() < 2) return expr;  // 不足一对或奇数个，交回解析器
        size_t li = std::string::npos, ri = std::string::npos;
        for (size_t k = 0; k + 1 < bars.size(); ++k) {
            if (bars[k + 1] > bars[k] + 1) { li = k; ri = k + 1; break; }  // 中间非空
        }
        if (li == std::string::npos) return expr;
        size_t l = bars[li], r = bars[ri];
        std::string inner = expr.substr(l + 1, r - l - 1);
        expr = expr.substr(0, l) + "Abs(" + inner + ")" + expr.substr(r + 1);
    }
}

static std::string replaceDegrees(const std::string &input) {
    std::string expr = input;
    const char *degSym = u8"°";
    // 形如 sin(... )° 需要报错
    const char *funs[] = {"sin", "cos", "tan", "cot", "sec", "csc"};
    for (size_t f = 0; f < 6; ++f) {
        size_t p = 0;
        while ((p = expr.find(funs[f], p)) != std::string::npos) {
            size_t op = expr.find('(', p);
            if (op != std::string::npos && startsWith(expr, matchingParenthesis(expr, op) + 1, degSym))
                throw std::runtime_error(u8"请把 ° 放在函数参数内：用 sin(30°)，不要写 sin(30)°");
            p += strlen(funs[f]);
        }
    }
    while (true) {
        size_t d = expr.find(degSym);
        if (d == std::string::npos) break;
        // 向前找操作数：优先括号组，其次标识符/数字
        size_t start = d;
        if (start >= 1 && expr[start - 1] == ')') {
            int depth = 0; size_t i = start - 1;
            for (;; --i) {
                if (expr[i] == ')') ++depth;
                else if (expr[i] == '(') { --depth; if (depth == 0) break; }
                if (i == 0) break;
            }
            start = i;
        } else {
            size_t i = d;
            while (i > 0 && isWordChar((unsigned char)expr[i - 1])) {
                size_t len; size_t p = i - 1;
                // 从 p 回退一个 UTF-8 字符
                while (p > 0 && ((unsigned char)expr[p] & 0xC0) == 0x80) --p;
                isIdentifierCharAt(expr, p, len);
                i = p;
            }
            if (i < d && !(d - i == 1 && std::isdigit((unsigned char)expr[i]))) {
                // 多字符数字或标识符
            }
            start = i;
        }
        std::string operand = expr.substr(start, d - start);
        expr = expr.substr(0, start) + "deg(" + operand + ")" + expr.substr(d + strlen(degSym));
    }
    return expr;
}

// expression_tail_end：从 start 起找到表达式结束（遇到顶层逗号或闭合括号）
static size_t expressionTailEnd(const std::string &expr, size_t start) {
    int par = 0, brk = 0, brc = 0;
    for (size_t i = start; i < expr.size(); ++i) {
        char c = expr[i];
        if (c == '(') ++par;
        else if (c == ')') { if (par == 0) return i; --par; }
        else if (c == '[') ++brk;
        else if (c == ']') { if (brk == 0) return i; --brk; }
        else if (c == '{') ++brc;
        else if (c == '}') { if (brc == 0) return i; --brc; }
        else if (c == ',' && par == 0 && brk == 0 && brc == 0) return i;
    }
    return expr.size();
}

static std::string replaceSumsAndProducts(const std::string &input) {
    std::string expr = input;
    while (true) {
        size_t sp = expr.find(u8"∑"), pp = expr.find(u8"∏");
        size_t pos = std::string::npos;
        if (sp != std::string::npos) pos = sp;
        if (pp != std::string::npos && (pos == std::string::npos || pp < pos)) pos = pp;
        if (pos == std::string::npos) return expr;
        bool isSum = startsWith(expr, pos, u8"∑");
        std::string function = isSum ? "summation" : "product";
        std::string op = isSum ? u8"∑" : u8"∏";
        size_t start = pos + strlen(u8"∑");
        while (start < expr.size() && std::isspace((unsigned char)expr[start])) ++start;
        std::vector<std::string> args;
        size_t end;
        std::string body;
        if (start < expr.size() && expr[start] == '(') {
            size_t close = matchingParenthesis(expr, start);
            args = splitTopLevel(expr.substr(start + 1, close - start - 1));
            if (args.size() != 3) throw std::runtime_error("Use " + op + "(i=lower,upper,expression)");
            end = close + 1;
            body = args[2];
        } else {
            if (start >= expr.size() || expr[start] != '_')
                throw std::runtime_error("Use " + op + "(i=lower,upper,expression)");
            size_t ls = start + 1;
            while (ls < expr.size() && std::isspace((unsigned char)expr[ls])) ++ls;
            if (ls >= expr.size() || expr[ls] != '(') throw std::runtime_error("Expected ( after sum_");
            size_t le = matchingParenthesis(expr, ls);
            size_t caret = le + 1;
            while (caret < expr.size() && std::isspace((unsigned char)expr[caret])) ++caret;
            if (caret >= expr.size() || expr[caret] != '^') throw std::runtime_error("Expected ^ after lower bound");
            size_t us = caret + 1;
            while (us < expr.size() && std::isspace((unsigned char)expr[us])) ++us;
            if (us >= expr.size() || expr[us] != '(') throw std::runtime_error("Expected ( after sum_...^");
            size_t ue = matchingParenthesis(expr, us);
            args.push_back(expr.substr(ls + 1, le - ls - 1));
            args.push_back(expr.substr(us + 1, ue - us - 1));
            size_t bs = ue + 1;
            end = expressionTailEnd(expr, bs);
            body = expr.substr(bs, end - bs);
        }
        std::vector<std::string> bound = splitTopLevel(args[0], '=');
        if (bound.size() != 2 || trim(bound[0]).empty())
            throw std::runtime_error("A bound must have the form variable=lower");
        std::string var = trim(bound[0]), lower = trim(bound[1]);
        std::string upper = trim(args[1]);
        body = trim(body);
        if (body.empty()) throw std::runtime_error(op + " requires an expression");
        std::ostringstream rep;
        rep << function << "(" << body << ",(" << var << "," << lower << "," << upper << "))";
        expr = expr.substr(0, pos) + rep.str() + expr.substr(end);
    }
}

static std::string replaceIntegrals(const std::string &input) {
    std::string expr = input;
    const char *intSym = u8"∫";
    while (true) {
        size_t pos = expr.find(intSym);
        if (pos == std::string::npos) return expr;
        size_t start = pos + strlen(intSym);
        while (start < expr.size() && std::isspace((unsigned char)expr[start])) ++start;
        if (start < expr.size() && expr[start] == '(') {
            expr = expr.substr(0, pos) + "integrate" + expr.substr(start);
            continue;
        }
        std::string lower, upper;
        bool bounded = false;
        if (start < expr.size() && expr[start] == '_') {
            size_t ls = start + 1;
            while (ls < expr.size() && std::isspace((unsigned char)expr[ls])) ++ls;
            if (ls >= expr.size() || expr[ls] != '(') throw std::runtime_error("Expected ( after int_");
            size_t le = matchingParenthesis(expr, ls);
            size_t caret = le + 1;
            while (caret < expr.size() && std::isspace((unsigned char)expr[caret])) ++caret;
            if (caret >= expr.size() || expr[caret] != '^') throw std::runtime_error("Expected ^ after integral lower bound");
            size_t us = caret + 1;
            while (us < expr.size() && std::isspace((unsigned char)expr[us])) ++us;
            if (us >= expr.size() || expr[us] != '(') throw std::runtime_error("Expected ( after int_...^");
            size_t ue = matchingParenthesis(expr, us);
            lower = expr.substr(ls + 1, le - ls - 1);
            upper = expr.substr(us + 1, ue - us - 1);
            start = ue + 1;
            bounded = true;
        }
        size_t end = expressionTailEnd(expr, start);
        std::string tail = expr.substr(start, end - start);
        // 形如 " x^2 dx"：找到 d<var>
        size_t dpos = std::string::npos;
        for (size_t i = tail.size(); i >= 1; --i) {
            if (tail[i - 1] == 'd' && i < tail.size() && isWordChar((unsigned char)tail[i])) { dpos = i - 1; break; }
        }
        if (dpos == std::string::npos) throw std::runtime_error("An integral without parentheses must contain a differential such as dx");
        std::string body = trim(tail.substr(0, dpos));
        std::string var = tail.substr(dpos + 1);
        size_t vlen; isIdentifierCharAt(var, 0, vlen); var = var.substr(0, vlen);
        std::string suffix = trim(tail.substr(dpos + 1 + vlen));
        if (!body.empty() && body[body.size() - 1] == '*') body = trim(body.substr(0, body.size() - 1));
        std::ostringstream rep;
        rep << "integrate(" << body << ",(" << var;
        if (bounded) rep << "," << lower << "," << upper;
        rep << "))";
        expr = expr.substr(0, pos) + rep.str() + suffix + expr.substr(end);
    }
}

static std::string replaceLimits(const std::string &input) {
    std::string expr = input;
    while (true) {
        size_t p = expr.find("lim");
        if (p == std::string::npos || p + 3 >= expr.size() || expr[p + 3] != '_') return expr;
        size_t op = p + 4;
        while (op < expr.size() && std::isspace((unsigned char)expr[op])) ++op;
        if (op >= expr.size() || expr[op] != '(') return expr;
        size_t cl = matchingParenthesis(expr, op);
        std::string inside = expr.substr(op + 1, cl - op - 1);
        // variable -> point
        std::string var, point;
        size_t arrow = std::string::npos;
        for (const char *a : {"->", u8"→", u8"⟶"}) {
            size_t q = inside.find(a);
            if (q != std::string::npos) { arrow = q; point = inside.substr(q + strlen(a)); var = inside.substr(0, q); break; }
        }
        if (arrow == std::string::npos) return expr;
        var = trim(var); point = trim(point);
        std::string dir;
        if (point.size() > 1 && point[point.size() - 1] == '+') { point = trim(point.substr(0, point.size() - 1)); dir = ",'+'"; }
        else if (point.size() > 1 && point[point.size() - 1] == '-') { point = trim(point.substr(0, point.size() - 1)); dir = ",'-'"; }
        size_t bs = cl + 1;
        size_t end = expressionTailEnd(expr, bs);
        std::string body = trim(expr.substr(bs, end - bs));
        if (body.empty()) throw std::runtime_error("A limit requires an expression");
        std::ostringstream rep;
        rep << "limit(" << body << "," << var << "," << point << dir << ")";
        expr = expr.substr(0, p) + rep.str() + expr.substr(end);
    }
}

static int topLevelEquality(const std::string &expr) {
    int par = 0, brk = 0, brc = 0;
    for (size_t i = 0; i < expr.size(); ++i) {
        char c = expr[i];
        if (c == '(') ++par;
        else if (c == ')') --par;
        else if (c == '[') ++brk;
        else if (c == ']') --brk;
        else if (c == '{') ++brc;
        else if (c == '}') --brc;
        else if (c == '=' && par == 0 && brk == 0 && brc == 0) {
            char prev = i ? expr[i - 1] : 0;
            char next = (i + 1 < expr.size()) ? expr[i + 1] : 0;
            if (prev != '=' && prev != '!' && prev != '<' && prev != '>' && next != '=')
                return (int)i;
        }
    }
    return -1;
}

static std::string replaceEqualities(const std::string &expr) {
    std::vector<std::string> parts = splitTopLevel(expr);
    if (parts.size() > 1) {
        std::string out;
        for (size_t i = 0; i < parts.size(); ++i) {
            if (i) out += ",";
            out += replaceEqualities(parts[i]);
        }
        return out;
    }
    int eq = topLevelEquality(expr);
    if (eq >= 0)
        return "Eq(" + replaceEqualities(expr.substr(0, eq)) + "," + replaceEqualities(expr.substr(eq + 1)) + ")";
    std::string out;
    size_t i = 0;
    while (i < expr.size()) {
        if (expr[i] != '(') { out += expr[i]; ++i; continue; }
        size_t e = matchingParenthesis(expr, i);
        out += "(";
        out += replaceEqualities(expr.substr(i + 1, e - i - 1));
        out += ")";
        i = e + 1;
    }
    return out;
}

static std::string normalize(std::string expr) {
    // 符号翻译
    for (size_t i = 0; i < expr.size();) {
        bool matched = false;
        for (size_t k = 0; k < SYMBOL_TRANSLATION.size(); ++k) {
            if (startsWith(expr, i, SYMBOL_TRANSLATION[k].first)) {
                expr.replace(i, SYMBOL_TRANSLATION[k].first.size(), SYMBOL_TRANSLATION[k].second);
                i += SYMBOL_TRANSLATION[k].second.size();
                matched = true; break;
            }
        }
        if (!matched) ++i;
    }
    expr = replaceAll(expr, u8"∂(", "diff(");
    expr = replaceCompactBounds(expr);
    expr = convertSuperscripts(expr);
    expr = convertSubscripts(expr);
    expr = replaceSumsAndProducts(expr);
    expr = replaceIntegrals(expr);
    expr = replaceLimits(expr);
    expr = replaceRoots(expr);
    expr = replaceAbsoluteValues(expr);
    expr = replaceDegrees(expr);
    expr = replaceEqualities(expr);
    return expr;
}

// =============================================================================
// 第二部分：表达式 AST
// =============================================================================
enum class Kind { Num, Real, Sym, Const, Add, Mul, Pow, Fun };
struct Expr;
typedef std::shared_ptr<const Expr> EP;

struct Expr {
    Kind k;
    Rational num;
    double real;
    std::string name;
    std::vector<EP> a;
    Expr() : k(Kind::Num), num(), real(0) {}
};

static EP makeExpr(Kind k) { std::shared_ptr<Expr> e(new Expr()); e->k = k; return e; }
static EP mkNum(const Rational &r) { EP e = makeExpr(Kind::Num); std::shared_ptr<Expr> p = std::const_pointer_cast<Expr>(e); p->num = r; return e; }
static EP mkReal(double v) {
    if (!std::isfinite(v) || std::fabs(v) > 1e308)
        throw std::runtime_error("number out of range");
    EP e = makeExpr(Kind::Real);
    std::shared_ptr<Expr> p = std::const_pointer_cast<Expr>(e);
    p->real = v;
    return e;
}
static EP mkInt(long long n) { return mkNum(Rational(n)); }
static EP mkSym(const std::string &name) { EP e = makeExpr(Kind::Sym); std::shared_ptr<Expr> p = std::const_pointer_cast<Expr>(e); p->name = name; return e; }
static EP mkConst(const std::string &name) { EP e = makeExpr(Kind::Const); std::shared_ptr<Expr> p = std::const_pointer_cast<Expr>(e); p->name = name; return e; }
static EP mkNary(Kind k, const std::vector<EP> &args) { EP e = makeExpr(k); std::shared_ptr<Expr> p = std::const_pointer_cast<Expr>(e); p->a = args; return e; }
static EP mkFun(const std::string &name, const std::vector<EP> &args) { EP e = makeExpr(Kind::Fun); std::shared_ptr<Expr> p = std::const_pointer_cast<Expr>(e); p->name = name; p->a = args; return e; }
static EP mkPow(const EP &b, const EP &e) { std::vector<EP> v; v.push_back(b); v.push_back(e); return mkNary(Kind::Pow, v); }
static bool sameExpr(const EP &a, const EP &b) {
    if (a->k != b->k) return false;
    if (a->k == Kind::Num) return a->num.n == b->num.n && a->num.d == b->num.d;
    if (a->k == Kind::Real) return a->real == b->real;
    if (a->k == Kind::Sym || a->k == Kind::Const || a->k == Kind::Fun) return a->name == b->name;
    if (a->a.size() != b->a.size()) return false;
    for (size_t i = 0; i < a->a.size(); ++i) if (!sameExpr(a->a[i], b->a[i])) return false;
    return true;
}

// -----------------------------------------------------------------------------
// 解析器（递归下降）
// -----------------------------------------------------------------------------
enum class Tok { Num, Id, Op, LParen, RParen, Comma, End };
struct Token {
    Tok t;
    std::string s;
    Rational num;
    bool isReal;
    double real;
    Token() : t(Tok::End), num(), isReal(false), real(0) {}
};

// 数字字面量统一走范围检查：超出 double 可表示范围直接报错，
// 不能用 atoll/strtod 的静默溢出结果参与后续乘幂运算。
static Token makeNumberToken(const std::string &raw) {
    size_t epos = raw.find_first_of("eE");
    std::string mant = (epos == std::string::npos) ? raw : raw.substr(0, epos);
    int exp10 = 0;
    if (epos != std::string::npos) {
        std::string es = raw.substr(epos + 1);
        int sign = 1; size_t k = 0;
        if (k < es.size() && (es[k] == '+' || es[k] == '-')) {
            if (es[k] == '-') sign = -1;
            ++k;
        }
        for (; k < es.size(); ++k) {
            if (exp10 < 100000) exp10 = exp10 * 10 + (es[k] - '0');
        }
        exp10 *= sign;
    }
    if (std::abs(exp10) > 400) throw std::runtime_error("number out of range");
    double dv = std::strtod(raw.c_str(), NULL);
    // 仅正指数方向下溢到 0 才算上溢越界；负指数下溢（如 1e-400）按 0 处理
    if (!std::isfinite(dv) || std::fabs(dv) > 1e308
        || (exp10 > 0 && dv == 0.0 && mant.find_first_not_of("0.") != std::string::npos))
        throw std::runtime_error("number out of range");
    Token tk; tk.t = Tok::Num; tk.isReal = false;
    size_t dot = mant.find('.');
    if (epos == std::string::npos && dot == std::string::npos && mant.size() <= 18) {
        tk.num = Rational(std::atoll(mant.c_str()), 1);
        return tk;
    }
    if (epos == std::string::npos && dot != std::string::npos) {
        std::string frac = mant.substr(dot + 1);
        std::string digits = mant.substr(0, dot) + frac;
        long long den = 1;
        for (size_t k = 0; k < frac.size(); ++k) {
            if (den > LLONG_MAX / 10) { den = 0; break; }
            den *= 10;
        }
        if (den > 0 && digits.size() <= 18) {
            tk.num = Rational(std::atoll(digits.c_str()), den);
            return tk;
        }
    }
    tk.isReal = true; tk.real = dv;
    return tk;
}

class Lexer {
public:
    explicit Lexer(const std::string &src) : s(src), i(0) {}
    std::vector<Token> tokenize() {
        std::vector<Token> out;
        while (i < s.size()) {
            unsigned char c = (unsigned char)s[i];
            if (std::isspace(c)) { ++i; continue; }
            if (std::isdigit(c) || (c == '.' && i + 1 < s.size() && std::isdigit((unsigned char)s[i + 1]))) {
                size_t b = i;
                while (i < s.size() && (std::isdigit((unsigned char)s[i]) || s[i] == '.')) ++i;
                if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
                    size_t j = i + 1;
                    if (j < s.size() && (s[j] == '+' || s[j] == '-')) ++j;
                    if (j < s.size() && std::isdigit((unsigned char)s[j])) {
                        while (j < s.size() && std::isdigit((unsigned char)s[j])) ++j;
                        i = j;
                    }
                }
                std::string num = s.substr(b, i - b);
                if (std::count(num.begin(), num.end(), '.') > 1) throw std::runtime_error("Invalid number: " + num);
                out.push_back(makeNumberToken(num));
                continue;
            }
            size_t len;
            if (isIdentifierCharAt(s, i, len)) {
                size_t b = i; i += len;
                while (i < s.size() && isWordChar((unsigned char)s[i])) {
                    size_t l; if (!isIdentifierCharAt(s, i, l)) break; i += l;
                }
                Token tk; tk.t = Tok::Id; tk.s = s.substr(b, i - b); out.push_back(tk); continue;
            }
            if (c == '(') { Token tk; tk.t = Tok::LParen; tk.s = "("; out.push_back(tk); ++i; continue; }
            if (c == ')') { Token tk; tk.t = Tok::RParen; tk.s = ")"; out.push_back(tk); ++i; continue; }
            if (c == ',') { Token tk; tk.t = Tok::Comma; tk.s = ","; out.push_back(tk); ++i; continue; }
            // 运算符：<= >= != ** // -> 等
            std::string op;
            if (i + 1 < s.size()) {
                std::string two = s.substr(i, 2);
                if (two == "<=" || two == ">=" || two == "!=" || two == "==" || two == "**" || two == "//" || two == "->") op = two;
            }
            if (op.empty()) op = std::string(1, (char)c);
            Token tk; tk.t = Tok::Op; tk.s = op; out.push_back(tk);
            i += op.size();
        }
        Token e; e.t = Tok::End; out.push_back(e);
        return out;
    }
private:
    std::string s; size_t i;
};

class Parser {
public:
    explicit Parser(const std::vector<Token> &ts) : t(ts), p(0) {}
    EP parse() {
        EP e = parseExpr();
        if (peek().t != Tok::End)
            throw std::runtime_error("Unexpected token: " + (peek().s.empty() ? "<end of expression>" : peek().s));
        return e;
    }
private:
    const Token &peek() const { return t[p]; }
    Token take() { return t[p++]; }
    bool accept(const std::string &op) {
        if (peek().t == Tok::Op && peek().s == op) { ++p; return true; }
        return false;
    }
    bool accept(const Tok &tt) { if (peek().t == tt) { ++p; return true; } return false; }

    EP parseExpr() {
        EP lhs = parseTerm();
        while (true) {
            if (accept("+")) lhs = mkNary(Kind::Add, {lhs, parseTerm()});
            else if (accept("-")) lhs = mkNary(Kind::Add, {lhs, mkNary(Kind::Mul, {mkInt(-1), parseTerm()})});
            else break;
        }
        return lhs;
    }
    EP parseTerm() {
        EP lhs = parseUnary();
        while (true) {
            if (accept("*")) lhs = mkNary(Kind::Mul, {lhs, parseUnary()});
            else if (accept("/")) lhs = mkNary(Kind::Mul, {lhs, mkPow(parseUnary(), mkInt(-1))});
            else if (accept("//")) lhs = mkFun("floor", {mkNary(Kind::Mul, {lhs, mkPow(parseUnary(), mkInt(-1))})});
            else if (accept("%")) lhs = mkFun("mod", {lhs, parseUnary()});
            else if (peek().t == Tok::Num || peek().t == Tok::Id || peek().t == Tok::LParen)
                lhs = mkNary(Kind::Mul, {lhs, parseUnary()});  // 隐式乘法
            else break;
        }
        return lhs;
    }
    // 一元运算：负号优先级低于 ^（所以 -2^2 = -(2^2) = -4）
    EP parseUnary() {
        if (accept("+")) return parseUnary();
        if (accept("-")) {
            std::vector<EP> m; m.push_back(mkInt(-1)); m.push_back(parseUnary());
            return mkNary(Kind::Mul, m);
        }
        return parsePower();
    }
    // 幂：右结合，指数可以是一元表达式（2^-3、2^3^2）
    EP parsePower() {
        EP base = parseAtomWithFactorial();
        if (accept("^")) {
            EP exp = parseUnary();
            return mkPow(base, exp);
        }
        return base;
    }
    EP parseAtomWithFactorial() {
        EP atom = parseAtom();
        // 后缀阶乘：5!  或  5!!（双阶乘）
        int count = 0;
        while (peek().t == Tok::Op && peek().s == "!") { take(); ++count; }
        if (count == 1) { std::vector<EP> a; a.push_back(atom); return mkFun("factorial", a); }
        if (count == 2) { std::vector<EP> a; a.push_back(atom); return mkFun("factorial2", a); }
        return atom;
    }
    EP parseAtom() {
        Token tk = take();
        if (tk.t == Tok::Num) return tk.isReal ? mkReal(tk.real) : mkNum(tk.num);
        if (tk.t == Tok::Id) {
            if (peek().t == Tok::LParen) {
                take();
                std::vector<EP> args;
                if (peek().t != Tok::RParen) {
                    args.push_back(parseExpr());
                    while (accept(Tok::Comma)) args.push_back(parseExpr());
                }
                if (!accept(Tok::RParen)) throw std::runtime_error("Expected ) after function arguments");
                return mkFun(tk.s, args);
            }
            // 常量
            if (tk.s == "pi" || tk.s == u8"π" || tk.s == "PI") return mkConst("pi");
            if (tk.s == "e" || tk.s == "E") return mkConst("e");
            if (tk.s == "I") return mkConst("I");
            if (tk.s == "oo" || tk.s == "inf" || tk.s == "oo") return mkConst("oo");
            if (tk.s == "tau" || tk.s == u8"τ") return mkFun("mul", {mkConst("pi"), mkInt(2)});
            if (tk.s == "phi" || tk.s == u8"φ") return mkConst("GoldenRatio");
            if (tk.s == "EulerGamma") return mkConst("EulerGamma");
            if (tk.s == "Catalan") return mkConst("Catalan");
            if (tk.s == "GoldenRatio") return mkConst("GoldenRatio");
            return mkSym(tk.s);
        }
        if (tk.t == Tok::LParen) {
            std::vector<EP> args;
            args.push_back(parseExpr());
            while (accept(Tok::Comma)) args.push_back(parseExpr());
            if (!accept(Tok::RParen)) throw std::runtime_error("Unmatched parentheses");
            if (args.size() == 1) return args[0];
            return mkFun("tuple", args);  // 元组 (a,b,c)
        }
        throw std::runtime_error("Unexpected token: " + (tk.s.empty() ? "<end of expression>" : tk.s));
    }
    std::vector<Token> t; size_t p;
};

static EP parseExpression(const std::string &s) {
    Lexer lx(s);
    Parser ps(lx.tokenize());
    return ps.parse();
}

// =============================================================================
// 第三部分：符号运算引擎
// =============================================================================
static double constValue(const EP &e, bool &ok) {
    ok = true;
    if (e->k == Kind::Num) return e->num.toDouble();
    if (e->k == Kind::Const) {
        if (e->name == "pi") return 3.14159265358979323846;
        if (e->name == "e") return 2.71828182845904523536;
        if (e->name == "EulerGamma") return 0.57721566490153286060;
        if (e->name == "Catalan") return 0.91596559417721901505;
        if (e->name == "GoldenRatio") return 1.61803398874989484820;
        if (e->name == "oo") return std::numeric_limits<double>::infinity();
        if (e->name == "I") { ok = false; return 0; }
    }
    ok = false; return 0;
}

// 判断表达式里是否含有某个符号常数（pi / e 等）
static bool containsConst(const EP &e, const std::string &name) {
    if (e->k == Kind::Const && e->name == name) return true;
    for (size_t i = 0; i < e->a.size(); ++i)
        if (containsConst(e->a[i], name)) return true;
    return false;
}

static bool evalRational(const EP &e, Rational &out);  // 前向声明

// 把表达式精确分解为 coef * pi（coef 为有理数）；含浮点扰动或非 pi 因子返回 false
static bool piRationalCoef(const EP &e, Rational &coef) {
    if (e->k == Kind::Const) {
        if (e->name == "pi") { coef = Rational(1); return true; }
        if (e->name == "tau") { coef = Rational(2); return true; }
        return false;
    }
    if (e->k == Kind::Real) return false;
    Rational r;
    if (evalRational(e, r)) { coef = Rational(0); return true; }
    if (e->k == Kind::Add) {
        Rational total(0);
        for (size_t i = 0; i < e->a.size(); ++i) {
            Rational part;
            if (!piRationalCoef(e->a[i], part)) return false;
            total = total + part;
        }
        coef = total;
        return true;
    }
    if (e->k == Kind::Mul) {
        Rational prod(1);
        bool foundPi = false;
        for (size_t i = 0; i < e->a.size(); ++i) {
            Rational factor;
            if (evalRational(e->a[i], factor)) { prod = prod * factor; continue; }
            Rational part;
            if (foundPi || !piRationalCoef(e->a[i], part)) return false;
            foundPi = true;
            prod = prod * part;
        }
        if (!foundPi) return false;
        coef = prod;
        return true;
    }
    return false;
}

static double evalDouble(const EP &e, const std::map<std::string, double> &vars);  // 前向声明

// 精确判定三角极点：halfPiOdd=true 判 k·pi/2（k 为奇数），false 判 k·pi（k 为整数）
static bool trigPole(const EP &arg, bool halfPiOdd) {
    if (!containsConst(arg, "pi") && !containsConst(arg, "tau")) return false;
    Rational c;
    if (!piRationalCoef(arg, c)) return false;
    if (halfPiOdd) {
        Rational twice = c * Rational(2);
        return twice.isInteger() && (twice.n % 2 != 0);
    }
    return c.isInteger();
}

// 把含 pi 的参数精确拆成 c*pi + d，避免 pi 的 double 残差在极点附近被放大
static bool piLinearDecompose(const EP &e, Rational &coef, double &rest) {
    bool hasPi = containsConst(e, "pi") || containsConst(e, "tau");
    if (!hasPi) {
        try { rest = evalDouble(e, std::map<std::string, double>()); }
        catch (...) { return false; }
        coef = Rational(0);
        return std::isfinite(rest);
    }
    if (e->k == Kind::Const && (e->name == "pi" || e->name == "tau")) {
        coef = Rational(e->name == "pi" ? 1 : 2);
        rest = 0.0;
        return true;
    }
    if (e->k == Kind::Add) {
        Rational c(0);
        double d = 0;
        for (size_t i = 0; i < e->a.size(); ++i) {
            Rational ci; double di;
            if (!piLinearDecompose(e->a[i], ci, di)) return false;
            c = c + ci;
            d += di;
        }
        coef = c; rest = d;
        return std::isfinite(d);
    }
    if (e->k == Kind::Mul) {
        Rational c(0), scale(1);
        for (size_t i = 0; i < e->a.size(); ++i) {
            Rational ci; double di;
            if (!piLinearDecompose(e->a[i], ci, di)) return false;
            if (ci.n == 0) {
                Rational sr;
                if (!evalRational(e->a[i], sr)) return false;  // 非有理缩放，保守拒绝
                scale = scale * sr;
                continue;
            }
            if (c.n != 0 || di != 0.0) return false;  // 非线性或交叉项，保守拒绝
            c = ci;
        }
        coef = c * scale;
        rest = 0.0;
        return true;
    }
    return false;
}

// 三角周期归约：参数 = c*pi + d -> frac*pi + d（含 flip 符号与半 pi 标记）
static bool trigReduce(const EP &arg, double &fracPi, double &d, bool &flip, bool &halfPi) {
    Rational c;
    if (!piLinearDecompose(arg, c, d)) return false;
    long long fl = (c.n >= 0) ? (c.n / c.d) : -((-c.n + c.d - 1) / c.d);
    flip = (fl % 2 != 0);
    Rational rem = c - Rational(fl);
    halfPi = (rem.n * 2 == rem.d);
    fracPi = rem.toDouble();
    return true;
}

static double checkFinite(double v, const char *context) {
    if (!std::isfinite(v))
        throw std::runtime_error(std::string("number out of range (") + context + " overflow)");
    return v;
}

// 数值求值（含符号时给出默认值 1 用于近似；精确结果走符号路径）
static double evalDouble(const EP &e, const std::map<std::string, double> &vars) {
    bool ok;
    double cv = constValue(e, ok);
    if (ok) return cv;
    switch (e->k) {
        case Kind::Num: return e->num.toDouble();
        case Kind::Real: return checkFinite(e->real, "literal");
        case Kind::Sym: {
            std::map<std::string, double>::const_iterator it = vars.find(e->name);
            return it == vars.end() ? 1.0 : checkFinite(it->second, "substitution");
        }
        case Kind::Const: return 0;
        case Kind::Add: {
            // ∞ - ∞ / ∞ + (-∞) 是不定式 NaN，不是加法溢出
            bool hasPosInf = false, hasNegInf = false;
            double s = 0;
            for (size_t i = 0; i < e->a.size(); ++i) {
                double f = evalDouble(e->a[i], vars);
                if (std::isinf(f)) {
                    if (f > 0) hasPosInf = true; else hasNegInf = true;
                    continue;
                }
                s += f;
                checkFinite(s, "addition");
            }
            if (hasPosInf && hasNegInf) throw std::runtime_error("undefined (NaN)");
            if (hasPosInf || hasNegInf) return hasPosInf ? INFINITY : -INFINITY;
            return s;
        }
        case Kind::Mul: {
            // 0/0（0 与 0 的负次幂同现）是不定式 NaN；∞*0 同样是 NaN
            bool zeroBaseNegPow = false, hasZeroFactor = false;
            for (size_t i = 0; i < e->a.size(); ++i) {
                Rational r;
                if (evalRational(e->a[i], r) && r.n == 0) hasZeroFactor = true;
                if (e->a[i]->k == Kind::Pow && e->a[i]->a.size() == 2) {
                    Rational br, er;
                    if (evalRational(e->a[i]->a[0], br) && br.n == 0
                        && evalRational(e->a[i]->a[1], er) && er.n < 0)
                        zeroBaseNegPow = true;
                }
            }
            if (zeroBaseNegPow && hasZeroFactor) throw std::runtime_error("undefined (NaN)");
            double s = 1;
            bool hasZero = false, hasInf = false, neg = false;
            for (size_t i = 0; i < e->a.size(); ++i) {
                double f = evalDouble(e->a[i], vars);
                if (std::isinf(f)) { hasInf = true; if (f < 0) neg = !neg; continue; }
                if (f == 0.0) { hasZero = true; continue; }
                if (f < 0) neg = !neg;
                s *= std::fabs(f);
                checkFinite(s, "multiplication");
            }
            if (hasInf && hasZero) throw std::runtime_error("undefined (NaN)");
            if (hasInf) return neg ? -INFINITY : INFINITY;
            return hasZero ? 0.0 : (neg ? -s : s);
        }
        case Kind::Pow: {
            double b = evalDouble(e->a[0], vars), p = evalDouble(e->a[1], vars);
            if (b == 0.0 && p < 0) throw std::runtime_error("division by zero");
            return checkFinite(std::pow(b, p), "power");
        }
        case Kind::Fun: {
            std::vector<double> v;
            for (size_t i = 0; i < e->a.size(); ++i) v.push_back(evalDouble(e->a[i], vars));
            double x = v.empty() ? 0 : v[0];
            const std::string &f = e->name;
            // 参数个数校验：单参数函数多给参数应报错，不能静默丢弃
            static const char *unary[] = {
                "sin","cos","tan","cot","sec","csc","asin","acos","atan",
                "sinh","cosh","tanh","exp","log2","log10","sqrt","cbrt",
                "Abs","abs","sign","floor","ceiling","factorial","factorial2","deg","N"
            };
            for (size_t k = 0; k < sizeof(unary)/sizeof(unary[0]); ++k) {
                if (f == unary[k] && v.size() != 1)
                    throw std::runtime_error(f + "() expects 1 argument, got " + std::to_string((int)v.size()));
            }
            if (f == "root" && (v.empty() || v.size() > 2))
                throw std::runtime_error("root() expects 1 or 2 arguments, got " + std::to_string((int)v.size()));
            // 三角函数统一路径：极点按精确有理系数判定，参数按 c*pi + d 周期归约
            bool symbolicAngle = !e->a.empty()
                && (containsConst(e->a[0], "pi") || containsConst(e->a[0], "tau"));
            if (f == "sin" || f == "cos" || f == "tan" || f == "cot" || f == "sec" || f == "csc") {
                bool oddHalf = (f == "tan" || f == "sec");
                bool hasPole = (f == "tan" || f == "cot" || f == "sec" || f == "csc");
                if (hasPole && trigPole(e->a[0], oddHalf))
                    throw std::runtime_error(std::string(f) + (oddHalf
                        ? " is undefined at odd multiples of pi/2"
                        : " is undefined at multiples of pi"));
                double fracPi = 0, d = x;
                bool flip = false, halfPi = false;
                if (!symbolicAngle || !trigReduce(e->a[0], fracPi, d, flip, halfPi)) {
                    fracPi = 0; d = x; flip = false; halfPi = false;
                }
                double sgn = flip ? -1.0 : 1.0;
                double r;
                if (halfPi) {
                    // sin(pi/2+d)=cos d, cos(pi/2+d)=-sin d, tan(pi/2+d)=-1/tan d
                    if (f == "sin") r = sgn * std::cos(d);
                    else if (f == "cos") r = -sgn * std::sin(d);
                    else if (f == "tan") r = -1.0 / std::tan(d);
                    else if (f == "cot") r = -std::tan(d);
                    else if (f == "sec") r = -sgn / std::sin(d);
                    else r = sgn / std::cos(d);
                } else {
                    double a = fracPi * 3.14159265358979323846 + d;
                    if (f == "sin") r = sgn * std::sin(a);
                    else if (f == "cos") r = sgn * std::cos(a);
                    else if (f == "tan") {
                        if (std::cos(a) == 0.0)
                            throw std::runtime_error("tan is undefined at odd multiples of pi/2");
                        r = std::tan(a);
                    } else if (f == "cot") {
                        double t = std::tan(a);
                        if (t == 0.0)
                            throw std::runtime_error("cot is undefined at multiples of pi");
                        r = 1.0 / t;
                    } else if (f == "sec") {
                        double c = std::cos(a);
                        if (c == 0.0)
                            throw std::runtime_error("sec is undefined at odd multiples of pi/2");
                        r = sgn / c;
                    } else {
                        double s = std::sin(a);
                        if (s == 0.0)
                            throw std::runtime_error("csc is undefined at multiples of pi");
                        r = sgn / s;
                    }
                }
                if (r == 0.0) return 0.0;  // 不输出 -0
                return checkFinite(r, f.c_str());
            }
            if (f == "asin" || f == "acos") {
                if (x < -1.0 || x > 1.0)
                    throw std::runtime_error(f + " argument out of range [-1, 1]");
                return (f == "asin") ? std::asin(x) : std::acos(x);
            }
            if (f == "atan") return std::atan(x);
            if (f == "atan2") return std::atan2(x, v.size() > 1 ? v[1] : 1);
            if (f == "sinh") return checkFinite(std::sinh(x), "sinh");
            if (f == "cosh") return checkFinite(std::cosh(x), "cosh");
            if (f == "tanh") return std::tanh(x);
            if (f == "exp") return checkFinite(std::exp(x), "exp");
            if (f == "log" || f == "ln") {
                if (x <= 0) throw std::runtime_error("log of non-positive argument is undefined");
                if (v.size() > 1) {
                    if (v[1] <= 0 || v[1] == 1)
                        throw std::runtime_error("log base must be positive and not 1");
                    return std::log(x) / std::log(v[1]);
                }
                return std::log(x);
            }
            if (f == "log2") {
                if (x <= 0) throw std::runtime_error("log of non-positive argument is undefined");
                return std::log(x) / std::log(2.0);
            }
            if (f == "log10") {
                if (x <= 0) throw std::runtime_error("log of non-positive argument is undefined");
                return std::log10(x);
            }
            if (f == "sqrt") {
                if (x < 0) throw std::runtime_error("sqrt of negative number (use I for imaginary unit)");
                return std::sqrt(x);
            }
            if (f == "cbrt") return x < 0 ? -std::pow(-x, 1.0 / 3.0) : std::pow(x, 1.0 / 3.0);
            if (f == "root") {
                double deg = v.size() > 1 ? v[1] : 2;
                if (deg == 0) throw std::runtime_error("root degree cannot be 0");
                if (x < 0 && std::fmod(deg, 2.0) == 0)
                    throw std::runtime_error("even root of negative number (use I for imaginary unit)");
                return checkFinite(std::pow(x, 1.0 / deg), "root");
            }
            if (f == "Abs" || f == "abs") return checkFinite(std::fabs(x), "Abs");
            if (f == "sign") return x > 0 ? 1 : (x < 0 ? -1 : 0);
            if (f == "floor") return checkFinite(std::floor(x), "floor");
            if (f == "ceiling") return checkFinite(std::ceil(x), "ceiling");
            if (f == "mod") {
                if (v.size() != 2) throw std::runtime_error("mod() expects 2 arguments");
                if (v[1] == 0) throw std::runtime_error("modulo by zero");
                return std::fmod(x, v[1]);
            }
            if (f == "factorial" || f == "fac") {
                if (x < 0 && x == std::floor(x))
                    throw std::runtime_error("factorial is undefined for negative integers");
                if (x < 0 || x > 20 || x != std::floor(x))
                    throw std::runtime_error("factorial requires an integer in [0, 20]");
                double r = 1; for (int k = 2; k <= (int)x; ++k) r *= k; return r;
            }
            if (f == "factorial2" || f == "dfac") {
                if (x < 0 || x > 30 || x != std::floor(x))
                    throw std::runtime_error("double factorial requires an integer in [0, 30]");
                double r = 1; for (int k = (int)x; k > 1; k -= 2) r *= k; return r;
            }
            if (f == "deg") return checkFinite(x * 3.14159265358979323846 / 180.0, "deg");
            if (f == "Min") { double r = x; for (size_t i = 1; i < v.size(); ++i) r = std::min(r, v[i]); return r; }
            if (f == "Max") { double r = x; for (size_t i = 1; i < v.size(); ++i) r = std::max(r, v[i]); return r; }
            if (f == "mul") {
                double r = 1;
                for (size_t i = 0; i < v.size(); ++i) {
                    r *= v[i];
                    checkFinite(r, "multiplication");
                }
                return r;
            }
            if (f == " GoldenRatio") return 1.61803398874989484820;
            throw std::runtime_error("undefined function: " + f + "(...)");
        }
    }
    return 0;
}

// 精确有理数求值（纯有理表达式）
static bool evalRational(const EP &e, Rational &out) {
    if (e->k == Kind::Num) { out = e->num; return true; }
    if (e->k == Kind::Const || e->k == Kind::Real) return false;  // 符号常数 / 浮点不是有理数
    // 只有 Fun 节点里的可精确求值函数才尝试（由 evalExactFunction 处理，避免循环）
    if (e->k == Kind::Fun) return false;
    if (e->k == Kind::Add) {
        Rational r; if (!evalRational(e->a[0], r)) return false;
        for (size_t i = 1; i < e->a.size(); ++i) { Rational x; if (!evalRational(e->a[i], x)) return false; r = r + x; }
        out = r; return true;
    }
    if (e->k == Kind::Mul) {
        Rational r(1); for (size_t i = 0; i < e->a.size(); ++i) { Rational x; if (!evalRational(e->a[i], x)) return false; r = r * x; }
        out = r; return true;
    }
    if (e->k == Kind::Pow) {
        Rational b, x;
        if (!evalRational(e->a[0], b) || !evalRational(e->a[1], x)) return false;
        if (!x.isInteger()) return false;
        if (x.n > 100 || x.n < -100) {
            // 大整数幂：能精确算就交给 __int128 检查，否则明确报错而非静默回显
            long long mag = x.n > 0 ? x.n : -x.n;
            __int128 acc = 1;
            for (long long i = 0; i < mag && i < 20000; ++i) {
                acc = (x.n >= 0) ? acc * b.n : acc * b.d;
                if (acc > LLONG_MAX || acc < LLONG_MIN)
                    throw std::runtime_error("integer overflow (result exceeds 64-bit range)");
            }
            return false;  // 未溢出但超出小指数范围 -> 交给数值路径
        }
        if (x.n < 0 && b.n == 0) return false;  // 0 的负次幂交给 evalDouble 区分 1/0 与 0/0
        Rational r(1);
        if (x.n >= 0) { for (long long i = 0; i < x.n; ++i) r = r * b; }
        else { for (long long i = 0; i < -x.n; ++i) r = r / b; }
        out = r; return true;
    }
    return false;
}

// 前向声明
static bool evalExactFunction(const EP &e, Rational &out);

// 化简
static EP simplify(const EP &e) {
    Rational r;
    if (evalRational(e, r)) return mkNum(r);
    if (evalExactFunction(e, r)) return mkNum(r);
    if (e->k == Kind::Add || e->k == Kind::Mul) {
        std::vector<EP> args;
        for (size_t i = 0; i < e->a.size(); ++i) args.push_back(simplify(e->a[i]));
        // 移除加法中的 0 / 乘法中的 1
        std::vector<EP> out;
        for (size_t i = 0; i < args.size(); ++i) {
            if (e->k == Kind::Add && args[i]->k == Kind::Num && args[i]->num.n == 0) continue;
            if (e->k == Kind::Mul && args[i]->k == Kind::Num && args[i]->num.n == 1 && args[i]->num.d == 1) continue;
            out.push_back(args[i]);
        }
        if (e->k == Kind::Mul) {
            for (size_t i = 0; i < out.size(); ++i)
                if (out[i]->k == Kind::Num && out[i]->num.n == 0) return mkInt(0);
        }
        if (out.empty()) return e->k == Kind::Add ? mkInt(0) : mkInt(1);
        if (out.size() == 1) return out[0];
        return mkNary(e->k, out);
    }
    if (e->k == Kind::Pow) {
        EP b = simplify(e->a[0]), x = simplify(e->a[1]);
        if (x->k == Kind::Num && x->num.n == 0) return mkInt(1);
        if (x->k == Kind::Num && x->num.n == 1 && x->num.d == 1) return b;
        return mkPow(b, x);
    }
    if (e->k == Kind::Fun) {
        std::vector<EP> args;
        for (size_t i = 0; i < e->a.size(); ++i) args.push_back(simplify(e->a[i]));
        return mkFun(e->name, args);
    }
    return e;
}

static std::string exprToString(const EP &e, int parentPrec);

// 求导
static EP diffExpr(const EP &e, const std::string &var);

static EP diffFun(const std::string &f, const EP &arg, const std::string &var) {
    EP inner = diffExpr(arg, var);
    EP zero = mkInt(0);
    if (inner->k == Kind::Num && inner->num.n == 0) return zero;
    // 常见函数导数公式：f'(g)*g'
    if (f == "sin") {
        std::vector<EP> sinArgs; sinArgs.push_back(arg);
        EP cosE = mkFun("cos", sinArgs);
        std::vector<EP> prod; prod.push_back(cosE); prod.push_back(inner);
        return mkNary(Kind::Mul, prod);
    }
    if (f == "cos") return mkNary(Kind::Mul, {mkInt(-1), mkFun("sin", {arg}), inner});
    if (f == "tan") return mkNary(Kind::Mul, {mkPow(mkFun("sec", {arg}), mkInt(2)), inner});
    if (f == "exp") return mkNary(Kind::Mul, {mkFun("exp", {arg}), inner});
    if (f == "log" || f == "ln") return mkNary(Kind::Mul, {inner, mkPow(arg, mkInt(-1))});
    if (f == "sqrt") return mkNary(Kind::Mul, {inner, mkPow(mkFun("sqrt", {arg}), mkInt(-1)), mkNum(Rational(1, 2))});
    // 通用：用未求值的 Derivative 节点表示
    std::vector<EP> args; args.push_back(arg); args.push_back(mkSym(var));
    return mkFun("Derivative(" + f, args);
}

static EP diffExpr(const EP &e, const std::string &var) {
    if (e->k == Kind::Num || e->k == Kind::Real || e->k == Kind::Const) return mkInt(0);
    if (e->k == Kind::Sym) return e->name == var ? mkInt(1) : mkInt(0);
    if (e->k == Kind::Add) {
        std::vector<EP> args;
        for (size_t i = 0; i < e->a.size(); ++i) args.push_back(diffExpr(e->a[i], var));
        return mkNary(Kind::Add, args);
    }
    if (e->k == Kind::Mul) {
        std::vector<EP> terms;
        for (size_t i = 0; i < e->a.size(); ++i) {
            std::vector<EP> prod;
            for (size_t j = 0; j < e->a.size(); ++j) prod.push_back(j == i ? diffExpr(e->a[j], var) : e->a[j]);
            terms.push_back(mkNary(Kind::Mul, prod));
        }
        return mkNary(Kind::Add, terms);
    }
    if (e->k == Kind::Pow) {
        EP b = e->a[0], x = e->a[1];
        // b^0 恒为 1（含 b 为变量时），导数为 0；避免生成多余的 x^-1 分支
        if (x->k == Kind::Num && x->num.n == 0 && x->num.d == 1) return mkInt(0);
        if (x->k == Kind::Num) {
            // d(b^n) = n*b^(n-1)*b'，指数保留有理数（不能只取分子）
            Rational newExp = x->num - Rational(1);
            return mkNary(Kind::Mul, {x, mkPow(b, mkNum(newExp)), diffExpr(b, var)});
        }
        // 通用：b^x * (x' ln b + x b'/b)
        return mkNary(Kind::Mul, {
            mkPow(b, x),
            mkNary(Kind::Add, {
                mkNary(Kind::Mul, {diffExpr(x, var), mkFun("log", {b})}),
                mkNary(Kind::Mul, {x, diffExpr(b, var), mkPow(b, mkInt(-1))})
            })
        });
    }
    if (e->k == Kind::Fun) {
        if (e->name == "Abs") return mkNary(Kind::Mul, {mkFun("sign", {e->a[0]}), diffExpr(e->a[0], var)});
        if (e->name == "deg") {
            std::vector<EP> c; c.push_back(mkConst("pi")); c.push_back(mkInt(180));
            return mkNary(Kind::Mul, {mkFun("div", c), diffExpr(e->a[0], var)});
        }
        if (!e->a.empty()) return diffFun(e->name, e->a[0], var);
    }
    return mkInt(0);
}

// 多项式积分（仅 b 为 x 的幂、且 x 与变量匹配时）
static EP integrateExpr(const EP &e, const std::string &var) {
    if (e->k == Kind::Num || e->k == Kind::Real || e->k == Kind::Const) {
        // ∫ c dx = c*x
        return mkNary(Kind::Mul, {e, mkSym(var)});
    }
    if (e->k == Kind::Sym) {
        if (e->name == var) return mkFun("div", {mkPow(mkSym(var), mkInt(2)), mkInt(2)});
        return mkNary(Kind::Mul, {e, mkSym(var)});
    }
    if (e->k == Kind::Add) {
        std::vector<EP> args;
        for (size_t i = 0; i < e->a.size(); ++i) args.push_back(integrateExpr(e->a[i], var));
        return mkNary(Kind::Add, args);
    }
    if (e->k == Kind::Mul) {
        // 提取常数因子：const * rest
        for (size_t i = 0; i < e->a.size(); ++i) {
            Rational c;
            if (evalRational(e->a[i], c)) {
                std::vector<EP> rest;
                for (size_t j = 0; j < e->a.size(); ++j) if (j != i) rest.push_back(e->a[j]);
                EP r = rest.size() == 1 ? rest[0] : mkNary(Kind::Mul, rest);
                return mkNary(Kind::Mul, {mkNum(c), integrateExpr(r, var)});
            }
        }
    }
    if (e->k == Kind::Pow && e->a[0]->k == Kind::Sym && e->a[0]->name == var && e->a[1]->k == Kind::Num) {
        Rational n = e->a[1]->num;
        if (n.isInteger() && n.n != -1) {
            Rational newExp(n.n + 1, 1);
            return mkNary(Kind::Mul, {mkPow(mkSym(var), mkNum(newExp)), mkPow(mkNum(newExp), mkInt(-1))});
        }
    }
    throw std::runtime_error("integrate: only polynomials are supported in this prototype");
}

// 字符串输出
static int precedence(const EP &e) {
    if (e->k == Kind::Add) return 1;
    if (e->k == Kind::Mul) return 2;
    if (e->k == Kind::Pow) return 4;
    if (e->k == Kind::Fun) return 5;
    return 6;
}

static std::string exprToString(const EP &e, int parentPrec = 0) {
    int prec = precedence(e);
    std::string s;
    if (e->k == Kind::Num) s = e->num.str();
    else if (e->k == Kind::Real) {
        if (!std::isfinite(e->real)) throw std::runtime_error("number out of range");
        std::ostringstream os; os << std::setprecision(15) << e->real; s = os.str();
    }
    else if (e->k == Kind::Sym) s = e->name;
    else if (e->k == Kind::Const) s = e->name;
    else if (e->k == Kind::Add || e->k == Kind::Mul) {
        std::string op = (e->k == Kind::Add) ? " + " : "*";
        // 加法中的负项用减号显示
        std::ostringstream os;
        for (size_t i = 0; i < e->a.size(); ++i) {
            if (i) {
                if (e->k == Kind::Add && e->a[i]->k == Kind::Mul && e->a[i]->a.size() == 2
                    && e->a[i]->a[0]->k == Kind::Num && e->a[i]->a[0]->num.n == -1) {
                    os << " - " << exprToString(e->a[i]->a[1], prec);
                    continue;
                }
                os << (e->k == Kind::Add ? " + " : "*");
            }
            if (e->k == Kind::Add && e->a[i]->k == Kind::Num && e->a[i]->num.n == -1 && i == 0) { os << "-1"; continue; }
            os << exprToString(e->a[i], prec);
        }
        s = os.str();
    } else if (e->k == Kind::Pow) {
        // 底数和指数：非原子表达式必须加括号，避免 x^2^-1 这类歧义
        EP base = e->a[0], expn = e->a[1];
        std::string bs = exprToString(base, 0), es = exprToString(expn, 0);
        // 有理数（如 1/2、3/2）渲染成 n/d 不原子，必须加括号
        bool baseAtom = ((base->k == Kind::Num && base->num.d == 1)
                         || base->k == Kind::Sym || base->k == Kind::Const);
        bool expAtom = ((expn->k == Kind::Num && expn->num.d == 1)
                        || expn->k == Kind::Sym || expn->k == Kind::Const);
        s = (baseAtom ? bs : "(" + bs + ")") + "^" + (expAtom ? es : "(" + es + ")");
    } else if (e->k == Kind::Fun) {
        std::string name = e->name;
        if (name.size() > 1 && name[0] == ' ') name = name.substr(1);
        if (name == "div") {
            s = exprToString(e->a[0], prec) + "/" + exprToString(e->a[1], prec);
        } else {
            std::ostringstream os; os << name << "(";
            for (size_t i = 0; i < e->a.size(); ++i) { if (i) os << ","; os << exprToString(e->a[i], 0); }
            os << ")"; s = os.str();
        }
    }
    if (prec < parentPrec) s = "(" + s + ")";
    return s;
}

// 提取变量集合
static void collectVars(const EP &e, std::set<std::string> &out) {
    if (e->k == Kind::Sym) out.insert(e->name);
    for (size_t i = 0; i < e->a.size(); ++i) collectVars(e->a[i], out);
}

// 在变量 var 处数值代入
static EP substitute(const EP &e, const std::string &var, const Rational &value) {
    if (e->k == Kind::Sym && e->name == var) return mkNum(value);
    if (e->k == Kind::Num || e->k == Kind::Real || e->k == Kind::Const) return e;
    std::vector<EP> args;
    for (size_t i = 0; i < e->a.size(); ++i) args.push_back(substitute(e->a[i], var, value));
    if (e->k == Kind::Fun) return mkFun(e->name, args);
    return mkNary(e->k, args);
}

// 提取多项式系数 a0..an（通过逐点代入求导近似；这里用有限差分求值）
static std::vector<double> polyCoeffs(const EP &expr, const std::string &var, int degree) {
    std::vector<double> coeffs;
    EP d = expr;
    for (int k = 0; k <= degree; ++k) {
        std::map<std::string, double> vars; vars[var] = 0.0;
        double val = evalDouble(d, vars);
        double fact = 1; for (int i = 2; i <= k; ++i) fact *= i;
        coeffs.push_back(val / fact);
        d = diffExpr(d, var);
    }
    return coeffs;
}

// 精确函数求值：对√、root、log 等，当结果是整数/有理数时给出精确值
static bool evalExactFunction(const EP &e, Rational &out) {
    if (e->k != Kind::Fun || e->a.empty()) return false;
    const std::string &f = e->name;
    std::vector<Rational> v;
    for (size_t i = 0; i < e->a.size(); ++i) {
        Rational r;
        if (!evalRational(e->a[i], r)) return false;
        v.push_back(r);
    }
    Rational x = v[0];
    if (f == "root" && v.size() >= 2) {
        long long deg = v[1].n;
        if (!v[1].isInteger() || deg <= 0) return false;
        // 试整数根
        int sign = x.n < 0 ? -1 : 1;
        long long base = (long long)std::round(std::pow(std::fabs(x.toDouble()), 1.0 / deg));
        if (base < 0) base = 0;
        bool neg = (deg % 2 == 0 && sign < 0);  // 偶次负根无实数解
        if (neg) return false;
        Rational candidate(sign * base, 1);
        EP candidateE = mkNum(candidate);
        EP p = mkInt(1);
        std::vector<EP> mulArgs1; mulArgs1.push_back(p); mulArgs1.push_back(candidateE);
        for (long long i = 0; i < deg; ++i) { mulArgs1[0] = p; p = mkNary(Kind::Mul, mulArgs1); }
        Rational check;
        if (evalRational(p, check) && check.n == x.n && check.d == x.d) { out = candidate; return true; }
        // 试有理数根（分子分母分别开方）
        long long rn = (long long)std::round(std::pow(std::fabs((double)x.n), 1.0 / deg));
        long long rd = (long long)std::round(std::pow((double)x.d, 1.0 / deg));
        if (rd > 0) {
            Rational r(sign * rn, rd);
            EP rE = mkNum(r);
            EP pp = mkInt(1);
            std::vector<EP> mulArgs2; mulArgs2.push_back(pp); mulArgs2.push_back(rE);
            for (long long i = 0; i < deg; ++i) { mulArgs2[0] = pp; pp = mkNary(Kind::Mul, mulArgs2); }
            Rational ck;
            if (evalRational(pp, ck) && ck.n == x.n && ck.d == x.d) { out = r; return true; }
        }
        return false;
    }
    if ((f == "sqrt" || f == "Abs" || f == "abs") && v.size() == 1) {
        if (f == "Abs" || f == "abs") { out = Rational(std::llabs(x.n), x.d); return true; }
        long long r = (long long)std::round(std::sqrt(x.toDouble()));
        if (r * r == x.n && x.d == 1) { out = Rational(r); return true; }
        return false;
    }
    if (f == "factorial" && v.size() == 1 && x.isInteger() && x.n >= 0) {
        if (x.n > 20) throw std::runtime_error("factorial too large for 64-bit exact integer (n > 20)");
        long long r = 1; for (long long i = 2; i <= x.n; ++i) r *= i;
        out = Rational(r); return true;
    }
    if (f == "factorial2" && v.size() == 1 && x.isInteger() && x.n >= 0) {
        if (x.n > 30) throw std::runtime_error("double factorial too large for 64-bit exact integer");
        long long r = 1; for (long long i = x.n; i > 1; i -= 2) r *= i;
        out = Rational(r); return true;
    }
    if (f == "mod" && v.size() == 2 && v[0].isInteger() && v[1].isInteger()) {
        if (v[1].n == 0) throw std::runtime_error("modulo by zero");
        long long r = v[0].n % v[1].n;
        out = Rational(r); return true;
    }
    if ((f == "log" || f == "ln") && v.size() == 1 && x.n == 1) { out = Rational(0); return true; }
    if (f == "log10" && v.size() == 1 && x.isInteger() && x.n > 0) {
        long long r = (long long)std::round(std::log10((double)x.n));
        if (std::fabs(std::pow(10.0, r) - x.n) < 1e-9) { out = Rational(r); return true; }
    }
    return false;
}

// =============================================================================
// 第四部分：命令求值（diff / integrate / solve / summation / limit / N ...）
// =============================================================================
static EP tryFunctionCommand(const EP &e, bool &handled) {
    handled = false;
    if (e->k != Kind::Fun || e->a.empty()) return e;
    const std::string &f = e->name;

    if (f == "diff" || f == "derivative" || f == "D") {
        if (e->a.size() < 2 || e->a[1]->k != Kind::Sym) throw std::runtime_error("diff(expr, variable[, n])");
        EP r = e->a[0];
        std::string var = e->a[1]->name;
        int n = 1;
        if (e->a.size() >= 3 && e->a[2]->k == Kind::Num) n = (int)e->a[2]->num.n;
        for (int i = 0; i < n; ++i) r = diffExpr(r, var);
        handled = true; return simplify(r);
    }
    if (f == "integrate" || f == "integral") {
        if (e->a.size() < 2) throw std::runtime_error("integrate(expr, variable[, lower, upper])");
        // normalize 把带界积分产成 integrate(body,(var,lo,hi)) —— 第二参数是 tuple
        EP loEP, hiEP;
        std::string var = "x";
        EP body = e->a[0];
        if (e->a[1]->k == Kind::Fun && e->a[1]->name == "tuple") {
            std::vector<EP> t = e->a[1]->a;
            if (t.empty()) throw std::runtime_error("integrate: empty variable tuple");
            if (t[0]->k == Kind::Sym) var = t[0]->name;
            if (t.size() >= 3) { loEP = t[1]; hiEP = t[2]; }
        } else {
            if (e->a[1]->k == Kind::Sym) var = e->a[1]->name;
            if (e->a.size() >= 4) { loEP = e->a[2]; hiEP = e->a[3]; }
        }
        EP r = integrateExpr(body, var);
        if (loEP && hiEP) {
            double lo = evalDouble(loEP, std::map<std::string, double>());
            double hi = evalDouble(hiEP, std::map<std::string, double>());
            std::map<std::string, double> v1, v2;
            v1[var] = lo; v2[var] = hi;
            double val = evalDouble(r, v2) - evalDouble(r, v1);
            // 尝试用小分母有理数精确表示（1/3、1/2 等）
            Rational best = Rational((long long)std::lround(val * 1e9), 1000000000LL);
            for (long long d = 1; d <= 64; ++d) {
                long long n = (long long)std::lround(val * d);
                if (std::fabs(val - double(n) / d) < 1e-9) { best = Rational(n, d); break; }
            }
            handled = true;
            return mkNum(best);
        }
        handled = true; return simplify(r);
    }
    if (f == "solve") {
        // solve(Eq(lhs,rhs), var): p(x) = lhs - rhs
        EP p = e->a[0];
        std::string var = "x";
        if (e->a.size() >= 2 && e->a[1]->k == Kind::Sym) var = e->a[1]->name;
        if (p->k == Kind::Fun && p->name == "Eq" && p->a.size() == 2)
            p = mkNary(Kind::Add, {p->a[0], mkNary(Kind::Mul, {mkInt(-1), p->a[1]})});
        if (e->a.size() >= 2 && e->a[0]->k == Kind::Fun && e->a[0]->name == "Eq" && e->a[0]->a.size() == 2
            && e->a[1]->k == Kind::Sym)
            var = e->a[1]->name;
        std::vector<double> c = polyCoeffs(p, var, 3);  // c[k] = a_k (x^k 的系数)
        int deg = 0;
        for (int k = 3; k >= 0; --k) if (std::fabs(c[k]) > 1e-9) { deg = k; break; }
        // 数值采样检测高次项：若 p(10) 与三次截断模型偏差显著，说明有更高次项
        // （不继续符号求导，否则表达式树爆炸）
        std::map<std::string, double> probe; probe[var] = 10.0;
        double actual10 = evalDouble(p, probe);
        double model10 = c[0] + c[1] * 10.0 + c[2] * 100.0 + c[3] * 1000.0;
        if (std::fabs(actual10 - model10) > 1e-6 * std::max(1.0, std::fabs(actual10)))
            throw std::runtime_error("not supported: solve degree > 3 (only linear/quadratic are supported)");
        if (deg > 2)
            throw std::runtime_error("not supported: solve degree > 2 (only linear/quadratic are supported)");
        std::ostringstream os;
        if (deg == 0) {
            // 与 Python 版一致：先判恒等式，再判目标符号是否出现，最后判常量矛盾
            if (std::fabs(c[0]) < 1e-9) {
                os << "all real numbers (identity)";
            } else {
                std::set<std::string> allVars;
                collectVars(p, allVars);
                if (!allVars.empty() && allVars.find(var) == allVars.end())
                    throw std::runtime_error("symbol " + var + " does not appear in the equation");
                os << "no solution";
            }
        } else if (deg == 1) {
            std::ostringstream s; s << std::setprecision(10) << (-c[0] / c[1]);
            os << s.str();
        } else if (deg == 2) {
            double disc = c[1] * c[1] - 4 * c[2] * c[0];
            if (disc >= -1e-10) {
                double sq = std::sqrt(std::max(0.0, disc));
                std::ostringstream s; s << std::setprecision(10)
                    << ((-c[1] + sq) / (2 * c[2])) << ", " << ((-c[1] - sq) / (2 * c[2]));
                os << s.str();
            } else os << "complex roots (not shown)";
        }
        handled = true;
        return mkFun("solutions", {mkSym(os.str())});
    }
    // 帮助文本里的 sum(i=lo,hi,expr) / product(i=lo,hi,expr) 是求和/求积的标准别名
    std::string sf = f;
    EP se = e;
    if ((f == "sum" || f == "product") && e->a.size() == 3
        && e->a[0]->k == Kind::Fun && e->a[0]->name == "Eq"
        && e->a[0]->a.size() == 2 && e->a[0]->a[0]->k == Kind::Sym) {
        sf = (f == "sum") ? "summation" : "product";
        se = mkFun(sf, {e->a[2],
            mkFun("tuple", {e->a[0]->a[0], e->a[0]->a[1], e->a[1]})});
    }
    if (sf == "summation" || sf == "product" || f == "sum") {
        // summation(body, (var, lower, upper))
        if (se->a.size() >= 2 && se->a[1]->k == Kind::Fun && se->a[1]->name == "tuple" && se->a[1]->a.size() == 3) {
            std::string var = se->a[1]->a[0]->k == Kind::Sym ? se->a[1]->a[0]->name : "i";
            if (containsConst(se->a[1]->a[1], "oo") || containsConst(se->a[1]->a[2], "oo"))
                throw std::runtime_error(std::string("not supported: infinite ") + sf + " (oo bound)");
            Rational lo, hi;
            if (!evalRational(se->a[1]->a[1], lo) || !evalRational(se->a[1]->a[2], hi))
                throw std::runtime_error(std::string("not supported: non-integer ") + sf + " bounds");
            if (!lo.isInteger() || !hi.isInteger() || hi.n - lo.n > 100000)
                throw std::runtime_error("sum bounds must be finite integers (span <= 100000)");
            Rational acc = (sf == "product") ? Rational(1) : Rational(0);
            for (long long k = lo.n; k <= hi.n; ++k) {
                EP term = substitute(se->a[0], var, Rational(k));
                Rational val;
                if (!evalRational(term, val)) {
                    double dv = evalDouble(term, std::map<std::string, double>());
                    val = Rational((long long)std::lround(dv * 1e6), 1000000LL);
                }
                acc = (sf == "product") ? acc * val : acc + val;
            }
            handled = true;
            return mkNum(acc);
        }
        // 参数形状不对必须明确报错，绝不能把内部节点原样回显给用户
        std::string expected = (f == "sum" || f == "product")
            ? (std::string(f) + "(var=lo,hi,expr)")
            : (std::string(sf) + "(body,(var,lo,hi))");
        throw std::runtime_error(f + "() expects " + expected);
    }
    if (f == "N") {
        std::map<std::string, double> vars;
        double v = evalDouble(e->a[0], vars);
        int digits = 6;
        if (e->a.size() >= 2 && e->a[1]->k == Kind::Num) digits = (int)e->a[1]->num.n;
        // double 只有约 15-16 位有效数字，超过就是假精度
        bool approx = digits > 15;
        if (approx) digits = 15;
        std::ostringstream os; os << std::setprecision(digits) << v;
        if (approx) os << " (approx)";
        handled = true;
        return mkFun("num", {mkSym(os.str())});
    }
    if (f == "Eq") {
        handled = false; return e;
    }
    return e;
}

// =============================================================================
// 第五部分：REPL
// =============================================================================
static const char *TIPS =
    "Advanced Symbolic Mathematics Calculator (C++ prototype)\n"
    "=========================================================\n"
    "Enter an expression directly; no print statement is needed.\n"
    "  Arithmetic:    + - * / x // %        (1 + 2) x 3\n"
    "  Powers:        ^ ** superscripts     2^10, 2¹⁰\n"
    "  Roots:         sqrt, root, √ ∛ ∜    √16, ∛27\n"
    "  Constants:     pi e I oo tau phi ∞\n"
    "  Functions:     sin cos tan ln log exp sqrt Abs floor ...\n"
    "  Calculus:      diff(f,x)   integrate(f,x)   (polynomials only)\n"
    "  Sums:          sum(i=lo,hi,expr)  product(...)\n"
    "  Equations:     solve(Eq(lhs,rhs), x)  (linear/quadratic)\n"
    "  Not supported: expand/factor/simplify/limit/series/latex -> explicit error\n"
    "  Commands:      help / ? / 帮助, examples / 例子, quit / 退出\n";

static const char *EXAMPLES =
    "Examples / 例子\n"
    "  2^10                     √16 + ∛27\n"
    "  sin(30°)                 log(e) + log10(100)\n"
    "  solve(Eq(x^2 - 4, 0), x) diff(sin(x), x)\n"
    "  integrate(x^2, x)        integrate(x^2, x, 0, 1)\n"
    "  N(pi, 12)                solve(Eq(2*x+3,7), x)\n";

// 未实现的函数：遇到就报错，绝不静默回显成"结果"
static void rejectUnsupported(const EP &e, bool nested = false) {
    if (e->k == Kind::Fun) {
        const std::string &f = e->name;
        if (f == "expand" || f == "factor" || f == "simplify" || f == "limit" || f == "apart"
            || f == "cancel" || f == "collect" || f == "trigsimp" || f == "series" || f == "latex")
            throw std::runtime_error("not supported: " + f + "() (this prototype does not implement it; see README Known Issues)");
        // 绝不能把内部节点名泄漏给用户
        if (f == "div" || f == "solutions" || f == "num"
            || f == "unevaluated" || f == "Derivative(sin" || f == "Derivative(cos")
            throw std::runtime_error("internal representation leaked: " + f + " (report this as a bug)");
        // 符号取模无意义：mod 含自由变量时不能回显内部名，明确报错
        if (f == "mod") {
            std::set<std::string> mv; collectVars(e, mv);
            if (!mv.empty()) throw std::runtime_error("modulo with symbolic operand is not supported");
        }
        // 命令函数由 tryFunctionCommand 处理，不能在这里拦
        if (f == "solve" || f == "diff" || f == "derivative" || f == "D"
            || f == "integrate" || f == "integral" || f == "latex" || f == "N"
            || f == "summation" || f == "product" || f == "sum") {
            // 命令只在顶层求值；嵌在算式里不会算，必须明确报错（不能静默回显）
            if (nested)
                throw std::runtime_error("command " + f + "() is only allowed at top level");
            for (size_t i = 0; i < e->a.size(); ++i) rejectUnsupported(e->a[i], true);
            return;
        }
        // 已知函数白名单（集中维护，新增函数只改这一处）
        static const std::set<std::string> KNOWN_FUNCTIONS = {
            "Eq", "factorial", "factorial2", "fac", "dfac",
            "sin", "cos", "tan", "cot", "sec", "csc",
            "asin", "acos", "atan", "atan2",
            "sinh", "cosh", "tanh", "exp",
            "log", "ln", "log2", "log10",
            "sqrt", "cbrt", "root", "Abs", "abs",
            "sign", "floor", "ceiling", "deg",
            "Min", "Max", "mul", "mod", "tuple",
        };
        // 未知函数（用户自定义的 f(x) 等）不静默回显
        if (!f.empty() && KNOWN_FUNCTIONS.find(f) == KNOWN_FUNCTIONS.end())
            throw std::runtime_error("undefined function: " + f + "(...)");
    }
    for (size_t i = 0; i < e->a.size(); ++i) rejectUnsupported(e->a[i], true);
}

// '%' 只支持二元取模：50% 这类孤立百分号必须明确报错，而不是抛空 token 错误
static void validatePercent(const std::string &expr) {
    if (expr.find('%') == std::string::npos) return;
    for (size_t i = 0; i < expr.size(); ++i) {
        if (expr[i] != '%') continue;
        size_t l = i; while (l > 0 && std::isspace((unsigned char)expr[l - 1])) --l;
        size_t r = i + 1; while (r < expr.size() && std::isspace((unsigned char)expr[r])) ++r;
        char lc = l > 0 ? expr[l - 1] : 0;
        char rc = r < expr.size() ? expr[r] : 0;
        bool hasLeft = std::isalnum((unsigned char)lc) || lc == ')' || lc == ']' || (unsigned char)lc >= 0x80;
        bool hasRight = std::isalnum((unsigned char)rc) || rc == '(' || rc == '['
                        || rc == '+' || rc == '-' || (unsigned char)rc >= 0x80;
        if (!hasLeft || !hasRight)
            throw std::runtime_error("'%' is only supported as binary modulo, e.g. 5 % 2");
    }
}

static void printResult(const EP &e) {
    rejectUnsupported(e);
    bool handled;
    EP r = tryFunctionCommand(e, handled);
    if (handled) {
        // 命令结果用特殊包装显示（solutions / num / unevaluated 的名字存在参数里）
        if (r->k == Kind::Fun && (r->name == "solutions" || r->name == "num" || r->name == "unevaluated")
            && !r->a.empty() && r->a[0]->k == Kind::Sym)
            std::cout << r->a[0]->name << std::endl;
        else
            std::cout << exprToString(r) << std::endl;
        return;
    }
    Rational rat;
    if (evalRational(e, rat)) { std::cout << rat.str() << std::endl; return; }
    // 函数节点的精确值（20!、sqrt(16) 等）——必须进主路径，否则掉到浮点近似
    if (evalExactFunction(e, rat)) { std::cout << rat.str() << std::endl; return; }
    // 无自由变量的表达式：尝试数值求值并输出近似值
    std::set<std::string> vars;
    collectVars(e, vars);
    if (vars.empty()) {
        double v = evalDouble(e, std::map<std::string, double>());
        if (std::isinf(v)) { std::cout << (v > 0 ? "∞" : "-∞") << std::endl; return; }
        checkFinite(v, "evaluation");
        std::ostringstream os;
        os << std::setprecision(15) << v;  // 与 Python 版/README 的 15 位有效数字一致
        std::cout << os.str() << std::endl;
        return;
    }
    std::cout << exprToString(simplify(e)) << std::endl;
}

static std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), (int(*)(int))std::tolower);
    return s;
}

int main() {
    std::cout << TIPS << std::endl;
    while (true) {
        std::cout << "请输入表达式 / Enter an expression: ";
        std::string line;
        if (!std::getline(std::cin, line)) { std::cout << "\n再见 / Goodbye!" << std::endl; break; }
        std::string expr = trim(line);
        std::string cmd = toLower(expr);
        if (cmd == "q" || cmd == "quit" || cmd == "exit" || expr == u8"退出") { std::cout << "再见 / Goodbye!" << std::endl; break; }
        if (cmd == "help" || cmd == "?" || expr == u8"帮助") { std::cout << TIPS << std::endl; continue; }
        if (cmd == "example" || cmd == "examples" || expr == u8"例子" || expr == u8"示例") { std::cout << EXAMPLES << std::endl; continue; }
        if (expr.empty()) continue;
        try {
            std::string normalized = normalize(expr);
            if (normalized.find("Matrix(") != std::string::npos)
                throw std::runtime_error("not supported: Matrix (see README Known Issues)");
            validatePercent(normalized);
            EP e = parseExpression(normalized);
            printResult(e);
        } catch (const std::exception &ex) {
            std::cout << "错误 / Error: " << ex.what() << std::endl;
        }
    }
    return 0;
}
