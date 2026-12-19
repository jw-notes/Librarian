// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 jw-notes <https://github.com/jw-notes>
// This file is part of Librarian. Additional terms under GPLv3 section 7
// and third-party notices: see the NOTICE file.

#include "gfx/bidi.h"

#include <algorithm>

#include "core/text.h"

namespace gfx {

namespace {

// Arabic letters and their joined shapes: {letter, isolated, final, initial,
// medial}; 0 where the letter does not join on that side.
struct Forms {
    uint16_t cp, isolated, final, initial, medial;
};
const Forms kForms[] = {
    {0x0621, 0xFE80, 0x0000, 0x0000, 0x0000}, {0x0622, 0xFE81, 0xFE82, 0x0000, 0x0000},
    {0x0623, 0xFE83, 0xFE84, 0x0000, 0x0000}, {0x0624, 0xFE85, 0xFE86, 0x0000, 0x0000},
    {0x0625, 0xFE87, 0xFE88, 0x0000, 0x0000}, {0x0626, 0xFE89, 0xFE8A, 0xFE8B, 0xFE8C},
    {0x0627, 0xFE8D, 0xFE8E, 0x0000, 0x0000}, {0x0628, 0xFE8F, 0xFE90, 0xFE91, 0xFE92},
    {0x0629, 0xFE93, 0xFE94, 0x0000, 0x0000}, {0x062A, 0xFE95, 0xFE96, 0xFE97, 0xFE98},
    {0x062B, 0xFE99, 0xFE9A, 0xFE9B, 0xFE9C}, {0x062C, 0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0},
    {0x062D, 0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4}, {0x062E, 0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8},
    {0x062F, 0xFEA9, 0xFEAA, 0x0000, 0x0000}, {0x0630, 0xFEAB, 0xFEAC, 0x0000, 0x0000},
    {0x0631, 0xFEAD, 0xFEAE, 0x0000, 0x0000}, {0x0632, 0xFEAF, 0xFEB0, 0x0000, 0x0000},
    {0x0633, 0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4}, {0x0634, 0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8},
    {0x0635, 0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC}, {0x0636, 0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0},
    {0x0637, 0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4}, {0x0638, 0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8},
    {0x0639, 0xFEC9, 0xFECA, 0xFECB, 0xFECC}, {0x063A, 0xFECD, 0xFECE, 0xFECF, 0xFED0},
    {0x0641, 0xFED1, 0xFED2, 0xFED3, 0xFED4}, {0x0642, 0xFED5, 0xFED6, 0xFED7, 0xFED8},
    {0x0643, 0xFED9, 0xFEDA, 0xFEDB, 0xFEDC}, {0x0644, 0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0},
    {0x0645, 0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4}, {0x0646, 0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8},
    {0x0647, 0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC}, {0x0648, 0xFEED, 0xFEEE, 0x0000, 0x0000},
    {0x0649, 0xFEEF, 0xFEF0, 0xFBE8, 0xFBE9}, {0x064A, 0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4},
    {0x0671, 0xFB50, 0xFB51, 0x0000, 0x0000}, {0x0677, 0xFBDD, 0x0000, 0x0000, 0x0000},
    {0x0679, 0xFB66, 0xFB67, 0xFB68, 0xFB69}, {0x067A, 0xFB5E, 0xFB5F, 0xFB60, 0xFB61},
    {0x067B, 0xFB52, 0xFB53, 0xFB54, 0xFB55}, {0x067E, 0xFB56, 0xFB57, 0xFB58, 0xFB59},
    {0x067F, 0xFB62, 0xFB63, 0xFB64, 0xFB65}, {0x0680, 0xFB5A, 0xFB5B, 0xFB5C, 0xFB5D},
    {0x0683, 0xFB76, 0xFB77, 0xFB78, 0xFB79}, {0x0684, 0xFB72, 0xFB73, 0xFB74, 0xFB75},
    {0x0686, 0xFB7A, 0xFB7B, 0xFB7C, 0xFB7D}, {0x0687, 0xFB7E, 0xFB7F, 0xFB80, 0xFB81},
    {0x0688, 0xFB88, 0xFB89, 0x0000, 0x0000}, {0x068C, 0xFB84, 0xFB85, 0x0000, 0x0000},
    {0x068D, 0xFB82, 0xFB83, 0x0000, 0x0000}, {0x068E, 0xFB86, 0xFB87, 0x0000, 0x0000},
    {0x0691, 0xFB8C, 0xFB8D, 0x0000, 0x0000}, {0x0698, 0xFB8A, 0xFB8B, 0x0000, 0x0000},
    {0x06A4, 0xFB6A, 0xFB6B, 0xFB6C, 0xFB6D}, {0x06A6, 0xFB6E, 0xFB6F, 0xFB70, 0xFB71},
    {0x06A9, 0xFB8E, 0xFB8F, 0xFB90, 0xFB91}, {0x06AD, 0xFBD3, 0xFBD4, 0xFBD5, 0xFBD6},
    {0x06AF, 0xFB92, 0xFB93, 0xFB94, 0xFB95}, {0x06B1, 0xFB9A, 0xFB9B, 0xFB9C, 0xFB9D},
    {0x06B3, 0xFB96, 0xFB97, 0xFB98, 0xFB99}, {0x06BA, 0xFB9E, 0xFB9F, 0x0000, 0x0000},
    {0x06BB, 0xFBA0, 0xFBA1, 0xFBA2, 0xFBA3}, {0x06BE, 0xFBAA, 0xFBAB, 0xFBAC, 0xFBAD},
    {0x06C0, 0xFBA4, 0xFBA5, 0x0000, 0x0000}, {0x06C1, 0xFBA6, 0xFBA7, 0xFBA8, 0xFBA9},
    {0x06C5, 0xFBE0, 0xFBE1, 0x0000, 0x0000}, {0x06C6, 0xFBD9, 0xFBDA, 0x0000, 0x0000},
    {0x06C7, 0xFBD7, 0xFBD8, 0x0000, 0x0000}, {0x06C8, 0xFBDB, 0xFBDC, 0x0000, 0x0000},
    {0x06C9, 0xFBE2, 0xFBE3, 0x0000, 0x0000}, {0x06CB, 0xFBDE, 0xFBDF, 0x0000, 0x0000},
    {0x06CC, 0xFBFC, 0xFBFD, 0xFBFE, 0xFBFF}, {0x06D0, 0xFBE4, 0xFBE5, 0xFBE6, 0xFBE7},
    {0x06D2, 0xFBAE, 0xFBAF, 0x0000, 0x0000}, {0x06D3, 0xFBB0, 0xFBB1, 0x0000, 0x0000},
};

const Forms* forms_of(uint32_t cp) {
    const Forms* end = kForms + sizeof kForms / sizeof kForms[0];
    const Forms* f = std::lower_bound(kForms, end, cp, [](const Forms& a, uint32_t v) { return a.cp < v; });
    return f != end && f->cp == cp ? f : nullptr;
}

bool in(uint32_t cp, uint32_t a, uint32_t b) { return cp >= a && cp <= b; }

// Marks drawn on the letter before them.
bool is_mark(uint32_t cp) {
    return in(cp, 0x0300, 0x036F) || in(cp, 0x0591, 0x05BD) || cp == 0x05BF || in(cp, 0x05C1, 0x05C2) ||
           in(cp, 0x05C4, 0x05C5) || cp == 0x05C7 || in(cp, 0x0610, 0x061A) || in(cp, 0x064B, 0x065F) || cp == 0x0670 ||
           in(cp, 0x06D6, 0x06DC) || in(cp, 0x06DF, 0x06E4) || in(cp, 0x06E7, 0x06E8) || in(cp, 0x06EA, 0x06ED) ||
           in(cp, 0x08D3, 0x08E1) || in(cp, 0x08E3, 0x08FF) || in(cp, 0xFE00, 0xFE0F) || in(cp, 0x20D0, 0x20F0);
}

// Characters with no shape of their own.
bool is_invisible(uint32_t cp) {
    return cp == 0xAD || cp == 0x061C || in(cp, 0x200B, 0x200F) || in(cp, 0x202A, 0x202E) || in(cp, 0x2060, 0x2069) ||
           cp == 0xFEFF || in(cp, 0xFE00, 0xFE0F);
}

enum Type : uint8_t { L, R, AL, EN, AN, ES, ET, CS, NSM, WS, ON };

Type type_of(uint32_t cp) {
    if (cp < 0x80) {
        if (in(cp, 'a', 'z') || in(cp, 'A', 'Z')) return L;
        if (in(cp, '0', '9')) return EN;
        if (cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r') return WS;
        if (cp == '+' || cp == '-') return ES;
        if (cp == '#' || cp == '$' || cp == '%') return ET;
        if (cp == ',' || cp == '.' || cp == '/' || cp == ':') return CS;
        return ON;
    }
    if (cp == 0x200E) return L;
    if (cp == 0x200F) return R;
    if (cp == 0x061C) return AL;
    if (is_mark(cp) || is_invisible(cp)) return NSM;  // takes the type of what it follows
    if (cp < 0x0590) {
        if (cp == 0xA0) return CS;
        if (in(cp, 0xA2, 0xA5) || cp == 0xB0 || cp == 0xB1) return ET;
        if (cp == 0xB2 || cp == 0xB3 || cp == 0xB9) return EN;
        if (in(cp, 0x80, 0xBF)) return cp == 0xAA || cp == 0xB5 || cp == 0xBA ? L : ON;
        return cp == 0xD7 || cp == 0xF7 ? ON : L;
    }
    if (cp <= 0x05FF) return R;
    if (cp <= 0x07BF) {
        if (cp <= 0x0605 || in(cp, 0x0660, 0x0669) || cp == 0x066B || cp == 0x066C || cp == 0x06DD) return AN;
        if (in(cp, 0x06F0, 0x06F9)) return EN;
        if (cp == 0x0609 || cp == 0x060A || cp == 0x066A) return ET;
        if (cp == 0x060C) return CS;
        if (cp == 0x0606 || cp == 0x0607 || cp == 0x060E || cp == 0x060F || cp == 0x06DE || cp == 0x06E9) return ON;
        return AL;
    }
    if (cp <= 0x085F) return R;
    if (cp <= 0x08FF) return AL;
    if (in(cp, 0x2000, 0x200A) || cp == 0x2028 || cp == 0x205F || cp == 0x3000) return WS;
    if (cp == 0x202F || cp == 0x2044) return CS;
    if (in(cp, 0x2030, 0x2034) || in(cp, 0x20A0, 0x20CF)) return ET;
    if (cp == 0x2212) return ES;
    if (cp == 0x2070 || in(cp, 0x2074, 0x2079) || in(cp, 0x2080, 0x2089)) return EN;
    if (in(cp, 0x2010, 0x2070) || in(cp, 0x207A, 0x208E) || in(cp, 0x2190, 0x2BFF) || in(cp, 0x3001, 0x3020)) return ON;
    if (in(cp, 0xFB1D, 0xFB4F)) return R;
    if (cp == 0xFD3E || cp == 0xFD3F || cp == 0xFFFD) return ON;
    if (in(cp, 0xFB50, 0xFDFF) || in(cp, 0xFE70, 0xFEFE)) return AL;
    return L;
}

// The character shown instead where text runs right to left; 0: none.
uint32_t mirror_of(uint32_t cp) {
    static const uint16_t pairs[][2] = {{'(', ')'},       {'[', ']'},       {'{', '}'},       {'<', '>'},
                                        {0xAB, 0xBB},     {0x2039, 0x203A}, {0x2045, 0x2046}, {0x2264, 0x2265},
                                        {0x27E8, 0x27E9}, {0x3008, 0x3009}, {0x300A, 0x300B}};
    for (const auto& p : pairs) {
        if (cp == p[0]) return p[1];
        if (cp == p[1]) return p[0];
    }
    return 0;
}

struct Line {
    std::vector<uint32_t> cp;
    std::vector<size_t> at;  // byte offsets; one more than cp
    std::vector<uint8_t> level;
};

Line resolve(std::string_view text, bool rtl) {
    Line line;
    for (size_t i = 0; i < text.size();) {
        line.at.push_back(i);
        line.cp.push_back(lib::utf8_next(text, i));
    }
    line.at.push_back(text.size());
    const size_t n = line.cp.size();
    const Type base = rtl ? R : L;
    std::vector<Type> t(n), original(n);
    for (size_t i = 0; i < n; ++i) original[i] = t[i] = type_of(line.cp[i]);

    // Not in the standard: a size ("1.5 MB") is one number, read left to right.
    // After Arabic text its digits would otherwise part from the unit, which
    // would also pull what follows to its side.
    bool latin = !rtl;
    for (size_t i = 1; i + 2 < n; ++i) {
        const Type before = t[i - 1];
        if (before == L || before == R || before == AL) latin = before == L;
        if (latin || t[i] != WS || before != EN || line.cp[i + 2] != 'B') continue;
        const uint32_t unit = line.cp[i + 1];
        if ((unit != 'K' && unit != 'M' && unit != 'G' && unit != 'T') || (i + 3 < n && t[i + 3] == L)) continue;
        t[i] = t[i + 1] = t[i + 2] = AN;
        for (size_t k = i; k-- > 0 && (t[k] == EN || line.cp[k] == '.' || line.cp[k] == ',');) t[k] = AN;
    }

    // W1-W3: marks follow their letter; digits after Arabic are Arabic numbers.
    Type previous = base, strong = base;
    for (size_t i = 0; i < n; ++i) {
        if (t[i] == NSM) t[i] = previous;
        previous = t[i];
        if (t[i] == L || t[i] == R || t[i] == AL) strong = t[i];
        else if (t[i] == EN && strong == AL) t[i] = AN;
    }
    for (auto& v : t)
        if (v == AL) v = R;
    // W4: one separator inside a number belongs to it.
    for (size_t i = 1; i + 1 < n; ++i) {
        if (t[i] == ES && t[i - 1] == EN && t[i + 1] == EN) t[i] = EN;
        else if (t[i] == CS && t[i - 1] == t[i + 1] && (t[i - 1] == EN || t[i - 1] == AN)) t[i] = t[i - 1];
    }
    // W5-W6: "%", "$" beside a number belong to it; other separators are neutral.
    for (size_t i = 0; i < n;) {
        if (t[i] != ET) {
            ++i;
            continue;
        }
        size_t end = i;
        while (end < n && t[end] == ET) ++end;
        const bool number = (i > 0 && t[i - 1] == EN) || (end < n && t[end] == EN);
        for (; i < end; ++i) t[i] = number ? EN : ON;
    }
    for (auto& v : t)
        if (v == ES || v == CS) v = ON;
    // W7: numbers in left-to-right text are part of it.
    strong = base;
    for (auto& v : t) {
        if (v == L || v == R) strong = v;
        else if (v == EN && strong == L) v = L;
    }
    const auto side = [](Type v) { return v == L ? L : v == R || v == EN || v == AN ? R : ON; };

    // N0: a pair of brackets takes one direction.
    struct Open {
        uint32_t close;
        size_t at;
    };
    std::vector<Open> stack;
    std::vector<std::pair<size_t, size_t>> pairs;
    for (size_t i = 0; i < n; ++i) {
        const uint32_t cp = line.cp[i];
        if (t[i] != ON) continue;
        if (cp == '(' || cp == '[' || cp == '{') {
            stack.push_back({mirror_of(cp), i});
        } else if (cp == ')' || cp == ']' || cp == '}') {
            for (size_t k = stack.size(); k-- > 0;)
                if (stack[k].close == cp) {
                    pairs.push_back({stack[k].at, i});
                    stack.resize(k);
                    break;
                }
        }
    }
    std::sort(pairs.begin(), pairs.end());
    for (const auto& p : pairs) {
        bool same = false, other = false;
        for (size_t i = p.first + 1; i < p.second; ++i) {
            const Type s = side(t[i]);
            if (s == base) same = true;
            else if (s != ON) other = true;
        }
        if (!same && !other) continue;
        Type to = base;
        if (!same) {
            Type before = base;
            for (size_t i = p.first; i-- > 0;)
                if (side(t[i]) != ON) {
                    before = side(t[i]);
                    break;
                }
            to = before;  // the other direction only where the text before has it too
        }
        t[p.first] = t[p.second] = to;
    }
    // N1-N2: neutrals between two of a kind join them; others follow the paragraph.
    for (size_t i = 0; i < n;) {
        if (side(t[i]) != ON) {
            ++i;
            continue;
        }
        size_t end = i;
        while (end < n && side(t[end]) == ON) ++end;
        const Type before = i ? side(t[i - 1]) : base, after = end < n ? side(t[end]) : base;
        for (; i < end; ++i) t[i] = before == after ? before : base;
    }
    // I1-I2, and L1: spaces at the end of the line follow the paragraph.
    line.level.resize(n);
    for (size_t i = 0; i < n; ++i) {
        if (rtl) line.level[i] = t[i] == R ? 1 : 2;
        else line.level[i] = t[i] == L ? 0 : t[i] == R ? 1 : 2;
    }
    for (size_t i = n; i-- > 0 && (original[i] == WS || is_invisible(line.cp[i]));) line.level[i] = rtl ? 1 : 0;
    return line;
}

// L2: `level` of each item in reading order -> item numbers as drawn.
std::vector<size_t> reorder(const std::vector<uint8_t>& level) {
    std::vector<size_t> order(level.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    for (int l = 2; l >= 1; --l)
        for (size_t i = 0; i < level.size();) {
            if (level[i] < l) {
                ++i;
                continue;
            }
            size_t end = i;
            while (end < level.size() && level[end] >= l) ++end;
            std::reverse(order.begin() + (long)i, order.begin() + (long)end);
            i = end;
        }
    return order;
}

}  // namespace

bool is_arabic(uint32_t cp) {
    return in(cp, 0x0600, 0x06FF) || in(cp, 0x0750, 0x077F) || in(cp, 0x08A0, 0x08FF) || in(cp, 0xFB50, 0xFDFF) ||
           in(cp, 0xFE70, 0xFEFE);
}

bool needs_bidi(std::string_view s) {
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char a = (unsigned char)s[i];
        if (a < 0xD6) continue;  // (continuation bytes too)
        const unsigned char b = i + 1 < s.size() ? (unsigned char)s[i + 1] : 0;
        const unsigned char c = i + 2 < s.size() ? (unsigned char)s[i + 2] : 0;
        if (a == 0xD6 ? b >= 0x90 : a <= 0xDF) return true;                          // U+0590..07FF
        if (a == 0xE0 && b >= 0xA0 && b <= 0xA3) return true;                         // U+0800..08FF
        if (a == 0xE2 && b == 0x80 && (c == 0x8E || c == 0x8F)) return true;          // the marks above
        if (a == 0xEF && ((b == 0xAC && c >= 0x9D) || (b >= 0xAD && b <= 0xB7))) return true;
        if (a == 0xEF && ((b == 0xB9 && c >= 0xB0) || b == 0xBA || (b == 0xBB && c != 0xBF))) return true;
    }
    return false;
}

int first_direction(std::string_view text) {
    for (size_t i = 0; i < text.size();) {
        const Type t = type_of(lib::utf8_next(text, i));
        if (t == L) return -1;
        if (t == R || t == AL) return 1;
    }
    return 0;
}

bool has_rtl(std::string_view text) {
    if (!needs_bidi(text)) return false;
    for (size_t i = 0; i < text.size();) {
        const Type t = type_of(lib::utf8_next(text, i));
        if (t == R || t == AL) return true;
    }
    return false;
}

std::vector<VisualGlyph> visual_order(std::string_view text, bool rtl) {
    const Line line = resolve(text, rtl);
    const size_t n = line.cp.size();
    // Letters with the marks on them, in reading order.
    struct Cluster {
        uint32_t cp;
        size_t from;          // index in line.cp
        std::vector<uint32_t> marks;
        bool cut_before;      // a zero-width non-joiner precedes it
        bool join_before;     // a zero-width joiner precedes it
        bool join_after = false;
    };
    std::vector<Cluster> clusters;
    std::vector<uint8_t> level;
    bool cut = false, join = false;
    for (size_t i = 0; i < n; ++i) {
        const uint32_t cp = line.cp[i];
        if (cp == 0x200C) cut = true;
        if (cp == 0x200D) {
            join = true;
            if (!clusters.empty()) clusters.back().join_after = true;
        }
        if (is_invisible(cp)) continue;
        if (is_mark(cp) && !clusters.empty()) {
            clusters.back().marks.push_back(cp);
            continue;
        }
        clusters.push_back({cp, i, {}, cut, join});
        level.push_back(line.level[i]);
        cut = join = false;
    }
    // Joining: a letter connects to the next when it has an initial shape and
    // the next one a final shape; the stretcher (tatweel) connects both ways.
    const auto joins_next = [](uint32_t cp) {
        const Forms* f = forms_of(cp);
        return cp == 0x0640 || (f && f->initial);
    };
    const auto joins_previous = [](uint32_t cp) {
        const Forms* f = forms_of(cp);
        return cp == 0x0640 || (f && f->final);
    };
    std::vector<uint32_t> shaped(clusters.size());
    for (size_t i = 0; i < clusters.size(); ++i) {
        const Cluster& c = clusters[i];
        shaped[i] = c.cp;
        const Forms* f = forms_of(c.cp);
        if (!f) continue;
        const bool before = f->final && (c.join_before || (i > 0 && !c.cut_before && joins_next(clusters[i - 1].cp)));
        const bool after = f->initial && (c.join_after || (i + 1 < clusters.size() && !clusters[i + 1].cut_before &&
                                                           joins_previous(clusters[i + 1].cp)));
        shaped[i] = before && after ? f->medial : before ? f->final : after ? f->initial : f->isolated;
    }
    // Lam and alef are always written as one shape.
    std::vector<uint8_t> dropped(clusters.size(), 0);
    for (size_t i = 0; i + 1 < clusters.size(); ++i) {
        if (clusters[i].cp != 0x0644 || clusters[i + 1].cut_before) continue;
        const uint32_t alef = clusters[i + 1].cp;
        const uint32_t ligature = alef == 0x0622 ? 0xFEF5 : alef == 0x0623 ? 0xFEF7 : alef == 0x0625 ? 0xFEF9 : alef == 0x0627 ? 0xFEFB : 0;
        if (!ligature) continue;
        const bool joined = shaped[i] == 0xFEE0;  // lam, medial: joined to the letter before
        shaped[i] = ligature + (joined ? 1 : 0);
        clusters[i].marks.insert(clusters[i].marks.end(), clusters[i + 1].marks.begin(), clusters[i + 1].marks.end());
        dropped[i + 1] = 1;
    }
    std::vector<VisualGlyph> out;
    out.reserve(n);
    for (size_t i : reorder(level)) {
        if (dropped[i]) continue;
        uint32_t cp = shaped[i];
        if (level[i] & 1)
            if (const uint32_t m = mirror_of(cp)) cp = m;
        out.push_back({cp, false});
        for (uint32_t m : clusters[i].marks) out.push_back({m, true});
    }
    return out;
}

std::vector<BidiSpan> bidi_spans(std::string_view text, bool rtl) {
    const Line line = resolve(text, rtl);
    std::vector<BidiSpan> spans;
    std::vector<uint8_t> level;
    for (size_t i = 0; i < line.cp.size(); ++i) {
        if (!spans.empty() && level.back() == line.level[i]) {
            spans.back().end = line.at[i + 1];
        } else {
            spans.push_back({line.at[i], line.at[i + 1], (line.level[i] & 1) != 0});
            level.push_back(line.level[i]);
        }
    }
    std::vector<BidiSpan> out;
    for (size_t i : reorder(level)) out.push_back(spans[i]);
    return out;
}

}  // namespace gfx
