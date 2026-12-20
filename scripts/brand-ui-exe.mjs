import { copyFileSync } from 'node:fs';
import path from 'node:path';
import { rcedit } from 'rcedit';

const runtime = process.argv[2];
const icon = process.argv[3];
if (!runtime || !icon) {
  throw new Error('usage: node scripts/brand-ui-exe.mjs <runtime-dir> <icon>');
}

const source = path.join(runtime, 'electron.exe');
const branded = path.join(runtime, '小花輸入法.exe');
copyFileSync(source, branded);
await rcedit(branded, {
  icon,
  'version-string': {
    FileDescription: '小花輸入法',
    ProductName: '小花輸入法 HSIAO HUA IME',
    InternalFilename: '小花輸入法',
    OriginalFilename: '小花輸入法.exe',
    CompanyName: '小花輸入法',
  },
});
console.log(`branded ui exe: ${branded}`);
