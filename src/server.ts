import { createServer } from 'node:http';
import { readFileSync, existsSync, statSync } from 'node:fs';
import { extname, join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const playground = join(here, 'playground');
const dictPath = join(here, '..', '..', 'data', 'compiled', 'dict.json');
const port = Number(process.env.PORT ?? 2718);

const TYPES: Record<string, string> = {
  '.html': 'text/html; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
};

function send(res: import('node:http').ServerResponse, status: number, body: Buffer | string, type: string): void {
  res.writeHead(status, { 'content-type': type, 'cache-control': 'no-store' });
  res.end(body);
}

const server = createServer((req, res) => {
  const url = new URL(req.url ?? '/', `http://127.0.0.1:${port}`);
  const path = url.pathname === '/' ? '/playground/index.html' : url.pathname;

  if (path === '/dict.json') {
    if (!existsSync(dictPath)) {
      send(res, 500, 'dictionary missing; run npm run build:dict', 'text/plain; charset=utf-8');
      return;
    }
    send(res, 200, readFileSync(dictPath), TYPES['.json']!);
    return;
  }

  const relative = path.replace(/^\//, '');
  let filePath = join(here, relative);
  if (filePath.startsWith(here) && existsSync(filePath) && statSync(filePath).isDirectory()) {
    filePath = join(filePath, 'index.html');
  }
  if (!filePath.startsWith(here) || !existsSync(filePath) || statSync(filePath).isDirectory()) {
    send(res, 404, 'not found', 'text/plain; charset=utf-8');
    return;
  }
  send(res, 200, readFileSync(filePath), TYPES[extname(filePath)] ?? 'application/octet-stream');
});

server.listen(port, '127.0.0.1', () => {
  console.log(`小花輸入法練習場： http://127.0.0.1:${port}`);
  console.log(`playground root: ${playground}`);
});
