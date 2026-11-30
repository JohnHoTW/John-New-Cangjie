# 檢查更新

醬倉頡會向 GitHub 查詢有沒有新版本。**程式不會自動安裝**:發現新版時只會告訴你,
你按「是」之後,瀏覽器會開始下載新版安裝檔,下載完成後由你自己執行安裝。

更新來源是 GitHub 倉庫 **JohnHoTw/John-New-Cangjie**(必須是公開倉庫):

- 查詢最新版本:`https://api.github.com/repos/JohnHoTw/John-New-Cangjie/releases/latest`
- 下載安裝檔:`https://github.com/JohnHoTw/John-New-Cangjie/releases/latest/download/CangjieIME-Setup.exe`

## 什麼時候會檢查

- **手動**:系統匣圖示按右鍵 →「檢查更新」,或設定視窗的「立即檢查更新」。一定會顯示結果(已是最新版 / 有新版 / 失敗原因)。
- **每週自動**:輸入法啟動時,若距離上次檢查超過 7 天,會在背景檢查一次。**只有發現新版才會跳出提示**,
  沒有新版、沒有網路都不會打擾你;同一個新版本只會自動提示一次(之後想看可以手動檢查)。
  可在設定視窗取消勾選「每週自動檢查一次更新」。

## 程式怎麼判斷有沒有新版

讀取最新 Release 的資料,取出:

- **標籤(tag)** = 版本號。`v1.3.0` 和 `1.3.0` 都可以,開頭的 `v` 會被去掉。比目前安裝的版本新,才算有新版。
- **說明(body)** = 顯示在提示視窗裡的更新內容(太長只顯示前 600 字)。

草稿(Draft)與預先發行(Pre-release)不會被當成新版。標籤如果不是版本號(例如 `nightly`),會顯示格式錯誤。

隱私:程式只對 `api.github.com` 發出一個 GET 請求,User-Agent 是 `JiangCangjie/版本號`,不會上傳任何個人資料。
GitHub 對未登入的查詢有次數限制(每個 IP 每小時 60 次),每週一次的檢查遠低於這個數字;
如果被限制,手動檢查會顯示「暫時限制了查詢次數」。

## 發佈新版本

**每個 Release 都必須附上檔名固定為 `CangjieIME-Setup.exe` 的安裝檔**,「按『是』直接下載」靠這個檔名找到它。

### 做法 A:推標籤,全自動(建議)

1. 改版本號(三個地方要一致):`tsf/Version.h`、`packaging/CangjieIME.iss` 的 `AppVersion`、`tsf/CangjieIME.rc` 的 `FILEVERSION`。
2. 提交並推送:`git commit -am "版本 1.3.0"` 然後 `git push`。
3. 打標籤並推送(標籤要是 `v` 加版本號):

   ```
   git tag v1.3.0
   git push origin v1.3.0
   ```

4. GitHub Actions(`.github/workflows/release.yml`)會自動在 Windows 主機上編譯、測試、打包,
   建立 Release,並上傳 `CangjieIME-Setup.exe` 和 `CangjieIME-portable.zip`。
   進度在倉庫的 Actions 頁面看。標籤與 `tsf/Version.h`、`.iss` 的版本號不一致時,會先停下來並說明原因。

### 做法 B:手動

1. 照上面改版本號,在自己的電腦執行 `build.bat` 與 `package.bat`,產生 `dist\CangjieIME-Setup.exe`。
2. 到倉庫的 Releases 頁面按「Draft a new release」,Tag 填 `v1.3.0`,
   把 `CangjieIME-Setup.exe`(以及 `CangjieIME-portable.zip`)拖進去,寫更新說明,按「Publish release」。

### 發佈後怎麼確認

在瀏覽器開 `https://api.github.com/repos/JohnHoTw/John-New-Cangjie/releases/latest`,
應該會看到最新 Release 的 JSON,裡面的 `tag_name` 就是版本號。
再開 `https://github.com/JohnHoTw/John-New-Cangjie/releases/latest/download/CangjieIME-Setup.exe`,應該會開始下載安裝檔。
