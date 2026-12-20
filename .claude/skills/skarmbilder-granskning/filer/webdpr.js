// Skärmbilder med hög pixeltäthet (som en Retina-skärm) och ett klick på en knapp.
// Exempel: skärmbild med deviceScaleFactor 2 och ett klick, för att se om text och 3D är skarpa på HiDPI.
const { chromium } = require('playwright');
(async () => {
  const [url, out, clickX, clickY] = process.argv.slice(2);
  const browser = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const page = await browser.newPage({ viewport: { width: 1280, height: 720 }, deviceScaleFactor: 2 });
  const logs = [];
  page.on('pageerror', e => logs.push('PAGEERROR: ' + e.message));
  await page.goto(url);
  await page.waitForTimeout(9000);
  await page.screenshot({ path: out + '_title.png' });
  const size = await page.evaluate(() => { const c = document.getElementById('canvas'); return [c.width, c.height, c.clientWidth, c.clientHeight]; });
  console.log('canvas backing/css:', size.join(' '));
  if (clickX) {
    await page.mouse.move(+clickX, +clickY);
    await page.waitForTimeout(300);
    await page.mouse.down(); await page.waitForTimeout(80); await page.mouse.up();
    await page.waitForTimeout(1500);
    await page.screenshot({ path: out + '_click.png' });
  }
  logs.forEach(l => console.log(l));
  await browser.close();
})();
