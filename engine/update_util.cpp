// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "update_util.h"

#include <cctype>
#include <vector>

namespace cj {

static std::vector<long> SplitVersion(const std::string& s) {
    std::vector<long> parts;
    size_t i = 0;
    while (i < s.size()) {
        if (std::isdigit(static_cast<unsigned char>(s[i]))) {
            long v = 0;
            while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
                v = v * 10 + (s[i] - '0');
                if (v > 100000000) v = 100000000;
                ++i;
            }
            parts.push_back(v);
            if (i < s.size() && s[i] == '.') ++i; else break;   // 遇到「.」以外的字元就停(例如 -beta)
        } else {
            break;
        }
    }
    return parts;
}

int CompareVersions(const std::string& a, const std::string& b) {
    auto pa = SplitVersion(a), pb = SplitVersion(b);
    size_t n = pa.size() > pb.size() ? pa.size() : pb.size();
    for (size_t i = 0; i < n; ++i) {
        long x = i < pa.size() ? pa[i] : 0, y = i < pb.size() ? pb[i] : 0;
        if (x != y) return x < y ? -1 : 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// 極簡 JSON 字串讀取(只支援我們需要的頂層 "key": "string value")
// ---------------------------------------------------------------------------
static void AppendUtf8(std::string& out, unsigned cp) {
    if (cp < 0x80) out.push_back(static_cast<char>(cp));
    else if (cp < 0x800) { out.push_back(static_cast<char>(0xC0 | (cp >> 6))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
    else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

static bool Hex4(const std::string& s, size_t i, unsigned* v) {
    if (i + 4 > s.size()) return false;
    unsigned r = 0;
    for (size_t k = 0; k < 4; ++k) {
        char c = s[i + k];
        r <<= 4;
        if (c >= '0' && c <= '9') r |= c - '0';
        else if (c >= 'a' && c <= 'f') r |= c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') r |= c - 'A' + 10;
        else return false;
    }
    *v = r;
    return true;
}

// 從 pos(必須指向開頭的雙引號)讀一個 JSON 字串;成功時 pos 移到結尾引號之後
static bool ReadJsonString(const std::string& s, size_t* pos, std::string* out) {
    size_t i = *pos;
    if (i >= s.size() || s[i] != '"') return false;
    ++i;
    out->clear();
    while (i < s.size()) {
        char c = s[i];
        if (c == '"') { *pos = i + 1; return true; }
        if (c == '\\') {
            if (++i >= s.size()) return false;
            switch (s[i]) {
                case '"': out->push_back('"'); break;
                case '\\': out->push_back('\\'); break;
                case '/': out->push_back('/'); break;
                case 'b': out->push_back('\b'); break;
                case 'f': out->push_back('\f'); break;
                case 'n': out->push_back('\n'); break;
                case 'r': out->push_back('\r'); break;
                case 't': out->push_back('\t'); break;
                case 'u': {
                    unsigned cp;
                    if (!Hex4(s, i + 1, &cp)) return false;
                    i += 4;
                    if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 < s.size() && s[i + 1] == '\\' && s[i + 2] == 'u') {
                        unsigned lo;
                        if (Hex4(s, i + 3, &lo) && lo >= 0xDC00 && lo <= 0xDFFF) {
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                            i += 6;
                        }
                    }
                    AppendUtf8(*out, cp);
                    break;
                }
                default: return false;
            }
            ++i;
        } else {
            out->push_back(c);
            ++i;
        }
    }
    return false;   // 沒有結尾引號
}

// 找頂層的 "key": "value"(跳過巢狀字串內容,避免誤判);沒找到回傳 false
static bool FindStringValue(const std::string& s, const std::string& key, std::string* value) {
    size_t i = 0;
    int depth = 0;
    while (i < s.size()) {
        char c = s[i];
        if (c == '{' || c == '[') { ++depth; ++i; continue; }
        if (c == '}' || c == ']') { --depth; ++i; continue; }
        if (c == '"') {
            std::string str;
            size_t p = i;
            if (!ReadJsonString(s, &p, &str)) return false;
            size_t q = p;
            while (q < s.size() && std::isspace(static_cast<unsigned char>(s[q]))) ++q;
            if (depth == 1 && q < s.size() && s[q] == ':' && str == key) {
                ++q;
                while (q < s.size() && std::isspace(static_cast<unsigned char>(s[q]))) ++q;
                return ReadJsonString(s, &q, value);
            }
            i = p;
            continue;
        }
        ++i;
    }
    return false;
}

static std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

bool ParseGitHubRelease(const std::string& input, UpdateInfo* out, std::string* error) {
    auto fail = [&](const char* msg) { if (error) *error = msg; return false; };
    std::string s = input;
    if (s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xEF && static_cast<unsigned char>(s[1]) == 0xBB &&
        static_cast<unsigned char>(s[2]) == 0xBF)
        s.erase(0, 3);   // UTF-8 BOM
    size_t first = 0;
    while (first < s.size() && std::isspace(static_cast<unsigned char>(s[first]))) ++first;
    if (first >= s.size()) return fail("empty");
    if (s[first] != '{') return fail("not-json");   // 例如拿到 HTML 網頁

    UpdateInfo info;
    std::string v;
    if (!FindStringValue(s, "tag_name", &v)) return fail("no-version");   // 例如 {"message":"Not Found"}
    v = Trim(v);
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(0, 1);          // v1.3.0 -> 1.3.0
    if (v.empty() || !std::isdigit(static_cast<unsigned char>(v[0]))) return fail("bad-version");
    info.version = v;
    if (FindStringValue(s, "body", &v)) info.notes = v;                      // body 可能是 null,此時沒有說明
    if (FindStringValue(s, "html_url", &v)) {
        v = Trim(v);
        // 只接受 http / https
        if (v.compare(0, 8, "https://") == 0 || v.compare(0, 7, "http://") == 0) info.url = v;
    }
    *out = info;
    return true;
}

}  // namespace cj
