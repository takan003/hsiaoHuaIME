# 小花輸入法自家詞庫增補層

這個目錄的資料會在編譯詞庫時疊加到小麥注音詞庫之上，輸出到
`data/compiled/dict.json` 與 `data/compiled/dict.bin`。一般使用者安裝後就會內建，
不需要自己建立自訂詞語。

## 檔案格式

- `phrases.txt`：新增詞條。格式與小麥 `BPMFMappings.txt` 相同：
  `詞語 讀音1 讀音2 ...`，至少要有兩個音節。
  例：`小計 ㄒㄧㄠˇ ㄐㄧˋ`
- `phrase.occ.txt`：新增或覆蓋詞頻。格式與小麥 `phrase.occ` 相同：
  `詞語 次數`，次數必須是 0 到 4294967295 的整數。
  例：`小計 80`
- `remove.txt`：移除小麥原有詞條，每行一個詞語。會同時移除詞條、詞頻與
  語言模型統計。例：`略施小計`

以 `#` 開頭的行與空白行會被忽略。若同一個詞同時出現在 `remove.txt` 與其他檔案，
以 `remove.txt` 為準。

## 詞頻注意事項

詞頻要和 `phrase.occ` 同一個量級（目前總詞頻約 2262 萬），不要填入極大數值，
否則會扭曲候選排序與轉換分數。新增詞條若沒有在 `phrase.occ.txt` 給詞頻，
詞頻視為 0，候選排序會比較後面。

## 編譯

修改後執行：

1. `npm run build:dict`：產生 TypeScript 引擎使用的 `dict.json`
2. `npm run build:native`：重新編譯原生引擎與 `dict.bin`
3. `npm test`：確認既有轉換沒有被破壞
