// Expression.cpp - Recursive-descent parser & cached AST evaluator for parameter expressions

#include "core/Expression.h"
#include "modules/Module.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <memory>
#include <unordered_map>
#include <vector>

namespace Fractal {
namespace Expression {

namespace {

enum class TokKind {
    End, Number, Ident,
    Plus, Minus, Star, Slash, Percent, Caret, Bang,
    LT, LE, GT, GE, EQ, NE, And, Or,
    LParen, RParen, Comma
};

struct Token {
    TokKind kind = TokKind::End;
    double num = 0.0;
    std::string text;
};

struct Node {
    enum class Kind { Number, Var, Unary, Binary, Call };
    Kind kind = Kind::Number;
    double value = 0.0;
    std::string name;
    TokKind op = TokKind::End;
    std::vector<std::unique_ptr<Node>> children;
};

static bool tokenize(const std::string& src, std::vector<Token>& out, std::string& err) {
    out.clear();
    size_t i = 0;
    while (i < src.size()) {
        unsigned char c = static_cast<unsigned char>(src[i]);
        if (std::isspace(c)) { i++; continue; }
        if (std::isdigit(c) || (c == '.' && i + 1 < src.size() && std::isdigit(static_cast<unsigned char>(src[i + 1])))) {
            size_t start = i;
            bool dot = false;
            while (i < src.size()) {
                unsigned char ch = static_cast<unsigned char>(src[i]);
                if (std::isdigit(ch)) { i++; }
                else if (ch == '.' && !dot) { dot = true; i++; }
                else break;
            }
            if (i < src.size() && (src[i] == 'e' || src[i] == 'E')) {
                i++;
                if (i < src.size() && (src[i] == '+' || src[i] == '-')) i++;
                while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) i++;
            }
            Token t;
            t.kind = TokKind::Number;
            try {
                t.num = std::stod(src.substr(start, i - start));
            } catch (...) {
                err = "Invalid number";
                return false;
            }
            out.push_back(std::move(t));
            continue;
        }
        if (std::isalpha(c) || c == '_') {
            size_t start = i;
            while (i < src.size() && (std::isalnum(static_cast<unsigned char>(src[i])) || src[i] == '_')) i++;
            Token t;
            t.kind = TokKind::Ident;
            t.text = src.substr(start, i - start);
            out.push_back(std::move(t));
            continue;
        }
        auto two = [&](char next) { return i + 1 < src.size() && src[i + 1] == next; };
        Token t;
        switch (c) {
            case '+': t.kind = TokKind::Plus; i++; break;
            case '-': t.kind = TokKind::Minus; i++; break;
            case '*': t.kind = TokKind::Star; i++; break;
            case '/': t.kind = TokKind::Slash; i++; break;
            case '%': t.kind = TokKind::Percent; i++; break;
            case '^': t.kind = TokKind::Caret; i++; break;
            case '(': t.kind = TokKind::LParen; i++; break;
            case ')': t.kind = TokKind::RParen; i++; break;
            case ',': t.kind = TokKind::Comma; i++; break;
            case '!': if (two('=')) { t.kind = TokKind::NE; i += 2; } else { t.kind = TokKind::Bang; i++; } break;
            case '<': if (two('=')) { t.kind = TokKind::LE; i += 2; } else { t.kind = TokKind::LT; i++; } break;
            case '>': if (two('=')) { t.kind = TokKind::GE; i += 2; } else { t.kind = TokKind::GT; i++; } break;
            case '=': if (two('=')) { t.kind = TokKind::EQ; i += 2; } else { err = "Unexpected '=' (use '==' for equality)"; return false; } break;
            case '&': if (two('&')) { t.kind = TokKind::And; i += 2; } else { err = "Unexpected '&' (use '&&')"; return false; } break;
            case '|': if (two('|')) { t.kind = TokKind::Or; i += 2; } else { err = "Unexpected '|' (use '||')"; return false; } break;
            default: err = std::string("Unexpected character: '") + src[i] + "'"; return false;
        }
        out.push_back(std::move(t));
    }
    out.push_back(Token{TokKind::End, 0.0, ""});
    return true;
}

static bool isKnownVar(const std::string& n) {
    static const char* kVars[] = {
        "pi", "tau", "e", "t", "time", "bpm", "beats", "beat", "phase", "bar",
        "vol", "volume", "sub", "bass", "mid", "high", "treble", "onset", "centroid", "peak",
        "b0", "b1", "b2", "b3", "b4", "b5", "b6", "b7",
        "eq0", "eq1", "eq2", "eq3", "eq4", "eq5", "eq6", "eq7",
        "m1", "m2", "m3", "m4", "m5", "m6", "m7", "m8",
        "f1", "f2", "f3", "f4",
        "xy1x", "xy1y", "xy2x", "xy2y",
        "luma", "motion", "lo", "hi", "val", "iter"
    };
    for (const char* v : kVars) if (n == v) return true;
    return false;
}

static int expectedArgs(const std::string& fn, int& minArgs, int& maxArgs) {
    struct FnSpec { const char* name; int mn; int mx; };
    static const FnSpec kFns[] = {
        {"sin", 1, 1}, {"cos", 1, 1}, {"tan", 1, 1}, {"abs", 1, 1},
        {"asin", 1, 1}, {"acos", 1, 1}, {"atan", 1, 1}, {"atan2", 2, 2},
        {"sinh", 1, 1}, {"cosh", 1, 1}, {"tanh", 1, 1},
        {"sqrt", 1, 1}, {"exp", 1, 1}, {"log", 1, 1}, {"floor", 1, 1},
        {"ceil", 1, 1}, {"round", 1, 1}, {"sign", 1, 1}, {"fract", 1, 1},
        {"noise", 1, 2}, {"rand", 0, 1},
        {"min", 2, 2}, {"max", 2, 2}, {"mod", 2, 2}, {"pow", 2, 2}, {"step", 2, 2},
        {"clamp", 3, 3}, {"lerp", 3, 3}, {"mix", 3, 3}, {"smoothstep", 3, 3}, {"if", 3, 3}
    };
    for (const auto& s : kFns) {
        if (fn == s.name) { minArgs = s.mn; maxArgs = s.mx; return 1; }
    }
    return 0;
}

class Parser {
public:
    explicit Parser(const std::vector<Token>& toks) : m_toks(toks) {}

    std::unique_ptr<Node> parse(std::string& err) {
        auto root = parseOr(err);
        if (!root) return nullptr;
        if (peek().kind != TokKind::End) {
            err = "Unexpected token '" + peek().text + "'";
            return nullptr;
        }
        return root;
    }

private:
    const std::vector<Token>& m_toks;
    size_t m_pos = 0;

    const Token& peek() const { return m_toks[std::min(m_pos, m_toks.size() - 1)]; }
    const Token& advance() { const Token& t = peek(); if (m_pos + 1 < m_toks.size()) m_pos++; return t; }
    bool match(TokKind k) { if (peek().kind == k) { advance(); return true; } return false; }

    std::unique_ptr<Node> makeBinary(TokKind op, std::unique_ptr<Node> a, std::unique_ptr<Node> b) {
        auto n = std::make_unique<Node>();
        n->kind = Node::Kind::Binary;
        n->op = op;
        n->children.push_back(std::move(a));
        n->children.push_back(std::move(b));
        return n;
    }

    std::unique_ptr<Node> parseOr(std::string& err) {
        auto left = parseAnd(err);
        if (!left) return nullptr;
        while (match(TokKind::Or)) {
            auto right = parseAnd(err);
            if (!right) return nullptr;
            left = makeBinary(TokKind::Or, std::move(left), std::move(right));
        }
        return left;
    }

    std::unique_ptr<Node> parseAnd(std::string& err) {
        auto left = parseEq(err);
        if (!left) return nullptr;
        while (match(TokKind::And)) {
            auto right = parseEq(err);
            if (!right) return nullptr;
            left = makeBinary(TokKind::And, std::move(left), std::move(right));
        }
        return left;
    }

    std::unique_ptr<Node> parseEq(std::string& err) {
        auto left = parseCmp(err);
        if (!left) return nullptr;
        while (peek().kind == TokKind::EQ || peek().kind == TokKind::NE) {
            TokKind op = advance().kind;
            auto right = parseCmp(err);
            if (!right) return nullptr;
            left = makeBinary(op, std::move(left), std::move(right));
        }
        return left;
    }

    std::unique_ptr<Node> parseCmp(std::string& err) {
        auto left = parseAdd(err);
        if (!left) return nullptr;
        while (peek().kind == TokKind::LT || peek().kind == TokKind::LE ||
               peek().kind == TokKind::GT || peek().kind == TokKind::GE) {
            TokKind op = advance().kind;
            auto right = parseAdd(err);
            if (!right) return nullptr;
            left = makeBinary(op, std::move(left), std::move(right));
        }
        return left;
    }

    std::unique_ptr<Node> parseAdd(std::string& err) {
        auto left = parseMul(err);
        if (!left) return nullptr;
        while (peek().kind == TokKind::Plus || peek().kind == TokKind::Minus) {
            TokKind op = advance().kind;
            auto right = parseMul(err);
            if (!right) return nullptr;
            left = makeBinary(op, std::move(left), std::move(right));
        }
        return left;
    }

    std::unique_ptr<Node> parseMul(std::string& err) {
        auto left = parseUnary(err);
        if (!left) return nullptr;
        while (peek().kind == TokKind::Star || peek().kind == TokKind::Slash || peek().kind == TokKind::Percent) {
            TokKind op = advance().kind;
            auto right = parseUnary(err);
            if (!right) return nullptr;
            left = makeBinary(op, std::move(left), std::move(right));
        }
        return left;
    }

    std::unique_ptr<Node> parseUnary(std::string& err) {
        if (peek().kind == TokKind::Minus || peek().kind == TokKind::Plus || peek().kind == TokKind::Bang) {
            TokKind op = advance().kind;
            auto sub = parseUnary(err);
            if (!sub) return nullptr;
            if (op == TokKind::Plus) return sub;
            auto n = std::make_unique<Node>();
            n->kind = Node::Kind::Unary;
            n->op = op;
            n->children.push_back(std::move(sub));
            return n;
        }
        return parsePow(err);
    }

    std::unique_ptr<Node> parsePow(std::string& err) {
        auto base = parsePrimary(err);
        if (!base) return nullptr;
        if (match(TokKind::Caret)) {
            auto exp = parseUnary(err);   // right-associative
            if (!exp) return nullptr;
            return makeBinary(TokKind::Caret, std::move(base), std::move(exp));
        }
        return base;
    }

    std::unique_ptr<Node> parsePrimary(std::string& err) {
        if (peek().kind == TokKind::Number) {
            auto n = std::make_unique<Node>();
            n->kind = Node::Kind::Number;
            n->value = advance().num;
            return n;
        }
        if (match(TokKind::LParen)) {
            auto inner = parseOr(err);
            if (!inner) return nullptr;
            if (!match(TokKind::RParen)) { err = "Missing ')'"; return nullptr; }
            return inner;
        }
        if (peek().kind == TokKind::Ident) {
            std::string name = advance().text;
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            if (match(TokKind::LParen)) {
                int mn = 0, mx = 0;
                if (!expectedArgs(name, mn, mx)) {
                    err = "Unknown function '" + name + "'";
                    return nullptr;
                }
                auto n = std::make_unique<Node>();
                n->kind = Node::Kind::Call;
                n->name = name;
                if (!match(TokKind::RParen)) {
                    while (true) {
                        auto arg = parseOr(err);
                        if (!arg) return nullptr;
                        n->children.push_back(std::move(arg));
                        if (match(TokKind::Comma)) continue;
                        if (match(TokKind::RParen)) break;
                        err = "Expected ',' or ')' in call to '" + name + "'";
                        return nullptr;
                    }
                }
                int argc = static_cast<int>(n->children.size());
                if (argc < mn || argc > mx) {
                    err = "Function '" + name + "' expects " + std::to_string(mn) +
                          (mn == mx ? "" : ".." + std::to_string(mx)) + " args";
                    return nullptr;
                }
                return n;
            }
            if (!isKnownVar(name)) {
                err = "Unknown variable '" + name + "'";
                return nullptr;
            }
            auto n = std::make_unique<Node>();
            n->kind = Node::Kind::Var;
            n->name = name;
            return n;
        }
        err = "Expected expression";
        return nullptr;
    }
};

struct Compiled {
    std::unique_ptr<Node> root;
    std::string error;
    bool ok = false;
};

static const Compiled& compileCached(const std::string& expr) {
    static std::unordered_map<std::string, Compiled> cache;
    auto it = cache.find(expr);
    if (it != cache.end()) return it->second;
    if (cache.size() > 256) cache.clear();

    Compiled c;
    std::string trimmed = expr;
    if (!trimmed.empty() && trimmed[0] == '=') trimmed.erase(trimmed.begin());
    std::vector<Token> toks;
    if (tokenize(trimmed, toks, c.error)) {
        Parser parser(toks);
        c.root = parser.parse(c.error);
        c.ok = (c.root != nullptr);
    }
    auto res = cache.emplace(expr, std::move(c));
    return res.first->second;
}

static double hash1(double x) {
    double s = std::sin(x * 127.1 + 311.7) * 43758.5453123;
    return s - std::floor(s);
}

static double noise1(double x) {
    double i = std::floor(x);
    double f = x - i;
    double u = f * f * (3.0 - 2.0 * f);
    return hash1(i) * (1.0 - u) + hash1(i + 1.0) * u;
}

static double lookupVar(const std::string& n, const ExprContext& ctx) {
    if (n == "pi") return 3.14159265358979323846;
    if (n == "tau") return 6.28318530717958647692;
    if (n == "e") return 2.71828182845904523536;
    if (n == "lo") return ctx.lo;
    if (n == "hi") return ctx.hi;
    if (n == "val") return ctx.current;
    if (n == "iter") return ctx.iteration;
    const AudioFrame* a = ctx.audio;
    if (!a) return 0.0;
    if (n == "t" || n == "time") return a->transportTime;
    if (n == "bpm") return a->bpm;
    if (n == "beats") return a->beats;
    if (n == "beat") return a->beat ? 1.0 : 0.0;
    if (n == "phase") return a->beatPhase;
    if (n == "bar") return a->barPhase;
    if (n == "vol" || n == "volume") return a->volume;
    if (n == "sub") return a->bands[0];
    if (n == "bass") return a->bass;
    if (n == "mid") return a->mid;
    if (n == "high" || n == "treble") return a->high;
    if (n == "onset") return a->onset;
    if (n == "centroid") return a->centroid;
    if (n == "peak") return a->peak;
    if (n == "luma") return a->imageLuma;
    if (n == "motion") return a->imageMotion;
    if (n == "xy1x") return a->xyPad[0][0];
    if (n == "xy1y") return a->xyPad[0][1];
    if (n == "xy2x") return a->xyPad[1][0];
    if (n == "xy2y") return a->xyPad[1][1];
    if (n.size() == 2 && n[0] == 'b' && n[1] >= '0' && n[1] <= '7') return a->bands[n[1] - '0'];
    if (n.size() == 3 && n[0] == 'e' && n[1] == 'q' && n[2] >= '0' && n[2] <= '7') return a->bands[n[2] - '0'];
    if (n.size() == 2 && n[0] == 'm' && n[1] >= '1' && n[1] <= '8') return a->macros[n[1] - '1'];
    if (n.size() == 2 && n[0] == 'f' && n[1] >= '1' && n[1] <= '4') return a->funcGen[n[1] - '1'];
    return 0.0;
}

static double evalNode(const Node* n, const ExprContext& ctx) {
    switch (n->kind) {
        case Node::Kind::Number: return n->value;
        case Node::Kind::Var: return lookupVar(n->name, ctx);
        case Node::Kind::Unary: {
            double v = evalNode(n->children[0].get(), ctx);
            if (n->op == TokKind::Minus) return -v;
            if (n->op == TokKind::Bang) return (std::fabs(v) < 1e-12) ? 1.0 : 0.0;
            return v;
        }
        case Node::Kind::Binary: {
            double a = evalNode(n->children[0].get(), ctx);
            double b = evalNode(n->children[1].get(), ctx);
            switch (n->op) {
                case TokKind::Plus: return a + b;
                case TokKind::Minus: return a - b;
                case TokKind::Star: return a * b;
                case TokKind::Slash: return std::fabs(b) < 1e-12 ? 0.0 : (a / b);
                case TokKind::Percent: return std::fabs(b) < 1e-12 ? 0.0 : std::fmod(a, b);
                case TokKind::Caret: return std::pow(a, b);
                case TokKind::LT: return a < b ? 1.0 : 0.0;
                case TokKind::LE: return a <= b ? 1.0 : 0.0;
                case TokKind::GT: return a > b ? 1.0 : 0.0;
                case TokKind::GE: return a >= b ? 1.0 : 0.0;
                case TokKind::EQ: return std::fabs(a - b) < 1e-9 ? 1.0 : 0.0;
                case TokKind::NE: return std::fabs(a - b) >= 1e-9 ? 1.0 : 0.0;
                case TokKind::And: return (std::fabs(a) > 1e-12 && std::fabs(b) > 1e-12) ? 1.0 : 0.0;
                case TokKind::Or: return (std::fabs(a) > 1e-12 || std::fabs(b) > 1e-12) ? 1.0 : 0.0;
                default: return 0.0;
            }
        }
        case Node::Kind::Call: {
            const std::string& f = n->name;
            auto arg = [&](size_t i) { return evalNode(n->children[i].get(), ctx); };
            if (f == "sin") return std::sin(arg(0));
            if (f == "cos") return std::cos(arg(0));
            if (f == "tan") return std::tan(arg(0));
            if (f == "asin") return std::asin(std::clamp(arg(0), -1.0, 1.0));
            if (f == "acos") return std::acos(std::clamp(arg(0), -1.0, 1.0));
            if (f == "atan") return std::atan(arg(0));
            if (f == "atan2") return std::atan2(arg(0), arg(1));
            if (f == "sinh") return std::sinh(std::clamp(arg(0), -20.0, 20.0));
            if (f == "cosh") return std::cosh(std::clamp(arg(0), -20.0, 20.0));
            if (f == "tanh") return std::tanh(arg(0));
            if (f == "abs") return std::fabs(arg(0));
            if (f == "sqrt") return std::sqrt(std::max(0.0, arg(0)));
            if (f == "exp") return std::exp(std::clamp(arg(0), -40.0, 40.0));
            if (f == "log") return std::log(std::max(1e-9, arg(0)));
            if (f == "floor") return std::floor(arg(0));
            if (f == "ceil") return std::ceil(arg(0));
            if (f == "round") return std::round(arg(0));
            if (f == "sign") { double v = arg(0); return v > 0.0 ? 1.0 : (v < 0.0 ? -1.0 : 0.0); }
            if (f == "fract") { double v = arg(0); return v - std::floor(v); }
            if (f == "min") return std::min(arg(0), arg(1));
            if (f == "max") return std::max(arg(0), arg(1));
            if (f == "mod") { double b = arg(1); if (std::fabs(b) < 1e-12) return 0.0; double r = std::fmod(arg(0), b); return r < 0 ? r + std::fabs(b) : r; }
            if (f == "pow") return std::pow(arg(0), arg(1));
            if (f == "step") return arg(1) >= arg(0) ? 1.0 : 0.0;
            if (f == "clamp") { double x = arg(0), a = arg(1), b = arg(2); return std::clamp(x, std::min(a, b), std::max(a, b)); }
            if (f == "lerp" || f == "mix") { double a = arg(0), b = arg(1), t = arg(2); return a + (b - a) * t; }
            if (f == "smoothstep") {
                double e0 = arg(0), e1 = arg(1), x = arg(2);
                double d = e1 - e0;
                double t = std::clamp(std::fabs(d) < 1e-9 ? 0.0 : (x - e0) / d, 0.0, 1.0);
                return t * t * (3.0 - 2.0 * t);
            }
            if (f == "if") return std::fabs(arg(0)) > 1e-12 ? arg(1) : arg(2);
            if (f == "rand") return n->children.empty() ? hash1((ctx.audio ? ctx.audio->transportTime : 0.0) * 60.0) : hash1(arg(0));
            if (f == "noise") {
                double x = arg(0);
                double seed = n->children.size() > 1 ? arg(1) * 17.3 : 0.0;
                return noise1(x + seed);
            }
            return 0.0;
        }
    }
    return 0.0;
}

} // namespace

bool evaluate(const std::string& expr, const ExprContext& ctx, float& outValue, std::string& outError) {
    if (expr.empty()) { outError = "Empty expression"; return false; }
    const Compiled& c = compileCached(expr);
    if (!c.ok) { outError = c.error; return false; }
    double r = evalNode(c.root.get(), ctx);
    if (!std::isfinite(r)) { outError = "Non-finite result"; return false; }
    outError.clear();
    outValue = static_cast<float>(r);
    return true;
}

bool validate(const std::string& expr, std::string& outError) {
    if (expr.empty()) { outError = "Empty expression"; return false; }
    const Compiled& c = compileCached(expr);
    outError = c.error;
    return c.ok;
}

} // namespace Expression
} // namespace Fractal
