const title = document.querySelector('#title');
const about = document.querySelector('#about');
const settings = document.querySelector('#settings');

function fitWindow() {
  const root = document.querySelector('.window');
  window.wanyung.fit({
    width: Math.ceil(root.getBoundingClientRect().width),
    height: Math.ceil(root.getBoundingClientRect().height),
  });
}

function show(page) {
  const settingsPage = page === 'settings';
  about.hidden = settingsPage;
  settings.hidden = !settingsPage;
  title.textContent = settingsPage ? '設定' : '說明';
  document.title = settingsPage ? '小花輸入法設定' : '小花輸入法說明';
  requestAnimationFrame(fitWindow);
}

const initial = new URLSearchParams(location.search).get('page');
show(initial === 'settings' ? 'settings' : 'about');

document.querySelector('#close').addEventListener('click', () => window.wanyung.close());
document.querySelectorAll('[data-url]').forEach((button) => {
  button.addEventListener('click', () => window.wanyung.open(button.dataset.url));
});
window.wanyung.onPage(show);
document.querySelectorAll('.logo').forEach((image) => {
  if (image.complete) return;
  image.addEventListener('load', fitWindow);
});
