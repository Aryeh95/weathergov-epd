// Run from the repository root with playwright-core available to Node.
// Only the local HTML and the simulator's fake device responses are used.
const { chromium } = require('playwright-core');
const { execFileSync } = require('node:child_process');
const fixtures = JSON.parse(
  execFileSync(
    process.env.PYTHON || 'python',
    [
      '-c',
      `
from tools import portal_preview as pp
import json, re
result = {"scan": pp.SCAN, "browser": pp.browser()}
for key in [*pp.BOARDS, "he"]:
    locale = "he_IL" if key == "he" else "en_US"
    info = pp.info("e1002" if key == "he" else key, locale)
    info["raw"] = re.sub(r'"hourly_graph_max": *[0-9]+', '"hourly_graph_max": 19',
                         pp.placeholder_config(locale)).replace('{','{"custom":"retained",',1)
    result[key] = info
print(json.dumps(result))
`,
    ],
    { encoding: 'utf8' },
  ),
);
(async () => {
  const browser = await chromium.launch({ executablePath: fixtures.browser, headless: true });
  try {
    const page = await browser.newPage({ viewport: { width: 1350, height: 910 }, colorScheme: 'light' });

    const fs = require('fs'),
      assert = require('node:assert/strict');
    const html = fs.readFileSync('platformio/data/portal.html', 'utf8');
    let key,
      posts = [],
      errors = [];
    page.setDefaultTimeout(2800);
    page.on('pageerror', (e) => {
      console.error(e.message, e.stack.slice(0, 200));
      errors.push(e.message);
    });
    let exits = 0;
    const online = [];
    const testProfile = fixtures.ee04.profile;
    const sample = {size: 7, signature: 'A'.repeat(96)};
    const catalog = {schema: 1, releases: [
      {version: 'v3.2.0', images: {[testProfile]: sample}},
      {version: 'v3.3.0-beta.1', images: {[testProfile]: sample}},
      {version: 'v4.0.0', images: {[fixtures.he.profile]: sample}},
      {version: 'v5.0.0', images: {[testProfile]: {...sample, size: 9000000}}},
    ]};
    await page.route('**/*', (route) => {
      const req = route.request(),
        url = new URL(req.url()),
        p = url.pathname;
      if (url.hostname === 'aryeh95.github.io') {
        online.push(p);
        const headers = {'Access-Control-Allow-Origin': '*'};
        if (p === '/weathergov-epd/catalog.json') return route.fulfill({headers, json:catalog});
        if (p.endsWith('.bin')) return route.fulfill({headers,body:'example'});
      }
      if (url.hostname !== 'weather.local') return route.abort();
      if (p === '/online') {
        assert.equal(req.method(), 'POST');
        assert.equal(url.search, '');
        assert.equal(req.headers()['x-release-version'], 'v3.3.0-beta.1');
        assert.equal(req.headers()['x-release-signature'],sample.signature);
        assert(req.postDataBuffer().includes(Buffer.from('example')));
        online.push(p);
        return route.fulfill({ json: { ok:true, message:'Firmware updated. Restarting...' } });
      }
      if (p === '/exit') {
        assert.equal(req.method(), 'POST');
        assert.equal(req.headers()['x-requested-with'], 'WeatherEPD');
        assert.equal(req.postData(), null);
        exits++;
        return route.fulfill({ json: { ok: true } });
      }
      if (req.method() === 'POST') {
        posts.push(JSON.parse(req.postData()));
        return route.fulfill({ json: { ok: true } });
      }
      if (p === '/') return route.fulfill({ contentType: 'text/html', body: html });
      if (p === '/info') return route.fulfill({ json: fixtures[key] });
      if (p === '/config')
        return route.fulfill({ body: fixtures[key].raw, contentType: 'application/json' });
      if (p === '/scan') return route.fulfill({ json: fixtures.scan });
      return route.abort();
    });
    for (key of ['ee04', '709', 'he', '426', 'red', 'e1002']) {
      posts = [];
      await page.goto('http://weather.local/');
      await page.waitForSelector('#exit');
      assert(await page.isVisible('#exit'));
      assert(await page.isHidden('#save'));
      assert.match(await page.textContent('#countdown'), /\d+:\d\d/);
      const go = async (name) => page.locator('#nav button[value=' + name + ']').click();
      for (const width of [1350, 390]) {
        await page.setViewportSize({ width, height: width === 390 ? 844 : 910 });
        for (const name of ['display', 'widgets', 'schedule', 'network', 'pin', 'sources', 'system']) {
          await go(name);
          assert(
            await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
            key + ' ' + name,
          );
        }
      }
      await go('display');
      const img = () => page.evaluate(() => document.querySelector('#zoom canvas').toDataURL());
      const before = await img();
      // A patch inside the current cloud should have a single smooth fill
      // on the phone, even for a panel that uses stipple on the device.
      const fill = await page.evaluate(() => {
        const source = document.querySelector('#zoom canvas');
        const c = source.cloneNode().getContext('2d');
        c.drawImage(source, 0, 0);
        const x = Math.round(source.width * 0.09);
        const y = Math.round(source.width * 0.15);
        const pixels = c.getImageData(x - 3, y - 3, 6, 6).data;
        return new Set(new Uint32Array(pixels.buffer)).size;
      });
      if (['red', 'e1002', 'ee04', 'he'].includes(key)) assert.equal(fill, 1, key);
      if (key === 'red') {
        // Thursday is a rain icon. Its center should be bare paper.
        const colors = await page.evaluate(() => {
          // Sample a copy: reading the original can switch the browser to
          // software rendering between the before/after snapshots.
          const source = document.querySelector('#zoom canvas');
          const c = source.cloneNode().getContext('2d');
          c.drawImage(source, 0, 0);
          const pixel = (x, y) => [...c.getImageData(x, y, 1, 1).data];
          return [pixel(518, 120), pixel(6, 6)];
        });
        assert.deepEqual(colors[0], colors[1]);
      }
      for (const [width, height] of [[390, 844], [844, 390]]) {
        await page.setViewportSize({ width, height });
        await page.click('#zoom');
        const close = page.locator('dialog[open] button');
        const button = await close.boundingBox();
        const preview = await page.locator('dialog[open] canvas').boundingBox();
        assert(button.y + button.height <= preview.y, 'Close covers the display');
        assert(preview.y + preview.height <= height, 'Display extends below viewport');
        await close.click();
        assert(await page.isHidden('dialog'));
      }
      await page.setViewportSize({ width: 390, height: 844 });
      await go('widgets');
      const id = ['709', '426'].includes(key) ? 'pslot_' : 'slot_';
      const slots = async () => Promise.all([0, 1].map((i) => page.inputValue('#' + id + i)));
      const old = await slots();
      const pollen = page.locator('#' + id + '0 option[value=pollen]');
      assert(await pollen.isDisabled());
      assert(await page.isVisible('#pollen-note'));
      await page.click('#pollen-note button');
      assert(await page.evaluate(() => document.activeElement.id === 'a_pollen'));
      await page.fill('#a_pollen', '  ');
      assert(await pollen.isDisabled());
      await page.fill('#a_pollen', 'example-key');
      await go('widgets');
      assert(await pollen.isEnabled());
      assert(await page.isHidden('#pollen-note'));
      await page.selectOption('#' + id + '0', 'pollen');
      await page.evaluate(() => new Promise(requestAnimationFrame));
      const withKey = await img();
      await go('sources');
      await page.fill('#a_pollen', '');
      await go('widgets');
      await page.evaluate(() => new Promise(requestAnimationFrame));
      assert(await pollen.isDisabled());
      assert.equal((await slots())[0], 'pollen');
      assert(await page.isEnabled('#' + id + '0'));
      assert.ok(withKey !== (await img()));
      await page.click('#discard');
      assert.deepEqual(await slots(), old);
      assert(await pollen.isDisabled());
      if (id === 'slot_') {
        assert.match(await page.textContent('#slotbox_0 label'), / 1 /);
        assert.match(await page.textContent('#slotbox_11 label'), / 12 /);
        const message = await page.evaluate(() => {
          const second = el('slot_1');
          const original = second.value;
          second.value = el('slot_0').value;
          const error = validateWidgets();
          second.value = original;
          return error;
        });
        assert.match(message, /1.*2/);
      }
      await page.selectOption('#' + id + '0', old[1]);
      assert.deepEqual(await slots(), [...old].reverse());
      await page.evaluate(() => new Promise(requestAnimationFrame));
      assert.ok(before !== (await img()));
      await page.click('#discard');
      await page.evaluate(() => new Promise(requestAnimationFrame));
      assert.ok(before === (await img()));
      await go('display');
      assert.equal(await page.inputValue('#s_graph'), '19');
      await page.fill('#s_graph', '32');
      await page.click('#discard');
      assert.equal(await page.inputValue('#s_graph'), '19');
      await page.fill('#s_graph', '32');
      assert(await page.isHidden('#exit'));
      assert(await page.isVisible('#save'));
      assert.equal(posts.length, 0);
      await page.click('#save');
      await page.waitForSelector('#status.ok');
      assert.equal(posts.length, 1);
      assert.equal(posts[0].sleep.hourly_graph_max, 32);
      assert.equal(posts[0].custom, 'retained');
      if (key === '709') assert.equal(posts[0].panel_slots[6], 'pollen');
      if (id === 'slot_') {
        assert.equal(posts[0].widget_positions[old[0]], 0);
        assert.equal(posts[0].widget_positions[old[1]], 1);
      }
      console.log(key, 'ok');
    }
    key = 'ee04';
    posts = [];
    await page.goto('http://weather.local/');
    await page.waitForSelector('#exit');
    await page.evaluate(() => { deadline = Date.now() + 3000; showCountdown(); });
    assert.match(await page.textContent('#countdown'), /0:03/);
    await page.click('#exit');
    await page.waitForSelector('#status.ok');
    assert.equal(exits, 1);
    assert.equal(posts.length, 0);
    assert(await page.isDisabled('#exit'));
    // Selecting an image must require an explicit check and confirmation.
    await page.goto('http://weather.local/');
    await page.click('#nav button[value=system]');
    assert.equal(online.length, 0);
    await page.click('#checkUpdates');
    await page.waitForSelector('#installRelease');
    assert.equal(await page.locator('#releaseList option').count(), 1);
    assert.equal(await page.inputValue('#releaseList'), 'v3.2.0');
    await page.selectOption('#releaseChannel','beta');
    assert(await page.isHidden('#installRelease'));
    await page.click('#checkUpdates');
    await page.waitForSelector('#installRelease');
    await page.check('#fwforce');
    page.once('dialog', d => d.dismiss());
    await page.click('#installRelease');
    assert.equal(online.length, 2);
    page.once('dialog', d => d.accept());
    await page.click('#installRelease');
    await page.waitForSelector('#status.ok');
    assert.deepEqual(online.slice(2), [
      '/weathergov-epd/v3.3.0-beta.1/' + testProfile + '.bin', '/online',
    ]);
    const previous = fixtures.ee04.version;
    fixtures.ee04.version = 'v4.0.0';
    await page.goto('http://weather.local/');
    await page.click('#nav button[value=system]');
    await page.click('#checkUpdates');
    await page.waitForSelector('#installRelease');
    const before = online.length;
    let warning;
    page.once('dialog', d => { warning = d.message(); return d.dismiss(); });
    await page.click('#installRelease');
    assert.match(warning, /Downgrade from v4.0.0 to v3.2.0/);
    assert.equal(online.length, before);
    fixtures.ee04.version = previous;
    fixtures.ee04.ota_low_battery = true;
    await page.goto('http://weather.local/');
    await page.click('#nav button[value=system]');
    await page.click('#checkUpdates');
    await page.waitForSelector('#installRelease');
    assert(await page.isDisabled('#installRelease'));
    await page.setInputFiles('#fwfile', {
      name: 'firmware.bin', mimeType: 'application/octet-stream', buffer: Buffer.from('demo'),
    });
    await page.evaluate(() => {
      window.confirm = () => true;
      window.XMLHttpRequest = class {
        upload = {};
        open(method, url) { this.url = url; }
        setRequestHeader() {}
        send() { window.transfer = this; }
      };
    });
    await page.click('#fwbtn');
    assert.match(await page.textContent('#status'), /Low battery/);
    assert(!await page.evaluate(() => window.transfer));
    await page.check('#fwforce');
    await page.click('#fwbtn');
    assert.equal(await page.evaluate(() => transfer.url), '/update?force=1');
    delete fixtures.ee04.ota_low_battery;

    // Exercise upload phases without flashing a device. Hold the response
    // after the transfer completes to catch premature success messages.
    await page.goto('http://weather.local/');
    await page.click('#nav button[value=system]');
    await page.evaluate(() => {
      window.confirm = () => true;
      window.XMLHttpRequest = class {
        upload = {};
        open(method, url) { this.url = url; }
        setRequestHeader() {}
        send() { window.transfer = this; }
      };
    });
    await page.setInputFiles('#fwfile', {
      name: 'firmware.bin', mimeType: 'application/octet-stream', buffer: Buffer.from('demo'),
    });
    await page.click('#fwbtn');
    await page.evaluate(() => transfer.upload.onprogress({ lengthComputable: true, loaded: 62, total: 100 }));
    assert.equal(await page.locator('#fwbar').evaluate(b => b.value), 62);
    assert(await page.isDisabled('#exit'));
    await page.evaluate(() => transfer.upload.onload());
    assert.match(await page.textContent('#fwphase'), /Waiting/);
    await page.evaluate(() => {
      transfer.status = 500;
      transfer.responseText = JSON.stringify({ok: false, error: 'Wrong panel'});
      transfer.onload();
    });
    assert(await page.isHidden('#fwprog'));
    assert(await page.isEnabled('#exit'));
    assert.match(await page.textContent('#status'), /Wrong panel/);
    await page.click('#fwbtn');
    await page.evaluate(() => transfer.onerror());
    assert(await page.isEnabled('#fwbtn'));
    await page.click('#fwbtn');
    await page.evaluate(() => {
      transfer.upload.onload();
      transfer.status = 200;
      transfer.responseText = JSON.stringify({ok: true, message: 'Firmware updated. Restarting...'});
      transfer.onload();
    });
    assert(await page.isDisabled('#exit'));
    assert.match(await page.textContent('#fwphase'), /Restarting/);
    assert.equal(posts.length, 0);
    fixtures[key].raw = JSON.stringify({
      wifi: { ssid: 'Example' }, api: { pollen_api_key: 'saved-key' },
      widget_positions: { pollen: 0 },
    });
    await page.goto('http://weather.local/');
    await page.click('#nav button[value=widgets]');
    assert(await page.isHidden('#pollen-note'));
    assert(await page.isEnabled('#slot_0 option[value=pollen]'));
    await page.click('#nav button[value=sources]');
    await page.fill('#a_pollen', '');
    await page.click('#discard');
    assert(await page.isEnabled('#slot_0 option[value=pollen]'));
    assert.equal(await page.inputValue('#slot_0'), 'pollen');
    fixtures[key].raw = '{}';
    await page.goto('http://weather.local/');
    await page.waitForSelector('#w_ssid:visible');
    assert(await page.isHidden('#exit'));
    await page.click('#scanbtn');
    await page.locator('#scanlist button').first().click();
    assert.equal(await page.inputValue('#w_ssid'), fixtures.scan.networks[0].ssid);
    fixtures[key].raw = '{broken';
    await page.goto('http://weather.local/');
    await page.waitForSelector('#status.err');
    assert(await page.isDisabled('#save'));
    assert.equal(posts.length, 0);
    assert.deepEqual(errors, []);
  } finally {
    await browser.close();
  }
})().catch((e) => {
  console.log(e.message);
  process.exitCode = 1;
});
