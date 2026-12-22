// node tools/release/deploy_test.mjs : deploy.mjs against made-up answers.
import assert from 'node:assert/strict';
import {deploy} from './deploy.mjs';
const env={GITHUB_REPOSITORY:'Own/repo',GITHUB_API_URL:'https://api.x',GH_TOKEN:'t',GITHUB_SHA:'abc',GITHUB_RUN_ID:'7',GITHUB_RUN_ATTEMPT:'2',ACTIONS_ID_TOKEN_REQUEST_URL:'https://oidc.x/t',ACTIONS_ID_TOKEN_REQUEST_TOKEN:'o',ARTIFACT_ID:'99',WGEPD_VERSION:'v1.0.0'};
const run=async(status,cat)=>{let n=0,c=0,body;const request=async(u,o={})=>{const j=v=>({ok:true,json:async()=>v});if(u.includes('oidc'))return j({value:'tok'});if(o.method==='POST'){body=JSON.parse(o.body);return j({id:5})}if(u.includes('/deployments/5'))return j({status:n++?status:'in_progress'});return j({releases:c++>1?cat:[]})};await deploy(env,{request,pause:0,log(){}});return body};
assert.deepEqual(await run('succeed',[{version:'v1.0.0'}]),{artifact_id:99,pages_build_version:'abc-7-2',oidc_token:'tok'});
await assert.rejects(run('succeed',[{version:'v0.9.0'}]),/does not offer/);
await assert.rejects(run('deployment_failed',[]),/failed/);
console.log('deploy ok');
