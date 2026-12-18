// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 引擎測試: 驗證「後面的字會改前面的字」「鎖定」「整句準確率」
#include <cstdio>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
#include <map>
#include <string>
#include <vector>
#include "../engine/cj_engine.h"
using namespace cj;

static int g_fail = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf("  FAIL: %s\n", msg); ++g_fail; } else std::printf("  ok:   %s\n", msg); } while (0)

static std::string typeCodes(Composer& c, const std::vector<std::string>& codes) {
    for (auto& code : codes) {
        for (char ch : code) c.PushLetter(ch);
        c.ConfirmPending();
    }
    return U32ToUtf8(c.Text());
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);   // 讓主控台正確顯示中文
#endif
    std::string dir = argc > 1 ? argv[1] : "../data";
    Dictionary d;
    if (!d.Load(dir + "/cangjie5.txt", dir + "/phrases.txt")) { std::printf(u8"載入資料失敗: %s\n", dir.c_str()); return 2; }
    if (!d.LoadCangjie3(dir + "/cangjie3.txt")) { std::printf(u8"載入三代碼表失敗\n"); return 2; }
    std::printf(u8"詞庫 %zu 筆\n", d.WordCount());

    std::printf(u8"[1] 皮 -> 板 (題目範例)\n");
    {
        Composer c(&d);
        for (char ch : std::string("dhe")) c.PushLetter(ch);
        c.ConfirmPending();
        std::string t1 = U32ToUtf8(c.Text());
        std::printf(u8"  木竹水 -> %s\n", t1.c_str());
        CHECK(t1 == u8"皮", u8"只有「木竹水」時預設是 皮");
        for (char ch : std::string("dhkb")) c.PushLetter(ch);
        c.ConfirmPending();
        std::string t2 = U32ToUtf8(c.Text());
        std::printf(u8"  再打 木竹大月(橋) -> %s\n", t2.c_str());
        CHECK(t2 == u8"板橋", u8"後面出現「橋」,前面的皮 被改成 板");
    }

    std::printf(u8"[2] 手動鎖定後不再被改\n");
    {
        Composer c(&d);
        for (char ch : std::string("dhe")) c.PushLetter(ch);
        c.ConfirmPending();
        // 手動選 皮(索引 0)並鎖定
        c.PickActive(0);
        for (char ch : std::string("dhkb")) c.PushLetter(ch);
        c.ConfirmPending();
        std::string t = U32ToUtf8(c.Text());
        std::printf(u8"  鎖定 皮 後再打 橋 -> %s\n", t.c_str());
        CHECK(t == u8"皮橋", u8"鎖定的「皮」沒有被改成「板」");
    }

    std::printf(u8"[3] 空白鍵換字 / 刪除字槽\n");
    {
        Composer c(&d);
        for (char ch : std::string("dhe")) c.PushLetter(ch);
        c.ConfirmPending();
        c.CycleActive();
        CHECK(U32ToUtf8(c.Text()) == u8"板", u8"換下一個候選 -> 板");
        c.DeleteLastSlot();
        CHECK(c.Text().empty() && c.SlotCount() == 0, u8"刪除後為空");
    }

    std::printf(u8"[3b] 關閉智慧選字 = 傳統倉頡\n");
    {
        Composer c(&d);
        c.SetSmartRevise(false);
        for (char ch : std::string("dhe")) c.PushLetter(ch);
        c.ConfirmPending();
        for (char ch : std::string("dhkb")) c.PushLetter(ch);
        c.ConfirmPending();
        std::string t = U32ToUtf8(c.Text());
        std::printf("  %s\n", t.c_str());
        CHECK(t == u8"皮橋", u8"關閉智慧選字後,「皮」不會被改成「板」");
        c.SetSmartRevise(true);
        CHECK(U32ToUtf8(c.Text()) == u8"板橋", u8"重新開啟智慧選字後又變回「板橋」");
    }

    std::vector<std::string> sents = {
        u8"我們今天一起去板橋吃飯", u8"台北市政府位於信義區", u8"他昨天晚上看了一部很好看的電影",
        u8"請把這份文件寄給王先生", u8"明天天氣預報說會下大雨", u8"學生在圖書館裡認真讀書",
        u8"這家餐廳的牛肉麵非常好吃", u8"政府宣布新的經濟政策", u8"我想買一台新的筆記型電腦",
        u8"高雄的夏天又悶又熱", u8"公司今年的營業額成長了百分之十", u8"老師要求大家準時交作業",
        u8"週末我們全家去海邊玩", u8"科學家發現了新的行星", u8"這個問題需要仔細討論",
        u8"捷運站就在前面的路口", u8"謝謝你的幫忙我很感激", u8"電腦輸入法可以提高工作效率",
        u8"孩子們在公園裡快樂地玩耍", u8"醫院的醫生正在照顧病人"};

    for (int version : {5, 3}) {
        std::printf(u8"[4] 整句準確率,倉頡%s(拿每個字的最短碼回推)\n", version == 3 ? u8"三代" : u8"五代");
        // 字 -> 碼(取最短的碼)
        std::map<char32_t, std::string> rev;
        {
            std::string path = dir + (version == 3 ? "/cangjie3.txt" : "/cangjie5.txt");
            FILE* f = std::fopen(path.c_str(), "rb");
            char line[256];
            while (f && std::fgets(line, sizeof line, f)) {
                std::string ln(line);
                size_t tab = ln.find('\t'); if (tab == std::string::npos) continue;
                std::string code = ln.substr(0, tab);
                auto u = Utf8ToU32(ln.substr(tab + 1, ln.find_last_not_of("\r\n") - tab));
                if (u.size() != 1) continue;
                auto it = rev.find(u[0]);
                if (it == rev.end() || code.size() < it->second.size()) rev[u[0]] = code;
            }
            if (f) std::fclose(f);
        }
        int totalChars = 0, okChars = 0, okSents = 0;
        for (auto& sent : sents) {
            Composer c(&d);
            c.SetVersion(version);
            auto u = Utf8ToU32(sent);
            for (char32_t ch : u) {
                auto it = rev.find(ch);
                if (it == rev.end()) continue;
                for (char k : it->second) c.PushLetter(k);
                c.ConfirmPending();
            }
            auto out = c.Text();
            int ok = 0;
            for (size_t i = 0; i < u.size() && i < out.size(); ++i) if (u[i] == out[i]) ++ok;
            totalChars += static_cast<int>(u.size()); okChars += ok;
            bool same = (out == u); okSents += same;
            std::printf("  %s %s\n", same ? "O" : "X", U32ToUtf8(out).c_str());
        }
        std::printf(u8"  字準確率 %d/%d = %.1f%%, 整句正確 %d/%zu\n", okChars, totalChars,
                    100.0 * okChars / totalChars, okSents, sents.size());
        CHECK(100.0 * okChars / totalChars >= 85.0, u8"字準確率 >= 85%");
    }

    std::printf(u8"[5] 三代 / 五代碼表的差異\n");
    {
        auto has = [&](const char* code, int ver, char32_t ch) {
            auto* v = d.Lookup(code, ver);
            if (!v) return false;
            for (char32_t x : *v) if (x == ch) return true;
            return false;
        };
        CHECK(d.HasCangjie3(), u8"已載入三代碼表");
        CHECK(has("mihui", 5, U'魂') && !has("mihui", 3, U'魂'), u8"「魂」五代是 mihui(三代沒有這個碼)");
        CHECK(has("mihi", 3, U'魂') && !has("mihi", 5, U'魂'), u8"「魂」三代是 mihi(五代沒有這個碼)");
        Composer c(&d);
        c.SetVersion(3);
        for (char ch : std::string("mihi")) c.PushLetter(ch);
        CHECK(c.ConfirmPending() && U32ToUtf8(c.Text()) == u8"魂", u8"三代模式打 mihi 得到「魂」");
        Composer c5(&d);
        c5.SetVersion(5);
        for (char ch : std::string("mihui")) c5.PushLetter(ch);
        CHECK(c5.ConfirmPending() && U32ToUtf8(c5.Text()) == u8"魂", u8"五代模式打 mihui 得到「魂」");
        Composer c3b(&d);
        c3b.SetVersion(3);
        std::string t = typeCodes(c3b, {"dhe", "dhkb"});
        CHECK(t == u8"板橋", u8"三代模式一樣能把「皮」改成「板橋」");
    }

    std::printf(u8"[6] 選字記錄: 選過的字排前面\n");
    {
        UserHistory h;
        auto cand = [&](int ver, const char* code) {   // 取得「木竹水」這類碼目前的候選字順序
            Composer c(&d);
            c.SetVersion(ver);
            c.SetHistory(&h);
            for (const char* p = code; *p; ++p) c.PushLetter(*p);
            return c.PendingCandidates();
        };
        auto first = [&](int ver, const char* code) { auto v = cand(ver, code); return v.empty() ? U'?' : v[0]; };

        CHECK(first(5, "dhe") == U'皮', u8"沒有記錄時,dhe 的第一個候選字是「皮」(碼表順序)");

        // 自動猜的字、沒有手動選的,不計次
        {
            Composer c(&d); c.SetHistory(&h);
            for (char ch : std::string("dhe")) c.PushLetter(ch);
            c.ConfirmPending();
            c.TakeText();
            CHECK(h.Count(5, "dhe", U'皮') == 0, u8"自動選出的字不會被計次");
        }
        // 手動選「板」,但取消(Clear)不計次
        {
            Composer c(&d); c.SetHistory(&h);
            for (char ch : std::string("dhe")) c.PushLetter(ch);
            c.ConfirmPending();
            c.PickActive(1);
            c.Clear();
            CHECK(h.Count(5, "dhe", U'板') == 0, u8"手動選了但放棄整串,不計次");
        }
        // 手動選「板」並送出 -> 計 1 次
        {
            Composer c(&d); c.SetHistory(&h);
            for (char ch : std::string("dhe")) c.PushLetter(ch);
            c.ConfirmPending();
            c.PickActive(1);
            std::string t = U32ToUtf8(c.TakeText());
            CHECK(t == u8"板" && h.Count(5, "dhe", U'板') == 1, u8"手動選「板」並送出後,「板」記 1 次");
        }
        CHECK(first(5, "dhe") == U'板', u8"之後打 dhe,「板」排到第一個");
        {   // 預設顯示的字也跟著變(沒有橋也一樣)
            Composer c(&d); c.SetHistory(&h);
            for (char ch : std::string("dhe")) c.PushLetter(ch);
            c.ConfirmPending();
            CHECK(U32ToUtf8(c.Text()) == u8"板", u8"預設顯示的字也變成「板」");
        }
        CHECK(first(3, "dhe") == U'皮', u8"記錄依倉頡版本分開:三代的 dhe 不受影響");

        // 「皮」選 3 次、「板」選 1 次 -> 皮在前(次數多的排前)
        for (int i = 0; i < 3; ++i) h.Add(5, "dhe", U'皮');
        CHECK(first(5, "dhe") == U'皮', u8"次數多的排前面(皮 3 次 > 板 1 次)");

        // 存檔格式往返
        std::string text = h.ToText();
        UserHistory h2;
        h2.LoadFromText(text);
        CHECK(h2.Count(5, "dhe", U'皮') == 3 && h2.Count(5, "dhe", U'板') == 1, u8"文字格式存檔/讀檔後次數不變");
        UserHistory h3;
        h3.LoadFromText("5\tdhe\t\xe6\x9d\xbf\n5\tdhe\t\xe6\x9d\xbf\t2\nbad line\n");
        CHECK(h3.Count(5, "dhe", U'板') == 3, u8"追加式記錄(沒有次數欄 = 1)會累加,壞行會被略過");

        // 不使用記錄 -> 回到碼表順序
        Composer c(&d);
        for (const char* p = "dhe"; *p; ++p) c.PushLetter(*p);
        CHECK(c.PendingCandidates()[0] == U'皮', u8"SetHistory(nullptr) 時維持碼表順序");

        // 取走待寫入清單
        auto fresh = h.TakeNewEntries();
        CHECK(!fresh.empty() && h.TakeNewEntries().empty(), u8"待寫入清單取走後清空");
    }

    std::printf(u8"[7] 簡易(速成): 只打首尾碼\n");
    {
        auto contains = [](const std::vector<char32_t>* v, char32_t ch) {
            if (!v) return false;
            for (char32_t x : *v) if (x == ch) return true;
            return false;
        };
        CHECK(contains(d.LookupQuick("de", 5), U'板') && contains(d.LookupQuick("de", 5), U'皮'),
              u8"簡易碼 de(木…水)包含「板」「皮」");
        CHECK(contains(d.LookupQuick("db", 5), U'橋'), u8"簡易碼 db(木…月)包含「橋」");
        auto* a = d.LookupQuick("a", 5);
        CHECK(a && a->size() > 2 && (*a)[0] == U'日' && (*a)[1] == U'曰', u8"只打 a: 單碼字「日」「曰」在最前面");
        CHECK(a && a->size() <= 2 + 90, u8"只打 a: 後面接的常用字有上限(最多 90 個)");

        Composer c(&d);
        c.SetQuick(true);
        CHECK(c.PushLetter('d') && c.PushLetter('e') && !c.PushLetter('h'), u8"簡易模式最多只能打 2 碼(第 3 個字母被拒絕)");
        CHECK(c.ConfirmPending(), u8"簡易碼 de + 空白 有字");
        for (char ch : std::string("db")) c.PushLetter(ch);
        c.ConfirmPending();
        std::string t = U32ToUtf8(c.Text());
        std::printf("  de + db -> %s\n", t.c_str());
        CHECK(t == u8"板橋", u8"簡易模式一樣會回頭修正:打 de、db 得到「板橋」");

        Composer full(&d);
        for (char ch : std::string("abcde")) full.PushLetter(ch);
        CHECK(full.Pending().size() == 5, u8"倉頡模式仍可打滿 5 碼");
        full.SetQuick(true);
        CHECK(full.Pending() == "ab", u8"切到簡易模式時,待輸入碼被截成 2 碼");

        // 整句準確率: 每個字只打首尾碼
        std::map<char32_t, std::string> rev;
        {
            FILE* f = std::fopen((dir + "/cangjie5.txt").c_str(), "rb");
            char line[256];
            while (f && std::fgets(line, sizeof line, f)) {
                std::string ln(line);
                size_t tab = ln.find('\t'); if (tab == std::string::npos) continue;
                std::string code = ln.substr(0, tab);
                auto u = Utf8ToU32(ln.substr(tab + 1, ln.find_last_not_of("\r\n") - tab));
                if (u.size() != 1) continue;
                std::string key = code.size() == 1 ? code : std::string{code.front(), code.back()};
                auto it = rev.find(u[0]);
                if (it == rev.end() || key.size() < it->second.size()) rev[u[0]] = key;
            }
            if (f) std::fclose(f);
        }
        int totalChars = 0, okChars = 0, okSents = 0;
        for (auto& sent : sents) {
            Composer q(&d);
            q.SetQuick(true);
            auto u = Utf8ToU32(sent);
            for (char32_t ch : u) {
                auto it = rev.find(ch);
                if (it == rev.end()) continue;
                for (char k : it->second) q.PushLetter(k);
                q.ConfirmPending();
            }
            auto out = q.Text();
            int ok = 0;
            for (size_t i = 0; i < u.size() && i < out.size(); ++i) if (u[i] == out[i]) ++ok;
            totalChars += static_cast<int>(u.size()); okChars += ok;
            bool same = (out == u); okSents += same;
            std::printf("  %s %s\n", same ? "O" : "X", U32ToUtf8(out).c_str());
        }
        std::printf(u8"  簡易模式字準確率 %d/%d = %.1f%%, 整句正確 %d/%zu\n", okChars, totalChars,
                    100.0 * okChars / totalChars, okSents, sents.size());
        CHECK(100.0 * okChars / totalChars >= 70.0, u8"簡易模式字準確率 >= 70%");

        // 簡易的選字記錄與倉頡分開
        UserHistory h;
        Composer qh(&d); qh.SetQuick(true); qh.SetHistory(&h);
        for (char ch : std::string("de")) qh.PushLetter(ch);
        qh.ConfirmPending();
        qh.PickActive(1);
        qh.TakeText();
        CHECK(h.Count(15, "de", (*d.LookupQuick("de", 5))[1]) == 1 && h.Count(5, "de", (*d.LookupQuick("de", 5))[1]) == 0,
              u8"簡易模式的選字記錄與倉頡分開記錄");
    }

    std::printf(u8"[8] 反查完整倉頡碼(簡易模式提示用)\n");
    {
        CHECK(d.LookupCode(U'板', 5, "de") == "dhe", u8"五代反查「板」(簡易碼 de)-> dhe");
        CHECK(U32ToUtf8(Composer::Radicals(d.LookupCode(U'板', 5, "de"))) == u8"木竹水", u8"「板」完整字根為 木竹水");
        CHECK(d.LookupCode(U'橋', 5, "db") == "dhkb", u8"五代反查「橋」(簡易碼 db)-> dhkb");
        CHECK(d.LookupCode(U'魂', 5, "mi") == "mihui", u8"五代反查「魂」-> mihui");
        CHECK(d.LookupCode(U'魂', 3, "mi") == "mihi", u8"三代反查「魂」-> mihi");
        CHECK(d.LookupCode(U'鱈', 5, "ns") == "nfmbs", u8"一字多碼時優先符合輸入的簡易首尾碼 ns -> nfmbs");
        CHECK(d.LookupCode(U'鱈', 5, "nm") == "nfmbm", u8"一字多碼時優先符合輸入的簡易首尾碼 nm -> nfmbm");
        CHECK(d.LookupCode(U'，', 5, "").empty(), u8"標點符號查無倉頡碼 -> 空字串");

        Composer q(&d);
        q.SetQuick(true);
        for (char ch : std::string("de")) q.PushLetter(ch);
        q.ConfirmPending();
        for (char ch : std::string("db")) q.PushLetter(ch);
        q.ConfirmPending();
        auto slots = q.CurrentSlots();
        CHECK(slots.size() == 2 && slots[0].ch == U'板' && slots[0].typedCode == "de" &&
                  slots[1].ch == U'橋' && slots[1].typedCode == "db",
              u8"CurrentSlots 反映智慧選字後的結果與簡易碼(板 de, 橋 db)");
    }

    std::printf(g_fail ? u8"\n有 %d 項失敗\n" : u8"\n全部通過\n", g_fail);
    return g_fail ? 1 : 0;
}
