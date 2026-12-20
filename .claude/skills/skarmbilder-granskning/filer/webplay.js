// Spelar webbversionen med tangentbord och mus i headless Chromium.
// Exempel från Potato Mountain: koordinaterna för knappen och nyckeln i localStorage
// ("skrothogen_save") hör till det spelet. Byt dem mot ditt spels.
const { chromium } = require('playwright');
(async () => {
  const [url, outDir] = process.argv.slice(2);
  const browser = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const ctx = await browser.newContext({ viewport: { width: 1280, height: 720 } });
  const page = await ctx.newPage();
  const logs = [];
  page.on('console', m => logs.push(m.type() + ': ' + m.text()));
  page.on('pageerror', e => logs.push('PAGEERROR: ' + e.message));
  const click = async (x, y) => { await page.mouse.move(x, y); await page.mouse.down(); await page.waitForTimeout(120); await page.mouse.up(); };
  await page.addInitScript(() => {
    window.__moves = [];
    window.addEventListener('mousemove', e => { if (window.__moves.length < 40) window.__moves.push([e.movementX, e.movementY, !!document.pointerLockElement]); }, true);
  });
  await page.goto(url);
  await page.waitForTimeout(5000);
  // "Nytt spel" ligger till vänster (x ≈ 230, y ≈ 312 vid 1280x720).
  await click(230, 312);
  await page.waitForTimeout(1500);
  await page.screenshot({ path: `${outDir}/webplay_1_start.png` });
  const locked1 = await page.evaluate(() => !!document.pointerLockElement);
  // Klicka för att låsa musen om det behövs.
  await click(640, 360);
  await page.waitForTimeout(800);
  const locked2 = await page.evaluate(() => !!document.pointerLockElement);
  // Gå fram mot högen och plocka.
  await page.keyboard.down('w');
  await page.waitForTimeout(900);
  await page.keyboard.up('w');
  await page.keyboard.down('e'); await page.waitForTimeout(100); await page.keyboard.up('e');
  await page.waitForTimeout(400);
  await page.screenshot({ path: `${outDir}/webplay_2_picked.png` });
  // Öppna uppgraderingarna.
  await page.keyboard.down('Tab'); await page.waitForTimeout(100); await page.keyboard.up('Tab');
  await page.waitForTimeout(800);
  await page.screenshot({ path: `${outDir}/webplay_3_tree.png` });
  await page.keyboard.down('Tab'); await page.waitForTimeout(100); await page.keyboard.up('Tab');
  await page.waitForTimeout(6000); // autosparning var 5:e sekund
  console.log('mousemove:', JSON.stringify(await page.evaluate(() => window.__moves)));
  const save = await page.evaluate(() => localStorage.getItem('skrothogen_save') || '');
  await page.reload();
  await page.waitForTimeout(5000);
  await page.screenshot({ path: `${outDir}/webplay_4_reload.png` });
  console.log('låst efter nytt spel:', locked1, ' efter klick:', locked2);
  console.log('sparning:', save.length, 'tecken; första raderna:', save.split('\n').slice(0, 6).join(' | '));
  const bad = logs.filter(l => /PAGEERROR|error/i.test(l));
  console.log('fel i konsolen:', bad.length); bad.slice(0, 10).forEach(l => console.log('  ' + l));
  await browser.close();
})();
