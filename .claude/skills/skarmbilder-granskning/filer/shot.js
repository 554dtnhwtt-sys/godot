// Kontroll av en webbversion i headless Chromium: laddar sidan med olika
// parametrar i adressen, väntar, mäter bildrutor per sekund, tar en skärmbild
// per scen och skriver ut alla JavaScript-fel. Felen ska vara [] innan man
// levererar.
//
//   node shot.js file:///abs/väg/dist/web/index.html UTMAPP "auto=#scene=auto" "title=#scene=title"
//
// SwiftShader (mjukvaru-WebGL) gör att headless Chromium kan köra WebGL 2.
// Siffran för bildrutor blir då låg (1–5 per sekund); den säger inget om
// hur snabbt spelet går på en riktig dator, bara att det går.
const { chromium } = require('playwright');
(async () => {
  const [url, outDir, ...scenes] = process.argv.slice(2);
  const list = scenes.length ? scenes.map(s => s.split('=').length > 1 ? [s.slice(0, s.indexOf('=')), s.slice(s.indexOf('=') + 1)] : [s, ''])
                             : [['title', '']];
  const browser = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const errs = [];
  for (const [name, hash] of list) {
    // En ny sida per scen, så att ändringen i adressen laddar om spelet.
    const page = await browser.newPage({ viewport: { width: 1280, height: 720 } });
    page.on('console', m => { if (m.type() === 'error') errs.push(`${name}: ${m.text()}`); });
    page.on('pageerror', e => errs.push(`${name}: ${String(e)}`));
    await page.goto(url + hash);
    await page.waitForTimeout(25000); // en stor JS-fil (8 MB) tar tid att tolka
    const fps = await page.evaluate(() => new Promise(r => {
      let n = 0; const t0 = performance.now();
      function f() { n++; if (performance.now() - t0 < 3000) requestAnimationFrame(f); else r(n / 3); }
      requestAnimationFrame(f);
    }));
    await page.screenshot({ path: `${outDir}/web_${name}.png` });
    console.log(name, 'raf/s', fps.toFixed(1));
    await page.close();
  }
  console.log('errors:', errs.slice(0, 10));
  await browser.close();
  process.exit(errs.length ? 1 : 0);
})();
