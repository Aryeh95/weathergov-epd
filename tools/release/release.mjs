// Run from the repository root with Node 22+. Only the final signing step
// sees the private key. Tags, file names and the board allowlist are explicit.
import fs from 'node:fs';
import { createHash, generateKeyPairSync, createPublicKey, sign, verify } from 'node:crypto';
import assert from 'node:assert/strict';

// `also`: profiles of earlier releases that this image replaces. A device
// asks for its own profile and verifies the signature over that name, so the
// image is signed, listed and mirrored under each of them too.
const matrix = [];
function add(env, panel, lang, slot, sensor='sht4x', flags='', also=[]) {
  const profile = [env, panel, lang, sensor].join('-');
  matrix.push({env, panel, profile, slot, flags, also});
}
// These carry every language. They used to come in English and in Hebrew, and
// a Hebrew one stays Hebrew (platformio/src/previous_language.cpp).
// 7.5-inch Seeed panels are always four-grey. Keep the legacy environments
// available for local builds, but never publish those one-bit variants.
for (const [env, panel, slot] of [
  ['seeed_xiao_ee04_grey','DISP_BW_V2',0x600000],
  ['seeed_reterminal_e1001_grey','DISP_BW_V2',0x300000],
  ['seeed_reterminal_e1002','DISP_7C_E6',0x300000],
  ['seeed_xiao_ee05','DISP_4G_426',0x600000],
  ['seeed_xiao_ee05_classic','DISP_BW_V2',0x600000],
]) add(env,panel,'en_US',slot,'sht4x','',[env+'-'+panel+'-he_IL-sht4x']);
// (The tiles on the E1002 had a build target of its own for Hebrew. Such a
// device refuses this image online; it takes a manual update with "Install
// even if".)
add('seeed_reterminal_e1002_426c','DISP_4G_426','en_US',0x300000);
// the 7.09-inch layout is worded in English
add('seeed_xiao_ee02_709','DISP_7C_709','en_US',0x600000);
for (const panel of ['DISP_BW_V2','DISP_3C_B']) {
  const env = 'dfrobot_firebeetle2_esp32e';
  add(env,panel,'en_US',0x1e0000,'auto','-D '+panel+' -D SENSOR_AUTO',
    ['bme280','sht4x','bme680','none'].map(s=>[env,panel,'en_US',s].join('-')));
}
// Every profile a release may list: the images built, the names they replace,
// and those no longer built that earlier releases still hold.
const listed = [...matrix, ...matrix.flatMap(row=>row.also.map(profile=>({...row,profile}))),
  {env:'seeed_reterminal_e1002_426c_he',panel:'DISP_4G_426',profile:'seeed_reterminal_e1002_426c_he-DISP_4G_426-he_IL-sht4x',slot:0x300000},
  {env:'seeed_xiao_ee02_709',panel:'DISP_7C_709',profile:'seeed_xiao_ee02_709-DISP_7C_709-he_IL-sht4x',slot:0x600000}];
const pub = createPublicKey({format:'der',type:'spki',
  key:Buffer.from(fs.readFileSync('tools/release/public.der.b64','utf8').trim(),'base64')});
const sha = data => createHash('sha256').update(data).digest('hex');
const version = process.env.WGEPD_VERSION;
function channel(tag) {
  const m = /^v\d+\.\d+\.\d+(?:-(beta|dev)\.\d+)?$/.exec(tag);
  assert(m && tag.length<=48,'Invalid firmware tag');
  return m[1] || 'stable';
}
// `built`: the profile compiled into the image, for one listed as another's.
function validate(data, row, tag, built=row.profile) {
  assert(data[0]===0xe9 && data.length<=row.slot, 'Bad ESP image or too large for OTA: '+row.profile);
  for(const marker of ['WGEPD-TARGET:'+row.env+'/'+row.panel+';',
      'WGEPD-RELEASE:'+built+'/'+tag+';',fs.readFileSync('tools/release/public.der.b64','utf8').trim()]) {
    assert(data.includes(marker),'Missing firmware marker: '+marker);
  }
}
const message = (profile,tag,data) => Buffer.concat([Buffer.from('WGEPD1\n'+profile+'\n'+tag+'\n'),data]);
function packageImages(key, trusted=pub) {
  const result={version,channel:channel(version),commit:process.env.GITHUB_SHA,images:{}};
  if (trusted !== pub) {
    result.rehearsal=true;
    result.testPublicKey=trusted.export({format:'der',type:'spki'}).toString('base64');
  }
  assert(key,'Missing release key');
  for(const row of matrix) {
    const {profile}=row, data=fs.readFileSync('dist/'+profile+'.bin');
    validate(data,row,version);
    for(const name of [profile,...row.also]) {
      const body=message(name,version,data), signature=sign('sha256',body,key);
      if (trusted !== pub) assert(!verify('sha256',body,pub,signature));
      assert(verify('sha256',body,trusted,signature),'Wrong signing key');
      assert(!verify('sha256',message(name,version+'0',data),trusted,signature));
      result.images[name]={size:data.length,sha256:sha(data),signature:signature.toString('base64')};
      if (name !== profile) result.images[name].image=profile;
    }
  }
  fs.writeFileSync('dist/manifest.json',JSON.stringify(result,null,2)+'\n');
}
// Rebuild the Pages mirror from immutable release files. Never trust file
// names, links, or executable markup supplied by an older release.
function mirror(trusted=pub) {
  const releases=[];
  for(const tag of fs.readdirSync('archive')) {
    const kind=channel(tag);
    const dir='archive/'+tag+'/';
    const manifest=JSON.parse(fs.readFileSync(dir+'manifest.json','utf8'));
    assert.equal(manifest.version,tag);
    assert.equal(Boolean(manifest.rehearsal),trusted !== pub);
    const images={};
    for(const row of listed) {
      const {profile}=row, item=manifest.images[profile];
      if(!item) continue;
      const built=item.image ?? profile;
      assert(built===profile || matrix.some(r=>r.profile===built && r.also.includes(profile)));
      const file=profile+'.bin', data=fs.readFileSync(dir+built+'.bin');
      validate(data,row,tag,built);
      assert.equal(sha(data),item.sha256);
      assert.equal(data.length,item.size);
      assert(verify('sha256',message(profile,tag,data),trusted,Buffer.from(item.signature,'base64')));
      fs.mkdirSync('site/'+tag,{recursive:true});
      fs.writeFileSync('site/'+tag+'/'+file,data);
      images[profile]=item;
    }
    releases.push({version:tag,channel:kind,images});
  }
  assert(releases.length);
  fs.writeFileSync('site/catalog.json',JSON.stringify({schema:1,releases}));
  // What a device reads once a day (platformio/src/update_check.cpp): the
  // newest version on each channel that has an image for it, one a line.
  fs.mkdirSync('site/latest',{recursive:true});
  const order=tag=>/^v(\d+)\.(\d+)\.(\d+)(?:-\w+\.(\d+))?$/.exec(tag).slice(1).map(n=>+(n||0));
  const later=(a,b)=>order(b).map((n,i)=>n-order(a)[i]).find(Boolean)||0;
  for(const {profile} of listed) {
    const newest=['stable','beta','dev'].map(kind=>releases
      .filter(r=>r.channel===kind && r.images[profile]).map(r=>r.version).sort(later)[0]).filter(Boolean);
    if(newest.length) fs.writeFileSync('site/latest/'+profile+'.txt',newest.join('\n')+'\n');
  }
  fs.writeFileSync('site/index.html','<!doctype html><title>Weather Display</title><a href="https://github.com/Aryeh95/weathergov-epd/releases">Weather Display firmware releases</a>');
}
const [command,profile,input]=process.argv.slice(2);
switch(command) {
  case 'matrix':
    channel(version);
    assert.equal(new Set(matrix.map(r=>r.profile)).size,matrix.length);
    console.log(JSON.stringify({include:matrix}));
    break;
  case 'stage': {
    const row=matrix.find(r=>r.profile===profile);
    assert(row);
    const data=fs.readFileSync(input);
    validate(data,row,version);
    console.log(profile, data.length,'bytes,',row.slot-data.length,'bytes free');
    fs.mkdirSync('dist',{recursive:true});
    fs.writeFileSync('dist/'+profile+'.bin',data);
    break;
  }
  case 'rehearse': {
    assert(!process.env.OTA_SIGNING_KEY, 'Unexpected release key in rehearsal');
    assert.match(version, /^v0\.0\.0-dev\.\d+$/);
    const {privateKey,publicKey}=generateKeyPairSync('ec',{namedCurve:'prime256v1'});
    packageImages(privateKey,publicKey);
    fs.cpSync('dist','archive/'+version,{recursive:true});
    mirror(publicKey);
    break;
  }
  case 'sign': packageImages(process.env.OTA_SIGNING_KEY); break;
  case 'history': {
    const counts={};
    for(const {tagName:tag,isDraft} of JSON.parse(fs.readFileSync('releases.json','utf8'))) {
      if(isDraft || !/^v\d+\.\d+\.\d+(-(beta|dev)\.\d+)?$/.test(tag)) continue;
      const kind=channel(tag);
      counts[kind]=(counts[kind]||0)+1;
      if(counts[kind]<=2) console.log(tag);
    }
    break;
  }
  case 'mirror': mirror(); break;
  default: throw Error('Expected matrix, stage, rehearse, sign, history or mirror');
}
