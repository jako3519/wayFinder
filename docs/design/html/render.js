const { chromium } = require('/usr/local/lib/pnpm/5/.pnpm/playwright@1.63.0-alpha-2026-08-31/node_modules/playwright');
const fs = require('fs');
const path = require('path');

(async () => {
  const out = process.argv[2] || '/workspace/wayfinder-design/v2';
  fs.mkdirSync(out, { recursive: true });
  const browser = await chromium.launch({ executablePath: '/usr/bin/google-chrome', args: ['--no-sandbox'] });
  const page = await browser.newPage({ viewport: { width: 1200, height: 1000 }, deviceScaleFactor: 3 });
  await page.goto('file://' + path.join(__dirname, 'index.html'));
  await page.evaluate(() => document.fonts.ready);
  const ids = await page.$$eval('.screen', els => els.map(e => e.id));
  for (const id of ids) {
    await page.locator('.screen').nth(ids.indexOf(id)).screenshot({ path: path.join(out, id + '.png') });
  }
  await page.locator('#tokens').screenshot({ path: path.join(out, 'tokens.png'), scale: 'css' });
  const report = await page.evaluate(() => {
    const issues = [];
    const screens = [...document.querySelectorAll('.screen')];
    for (const s of screens) {
      const sr = s.getBoundingClientRect();
      for (const c of s.querySelectorAll('.card')) {
        const v = c.querySelector('.value'), h = c.querySelector('.card-head');
        const cs = getComputedStyle(c), cr = c.getBoundingClientRect();
        const range = document.createRange(); range.selectNodeContents(v);
        const rr = range.getBoundingClientRect(), vb = v.getBoundingClientRect(), hr = h.getBoundingClientRect();
        const vr = {top:vb.top,bottom:vb.bottom,left:rr.left,right:rr.right,width:rr.width};
        const right = cr.right - parseFloat(cs.paddingRight) - 1;
        if (vr.right > right + .5) issues.push(s.id + ': value too wide ' + v.textContent + ' ' + vr.width.toFixed(1) + ' > ' + (right-vr.left).toFixed(1) + ' font ' + getComputedStyle(v).fontSize);
        if (c.classList.contains('horizontal')) {
          if (vr.left < hr.right + 6) issues.push(s.id + ': horizontal label/value gap ' + v.textContent);
        } else if (vr.top < hr.bottom + 3) issues.push(s.id + ': label/value gap ' + (vr.top-hr.bottom).toFixed(1) + ' ' + v.textContent);
        const head = [...h.children].map(e => e.getBoundingClientRect());
        if (!c.classList.contains('horizontal') && head.length === 2 && head[0].right > head[1].left - 2) issues.push(s.id + ': header crowded ' + h.textContent);
      }
      const items = [...s.querySelectorAll('.map-label,.float-btn,.scale,.position-wrap,.nav-banner,.popup,.speed-pill,.strip,.status-left,.clock,.single-label,.single-value,.single-unit')];
      for (let i=0;i<items.length;i++) {
        const a=items[i].getBoundingClientRect();
        if(a.left<sr.left-.5||a.right>sr.right+.5||a.top<sr.top-.5||a.bottom>sr.bottom+.5)
          issues.push(s.id+': outside '+items[i].getAttribute('class')+' '+items[i].textContent.trim());
        for(let j=i+1;j<items.length;j++){
          if(items[i].contains(items[j])||items[j].contains(items[i]))continue;
          const b=items[j].getBoundingClientRect();
          const w=Math.min(a.right,b.right)-Math.max(a.left,b.left);
          const h=Math.min(a.bottom,b.bottom)-Math.max(a.top,b.top);
          if(w>1&&h>1){
            const name=e=>(e.getAttribute('class').baseVal??e.getAttribute('class'))+':' + e.textContent.trim().slice(0,25);
            issues.push(s.id+': overlap '+name(items[i])+' <> '+name(items[j])+' ('+w.toFixed(1)+'x'+h.toFixed(1)+')');
          }
        }
      }
    }
    const values=[...document.querySelectorAll('.single-value,.pill-value')].map(e=>{
      const r=document.createRange();r.selectNodeContents(e);return {id:e.closest('.screen').id,width:r.getBoundingClientRect().width,font:getComputedStyle(e).fontSize};
    });
    return {font:document.fonts.check('650 24px Inter'),loaded:[...document.fonts].map(f=>f.family+' '+f.status),issues,values};
  });
  console.log(JSON.stringify(report,null,2));

  const overview = await browser.newPage({ viewport: { width: 1120, height: 1000 }, deviceScaleFactor: 1.5 });
  await overview.goto('file://' + path.join(__dirname, 'index.html'));
  await overview.evaluate(() => document.fonts.ready);
  await overview.addStyleTag({ content: `
    body{padding:32px}
    .gallery{grid-template-columns:repeat(4,240px);gap:30px 32px}
    .tokens{display:none}
    .screen{border-radius:10px;box-shadow:0 0 0 1px rgba(255,255,255,.12)}
  ` });
  await overview.evaluate(() => {
    const main=document.querySelector('.gallery');
    const title=document.createElement('div');
    title.style.cssText='grid-column:1/-1;display:flex;justify-content:space-between;align-items:baseline;margin-bottom:0';
    title.innerHTML='<div style="font-size:28px;font-weight:700;letter-spacing:-.03em">Wayfinder</div><div style="font-size:13px;color:#b3bdcc">UI-forslag · 240 × 320</div>';
    main.prepend(title);
  });
  // Full-page capture includes body padding.
  await overview.screenshot({ path:path.join(out,'oversigt.png'), fullPage:true });
  await browser.close();
})().catch(e=>{console.error(e);process.exit(1)});
