// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 新倉頡輸入法 核心引擎(純標準 C++17,不依賴 Windows,可在任何平台測試)
//
// 概念:
//   - 使用者每打完一個字的倉頡碼(按空白鍵),就新增一個「字槽」(Slot)。
//   - 每個字槽有一組候選字(同碼的所有字)。
//   - 每次有新字槽加入,引擎會對「整串字槽」重新做一次最佳解碼(Viterbi),
//     所以後面出現「橋」時,前面的「皮」會自動被改成「板」(因為「板橋」是詞)。
//   - 使用者用數字鍵手動選過的字會「鎖定」,不會再被後面的字改掉。
#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <tuple>
#include <vector>

namespace cj {

// ---------------------------------------------------------------------------
// 字庫 + 詞庫
// ---------------------------------------------------------------------------
class Dictionary {
public:
    // cangjie5.txt: 每行 "倉頡碼<TAB>字"   phrases.txt: 每行 "詞<TAB>詞頻"(須依碼點排序)
    // 這個函式載入「五代」碼表 + 詞庫;三代碼表另外用 LoadCangjie3 載入(可選)。
    bool Load(const std::filesystem::path& cangjie5, const std::filesystem::path& phrases);
    bool LoadCangjie3(const std::filesystem::path& cangjie3);
    bool Loaded() const { return loaded_; }
    bool HasCangjie3() const { return !table3_.empty(); }

    // 同碼的候選字(依碼表順序,常用字在前)。version = 3 或 5;找不到回傳 nullptr。
    // 沒載入三代碼表時,version = 3 會退回使用五代。
    const std::vector<char32_t>* Lookup(const std::string& code, int version = 5) const;

    // 簡易(速成): 只打「第一碼 + 最後一碼」。key 是 1 或 2 個字母。
    //   2 個字母 XY: 完整碼「以 X 開頭、以 Y 結尾」的字,常用字(字頻高)在前。
    //   1 個字母 X : 先列「單碼字」(碼就是 X),再接「以 X 開頭」的常用字(最多 90 個)。
    // 找不到回傳 nullptr。沒載入三代碼表時,version = 3 會退回使用五代。
    const std::vector<char32_t>* LookupQuick(const std::string& key, int version = 5) const;

    // 反查某個字的完整倉頡碼(供簡易模式提示完整字碼用)。
    // 若一字有多組碼,優先挑與 quickHint(剛打的簡易首尾碼)相符且最短的碼;找不到回傳空字串。
    std::string LookupCode(char32_t ch, int version = 5, const std::string& quickHint = "") const;

    // ---- 詞庫(已排序的詞陣列)的存取,供 Composer 做前綴搜尋 ----
    size_t WordCount() const { return words_.size(); }
    size_t WordLen(size_t i) const { return words_[i].len; }
    uint32_t WordFreq(size_t i) const { return words_[i].freq; }
    char32_t WordChar(size_t i, size_t k) const { return pool_[words_[i].off + k]; }
    // 單字字頻(查無回傳 0)與全部單字字頻總和(語料大小的近似)
    uint32_t CharFreq(char32_t c) const;
    double TotalCharFreq() const { return totalCharFreq_; }
    // [lo,hi) 內所有詞共用長度 d 的前綴;縮小到「第 d 個字 == c」的範圍。
    void Narrow(size_t lo, size_t hi, size_t d, char32_t c, size_t* nlo, size_t* nhi) const;

private:
    struct Word { uint32_t off; uint32_t freq; uint8_t len; };
    struct CodeEntry { std::string code; std::vector<char32_t> chars; };
    struct ReverseEntry { char32_t ch; std::string code; };
    std::vector<CodeEntry> table_;    // 五代,依 code 排序
    std::vector<CodeEntry> table3_;   // 三代,依 code 排序
    std::vector<CodeEntry> quick5_, quick3_;   // 簡易(首尾碼)索引,依 key 排序
    std::vector<ReverseEntry> rev5_, rev3_;    // 反查索引(字 -> 完整碼),依 ch 排序
    void BuildQuick(const std::vector<CodeEntry>& table, std::vector<CodeEntry>* out) const;
    static void BuildReverse(const std::vector<CodeEntry>& table, std::vector<ReverseEntry>* out);
    std::vector<Word> words_;        // 依內容排序
    std::vector<char32_t> pool_;
    std::vector<std::pair<char32_t, uint32_t>> charFreq_;   // 依字排序
    double totalCharFreq_ = 1;
    bool loaded_ = false;
};

// ---------------------------------------------------------------------------
// 使用者選字記錄: 「同一組碼,你手動選過幾次某個字」。次數越多,候選字排得越前面。
// (執行緒安全。檔案讀寫由呼叫端負責,引擎只管記憶體中的資料與文字格式。)
// ---------------------------------------------------------------------------
class UserHistory {
public:
    struct Entry { int version; std::string code; char32_t ch; };

    uint32_t Count(int version, const std::string& code, char32_t ch) const;
    void Add(int version, const std::string& code, char32_t ch);   // 次數 +1,並記入「待寫入」清單
    std::vector<Entry> TakeNewEntries();                           // 取走待寫入清單(供呼叫端追加到檔案)
    void Clear();
    size_t Size() const;
    // 文字格式: 每行 "版本<TAB>碼<TAB>字<TAB>次數"(次數可省略 = 1)。LoadFromText 會取代目前內容。
    void LoadFromText(const std::string& utf8);
    std::string ToText() const;

private:
    using Key = std::tuple<int, std::string, char32_t>;
    mutable std::mutex mu_;
    std::map<Key, uint32_t> counts_;
    std::vector<Entry> fresh_;
};

// ---------------------------------------------------------------------------
// 輸入中的組字串
// ---------------------------------------------------------------------------
class Composer {
public:
    static constexpr size_t kMaxCodeLen = 5;

    explicit Composer(const Dictionary* dict) : dict_(dict) {}

    // 智慧選字開關: true(預設)= 後面的字會回頭修正前面的字;false = 傳統倉頡
    void SetSmartRevise(bool on) { smart_ = on; if (!slots_.empty()) Decode(); }
    bool SmartRevise() const { return smart_; }

    // 倉頡版本: 3 = 三代, 5 = 五代(預設)。已經打好的字不受影響,只影響之後輸入的碼。
    void SetVersion(int v) { version_ = (v == 3) ? 3 : 5; }

    // 簡易(速成)模式: true = 只打首尾碼(最多 2 碼);false(預設)= 完整倉頡碼
    void SetQuick(bool on);
    bool Quick() const { return quick_; }

    // 選字記錄: 設定後,候選字依「你手動選過的次數」排序(次數多的在前),
    // 並且在整串送出(TakeText)時,把這串裡「手動選定」的字記一次。傳入 nullptr = 不使用。
    void SetHistory(UserHistory* h) { hist_ = h; }
    int Version() const { return version_; }

    // ----- 正在打的這個字(尚未按空白鍵) -----
    bool PushLetter(char c);                 // 'a'..'y';超過上限(倉頡 5 碼 / 簡易 2 碼)或不合法回傳 false
    bool PopLetter();
    const std::string& Pending() const { return pending_; }
    std::vector<char32_t> PendingCandidates() const;   // 目前碼「完全相符」的字
    bool ConfirmPending();                   // 空白鍵:自動選字並加入字槽;無此碼回傳 false
    bool PickPending(size_t index);          // 數字鍵:指定字並鎖定

    // ----- 已完成的字槽 -----
    size_t SlotCount() const { return slots_.size(); }
    bool Empty() const { return slots_.empty() && pending_.empty(); }
    bool DeleteLastSlot();
    void Clear();
    std::u32string Text() const;             // 目前解碼結果(不含 pending)
    std::u32string TakeText();               // 取出文字並清空
    struct SlotHint { char32_t ch; std::string typedCode; };
    std::vector<SlotHint> CurrentSlots() const;   // 目前所有字槽的解碼結果與輸入碼(供簡易提示完整碼用)

    // ----- 作用中的字槽(候選窗顯示它的候選字) -----
    size_t ActiveSlot() const { return active_; }
    bool MoveActive(int delta);
    const std::vector<char32_t>& ActiveCandidates() const;
    size_t ActiveChosenIndex() const;
    bool PickActive(size_t index);           // 鎖定該候選字,作用中字槽回到最後一個
    bool CycleActive();                      // 換下一個候選字並鎖定
    bool IsActiveLocked() const;

    // 倉頡字母 -> 字根(a->日 ...)
    static std::u32string Radicals(const std::string& code);

private:
    struct Slot {
        std::string code;
        std::vector<char32_t> cands;       // 這個字槽的候選字(已依選字記錄排序)
        int version = 5;                  // 建立字槽時使用的倉頡版本
        int locked = -1;        // >=0: 使用者鎖定的候選索引
        size_t chosen = 0;      // 解碼結果的候選索引
    };
    void Decode();
    std::vector<char32_t> OrderedCandidates(const std::string& code) const;

    const Dictionary* dict_;
    std::vector<Slot> slots_;
    std::string pending_;
    size_t active_ = 0;
    bool smart_ = true;
    int version_ = 5;
    bool quick_ = false;
    int HistVer() const { return version_ + (quick_ ? 10 : 0); }   // 選字記錄的版本鍵: 5/3 = 倉頡, 15/13 = 簡易
    UserHistory* hist_ = nullptr;
};

// UTF-8 / UTF-16 / UTF-32 轉換小工具
std::u32string Utf8ToU32(const std::string& s);
std::string U32ToUtf8(const std::u32string& s);
std::u16string U32ToUtf16(const std::u32string& s);

}  // namespace cj
