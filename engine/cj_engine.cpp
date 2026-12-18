// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "cj_engine.h"

#include <algorithm>
#include <sstream>
#include <cmath>
#include <fstream>
#include <functional>
#include <limits>

namespace cj {

// ===========================================================================
// 轉換小工具
// ===========================================================================
std::u32string Utf8ToU32(const std::string& s) {
    std::u32string out;
    size_t i = 0, n = s.size();
    while (i < n) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp; int len;
        if (c < 0x80) { cp = c; len = 1; }
        else if ((c >> 5) == 0x6) { cp = c & 0x1F; len = 2; }
        else if ((c >> 4) == 0xE) { cp = c & 0x0F; len = 3; }
        else if ((c >> 3) == 0x1E) { cp = c & 0x07; len = 4; }
        else { ++i; continue; }
        if (i + len > n) break;
        for (int k = 1; k < len; ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        out.push_back(cp);
        i += len;
    }
    return out;
}

std::string U32ToUtf8(const std::u32string& s) {
    std::string out;
    for (char32_t cp : s) {
        if (cp < 0x80) out.push_back(static_cast<char>(cp));
        else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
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
    return out;
}

std::u16string U32ToUtf16(const std::u32string& s) {
    std::u16string out;
    for (char32_t cp : s) {
        if (cp < 0x10000) out.push_back(static_cast<char16_t>(cp));
        else {
            cp -= 0x10000;
            out.push_back(static_cast<char16_t>(0xD800 + (cp >> 10)));
            out.push_back(static_cast<char16_t>(0xDC00 + (cp & 0x3FF)));
        }
    }
    return out;
}

// ===========================================================================
// Dictionary
// ===========================================================================
static bool ReadAll(const std::filesystem::path& p, std::string* out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    auto size = f.tellg();
    f.seekg(0, std::ios::beg);
    out->resize(static_cast<size_t>(size));
    if (size > 0) f.read(out->data(), size);
    return true;
}

// 讀取「碼<TAB>字」碼表;同碼內保持檔案中的順序(常用字在前)
static bool ReadTable(const std::filesystem::path& path, std::vector<std::pair<std::string, std::vector<char32_t>>>* out) {
    std::string buf;
    if (!ReadAll(path, &buf)) return false;
    std::vector<std::pair<std::string, char32_t>> rows;
    size_t pos = 0;
    while (pos < buf.size()) {
        size_t e = buf.find('\n', pos);
        if (e == std::string::npos) e = buf.size();
        size_t tab = buf.find('\t', pos);
        if (tab != std::string::npos && tab < e) {
            std::string code = buf.substr(pos, tab - pos);
            std::string chs = buf.substr(tab + 1, e - tab - 1);
            while (!chs.empty() && (chs.back() == '\r' || chs.back() == ' ')) chs.pop_back();
            auto u = Utf8ToU32(chs);
            if (!code.empty() && u.size() == 1) rows.emplace_back(code, u[0]);
        }
        pos = e + 1;
    }
    std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    out->clear();
    for (auto& r : rows) {
        if (out->empty() || out->back().first != r.first) out->push_back({r.first, {}});
        out->back().second.push_back(r.second);
    }
    return !out->empty();
}

bool Dictionary::LoadCangjie3(const std::filesystem::path& cangjie3) {
    std::vector<std::pair<std::string, std::vector<char32_t>>> t;
    table3_.clear();
    rev3_.clear();
    if (!ReadTable(cangjie3, &t)) return false;
    for (auto& e : t) table3_.push_back({e.first, std::move(e.second)});
    BuildQuick(table3_, &quick3_);
    BuildReverse(table3_, &rev3_);
    return true;
}

bool Dictionary::Load(const std::filesystem::path& cangjie5, const std::filesystem::path& phrases) {
    loaded_ = false;
    table_.clear(); rev5_.clear(); words_.clear(); pool_.clear();

    {
        std::vector<std::pair<std::string, std::vector<char32_t>>> t;
        if (!ReadTable(cangjie5, &t)) return false;
        for (auto& e : t) table_.push_back({e.first, std::move(e.second)});
    }

    std::string buf;
    if (!ReadAll(phrases, &buf)) return false;
    {
        size_t pos = 0;
        while (pos < buf.size()) {
            size_t e = buf.find('\n', pos);
            if (e == std::string::npos) e = buf.size();
            size_t tab = buf.find('\t', pos);
            if (tab != std::string::npos && tab < e) {
                auto u = Utf8ToU32(buf.substr(pos, tab - pos));
                uint32_t freq = static_cast<uint32_t>(std::strtoul(buf.c_str() + tab + 1, nullptr, 10));
                if (!u.empty() && u.size() < 255) {
                    Word w{static_cast<uint32_t>(pool_.size()), freq, static_cast<uint8_t>(u.size())};
                    pool_.insert(pool_.end(), u.begin(), u.end());
                    words_.push_back(w);
                }
            }
            pos = e + 1;
        }
    }
    // 檔案理應已排序;保險起見檢查一次,沒排序就排序。
    auto less = [this](const Word& a, const Word& b) {
        return std::lexicographical_compare(pool_.begin() + a.off, pool_.begin() + a.off + a.len,
                                            pool_.begin() + b.off, pool_.begin() + b.off + b.len);
    };
    if (!std::is_sorted(words_.begin(), words_.end(), less)) std::sort(words_.begin(), words_.end(), less);
    // 單字字頻
    charFreq_.clear(); totalCharFreq_ = 0;
    for (auto& w : words_)
        if (w.len == 1) { charFreq_.emplace_back(pool_[w.off], w.freq); totalCharFreq_ += w.freq; }
    std::sort(charFreq_.begin(), charFreq_.end());
    if (totalCharFreq_ < 1) totalCharFreq_ = 1;
    BuildQuick(table_, &quick5_);
    BuildReverse(table_, &rev5_);
    loaded_ = !table_.empty();
    return loaded_;
}

// 由完整碼表推出「首碼 + 尾碼」索引。字頻來自詞庫(要先載入詞庫才排得準)。
void Dictionary::BuildQuick(const std::vector<CodeEntry>& table, std::vector<CodeEntry>* out) const {
    out->clear();
    std::map<std::string, std::vector<char32_t>> single, pair, prefix;
    auto push = [](std::vector<char32_t>& v, char32_t ch) {
        if (std::find(v.begin(), v.end(), ch) == v.end()) v.push_back(ch);
    };
    for (const auto& e : table) {
        if (e.code.empty()) continue;
        for (char32_t ch : e.chars) {
            if (e.code.size() == 1) {
                push(single[e.code], ch);
            } else {
                std::string key;
                key.push_back(e.code.front());
                key.push_back(e.code.back());
                push(pair[key], ch);
                push(prefix[std::string(1, e.code.front())], ch);
            }
        }
    }
    auto byFreq = [this](std::vector<char32_t>& v) {
        std::stable_sort(v.begin(), v.end(), [this](char32_t a, char32_t b) { return CharFreq(a) > CharFreq(b); });
    };
    std::map<std::string, std::vector<char32_t>> result;
    for (auto& kv : pair) { byFreq(kv.second); result[kv.first] = kv.second; }
    for (char k = 'a'; k <= 'y'; ++k) {
        std::string key(1, k);
        std::vector<char32_t> list = single.count(key) ? single[key] : std::vector<char32_t>{};
        auto it = prefix.find(key);
        if (it != prefix.end()) {
            byFreq(it->second);
            size_t added = 0;
            for (char32_t ch : it->second) {
                if (added >= 90 || CharFreq(ch) == 0) break;          // 只收常用字(有字頻的),最多 90 個
                if (std::find(list.begin(), list.end(), ch) != list.end()) continue;
                list.push_back(ch);
                ++added;
            }
        }
        if (!list.empty()) result[key] = std::move(list);
    }
    for (auto& kv : result) out->push_back({kv.first, std::move(kv.second)});   // std::map 已依 key 排序
}

const std::vector<char32_t>* Dictionary::LookupQuick(const std::string& key, int version) const {
    const std::vector<CodeEntry>& t = (version == 3 && !quick3_.empty()) ? quick3_ : quick5_;
    auto it = std::lower_bound(t.begin(), t.end(), key,
                               [](const CodeEntry& e, const std::string& c) { return e.code < c; });
    if (it != t.end() && it->code == key) return &it->chars;
    return nullptr;
}

const std::vector<char32_t>* Dictionary::Lookup(const std::string& code, int version) const {
    const std::vector<CodeEntry>& t = (version == 3 && !table3_.empty()) ? table3_ : table_;
    auto it = std::lower_bound(t.begin(), t.end(), code,
                               [](const CodeEntry& e, const std::string& c) { return e.code < c; });
    if (it != t.end() && it->code == code) return &it->chars;
    return nullptr;
}

void Dictionary::BuildReverse(const std::vector<CodeEntry>& table, std::vector<ReverseEntry>* out) {
    out->clear();
    for (const auto& e : table) {
        if (e.code.empty()) continue;
        for (char32_t ch : e.chars) out->push_back({ch, e.code});
    }
    std::stable_sort(out->begin(), out->end(),
                     [](const ReverseEntry& a, const ReverseEntry& b) { return a.ch < b.ch; });
}

std::string Dictionary::LookupCode(char32_t ch, int version, const std::string& quickHint) const {
    const std::vector<ReverseEntry>& r = (version == 3 && !rev3_.empty()) ? rev3_ : rev5_;
    auto first = std::lower_bound(r.begin(), r.end(), ch,
                                  [](const ReverseEntry& e, char32_t c) { return e.ch < c; });
    if (first == r.end() || first->ch != ch) return {};
    auto last = std::upper_bound(first, r.end(), ch,
                                 [](char32_t c, const ReverseEntry& e) { return c < e.ch; });

    auto pickBest = [&](auto pred) -> const std::string* {
        const std::string* best = nullptr;
        for (auto it = first; it != last; ++it) {
            if (!pred(it->code)) continue;
            if (!best || it->code.size() < best->size()) best = &it->code;
        }
        return best;
    };

    if (quickHint.size() == 2) {
        if (const std::string* m = pickBest([&](const std::string& c) {
                return c.size() >= 2 && c.front() == quickHint[0] && c.back() == quickHint[1];
            }))
            return *m;
    } else if (quickHint.size() == 1) {
        if (const std::string* m = pickBest([&](const std::string& c) { return c == quickHint; })) return *m;
        if (const std::string* m = pickBest([&](const std::string& c) { return !c.empty() && c.front() == quickHint[0]; }))
            return *m;
    }
    const std::string* best = pickBest([](const std::string&) { return true; });
    return best ? *best : std::string{};
}

uint32_t Dictionary::CharFreq(char32_t c) const {
    auto it = std::lower_bound(charFreq_.begin(), charFreq_.end(), std::make_pair(c, uint32_t(0)));
    return (it != charFreq_.end() && it->first == c) ? it->second : 0;
}

void Dictionary::Narrow(size_t lo, size_t hi, size_t d, char32_t c, size_t* nlo, size_t* nhi) const {
    while (lo < hi && words_[lo].len == d) ++lo;   // 跳過「剛好等於前綴」的詞
    auto first = words_.begin() + lo, last = words_.begin() + hi;
    auto a = std::lower_bound(first, last, c, [&](const Word& w, char32_t ch) { return pool_[w.off + d] < ch; });
    auto b = std::upper_bound(a, last, c, [&](char32_t ch, const Word& w) { return ch < pool_[w.off + d]; });
    *nlo = static_cast<size_t>(a - words_.begin());
    *nhi = static_cast<size_t>(b - words_.begin());
}

// ===========================================================================
// UserHistory
// ===========================================================================
uint32_t UserHistory::Count(int version, const std::string& code, char32_t ch) const {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = counts_.find(Key(version, code, ch));
    return it == counts_.end() ? 0 : it->second;
}

void UserHistory::Add(int version, const std::string& code, char32_t ch) {
    std::lock_guard<std::mutex> lk(mu_);
    ++counts_[Key(version, code, ch)];
    fresh_.push_back({version, code, ch});
}

std::vector<UserHistory::Entry> UserHistory::TakeNewEntries() {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<Entry> out;
    out.swap(fresh_);
    return out;
}

void UserHistory::Clear() {
    std::lock_guard<std::mutex> lk(mu_);
    counts_.clear();
    fresh_.clear();
}

size_t UserHistory::Size() const {
    std::lock_guard<std::mutex> lk(mu_);
    return counts_.size();
}

void UserHistory::LoadFromText(const std::string& text) {
    std::lock_guard<std::mutex> lk(mu_);
    counts_.clear();
    size_t pos = 0;
    while (pos < text.size()) {
        size_t e = text.find('\n', pos);
        if (e == std::string::npos) e = text.size();
        std::string line = text.substr(pos, e - pos);
        pos = e + 1;
        while (!line.empty() && (line.back() == '\r')) line.pop_back();
        // 版本 \t 碼 \t 字 [\t 次數]
        size_t t1 = line.find('\t');
        if (t1 == std::string::npos) continue;
        size_t t2 = line.find('\t', t1 + 1);
        if (t2 == std::string::npos) continue;
        size_t t3 = line.find('\t', t2 + 1);
        int ver = std::atoi(line.substr(0, t1).c_str());
        std::string code = line.substr(t1 + 1, t2 - t1 - 1);
        std::string chs = line.substr(t2 + 1, t3 == std::string::npos ? std::string::npos : t3 - t2 - 1);
        uint32_t n = 1;
        if (t3 != std::string::npos) {
            long v = std::atol(line.c_str() + t3 + 1);
            if (v > 0) n = static_cast<uint32_t>(v);
        }
        auto u = Utf8ToU32(chs);
        if ((ver != 3 && ver != 5 && ver != 13 && ver != 15) || code.empty() || u.size() != 1) continue;
        counts_[Key(ver, code, u[0])] += n;
    }
}

std::string UserHistory::ToText() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::string out;
    for (auto& kv : counts_) {
        out += std::to_string(std::get<0>(kv.first)) + "\t" + std::get<1>(kv.first) + "\t" +
               U32ToUtf8(std::u32string(1, std::get<2>(kv.first))) + "\t" + std::to_string(kv.second) + "\n";
    }
    return out;
}

// ===========================================================================
// Composer
// ===========================================================================
static const char32_t kRadicals[] = {
    U'日', U'月', U'金', U'木', U'水', U'火', U'土', U'竹', U'戈', U'十', U'大', U'中', U'一',
    U'弓', U'人', U'心', U'手', U'口', U'尸', U'廿', U'山', U'女', U'田', U'難', U'卜'};  // a..y

std::u32string Composer::Radicals(const std::string& code) {
    std::u32string out;
    for (char c : code)
        if (c >= 'a' && c <= 'y') out.push_back(kRadicals[c - 'a']);
    return out;
}

bool Composer::PushLetter(char c) {
    if (c < 'a' || c > 'y') return false;
    if (pending_.size() >= (quick_ ? size_t(2) : kMaxCodeLen)) return false;
    pending_.push_back(c);
    return true;
}

void Composer::SetQuick(bool on) {
    quick_ = on;
    if (quick_ && pending_.size() > 2) pending_.resize(2);   // 切到簡易時,多出來的碼丟掉
}

bool Composer::PopLetter() {
    if (pending_.empty()) return false;
    pending_.pop_back();
    return true;
}

// 同碼候選字: 碼表順序為底,「手動選過的次數」多的排前面(次數相同則維持碼表順序)
std::vector<char32_t> Composer::OrderedCandidates(const std::string& code) const {
    auto* v = quick_ ? dict_->LookupQuick(code, version_) : dict_->Lookup(code, version_);
    if (!v) return {};
    std::vector<char32_t> out(*v);
    if (hist_ && out.size() > 1) {
        std::vector<std::pair<uint32_t, char32_t>> keyed;
        bool any = false;
        for (char32_t ch : out) {
            uint32_t n = hist_->Count(HistVer(), code, ch);
            any = any || n > 0;
            keyed.emplace_back(n, ch);
        }
        if (any) {
            std::stable_sort(keyed.begin(), keyed.end(),
                             [](const auto& a, const auto& b) { return a.first > b.first; });
            for (size_t i = 0; i < keyed.size(); ++i) out[i] = keyed[i].second;
        }
    }
    return out;
}

std::vector<char32_t> Composer::PendingCandidates() const {
    if (pending_.empty()) return {};
    return OrderedCandidates(pending_);
}

bool Composer::ConfirmPending() {
    if (pending_.empty()) return false;
    std::vector<char32_t> v = OrderedCandidates(pending_);
    if (v.empty()) return false;
    Slot s; s.code = pending_; s.cands = std::move(v); s.version = HistVer();
    slots_.push_back(s);
    pending_.clear();
    active_ = slots_.size() - 1;
    Decode();
    return true;
}

bool Composer::PickPending(size_t index) {
    if (pending_.empty()) return false;
    std::vector<char32_t> v = OrderedCandidates(pending_);
    if (index >= v.size()) return false;
    Slot s; s.code = pending_; s.cands = std::move(v); s.version = HistVer(); s.locked = static_cast<int>(index);
    slots_.push_back(s);
    pending_.clear();
    active_ = slots_.size() - 1;
    Decode();
    return true;
}

bool Composer::DeleteLastSlot() {
    if (slots_.empty()) return false;
    slots_.pop_back();
    active_ = slots_.empty() ? 0 : slots_.size() - 1;
    Decode();
    return true;
}

void Composer::Clear() { slots_.clear(); pending_.clear(); active_ = 0; }

std::u32string Composer::Text() const {
    std::u32string out;
    for (auto& s : slots_) out.push_back(s.cands[s.chosen]);
    return out;
}

std::vector<Composer::SlotHint> Composer::CurrentSlots() const {
    std::vector<SlotHint> out;
    out.reserve(slots_.size());
    for (const auto& s : slots_) out.push_back({s.cands[s.chosen], s.code});
    return out;
}

std::u32string Composer::TakeText() {
    auto t = Text();
    // 整串送出時,把「使用者手動選定」的字記進選字記錄(自動猜的字不算)
    if (hist_)
        for (auto& s : slots_)
            if (s.locked >= 0) hist_->Add(s.version, s.code, s.cands[s.chosen]);
    Clear();
    return t;
}

bool Composer::MoveActive(int delta) {
    if (slots_.empty()) return false;
    long n = static_cast<long>(slots_.size());
    long v = static_cast<long>(active_) + delta;
    if (v < 0 || v >= n) return false;
    active_ = static_cast<size_t>(v);
    return true;
}

const std::vector<char32_t>& Composer::ActiveCandidates() const {
    static const std::vector<char32_t> kEmpty;
    return slots_.empty() ? kEmpty : slots_[active_].cands;
}

size_t Composer::ActiveChosenIndex() const { return slots_.empty() ? 0 : slots_[active_].chosen; }
bool Composer::IsActiveLocked() const { return !slots_.empty() && slots_[active_].locked >= 0; }

bool Composer::PickActive(size_t index) {
    if (slots_.empty() || index >= slots_[active_].cands.size()) return false;
    slots_[active_].locked = static_cast<int>(index);
    active_ = slots_.size() - 1;   // 選完回到最後一個字槽,方便繼續打字
    Decode();
    return true;
}

bool Composer::CycleActive() {
    if (slots_.empty()) return false;
    Slot& s = slots_[active_];
    size_t next = (s.chosen + 1) % s.cands.size();
    s.locked = static_cast<int>(next);
    Decode();
    return true;
}

// ---------------------------------------------------------------------------
// 解碼: 在所有字槽上找「機率最高」的「單字 / 詞」切分與選字(unigram 語言模型)。
//   每個片段的分數 = ln(片段詞頻 / 語料大小)。
//   單字片段: 使用者鎖定的字,否則取碼表第 1 候選字(所以只打「木竹水」會先顯示 皮)。
//   詞片段:   候選字能湊成詞庫裡的詞時,依詞頻競爭。
//   例: 「皮」 + 「橋」 各自的機率相乘,遠不如詞「板橋」,所以皮被改成板。
// ---------------------------------------------------------------------------
static constexpr size_t kMaxWordLen = 6;

void Composer::Decode() {
    const size_t n = slots_.size();
    if (n == 0) return;
    if (!smart_) {   // 傳統倉頡: 不看詞,只取鎖定字或第 1 候選字
        for (auto& sl : slots_) sl.chosen = sl.locked >= 0 ? static_cast<size_t>(sl.locked) : 0;
        return;
    }
    const double NEG = -std::numeric_limits<double>::infinity();
    std::vector<double> best(n + 1, NEG);
    std::vector<size_t> backLen(n + 1, 1);
    std::vector<size_t> backWord(n + 1, SIZE_MAX);   // SIZE_MAX = 單字
    best[0] = 0;
    const double lnT = std::log(dict_->TotalCharFreq());
    auto lnp = [&](double freq) { return std::log(std::max(freq, 1.0)) - lnT; };

    for (size_t s = 0; s < n; ++s) {
        // 單字
        {
            const Slot& sl = slots_[s];
            size_t ci = sl.locked >= 0 ? static_cast<size_t>(sl.locked) : 0;
            double sc = best[s] + lnp(dict_->CharFreq(sl.cands[ci]));
            if (sc > best[s + 1]) { best[s + 1] = sc; backLen[s + 1] = 1; backWord[s + 1] = SIZE_MAX; }
        }

        // 詞: 沿著各字槽的候選字,在已排序詞庫上做前綴縮小
        std::function<void(size_t, size_t, size_t)> dfs = [&](size_t d, size_t lo, size_t hi) {
            if (d >= kMaxWordLen || s + d >= n) return;
            const Slot& sl = slots_[s + d];
            auto tryChar = [&](char32_t c) {
                size_t nlo, nhi;
                dict_->Narrow(lo, hi, d, c, &nlo, &nhi);
                if (nlo >= nhi) return;
                if (d + 1 >= 2 && dict_->WordLen(nlo) == d + 1) {
                    double sc = best[s] + lnp(dict_->WordFreq(nlo));
                    if (sc > best[s + d + 1]) {
                        best[s + d + 1] = sc; backLen[s + d + 1] = d + 1; backWord[s + d + 1] = nlo;
                    }
                }
                dfs(d + 1, nlo, nhi);
            };
            if (sl.locked >= 0) tryChar(sl.cands[sl.locked]);
            else for (char32_t c : sl.cands) tryChar(c);
        };
        dfs(0, 0, dict_->WordCount());
    }

    // 回溯
    size_t i = n;
    while (i > 0) {
        size_t len = backLen[i];
        size_t w = backWord[i];
        if (w == SIZE_MAX) {
            Slot& sl = slots_[i - 1];
            sl.chosen = sl.locked >= 0 ? static_cast<size_t>(sl.locked) : 0;
        } else {
            for (size_t k = 0; k < len; ++k) {
                Slot& sl = slots_[i - len + k];
                char32_t want = dict_->WordChar(w, k);
                for (size_t ci = 0; ci < sl.cands.size(); ++ci)
                    if (sl.cands[ci] == want) { sl.chosen = ci; break; }
            }
        }
        i -= len;
    }
}

}  // namespace cj
