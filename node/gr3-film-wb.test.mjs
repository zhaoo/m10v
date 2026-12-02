import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import path from 'node:path';
import {filmWbPatches} from './gr3-film-wb.mjs';
const folder=process.env.M10V_WB_CANDIDATE;
function fixture(t){
 if(!folder){t.skip('set final per-film WB candidate');return;}
 return {m:JSON.parse(readFileSync(path.join(folder,'M10V-runtime-manifest.json'))),runtime:readFileSync(path.join(folder,'M10V-runtime-arm.bin'))};
}
test('final private WB audit requires original scoped hooks and immutable controller table',t=>{
 const f=fixture(t);if(!f)return;
 assert.equal(filmWbPatches(f.runtime,f.m).length,18);
 const broken=structuredClone(f.m);broken.per_film_white_balance.owner_bytes+=4;
 assert.throws(()=>filmWbPatches(f.runtime,broken),/contract differs/);
 const wrongModel=structuredClone(f.m);wrongModel.camera_model='gr3x';
 assert.throws(()=>filmWbPatches(f.runtime,wrongModel),/contract differs/);
});
test('WB native axis wrapper cannot overwrite another saved register',t=>{
 const f=fixture(t);if(!f)return;
 const bytes=Buffer.from(f.runtime),at=f.m.per_film_white_balance.patches[10].entry-f.m.base;
 bytes.writeUInt32LE(0xe58d0010,at+24);
 assert.throws(()=>filmWbPatches(bytes,f.m),/register-preserving shim differs/);
});
test('WB stock-mode helpers cannot silently target another factory controller',t=>{
 const f=fixture(t);if(!f)return;
 const broken=structuredClone(f.m);broken.per_film_white_balance.patches[6].address=0x531c1fe4;
 assert.throws(()=>filmWbPatches(f.runtime,broken),/scoped hook differs/);
});
test('WB audit retains the existing approved native image bases',t=>{
 const f=fixture(t);if(!f)return;
 for(const base of [0x540b6000,0x540ba000]){
  const m=structuredClone(f.m),runtime=Buffer.concat([Buffer.alloc(m.base-base),f.runtime]);m.base=base;
  assert.equal(filmWbPatches(runtime,m).length,18);
 }
 const broken=structuredClone(f.m);broken.base=0x540b8000;
 assert.throws(()=>filmWbPatches(f.runtime,broken),/contract differs/);
});
