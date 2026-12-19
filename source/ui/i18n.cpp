// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 jw-notes <https://github.com/jw-notes>
// This file is part of Librarian. Additional terms under GPLv3 section 7
// and third-party notices: see the NOTICE file.

#include "ui/i18n.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <unordered_map>
#include <vector>

#include "core/log.h"
#include "core/text.h"
#include "platform/platform.h"
#include "services/settings.h"

namespace ui {

// i18n_catalog.cpp: {English, 日本語, Português (Brasil), Deutsch, Français, Español, العربية}.
struct CatalogEntry {
    const char* text[(int)Lang::Count];
};
extern const CatalogEntry kCatalog[];
extern const size_t kCatalogSize;

namespace {

Lang g_lang = Lang::En;

const char* kCodes[] = {"en", "ja", "pt-BR", "de", "fr", "es", "ar"};
const char* kNames[] = {"English", "日本語", "Português (Brasil)", "Deutsch", "Français", "Español", "العربية"};

const std::unordered_map<std::string, const CatalogEntry*>& index() {
    static std::unordered_map<std::string, const CatalogEntry*> map = [] {
        std::unordered_map<std::string, const CatalogEntry*> m;
        for (size_t i = 0; i < kCatalogSize; ++i) m[kCatalog[i].text[0]] = &kCatalog[i];
        return m;
    }();
    return map;
}

int code_index(const std::string& code) {
    for (int i = 0; i < (int)Lang::Count; ++i)
        if (code == kCodes[i]) return i;
    return -1;
}

Lang system_language() {
    const int i = code_index(platform::system_language());
    return i < 0 ? Lang::En : (Lang)i;
}

// The printf conversions of a format, in order ("%s%d").
std::string conversions(const char* s) {
    std::string out;
    for (const char* p = s; *p; ++p) {
        if (*p != '%') continue;
        ++p;
        if (*p == '%') continue;
        while (*p && strchr("-+ #0123456789.lhzjt", *p)) ++p;
        if (*p) out += *p;
        else break;
    }
    return out;
}

// A format cut at its conversions: its pieces of plain text.
std::vector<std::string> split_format(const char* s) {
    std::vector<std::string> out(1);
    for (const char* p = s; *p; ++p) {
        if (*p != '%') {
            out.back() += *p;
        } else if (p[1] == '%') {
            out.back() += *p++;
        } else {
            ++p;
            while (*p && strchr("-+ #0123456789.lhzjt", *p)) ++p;
            if (!*p) break;
            out.emplace_back();
        }
    }
    return out;
}

struct Pattern {
    std::vector<std::string> pieces;
    size_t letters = 0;
    const CatalogEntry* entry = nullptr;
};

// The formats long enough to recognise a sentence by.
const std::vector<Pattern>& patterns() {
    static const std::vector<Pattern> all = [] {
        std::vector<Pattern> v;
        for (size_t i = 0; i < kCatalogSize; ++i) {
            Pattern p;
            p.pieces = split_format(kCatalog[i].text[0]);
            for (const auto& s : p.pieces) p.letters += s.size();
            p.entry = &kCatalog[i];
            if (p.pieces.size() > 1 && p.letters >= 12) v.push_back(std::move(p));
        }
        return v;
    }();
    return all;
}

bool match(const Pattern& p, const std::string& text, std::vector<std::string>& values) {
    values.clear();
    const std::string &first = p.pieces.front(), &last = p.pieces.back();
    if (text.size() < p.letters || text.compare(0, first.size(), first) != 0 ||
        text.compare(text.size() - last.size(), last.size(), last) != 0)
        return false;
    const size_t end = text.size() - last.size();
    size_t at = first.size();
    for (size_t i = 1; i + 1 < p.pieces.size(); ++i) {
        const size_t found = text.find(p.pieces[i], at);
        if (found == std::string::npos || found + p.pieces[i].size() > end) return false;
        values.push_back(text.substr(at, found - at));
        at = found + p.pieces[i].size();
    }
    if (at > end) return false;
    values.push_back(text.substr(at, end - at));
    return true;
}

}  // namespace

const char* T(const char* en) {
    if (!en || !*en || g_lang == Lang::En) return en;
    const auto& m = index();
    auto it = m.find(en);
    if (it == m.end()) return en;
    const char* t = it->second->text[(int)g_lang];
    return t && *t ? t : en;
}

std::string T(const std::string& en) {
    if (en.empty() || g_lang == Lang::En) return en;
    const auto& m = index();
    auto it = m.find(en);
    if (it == m.end()) return en;
    const char* t = it->second->text[(int)g_lang];
    return t && *t ? std::string(t) : en;
}

std::string TF(const char* en, ...) {
    const char* format = T(en);
    va_list args, again;
    va_start(args, en);
    va_copy(again, args);
    const int n = vsnprintf(nullptr, 0, format, args);
    va_end(args);
    std::string out(n > 0 ? (size_t)n + 1 : 1, '\0');
    if (n > 0) vsnprintf(&out[0], out.size(), format, again);
    va_end(again);
    out.pop_back();
    return out;
}

std::string TM(const std::string& en) {
    if (en.empty() || g_lang == Lang::En) return en;
    if (index().count(en)) return T(en);
    // The format sharing the most text with it.
    const Pattern* best = nullptr;
    std::vector<std::string> values, v;
    for (const Pattern& p : patterns())
        if ((!best || p.letters > best->letters) && match(p, en, v)) {
            best = &p;
            values = v;
        }
    if (!best) return en;
    const auto pieces = split_format(best->entry->text[(int)g_lang]);
    std::string out = pieces[0];
    for (size_t i = 1; i < pieces.size(); ++i) {
        // A value may be a message itself ("...: The file could not be read."),
        // or what was being done ("Connecting failed (error ...).").
        const std::string& value = values[i - 1];
        const bool task = i == 1 && best->pieces[0].empty() && lib::starts_with(best->pieces[1], " failed (");
        out += (!value.empty() && value.back() == '.' ? TM(value) : task ? T(value) : value) + pieces[i];
    }
    return out;
}

Lang current_language() { return g_lang; }
bool interface_rtl() { return g_lang == Lang::Ar; }

void language_apply() {
    const int i = code_index(svc::settings().language);
    g_lang = i >= 0 ? (Lang)i : system_language();
    LOG("language: %s%s", kCodes[(int)g_lang], i >= 0 ? "" : " (the console's)");
}

// Auto, then each language.
void language_step(int dir) {
    int pref = code_index(svc::settings().language);  // -1: auto
    const int n = (int)Lang::Count + 1;
    pref = ((pref + 1) + dir + n) % n - 1;
    svc::settings().language = pref < 0 ? "auto" : kCodes[pref];
    language_apply();
}

std::string language_label() {
    const int i = code_index(svc::settings().language);
    if (i >= 0) return kNames[i];
    return std::string(T("Auto")) + " (" + kNames[(int)system_language()] + ")";
}

CatalogCheck check_catalog() {
    CatalogCheck c;
    c.entries = kCatalogSize;
    std::unordered_map<std::string, int> seen;
    for (size_t i = 0; i < kCatalogSize; ++i) {
        const CatalogEntry& e = kCatalog[i];
        if (++seen[e.text[0]] > 1) {
            c.problem = std::string("twice: ") + e.text[0];
            return c;
        }
        const std::string want = conversions(e.text[0]);
        for (int l = 1; l < (int)Lang::Count; ++l) {
            if (!e.text[l] || !*e.text[l]) {
                c.problem = std::string("no ") + kCodes[l] + ": " + e.text[0];
                return c;
            }
            if (conversions(e.text[l]) != want) {
                c.problem = std::string("conversions differ in ") + kCodes[l] + ": " + e.text[0];
                return c;
            }
        }
    }
    return c;
}

}  // namespace ui
