import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {join} from 'node:path';
import {settingsOwnerBytes} from './gr3-settings-menu.mjs';
import {buildNativeLibrary} from './gr3-m10v-native-build.mjs';
const folder=process.env.M10V_CONTROLS_CANDIDATE;
const config={skip:!folder};
const load=()=>({m:JSON.parse(readFileSync(join(folder,'M10V-runtime-manifest.json'))),r:readFileSync(join(folder,'M10V-runtime-arm.bin'))});
test('DNG global switch defaults off and has an independent native owner',config,()=>{
 const {m}=load();assert.equal(settingsOwnerBytes(m,0x613c),0x76e0);
 assert.equal(m.dng_filter.pipeline_ready,true);assert.equal(m.dng_filter.default,false);
 assert.equal(m.dng_filter.label,'DNG滤镜');assert.equal(m.dng_filter.global,true);
 for(const [key,value] of [['default',true],['global',false],['owner_offset',0x74c0],['artwork_version',8],['label','RAW效果']]){
  const bad=structuredClone(m);bad.dng_filter[key]=value;
  assert.throws(()=>settingsOwnerBytes(bad,0x613c),/DNG settings owner/);
 }
});
test('DNG retains original recipe offsets and extends only its private tail',config,()=>{
 const {m}=load(),d=m.dng_filter.capture;
 assert.equal(m.capture_lifecycle.owner.storage.extended_recipe_bytes,0x5df8);
 assert.equal(m.capture_lifecycle.owner.storage.color_offset,0x4a08);
 assert.equal(m.capture_lifecycle.owner.storage.stamp_offset,0x5140);
 assert.equal(m.torn_overlay.shot_offset,0x57d8);
 assert.equal(d.recipe_offset,0x57f8);assert.equal(d.recipe_bytes,0x600);
 assert.equal(d.resource,8);assert.equal(d.workspace_bytes,0x52840);
 assert.equal(d.cpu_color_processing,false);assert.equal(d.capture_data_heap_allocations,0);assert.equal(d.producer_filesystem_calls,0);
});
test('independent final runtime audit accepts DNG and rejects routing or resource tampering',config,()=>{
 const {m,r}=load(),official=readFileSync('bin/fwdc239b-gr3-official.bin');
 assert.ok(buildNativeLibrary(official,r,m));
 for(const mutate of [
  x=>{x.dng_filter.capture.resource=5;},
  x=>{x.dng_filter.capture.patches[0].address+=4;},
  x=>{x.dng_filter.capture.patches[4].replacement_hex='00000000';},
  x=>{x.capture_lifecycle.owner.storage.extended_recipe_bytes=0x57f8;},
 ]){const bad=structuredClone(m);mutate(bad);assert.throws(()=>buildNativeLibrary(official,r,bad));}
});
