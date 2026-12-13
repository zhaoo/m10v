import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {nativeCatalog,prepareNative,readNativeOfficial} from './gr3-native-library.mjs';
import {buildSdFilmPack,auditSdFilmPack,sdFilmRecord} from './gr3-sd-film-pack.mjs';
import {defaultConfiguration,toggleNativeFilm} from '../web/gr3/native-library-state.mjs';
import {fullLibraryRequest} from '../web/gr3/full-library.mjs';

const stocks=JSON.parse(readFileSync(new URL('../web/gr3/series-luts.json',import.meta.url))).stocks;
const ids=Array.from({length:10},(_,i)=>335+i);

test('R29 matches 74 identities, packed ISP previews, SD order and GR III gate',async()=>{
 const {films}=await nativeCatalog();
 assert.equal(films.length,74);
 assert.deepEqual(stocks.map(s=>s.id),ids);
 for(const [id,name] of [[338,'Japan Air'],[339,'Wong KarWai']]){
  const film=films.find(f=>f.id===id);
  assert.equal(film.name,name);
  assert.equal(stocks.find(s=>s.id===id).name,name);
  assert.equal(sdFilmRecord(id).subarray(16,40).toString('ascii').split('\0')[0],name);
  assert.match(film.description,/^[ -~]+$/);
 }
 assert.deepEqual(ids.map(id=>films.find(f=>f.id===id).group),
  ['E6','影像','影像','影像','影像','创意','影像','D76','C41','C41']);
 assert.deepEqual(auditSdFilmPack(buildSdFilmPack()).ids,films.map(f=>f.id));
 assert.ok(fullLibraryRequest('gr3x',films).body.ids.every(id=>!ids.includes(id)));
 const sha=values=>createHash('sha256').update(Buffer.from(values)).digest('hex');
 for(const s of stocks){
  assert.equal(films.find(f=>f.id===s.id).color_path,'native-isp-only');
  assert.equal(sdFilmRecord(s.id).subarray(64,96).toString('hex'),sha(s.native_values));
 }
 assert.equal(new Set(stocks.map(s=>sha(s.native_values))).size,10);
 const config=ids.reduce(toggleNativeFilm,{...defaultConfiguration(),slots:[]});
 assert.equal(prepareNative(await readNativeOfficial(),config,{live_color:false}).capture_pipeline,'gr3-native-v7');
 const x=await readNativeOfficial('gr3x');
 assert.throws(()=>prepareNative(x,config),/GR III/);
});
