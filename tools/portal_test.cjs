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
result = {"scan": pp.SCAN, "browser": pp.browser(),
          "weather": {"en": pp.weather(), "he": pp.weather("he_IL")}}
for key in [*pp.BOARDS, "he", "he-709", "he-ee04", "he-bw", "he-red"]:
    hebrew = key.startswith("he")
    locale = "he_IL" if hebrew else "en_US"
    info = pp.info((key[3:] or "e1002") if hebrew else key, locale)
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
    // as the firmware serves it, see platformio/scripts/shrink_page.py
    const html = execFileSync(process.platform === 'win32' ? 'python' : 'python3',
      ['platformio/scripts/shrink_page.py', 'platformio/data/portal.html'], {encoding: 'utf8'});
    let key,
      posts = [],
      errors = [];
    page.setDefaultTimeout(2800);
    page.on('pageerror', (e) => {
      console.error(e.message, e.stack.slice(0, 200));
      errors.push(e.message);
    });
    let exits = 0, resets = 0, refuse = false;
    const stays = [];
    // What the device last showed; nothing, at first.
    let weather = {};
    let asked;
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
      if (/^\/fonts\/NV_(Jost|Legible_Next|NinePoint)-(Regular|Bold)\.ttf$/.test(p)) {
        return route.fulfill({ path: 'fonts/ttf/' + p.split('/').pop(), contentType: 'font/ttf' });
      }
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
      if (p === '/refreshes') {
        assert.equal(req.method(), 'POST');
        assert.equal(req.headers()['x-requested-with'], 'WeatherEPD');
        resets++;
        return route.fulfill({ json: { ok: true } });
      }
      if (req.method() === 'POST') {
        posts.push(JSON.parse(req.postData()));
        stays.push(url.searchParams.get('stay'));
        if (refuse) return route.fulfill({ status: 400, json: { ok: false, error: 'full' } });
        return route.fulfill({ json: { ok: true } });
      }
      if (p === '/') return route.fulfill({ contentType: 'text/html', body: html });
      if (p === '/info') return route.fulfill({ json: fixtures[key] });
      if (p === '/config')
        return route.fulfill({ body: fixtures[key].raw, contentType: 'application/json' });
      if (p === '/weather') {
        assert.equal(req.headers()['x-requested-with'], 'WeatherEPD');
        asked = Object.fromEntries(url.searchParams);
        if (weather === null) return route.fulfill({ status: 500, body: 'failed' });
        return route.fulfill({ json: weather });
      }
      if (p === '/scan') return route.fulfill({ json: fixtures.scan });
      return route.abort();
    });
    for (key of ['ee04', 'bw', '709', 'he', '426', 'red', 'e1002']) {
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
      assert.equal(await page.isVisible('#s_fastbox'), ['he', '426', 'e1002', 'ee04'].includes(key), key);
      if (key === 'ee04') {
        assert.match(await page.textContent('#fasthint'), /without flashing.*weather icon/);
      }
      if (key === '426') {
        assert(await page.isHidden('#s_dark'));
        assert.match(await page.textContent('#fasthint'), /without flashing/);
      }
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
      if (key === '426') await page.selectOption('#s_fast', '1');
      assert(await page.isHidden('#exit'));
      assert(await page.isVisible('#save'));
      const font = key === 'he' ? 'Heebo' : 'LodestarPlus';
      if (key === '709') {
        assert.equal(await page.inputValue('#s_font_small'), 'NVJost');
        for (const id of ['s_font', 's_font_small']) {
          assert.deepEqual(await page.locator('#' + id + ' option').evaluateAll(o => o.map(x => x.value)),
            ['Bitter', 'FreeSans', 'NVJost', 'NVLegibleNext', 'NVNinePoint', 'LodestarPlus'], id);
          for (const [name, label] of [['NVJost','NV Jost'],['NVLegibleNext','NV Legible Next'],['NVNinePoint','NV NinePoint']]) {
            await page.selectOption('#'+id, name);
            assert(await page.evaluate(async label => {
              const faces = await document.fonts.load('22px "' + label + '"');
              return faces.length === 1 && faces[0].status === 'loaded';
            }, label), label);
          }
        }
      }
      for (const id of ['s_font', 's_font_small']) {
        const sel = page.locator('#' + id);
        assert(await sel.isVisible(), key + ' ' + id);
        const option = sel.locator('option[value="' + font + '"]');
        assert.equal(await option.textContent(), key === 'he' ? 'Heebo' : 'Lodestar B+');
        if (key === 'he') assert.equal(await sel.locator('[value=LodestarPlus]').count(), 0);
        await sel.selectOption(key === '709' ? (id === 's_font' ? 'NVNinePoint' : 'NVJost') : font);
      }
      assert.equal(posts.length, 0);
      await page.click('#save');
      await page.waitForSelector('#status.ok');
      assert.equal(posts.length, 1);
      assert.equal(posts[0].sleep.hourly_graph_max, 32);
      assert.equal(posts[0].font, key === '709' ? 'NVNinePoint' : font);
      assert.equal(posts[0].font_small, key === '709' ? 'NVJost' : font);
      assert.equal(posts[0].custom, 'retained');
      if (key === '709') assert.equal(posts[0].panel_slots[6], 'pollen');
      if (key === '426') assert.equal(posts[0].fast_refresh, true);
      if (id === 'slot_') {
        assert.equal(posts[0].widget_positions[old[0]], 0);
        assert.equal(posts[0].widget_positions[old[1]], 1);
      }
      console.log(key, 'ok');
    }
    // Record what the preview draws, to check wording, order and colors
    // that a comparison of snapshots cannot.
    const drawing = async (board, dark = false, set = {}) => {
      key = board;
      await page.setViewportSize({ width: 1350, height: 910 });
      await page.goto('http://weather.local/');
      await page.waitForSelector('#exit');
      await page.locator('#nav button[value=display]').click();
      if (weather?.hours)
        await page.waitForFunction(() => !/Sample|דוגמה/.test(el('previewNote').textContent));
      return page.evaluate(async ([dark, set]) => {
        const texts = [], rects = [];
        const proto = CanvasRenderingContext2D.prototype;
        const { fillText, fillRect } = proto;
        proto.fillText = function (s, x, y, ...rest) {
          texts.push({ s, x, y, color: this.fillStyle });
          return fillText.call(this, s, x, y, ...rest);
        };
        proto.fillRect = function (x, y, w, h) {
          const color = this.fillStyle;
          rects.push({ x, y, w, h, color: typeof color === 'string' ? color : 'gradient' });
          return fillRect.call(this, x, y, w, h);
        };
        // Switch the city too, so that the page repaints in either theme.
        el('s_dark').value = dark ? '1' : '0';
        el('l_city').value = 'Sample';
        for (const id in set) el(id).value = set[id];
        for (const id in set) el(id).dispatchEvent(new Event('change', { bubbles: true }));
        for (const id of ['s_dark', 'l_city'])
          for (const type of ['input', 'change'])
            el(id).dispatchEvent(new Event(type, { bubbles: true }));
        await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
        Object.assign(proto, { fillText, fillRect });
        return { texts, rects };
      }, [dark, set]);
    };
    const luminance = (hex) => {
      const [r, g, b] = [1, 3, 5].map((i) => {
        const n = parseInt(hex.slice(i, i + 2), 16) / 255;
        return n <= 0.04045 ? n / 12.92 : ((n + 0.055) / 1.055) ** 2.4;
      });
      return 0.2126 * r + 0.7152 * g + 0.0722 * b;
    };
    const contrast = (a, b) => {
      const [low, high] = [luminance(a), luminance(b)].sort((x, y) => x - y);
      return (high + 0.05) / (low + 0.05);
    };
    for (const [board, dark] of [
      ['e1002', false], ['e1002', true], ['red', false], ['ee04', false],
    ]) {
      const { texts, rects } = await drawing(board, dark);
      const label = texts.find((t) => t.s === '3 alerts');
      const badge = rects.find((r) => r.x === 0 && r.y === 26 && r.w === 74);
      assert(contrast(label.color, badge.color) >= 4.5, board + ' alert badge contrast');
      if (dark) {
        const white = texts.find((t) => t.s === 'Wed').color;
        for (const s of ['High wind warning Thu 10am-Fri 1am    |    Coastal flood warning Thu 7am-Fri 6am', '60°'])
          assert.equal(texts.find((t) => t.s === s).color, white, s + ' in the dark');
      }
    }
    // The plain black and white panel has its own heading, and no greys
    // behind the days.
    const plain = await drawing('bw');
    assert(plain.texts.some((t) => t.s.includes('Coastal flood warning')));
    assert(!plain.texts.some((t) => t.s === '3 alerts'));
    const shaded = (r) => /^rgba\(136, 136, 136, 0\.13/.test(r.color) && r.h > 90;
    assert(!plain.rects.some(shaded));
    assert((await drawing('ee04')).rects.some(shaded));
    for (const board of ['he-bw', 'he-ee04', 'he-red']) {
      const { texts } = await drawing(board);
      const days = texts.filter((t) => /\d+° \| \d+°/.test(t.s));
      assert(days.length >= 5, board);
      // Without the mark, right-to-left text shows the low first.
      for (const day of days) assert(day.s.startsWith('\u200e'), board + ' ' + day.s);
    }
    for (const dark of [false, true]) {
      const { texts, rects } = await drawing('he-709', dark);
      assert(texts.some((t) => t.s === 'גבוה'));
      assert(texts.some((t) => t.s === 'טובה'));
      assert.equal(texts.filter((t) => t.s === 'Low').length, 1); // the week's heading, not a level
      assert(!texts.some((t) => ['Good', '100%', '53%'].includes(t.s)));
      // One rainy day in the sample week, so one chance of rain.
      assert.equal(texts.filter((t) => t.s === '60%').length, 1);
      const tracks = rects.filter((r) => /^rgba\(136, 136, 136, 0\.4/.test(r.color));
      const bars = rects.filter((r) => r.color === 'gradient' && r.h === 6);
      assert(bars.length >= 5);
      assert.equal(bars.length, tracks.length);
      bars.forEach((bar, i) => {
        const track = tracks[i];
        assert(bar.x >= track.x - 0.01 && bar.x + bar.w <= track.x + track.w + 0.01,
          'Temperature bar leaves its scale');
      });
    }
    // The EE02 matrix receives optional cloud, direction, gust and amount columns.
    weather = structuredClone(fixtures.weather.en);
    weather.alerts = [];
    weather.summary_hours = 19;
    weather.summary = 'Rain to snow 7pm';
    weather.summary_icon = 'mix';
    weather.now.day = false;
    weather.now.id = 511;
    weather.now.text = 'Freezing rain';
    weather.hours.forEach(row => row.push(85, 210, 34, '0.2″', 501));
    for (const dark of [true, false]) {
      const { texts } = await drawing('709', dark);
      for (const label of ['Freezing rain', '☂❄ Rain to snow', 'Clouds', 'Gust mph', '0.2″', 'Wind dir'])
        assert(texts.some(t => String(t.s).includes(label)), 'Missing 709 preview ' + label);
    }
    // Twelve columns in portrait or eight, and eight where twelve would lose hours.
    for (const [columns, portrait, hours, want] of
         [[12, true, 24, 12], [8, true, 24, 8], [12, false, 24, 8], [12, true, 32, 8]]) {
      const { texts } = await drawing('709', false,
        { g_portrait: portrait ? '1' : '0', g_cols: String(columns), s_graph: String(hours) });
      const times = texts.filter(t => /^(\S+ )?\d+[ap]m$/.test(String(t.s))).length;
      assert.equal(times, want, JSON.stringify([columns, portrait, hours]));
      assert.equal(await page.inputValue('#g_dots'), '0');
      assert(await page.isVisible('#g_dots'));
      assert.equal(await page.isVisible('#colshint'), portrait);
      assert.equal(await page.evaluate(() => document.getElementById('g_colsbox').style.display !== 'none'), portrait);
    }
    weather = {};
    console.log('drawing ok');

    // The weather the device last showed, in place of the sample.
    const copy = (w) => JSON.parse(JSON.stringify(w));
    const real = fixtures.weather;
    const note = () => page.textContent('#previewNote');
    const has = (drawn, s, board) =>
      assert(drawn.texts.some((t) => t.s.replaceAll('\u200e', '').includes(s)), board + ' lacks ' + s);
    for (const board of ['e1002', 'ee04', 'bw', 'red', '709', '426']) {
      weather = real.en;
      const drawn = await drawing(board);
      for (const s of ['42', 'Feels Like 35°', 'Wed, November 25', 'High Wind Warning', '92%'])
        has(drawn, s, board);
      // none of the sample's
      assert(!drawn.texts.some((t) => /Coastal flood warning|Waxing/.test(t.s)), board);
      assert.match(await note(), /^Your weather from .*3:30pm/);
      assert.doesNotMatch(await note(), /Save to load/);
      // No alerts, sun times, indoor sensor or battery; a day missing.
      weather = copy(real.en);
      weather.alerts = [];
      delete weather.battery;
      delete weather.days_left;
      Object.assign(weather.now, { t: -12, sunrise: null, sunset: null, icon: 'snow',
        text: 'Thunderstorms with heavy freezing drizzle' });
      Object.assign(weather.values, { intemp: '--', inhumidity: '--', pressure: '--' });
      weather.chips = { air_quality: ['142', 'Unhealthy for Sensitive Groups', 3, 'USG'] };
      weather.hours = weather.hours.slice(0, 20)
        .map((x, i) => [x[0] - 60, i % 3 ? null : x[1], null, null, null, x[5], 'snow']);
      weather.days[4] = null;
      weather.days[2][2] = null;
      const bare = await drawing(board);
      has(bare, '-12', board);
      if (board !== '709') has(bare, 'USG', board);
      assert(!bare.texts.some((t) => /alert|⚠|Warning|NaN|undefined|null|Infinity/.test(t.s)), board);
    }
    for (const board of ['he', 'he-ee04', 'he-bw', 'he-red', 'he-709']) {
      weather = copy(real.he);
      weather.alerts = [['שיטפונות', 1080, '', 3]];
      const drawn = await drawing(board);
      for (const s of ['מרגיש כמו 27°', 'שיטפונות', 'כ"ד תשרי']) has(drawn, s, board);
      assert.match(await note(), /^הנתונים שלך/);
    }
    // More alerts than fit are counted, and a long one is cut.
    weather = copy(real.en);
    weather.alerts = [['Extreme Cold Warning For Every County In The Whole Region And Beyond It Until Further Notice', 540, 'Thu', 3],
      ['Winter Storm Watch', null, '', 2], ['Wind Advisory', 1080, '', 1]];
    const many = await drawing('e1002');
    for (const s of ['3 alerts', '..', '+2']) has(many, s, 'e1002');
    // Another place's weather comes only after a save.
    weather = real.en;
    await drawing('e1002');
    await page.evaluate(() => {
      el('l_lat').value = '10.5';
      el('l_lat').dispatchEvent(new Event('change', { bubbles: true }));
    });
    await page.waitForFunction(() => /Save to load/.test(el('previewNote').textContent));
    await page.click('#discard');
    await page.waitForFunction(() => !/Save to load/.test(el('previewNote').textContent));
    // No forecast yet, or no answer: the sample.
    for (weather of [{}, null]) {
      has(await drawing('e1002'), 'High wind warning', 'sample');
      assert.match(await note(), /^Sample weather/);
    }
    // Units: those of the build until some are saved. The device converts
    // the preview's weather, so it is asked again for others.
    weather = real.he;
    await drawing('he');
    assert.deepEqual(asked, fixtures.he.units);
    weather = real.en;
    await drawing('e1002');
    assert.deepEqual(asked, fixtures.e1002.units);
    weather = copy(real.en);
    Object.assign(weather.now, { t: 6, unit: '°C' });
    await page.selectOption('#u_temperature', 'celsius');
    await page.waitForFunction(() => !el('save').hidden);
    await page.waitForTimeout(100);
    assert.deepEqual(asked, { ...fixtures.e1002.units, temperature: 'celsius' });
    weather = real.en;
    await page.click('#discard');
    await page.waitForTimeout(100);
    assert.equal(await page.inputValue('#u_temperature'), 'fahrenheit');
    assert.deepEqual(asked, fixtures.e1002.units);
    await page.selectOption('#u_wind', 'm/s');
    posts = [];
    await page.click('#save');
    await page.waitForSelector('#status.ok');
    assert.deepEqual(posts[0].units, { ...fixtures.e1002.units, wind: 'm/s' });
    // Language: the units, clock and date style follow it, but not those
    // chosen by hand; it is saved, and discarded with the rest.
    const look = () => page.evaluate(() =>
      ['s_lang', 'u_temperature', 'u_wind', 't_clock', 't_date', 't_tz'].map((id) => el(id).value));
    await drawing('e1002');
    const start = await look();
    assert.deepEqual(start.slice(0, 5), ['en_US', 'fahrenheit', 'mph', '12', '%a, %B %e']);
    await page.selectOption('#s_lang', 'de_DE');
    assert.deepEqual(await look(), ['de_DE', 'celsius', 'km/h', '24', '%A, %e %B', start[5]]);
    await page.waitForTimeout(100);
    assert.equal(asked.temperature, 'celsius');
    await page.selectOption('#s_lang', 'en_US');
    assert.deepEqual(await look(), start);
    await page.selectOption('#u_wind', 'knots');
    await page.selectOption('#s_lang', 'he_IL');
    assert.deepEqual((await look()).slice(0, 3), ['he_IL', 'fahrenheit', 'knots']);
    posts = [];
    await page.click('#save');
    await page.waitForSelector('#status.ok');
    assert.equal(posts[0].language, 'he_IL');
    await drawing('e1002');
    await page.selectOption('#s_lang', 'de_DE');
    await page.click('#discard');
    assert.deepEqual(await look(), start);
    // the zones of the language's country come first, the others in a group
    const zones = () => page.evaluate(() => [...el('t_tz').children].map((o) => o.value ?? o.children.length));
    assert.equal((await zones()).length, 9);
    assert.equal((await zones())[8] > 10, true);
    await drawing('he');
    assert.equal((await look())[0], 'he_IL');
    assert.equal((await zones())[0], 'IST-2IDT,M3.4.4/26,M10.5.0');
    assert.equal((await zones()).length, 2);
    // a firmware with one language has nothing to choose, and saves none
    fixtures.e1002.languages.length = 1;
    await drawing('e1002');
    assert.equal(await page.isVisible('#langbox'), false);
    await page.selectOption('#u_wind', 'm/s');
    posts = [];
    await page.click('#save');
    await page.waitForSelector('#status.ok');
    assert.equal('language' in posts[0], false);
    weather = {};
    console.log('weather ok');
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
    // the refresh counter, and starting it again
    await page.goto('http://weather.local/');
    await page.click('#nav button[value=system]');
    assert.match(await page.textContent('#diag'), /253 since .*1 \(the panel stayed busy, last on .*17\.8 s/);
    page.once('dialog', d => d.dismiss());
    await page.click('#refreshreset');
    assert.equal(resets, 0);
    page.once('dialog', d => d.accept());
    await page.click('#refreshreset');
    await page.waitForFunction(() => /Refreshes0 since/.test(document.querySelector('#diag').textContent));
    assert.equal(resets, 1);
    assert.equal(posts.length, 0);
    // Selecting an image must require an explicit check and confirmation.
    await page.goto('http://weather.local/');
    await page.click('#nav button[value=system]');
    assert.equal(online.length, 0);
    assert(await page.isHidden('#updateready'));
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
    // Unsaved changes are stored first, without a restart of their own.
    const ready = async () => {
      await page.goto('http://weather.local/');
      await page.click('#nav button[value=schedule]');
      await page.fill('#s_dur', '60');
      await page.click('#nav button[value=system]');
      await page.click('#checkUpdates');
      await page.waitForSelector('#installRelease');
      posts = [];
      stays.length = online.length = 0;
    };
    let asking;
    await ready();
    page.once('dialog', d => { asking = d.message(); return d.dismiss(); });
    await page.click('#installRelease');
    assert.match(asking, /^Save your changes, install v3.2.0/);
    assert.equal(posts.length, 0);
    assert(await page.isEnabled('#discard'));
    refuse = true; // the settings are not stored, so nothing is installed
    page.once('dialog', d => d.accept());
    await page.click('#installRelease');
    await page.waitForSelector('#status.err');
    assert.match(await page.textContent('#status'), /Not saved: full/);
    assert(!online.includes('/online'));
    assert(await page.isVisible('#discard'));
    refuse = false;
    await ready();
    // a file goes the same way; when it fails, the settings stay stored
    await page.setInputFiles('#fwfile', {
      name: 'firmware.bin', mimeType: 'application/octet-stream', buffer: Buffer.from('demo'),
    });
    await page.evaluate(() => {
      window.confirm = (m) => { window.asked = m; return true; };
      window.XMLHttpRequest = class {
        upload = {};
        open(method, url) { this.url = url; }
        setRequestHeader() {}
        send() { window.transfer = this; }
      };
    });
    await page.click('#fwbtn');
    await page.waitForFunction(() => window.transfer);
    assert.match(await page.evaluate(() => asked), /^Save your changes and install "firmware.bin"/);
    assert.deepEqual([posts.length, stays[0]], [1, '1']);
    assert.equal(posts[0].sleep.sleep_duration_minutes, 60);
    await page.evaluate(() => transfer.onerror());
    assert.match(await page.textContent('#status'), /Your settings were saved/);
    assert(await page.isVisible('#exit'));
    assert(await page.isHidden('#discard'));
    // both the form and the raw JSON changed: neither can win quietly
    await page.evaluate(() => { el('s_dur').value = 30; });
    await page.evaluate(() => { el('raw').value += ' '; });
    await page.click('#fwbtn');
    assert.match(await page.textContent('#status'), /both the form and the raw JSON/);
    assert.equal(posts.length, 1);
    posts = [];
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
    // a newer release the display found by itself
    fixtures.ee04.update = 'v3.3.0-beta.1';
    await page.goto('http://weather.local/');
    await page.click('#nav button[value=system]');
    assert.match(await page.textContent('#releaseStatus'), /^v3.3.0-beta.1 is available/);
    // the header says so on every page, and leads there
    for (const width of [1350, 390]) {
      await page.setViewportSize({ width, height: 844 });
      await page.locator('#nav button[value=widgets]').click();
      assert(await page.isHidden('#onlineBox'));
      await page.click('#updateready');
      assert(await page.evaluate(() => {
        const r = el('checkUpdates').getBoundingClientRect();
        return r.height > 0 && r.top >= 0 && r.bottom <= innerHeight;
      }), 'update button ' + width);
      assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
    }
    assert.equal(await page.inputValue('#releaseChannel'), 'beta');
    delete fixtures.ee04.update;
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
    // hidden like a password, but not one the browser offers to save
    assert.equal(await page.locator('input[type=password]').count(), 0);
    const masked = () => page.evaluate(() => getComputedStyle(el('w_pass')).webkitTextSecurity);
    assert.equal(await masked(), 'disc');
    const show = page.locator('#w_pass + button');
    await show.click();
    assert.equal(await masked(), 'none');
    assert.match(await show.textContent(), /Hide/);
    await show.click();
    assert.equal(await masked(), 'disc');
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
