// Run after release.mjs mirror or rehearse. No network or USB device required.
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const { chromium } = require('playwright-core');

const site = path.resolve(process.argv[2] || 'site');
const releases = JSON.parse(fs.readFileSync(path.join(site, 'install/releases.json')));
const url = 'https://preview.invalid/install/';
async function test(page) {
  page.setDefaultTimeout(5000);
  const errors = [];
  page.on('pageerror', (err) => errors.push(err.message));
  await page.addInitScript(() => {
    window.picks = [];
    window.closes = 0;
    Object.defineProperty(navigator, 'serial', {
      value: {
        async requestPort(options) {
          window.picks.push(options?.filters || []);
          if (!window.mockConsole) throw new DOMException('Canceled', 'NotFoundError');
          return {
            readable: new ReadableStream({
              start(c) {
                c.enqueue(new TextEncoder().encode('Sample log line\r\n'));
              },
            }),
            async open({ baudRate }) {
              if (baudRate !== 115200) throw Error('Unexpected speed');
            },
            async close() {
              if (this.readable.locked) throw Error('Reader still locked');
              window.closes++;
            },
          };
        },
      },
    });
  });
  let fail;
  await page.route('**/*', (route) => {
    const file = new URL(route.request().url());
    const local = path.resolve(
      site,
      '.' + file.pathname + (file.pathname.endsWith('/') ? 'index.html' : ''),
    );
    if (
      file.origin !== new URL(url).origin ||
      !local.startsWith(site + path.sep) ||
      (fail && local.endsWith(fail))
    )
      return route.abort();
    return route.fulfill({ path: local });
  });
  for (const r of releases) {
    await page.goto(url);
    await page.selectOption('#release', r.version);
    for (const item of r.boards) {
      await page.locator('#boards .card').getByText(item.board, { exact: true }).first().click();
      if (await page.isVisible('#options')) {
        await page.locator('#panels .card').filter({ hasText: item.panel }).first().click();
      }
      await page.waitForSelector('#connect');
      const manifest = await page.locator('#install').evaluate((e) => e.dataset.manifest);
      assert.equal(manifest, r.version + '/' + item.profile + '.json');
      const file = path.join(site, 'install', manifest);
      const data = JSON.parse(fs.readFileSync(file));
      assert.equal(data.version, r.version);
      for (const part of data.builds[0].parts)
        assert(fs.statSync(path.resolve(path.dirname(file), part.path)).size > 0);
      await page.locator('#sample').evaluate((img) => img.decode());
      await page.click('#next');
      await page.click('#again');
      assert(await page.isHidden('#install'));
    }
    console.log(r.version, r.boards.length, 'installer choices passed');
  }
  await page.goto(url + '?board=ee04');
  await page.click('#panels .card');
  await page.waitForSelector('#install');
  assert.equal(await page.evaluate(() => window.picks.length), 0);
  await page.click('#install');
  await page.waitForSelector('#portStatus:not(:empty)');
  assert.deepEqual(await page.evaluate(() => window.picks[0]), [
    { usbVendorId: 0x303a, usbProductId: 0x1001 },
    { usbVendorId: 0x2886 },
  ]);
  assert(!(await page.locator('#next').evaluate((e) => e.classList.contains('primary'))));
  await page.check('#allPorts');
  await page.click('#install');
  assert.deepEqual(await page.evaluate(() => window.picks[1]), []);
  await page.uncheck('#allPorts');
  await page.evaluate(() => (window.mockConsole = true));
  await page.click('#console');
  await page.getByText('Sample log line').first().waitFor();
  assert.equal(await page.locator('ewt-install-dialog').count(), 0);
  await page.click('#close');
  await page.waitForFunction(() => window.closes === 1);
  // Intercept the hand-off before the dialog talks to the bootloader.
  await page.evaluate(() => {
    const append = document.body.appendChild.bind(document.body);
    document.body.appendChild = (node) => {
      if (node.localName !== 'ewt-install-dialog') return append(node);
      window.handoff = [node.manifestPath, !!node.port];
      node.dispatchEvent(new Event('closed'));
      return node;
    };
  });
  await page.click('#install');
  await page.waitForFunction(() => window.closes === 2);
  const ee04 = await page.locator('#install').evaluate((e) => e.dataset.manifest);
  assert.deepEqual(await page.evaluate(() => window.handoff), [ee04, true]);
  assert(await page.locator('#next').evaluate((e) => e.classList.contains('primary')));
  await page.goto(url + '?board=e1002');
  await page.locator('#panels .card').first().click();
  await page.click('#console');
  await page.waitForSelector('#portStatus:not(:empty)');
  assert(await page.evaluate(() => window.picks[0].some((f) => f.usbVendorId === 0x1a86)));
  console.log('USB filters, cancellation, console stream and disconnect passed');
  fail = 'serial.js';
  await page.goto(url + '?board=ee04');
  await page.click('#panels .card');
  assert(await page.isHidden('#install'));
  fail = 'releases.json';
  await page.goto(url);
  await page.waitForSelector('#failure');
  assert(await page.isHidden('#install'));
  assert.deepEqual(errors, []);
}
(async () => {
  const browser = await chromium.launch({ executablePath: process.env.BROWSER });
  try {
    await test(await browser.newPage());
  } finally {
    await browser.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
