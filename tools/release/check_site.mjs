// After the Pages deployment: does the public catalog offer the release?
// Pages keeps one site per commit and can serve an earlier one again while
// reporting success, so the deployment's own word is not enough.
//   node tools/release/check_site.mjs v1.2.3 owner/repo [seconds]
const [version, repository, seconds = 180] = process.argv.slice(2);
const [owner, name] = repository.split('/');
const catalog = `https://${owner.toLowerCase()}.github.io/${name}/catalog.json`;
const end = Date.now() + seconds * 1000;
let offered = [];
for (let tries = 0; ; tries++) {
  try {
    const r = await fetch(`${catalog}?check=${Date.now()}`);
    if (!r.ok) throw Error('HTTP ' + r.status);
    offered = (await r.json()).releases.map(x => x.version);
  } catch (e) { console.log(e.message); }
  if (offered.includes(version)) break;
  if (Date.now() > end) {
    console.error(`${version} is not in the published catalog, which offers: ${offered.join(', ')}`);
    process.exit(1);
  }
  await new Promise(r => setTimeout(r, 5000));
}
console.log('The published catalog offers', version);
