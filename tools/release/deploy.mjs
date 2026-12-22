// Deploy the uploaded Pages artifact, then wait for the site to offer the
// release. actions/deploy-pages names a deployment after the commit, and
// Pages answers a name it has seen with the earlier site: a commit released
// twice (v0.1.0 from the commit of v0.1.0-beta.1) put the old catalog back
// and still reported success. Each run attempt has a name of its own here.
import {pathToFileURL} from 'node:url';

export async function deploy(env, {request = fetch, pause = 5000, log = console.log} = {}) {
  const wait = () => new Promise(r => setTimeout(r, pause));
  const need = name => { if (!env[name]) throw Error(name + ' is not set'); return env[name]; };
  const get = async (url, options) => {
    const r = await request(url, options);
    if (!r.ok) throw Error(`${new URL(url).pathname}: ${r.status} ${(await r.text()).slice(0, 300)}`);
    return r.json();
  };
  const [owner, name] = need('GITHUB_REPOSITORY').split('/');
  const pages = `${need('GITHUB_API_URL')}/repos/${owner}/${name}/pages/deployments`;
  const headers = {Authorization: 'Bearer ' + need('GH_TOKEN'), Accept: 'application/vnd.github+json'};
  const build = [need('GITHUB_SHA'), need('GITHUB_RUN_ID'), need('GITHUB_RUN_ATTEMPT')].join('-');
  const {value: oidc_token} = await get(need('ACTIONS_ID_TOKEN_REQUEST_URL'),
    {headers: {Authorization: 'Bearer ' + need('ACTIONS_ID_TOKEN_REQUEST_TOKEN')}});
  const made = await get(pages, {method: 'POST', headers,
    body: JSON.stringify({artifact_id: Number(need('ARTIFACT_ID')), pages_build_version: build, oidc_token})});
  const id = made.id ?? made.status_url?.split('/').pop() ?? build;
  log('Deployment', id);
  for (let tries = 0; ; tries++) {
    const {status} = await get(`${pages}/${id}`, {headers});
    if (status === 'succeed') break;
    // (deployment_attempt_error is retried by Pages itself)
    if (/fail|cancel|lost/.test(status) || tries >= 60) throw Error('Pages deployment: ' + status);
    await wait();
  }
  // What the devices' portals see is what counts.
  const version = need('WGEPD_VERSION');
  const catalog = `https://${owner.toLowerCase()}.github.io/${name}/catalog.json`;
  for (let tries = 0; tries < 40; tries++) {
    const {releases} = await get(`${catalog}?build=${build}-${tries}`, {}).catch(() => ({releases: []}));
    if (releases.some(r => r.version === version)) return log('The catalog offers', version);
    await wait();
  }
  throw Error(`The published catalog does not offer ${version}`);
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  await deploy(process.env);
}
