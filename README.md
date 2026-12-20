# 小花輸入法 HSIAO HUA IME

Windows 注音輸入法。

## 安裝

1. 執行 `HsiaoHuaIME-1.0.0-setup.exe`。也可以解開 `HsiaoHuaIME-1.0.0.zip` 後執行 `install.bat`。
2. 安裝檔沒有微軟的公開程式碼簽章。若出現 SmartScreen「Windows 已保護您的電腦」，請按「其他資訊」，再按「仍要執行」。
3. 允許系統管理員權限。
4. 安裝完成後，用 Win + Space 切換到「小花輸入法」。
5. 已經開著的程式請先關掉再開，才會載入新的輸入法。

移除：到 Windows 設定解除安裝「小花輸入法」。

## 功能特色

- 注音排列：大千、倚天、許氏、精業
- 聲調可以省略
- 組字中可用方向鍵選字，並顯示關聯詞語
- 候選字可開關 emoji 與生難字
- 個人詞頻與自訂常用詞語，可匯出後拿到另一台電腦匯入
- 常用標點可用熱鍵直接送出，熱鍵與符號組合也可匯出、匯入
- 輕按 Shift 切換中文與英文；Shift + Space 切換全形與半形
- 右鍵工作列的「中」可開啟設定與說明

## 致敬 Windows 標點符號

設定的「熱鍵/符號」可選擇致敬版符號表，再用固定的 Alt + Ctrl + , 開啟。

Windows 10 以前的標點符號小鍵盤：

![致敬windows標點符號小鍵盤](docs/symbol-table-win10.png)

Windows 11 的標點符號表：

![致敬Windows標點符號表](docs/symbol-table-win11.png)

## 感謝與引用

詞庫來自[小麥注音 McBopomofo](https://github.com/openvanilla/McBopomofo)，包含 `BPMFBase.txt`、`BPMFMappings.txt`、`phrase.occ`、`Symbols.txt` 與 `heterophony1.list`。感謝小麥注音提供這些開放資料。授權為 MIT，全文見 [NOTICE.md](NOTICE.md) 與 [data/vendor/mcbopomofo/LICENSE.txt](data/vendor/mcbopomofo/LICENSE.txt)。

`BPMFMappings.txt` 最早整理自 TaBE 計畫 libtabe 的 `tsi.src`（BSD），後來由小麥注音修改。

設定與說明視窗使用 [Electron](https://www.electronjs.org/)，授權為 MIT。

## 說明與贊助

- 版本：2026.12.20 version 1.0
- 作者：張家誠 (Chang, Chia-Cheng)
- 網站：https://github.com/takan003/hsiaoHuaIME
- 贊助：https://p.ecpay.com.tw/36FF207
