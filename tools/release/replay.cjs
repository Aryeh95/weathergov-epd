// Replay a real Actions artifact through the portal with no live network or ESP.
// Usage: node tools/release/replay.cjs path/to/extracted/firmware [screenshot.png]
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const {execFileSync} = require('node:child_process');
const {chromium} = require('playwright-core');

const folder = process.argv[2];
const manifest = JSON.parse(fs.readFileSync(path.join(folder,'manifest.json')));
const pub = crypto.createPublicKey({type:'spki',format:'der',key:Buffer.from(
  fs.readFileSync('tools/release/public.der.b64','utf8').trim(),'base64')});
// Only the mock device may use a rehearsal key. Check production rejection too.
const mockKey = manifest.rehearsal === true ? crypto.createPublicKey({
  type:'spki',format:'der',key:Buffer.from(manifest.testPublicKey,'base64')}) : pub;
function verify(profile, data, version, signature, key=mockKey) {
  const verifier = crypto.createVerify('sha256');
  verifier.update('WGEPD1\n' + profile + '\n' + version + '\n');
  for (let pos = 0; pos < data.length; pos += 1436)
    verifier.update(data.subarray(pos,pos+1436));
  return verifier.verify(key, Buffer.from(signature,'base64'));
}
// The archive stores shared binaries once. Pages serves a copy under each
// requested profile, and the signature covers that profile, not the disk name.
function readImage(profile) {
  const meta = manifest.images[profile];
  assert(meta, 'Missing profile: ' + profile);
  const image = meta.image ?? profile;
  assert(typeof image === 'string' && /^[a-zA-Z0-9_-]+$/.test(image));
  return fs.readFileSync(path.join(folder,image+'.bin'));
}
for (const [profile, meta] of Object.entries(manifest.images)) {
  assert(/^[a-zA-Z0-9_-]+$/.test(profile));
  const data = readImage(profile);
  assert.equal(data.length,meta.size);
  assert.equal(crypto.createHash('sha256').update(data).digest('hex'),meta.sha256);
  assert(verify(profile,data,manifest.version,meta.signature));
  if (meta.image && meta.image !== profile)
    assert(!verify(meta.image,data,manifest.version,meta.signature));
  if (manifest.rehearsal) assert(!verify(profile,data,manifest.version,meta.signature,pub));
  assert(!verify(profile+'-other',data,manifest.version,meta.signature));
  data[data.length-1] ^= 1;
  assert(!verify(profile,data,manifest.version,meta.signature));
}
console.log('Checked signatures, wrong profiles and modified bytes:',Object.keys(manifest.images).length);

(async()=>{
  const {exe,raw,info} = JSON.parse(execFileSync(process.env.PYTHON || 'python',['-c',
    "from tools import portal_preview as p; import json; print(json.dumps(dict(exe=p.browser(),raw=p.placeholder_config(),info=p.info('red'))))"]));
  const browser=await chromium.launch({executablePath:exe,headless:true});
  try {
    const page=await browser.newPage({viewport:{width:390,height:844}});
    page.setDefaultTimeout(6000);
    const root='https://aryeh95.github.io/weathergov-epd/';
    const filename=info.profile+'.bin';
    const bin=readImage(info.profile);
    const headers={'access-control-allow-origin':'*'};
    let verified=false;
    await page.route('**/*',route=>{
      const req=route.request(), url=req.url();
      if(url===root+'catalog.json') return route.fulfill({headers,json:{schema:1,releases:[manifest]}});
      if(url===root+manifest.version+'/'+filename) return route.fulfill({headers,body:bin});
      if(url==='http://weather.local/') return route.fulfill({contentType:'text/html',path:'platformio/data/portal.html'});
      if(url==='http://weather.local/info') return route.fulfill({json:info});
      if(url==='http://weather.local/config') return route.fulfill({body:raw});
      if(url==='http://weather.local/online') {
        const h=req.headers(), data=req.postDataBuffer();
        assert(data.includes(bin));
        verified=verify(info.profile,bin,h['x-release-version'],h['x-release-signature']);
        return route.fulfill({json:{ok:verified,message:'Firmware updated. Restarting...'}});
      }
      return route.abort();
    });
    await page.goto('http://weather.local/');
    await page.click('#nav button[value=system]');
    await page.selectOption('#releaseChannel',manifest.channel);
    await page.click('#checkUpdates');
    await page.waitForSelector('#installRelease');
    if(process.argv[3]) await page.screenshot({path:process.argv[3]});
    page.once('dialog',d=>d.accept());
    await page.click('#installRelease');
    await page.waitForSelector('#status.ok');
    assert(verified);
    console.log('Verified signed browser transfer for',filename,manifest.version);
  } finally { await browser.close(); }
})().catch(err=>{console.error(err);process.exitCode=1});
