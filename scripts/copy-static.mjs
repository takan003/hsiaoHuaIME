import { copyFileSync, mkdirSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const dest = join(root, 'dist', 'src', 'playground');
mkdirSync(dest, { recursive: true });
for (const name of ['index.html', 'style.css', 'logo-flower.png']) {
  copyFileSync(join(root, 'src', 'playground', name), join(dest, name));
}
