// Testar reservläget: webbläsaren vägrar låsa musen.
const { chromium } = require('playwright');
(async () => {
  const [url, outDir] = process.argv.slice(2);
  const browser = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const page = await (await browser.newContext({ viewport: { width: 1280, height: 720 } })).newPage();
  const logs = [];
  page.on('pageerror', e => logs.push('PAGEERROR: ' + e.message));
  await page.addInitScript(() => { Element.prototype.requestPointerLock = function () { return Promise.reject(new Error('nej')); }; });
  const click = async (x, y) => { await page.mouse.move(x, y); await page.mouse.down(); await page.waitForTimeout(120); await page.mouse.up(); };
  await page.goto(url);
  await page.waitForTimeout(5000);
  await click(230, 312);            // Nytt spel
  await page.waitForTimeout(800);
  await click(640, 360);            // försök låsa
  await page.waitForTimeout(2500);  // reservläget slår till
  // Dra åt höger för att vrida kameran.
  await page.mouse.move(640, 360); await page.mouse.down();
  for (let i = 1; i <= 10; i++) { await page.mouse.move(640 + i * 20, 360); await page.waitForTimeout(30); }
  await page.mouse.up();
  await page.waitForTimeout(300);
  await page.screenshot({ path: `${outDir}/webnolock.png` });
  await page.waitForTimeout(5500);
  const save = await page.evaluate(() => localStorage.getItem('skrothogen_save') || '');
  console.log('låst:', await page.evaluate(() => !!document.pointerLockElement));
  console.log('spelare:', save.split('\n').find(l => l.startsWith('player')));
  console.log('fel:', logs.length, logs.slice(0, 5).join(' | '));
  await browser.close();
})();
