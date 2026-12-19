# 萬用注音 wanYung IME

Windows 上現有的注音輸入法又慢又煩，所以這個專案要做一款真正好用的**萬用注音**。

目前版本是可執行的第一個引擎與練習場：標準大千排列、詞庫選字、可省略聲調、中英混打。系統層級的 Windows TSF 輸入法會接在同一個引擎後面。

## 現況

- 注音轉換引擎（TypeScript）
- 小麥注音開放詞庫
- 本機練習場：在瀏覽器裡直接打字
- 尚未註冊成 Windows 系統輸入法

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
| ↓ | 候選字 |
| `1`–`9` | 選字 |
| 輕按 Shift | 中 / 英切換 |
| Shift + 字母 | 直接輸出英文 |
| `` ` `` | 標點候選 |
| Ctrl + `,` `.` `/` `;` | 中文標點 |
| Enter | 送出 |
| Esc | 取消組字 |

## 詞庫

`data/vendor/mcbopomofo/` 來自 [McBopomofo](https://github.com/openvanilla/McBopomofo)，授權見 [NOTICE.md](NOTICE.md)。

## 下一步

1. 把引擎接到 Windows TSF，讓它能在所有程式裡使用
2. 許氏 / 倚天等其他排列
3. 使用者詞庫與更穩的上下文選字
4. 安裝程式
