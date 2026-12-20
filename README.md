# 萬用注音 wanYung IME

Windows 上現有的注音輸入法又慢又煩，所以這個專案要做一款真正好用的**萬用注音**。

目前版本包含轉換引擎、本機練習場，以及可安裝的 Windows TSF 輸入法：標準大千排列、詞庫選字、可省略聲調、中英混打。

## 現況

- 注音轉換引擎（TypeScript 與原生 C++）
- 小麥注音開放詞庫
- 本機練習場：在瀏覽器裡直接打字
- Windows 系統輸入法：`native/` 的 TSF DLL，安裝後用 Win+Space 切到「萬用注音」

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
| ↓ | 候選字，並標出正在選的字 |
| `1`–`9` | 選字 |
| Backspace | 逐字刪除中文字 |
| Shift + Backspace | 改回注音後逐個刪除拼音 |
| ← → | 在組字中移動插入位置 |
| 數字鍵盤、Shift + 數字 | 在目前位置插入數字或符號 |
| 輕按 Shift | 中 / 英切換 |
| Shift + 字母 | 直接輸出英文 |
| `` ` `` | 標點候選 |
| Ctrl + `,` `.` `/` `;` | 組字中先送出中文，再輸入中文標點 |
| Enter | 送出 |
| Esc | 取消組字 |

## 詞庫

`data/vendor/mcbopomofo/` 來自 [McBopomofo](https://github.com/openvanilla/McBopomofo)，授權見 [NOTICE.md](NOTICE.md)。

## 安裝成系統輸入法

開發機需要 Visual Studio Build Tools（C++）與 Windows SDK。其他電腦只需要安裝包，不需要這些工具。

```powershell
npm run build:native
powershell -NoProfile -ExecutionPolicy Bypass -File installer\install.ps1
```

安裝程式會要求系統管理員權限，把檔案放到 `C:\Program Files\wanYung`，並註冊 64 位元與 32 位元輸入法。完成後用 Win+Space 切到「萬用注音」。

要拿到別台電腦安裝時，使用建置後的 `native\out\package`：裡面有 DLL、詞庫、`安裝.bat` 與 `移除.bat`。

移除：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File installer\uninstall.ps1
```

## 下一步

1. 許氏 / 倚天等其他排列
2. 使用者詞庫與更穩的上下文選字
3. 把安裝包做成單一安裝程式
