// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 jw-notes <https://github.com/jw-notes>
// This file is part of Librarian. Additional terms under GPLv3 section 7
// and third-party notices: see the NOTICE file.

#pragma once
// Right-to-left text: the order its characters are drawn in (the Unicode
// Bidirectional Algorithm, UAX #9, without explicit embeddings) and the joined
// shapes of Arabic letters (Arabic, Persian, Urdu), taken from the Arabic
// Presentation Forms the Noto Arabic fonts map. Strings stay in reading order
// everywhere else; only drawing and measuring (gfx/font.cpp) and line layout
// (doc/layout.cpp) come here.
#include <stddef.h>
#include <stdint.h>

#include <string>
#include <string_view>
#include <vector>

namespace gfx {

constexpr const char* kLrm = "\xE2\x80\x8E";  // invisible; makes a string left to right
constexpr const char* kRlm = "\xE2\x80\x8F";  // invisible; makes a string right to left

// Whether drawing `text` needs this module at all (a quick byte scan).
bool needs_bidi(std::string_view text);
bool is_arabic(uint32_t cp);

// The first letter with a direction: 1 right to left, -1 left to right, 0 none.
int first_direction(std::string_view text);
// Whether any letter runs right to left.
bool has_rtl(std::string_view text);

// One character to draw. A mark (a vowel sign) sits on the glyph before it.
struct VisualGlyph {
    uint32_t cp;
    bool mark;
};
// `text` (one line) shaped, left to right as drawn. `rtl`: its paragraph's direction.
std::vector<VisualGlyph> visual_order(std::string_view text, bool rtl);

// The stretches of one direction in a line, left to right as drawn.
struct BidiSpan {
    size_t begin, end;  // bytes
    bool rtl;
};
std::vector<BidiSpan> bidi_spans(std::string_view text, bool rtl);

}  // namespace gfx
