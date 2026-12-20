# 小花輸入法 HSIAO HUA IME

Windows 上現有的注音輸入法又慢又煩，所以這個專案要做一款真正好用的**小花輸入法**（HSIAO HUA IME）。

目前版本包含轉換引擎、本機練習場，以及可安裝的 Windows TSF 輸入法：標準大千排列、詞庫選字、可省略聲調、中英混打。

## 現況

- 注音轉換引擎（TypeScript 與原生 C++）
- 小麥注音開放詞庫
- 本機練習場：在瀏覽器裡直接打字
- Windows 系統輸入法：`native/` 的 TSF DLL，安裝後用 Win+Space 切到「小花輸入法」

## 執行

需要 Node.js 20+。

```powershell
npm install
npm start
```

打開 [http://127.0.0.1:2718](http://127.0.0.1:2718)。

```powershell
npm test
```

## 按鍵

| 按鍵 | 作用 |
| --- | --- |
| 大千排列 | 標準注音鍵位 |
| 聲調 `3` `4` `6` `7` | 可打可不打 |
| Space | 完成目前音節；組字完成後再按一次送出 |
| ↓ | 候選字；游標後面的字，最後一字則選最後一字 |
| `1`–`9` | 選字 |
| Backspace | 逐字刪除中文字 |
| Ctrl + Backspace | 把游標前一個字還原成注音 |
| Shift + Space | 切換全形／半形 |
| Alt + Ctrl + , | 開啟設定中選定的致敬符號表 |
| ← → | 在組字中移動插入位置 |
| Home、End | 組字中移到最前或最後，不會把游標交給應用程式 |
| 數字鍵盤、Shift + 數字 | 在目前位置插入數字或符號，不中斷組字 |
| 輕按 Shift | 中 / 英切換；組字中切換後仍留在同一段組字，按住 Shift 再按其他鍵則不切換 |
| Shift + 字母 | 組字中插入英文字母；沒有組字時直接輸出英文 |
| 英文模式 | 沒有組字時直接輸出英文；組字中的英文字母會插進目前組字 |
| `` ` `` | 標點候選，組字中插入所選標點 |
| Ctrl + `,` `.` `/` `;` `L` | 組字中插入 `，` `。` `？` `；` `：`，不中斷組字 |
| Enter | 送出 |
| Esc | 取消組字 |
| 右鍵工作列「中」 | 開啟設定與說明視窗 |

## 詞庫

`data/vendor/mcbopomofo/` 來自 [McBopomofo](https://github.com/openvanilla/McBopomofo)，授權見 [NOTICE.md](NOTICE.md)。

我的詞頻表以小麥 `phrase.occ` 為底，送出字詞後累加到 `%LOCALAPPDATA%\HsiaoHuaIME\user-freq.json`。選單順序依「小麥詞頻表 × 權重 + 我的詞頻表 × 權重」計算，權重在設定的「詞語」分頁調整。同一頁可以匯出完整的我的詞頻表，再到另一台電腦匯入。設定視窗的第一個分頁是「說明」，內容與功能選單的說明相同。「熱鍵/符號」分頁先選致敬版符號表。熱鍵-符號與熱鍵可以同時改熱鍵和符號，熱鍵-界面操作只改操作熱鍵，候選選字這類按鍵維持固定。符號表用固定的 Alt + Ctrl + , 開啟。自訂常用詞語庫可以從「詞語」分頁匯出與匯入。手動選過的字會固定，後文關聯不會再改寫它前面的字。

## 安裝成系統輸入法

開發機需要 Visual Studio Build Tools（C++）與 Windows SDK。其他電腦只需要安裝包，不需要這些工具。

```powershell
npm run build:native
powershell -NoProfile -ExecutionPolicy Bypass -File installer\install.ps1
```

安裝程式會要求系統管理員權限，把檔案放到 `C:\Program Files\HsiaoHuaIME`，並註冊 64 位元與 32 位元輸入法。完成後用 Win+Space 切到「小花輸入法」。

要拿到別台電腦安裝時，使用建置後的 `native\out\package`：裡面有 DLL、詞庫、介面、`安裝.bat` 與 `移除.bat`。

移除：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File installer\uninstall.ps1
```

## 下一步

1. 許氏 / 倚天等其他排列
2. 使用者詞庫與更穩的上下文選字
3. 把安裝包做成單一安裝程式
