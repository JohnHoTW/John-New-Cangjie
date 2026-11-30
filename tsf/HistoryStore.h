// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 選字記錄的檔案存取: 程式啟動/切換焦點時讀入,選字後追加寫入。多個程式(行程)共用同一個檔案。
#pragma once
#include "Globals.h"
#include "../engine/cj_engine.h"
#include <vector>

class HistoryStore {
public:
    static HistoryStore& Instance();

    cj::UserHistory& History() { return history_; }
    // 檔案被別的程式更新(或被清除)時,重新讀入;沒變就什麼都不做
    void Refresh();
    // 把新的選字追加到檔案
    void Append(const std::vector<cj::UserHistory::Entry>& entries);

private:
    HistoryStore() = default;
    cj::UserHistory history_;
    ULONGLONG lastSize_ = 0;
    FILETIME lastWrite_ = {0, 0};
    bool everLoaded_ = false;
};
