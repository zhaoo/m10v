import {validateCompanionIdentity,companionSourceFingerprint} from './gr3-companion-owner.mjs';
import {FILM_DIRECTORY,directoryFilm} from './gr3-film-directory.mjs';
import {createHash} from 'node:crypto';
import {readFile,writeFile,mkdtemp,rm,access} from 'node:fs/promises';
import {promisify} from 'node:util';
import {execFile} from 'node:child_process';
import path from 'node:path';
import {readFileSync,existsSync} from 'node:fs';
import os from 'node:os';
import {fileURLToPath} from 'node:url';
import {normalizeConfiguration,normalizeExtensions,activeExtensions} from '../web/gr3/native-library-state.mjs';
import {inspectNativeSource as inspectOfficial} from './gr3-native-source.mjs';
import {buildNativeLibrary,nativeSourceFingerprint,pureIspEffectPatches} from './gr3-m10v-native-build.mjs';
import {buildCameraComponents,composeNative,integrationFingerprint,cameraComponentBase} from './gr3-integrated-components.mjs';
import {normalizeVersionUnlock,applyVersionUnlock} from './gr3-version-unlock.mjs';
import {usesGr3Profile,modelCapabilities} from '../web/gr3/model-capabilities.mjs';
import {portNativeToGr3x} from './gr3x-native-port.mjs';
const root=fileURLToPath(new URL('..',import.meta.url));
const hash=b=>createHash('sha256').update(b).digest('hex');
const officialHash='d6a3c9c288d784080e7b283222ecdd8752adfeed6faa36dab44f73115354bfd4';
const run=promisify(execFile);
export async function nativeCatalog(){
 const source=await readFile(path.join(root,'native/gr3/m10v_library.c'),'utf8');
 const films=[...source.matchAll(/\{"([^"\n]+)",(-?\d+),(-?\d+),(-?\d+),(-?\d+),(-?\d+),(-?\d+),(-?\d+)\}/g)].map((m,i)=>({id:i+1,name:m[1]}));
 if(films.length!==33)throw Error('M10V 原生目录不完整');
 const legacy=JSON.parse(await readFile(path.join(root,'web/gr3/film-catalog.json'),'utf8')).looks;
 films.forEach(f=>f.group='M10V精选');
 films.push(...legacy.map((f,i)=>({id:34+i,name:f.name,group:f.group||'胶片模拟',legacy_id:f.id,color_path:'saved-jpeg-rgb-tables'})));
 films.push({id:66,key:'m10v-5207',name:'5207',group:'M10V精选',camera_calibrated:false,film_calibrated:false});
 films.push({id:67,key:'harman-phoenix-ii-200',name:'蓝凤凰',stock:'PhoenixII200',group:'M10V精选',camera_calibrated:false,film_calibrated:false},{id:68,key:'harman-red-125',name:'哈曼 RED',stock:'RED125',group:'M10V精选',camera_calibrated:false,film_calibrated:false});
 films.push(...[{id:69,key:'portra-160',name:'Portra 160'},{id:70,key:'fuji-industrial-100',name:'富士业务用 100'},{id:71,key:'lucky-c200-new',name:'乐凯 C200'},{id:72,key:'ccd-classic',name:'CCD Classic'}].map(f=>({...f,group:'M10V精选',camera_calibrated:false,film_calibrated:false})));
 films.push(...JSON.parse(readFileSync(path.join(root,'web/gr3/newstocks-luts.json'),'utf8')).stocks.map(({values,...f})=>({...f,group:'M10V精选',camera_calibrated:false,film_calibrated:false})));
 films.push({id:289,key:'kodak-charmera',name:'Kodak Charmera',group:'M10V精选',camera_calibrated:false,approximation:true,colors:['红','黄','蓝','灰']});
 films.push({id:290,key:'pixel-world',name:'方块世界',ascii_name:'Pixel World',group:'M10V精选',camera_calibrated:false,approximation:true,description:'方块像素与有限色阶，适合草地、天空与建筑；仅静态 JPEG，需更新固件。'});
 films.push(...JSON.parse(readFileSync(path.join(root,'web/gr3/style-filters-luts.json'),'utf8')).stocks.map(({values,...f})=>({...f,group:'M10V精选'})));
 films.push({id:298,key:'vision3-200t-5213',name:'5213',group:'ECN2',camera_calibrated:false,film_calibrated:false});
 films.push(...JSON.parse(readFileSync(path.join(root,'web/gr3/d76-luts.json'),'utf8')).stocks.map(({values,...f})=>({...f,group:'D76'})));
 films.push(...JSON.parse(readFileSync(path.join(root,'web/gr3/anime-e6-luts.json'),'utf8')).stocks.filter(s=>s.id>=309).map(({values,...f})=>f));
 films.push(...JSON.parse(readFileSync(path.join(root,'web/gr3/c41-luts.json'),'utf8')).stocks.map(({values,...f})=>f));
 films.push(...JSON.parse(readFileSync(path.join(root,'web/gr3/extra-films-luts.json'),'utf8')).stocks.map(({values,...f})=>f));
 films.push(...JSON.parse(readFileSync(path.join(root,'web/gr3/four-looks-luts.json'),'utf8')).stocks.map(({values,native_values,...f})=>({...f,camera_calibrated:false,film_calibrated:false,approximation:true,supported_models:['gr3'],color_path:'native-isp-only'})));
 films.push(...JSON.parse(readFileSync(path.join(root,'web/gr3/marlboro-luts.json'),'utf8')).stocks.map(({values,native_values,...f})=>({...f,supported_models:['gr3','gr3x'],color_path:'native-isp-only'})));
 films.push(
  {id:328,key:'lucky-shd50',name:'SHD50',group:'D76',camera_calibrated:false,film_calibrated:false,approximation:true,supported_models:['gr3','gr3x'],color_path:'native-isp-only'},
  {id:329,key:'revolog-kolor',name:'Revolog KOLOR',group:'C41',camera_calibrated:false,film_calibrated:false,approximation:true,supported_models:['gr3','gr3x'],color_path:'native-isp-only'},
  {id:330,key:'yodica-pegasus',name:'Pegasus',group:'C41',camera_calibrated:false,film_calibrated:false,approximation:true,supported_models:['gr3','gr3x'],color_path:'native-isp-only'},
 );
 films.push(...JSON.parse(readFileSync(path.join(root,'web/gr3/leica-luts.json'),'utf8')).stocks.map(({native_values,...f})=>({...f,camera_calibrated:false,film_calibrated:false,approximation:true,supported_models:['gr3'],color_path:'native-isp-only'})));
 films.push(...JSON.parse(readFileSync(path.join(root,'web/gr3/series-luts.json'),'utf8')).stocks.map(({native_values,...f})=>({...f,camera_calibrated:false,film_calibrated:false,approximation:true,supported_models:['gr3'],color_path:'native-isp-only'})));
 films.forEach(f=>{delete f.values;delete f.native_values;});
 films.forEach(f=>{const d=directoryFilm(f.id);if(d)Object.assign(f,d);});
 const icons=JSON.parse(await readFile(path.join(root,'web/gr3/film-icons/catalog.json'),'utf8'));
 if(icons.length!==films.length||icons.some((v,i)=>v.id!==films[i].id||v.name!==films[i].name))throw Error('M10V 图标目录与胶卷不同步');
 films.forEach((f,i)=>Object.assign(f,{icon_url:icons[i].icon_url,icon_compact_url:icons[i].icon_compact_url,icon_color:icons[i].color}));
 let available=false;try{available=hash(await readFile(path.join(root,'fwdc239b-offical.bin')))===officialHash;}catch{}
 const byId=new Map(films.map(f=>[f.id,f]));
 const visibleFilms=FILM_DIRECTORY.map(d=>({...byId.get(d.id),...d}));
 return {film_count:visibleFilms.length,local_sources:['gr3','gr3x'],films:visibleFilms,external_film_pack:true,camera_tested:false,local_source_available:available,
  scope:'GR III 新增最多十个独立胶卷位置，原厂预设保留；JPEG 与已接入的原生色调预览，RAW 再开发未接入。GR III / IIIx 使用相同十位置；2383、Classic Negative、Classic Chrome、LomoChrome Purple 仅接入 GR III 原生 ISP，属于近似效果，真机待验收。',slot_tone_ids:Array.from({length:10},(_,i)=>25+i)};
}
export async function readNativeOfficial(model='gr3'){
 const profiles={gr3:['bin/fwdc239b-gr3-official.bin',officialHash],gr3x:['bin/fwdc243b-gr3x-official.bin','708e79f3b7b96a7e1581b4acf4c412233050a1832718ef7f06c8397db1b431c7']};
 if(!profiles[model])throw Error('首批仅开放 GR III 和 GR IIIx');
 const [file,expected]=profiles[model];const b=await readFile(path.join(root,file));if(hash(b)!==expected)throw Error('本地官方固件摘要不匹配');return b;
}
export function initialState(configuration,{universal=false,perFilmEffects=false}={}){
 const c=normalizeConfiguration(configuration),b=Buffer.alloc(184);b.writeUInt32LE(0x5630314d);b.writeUInt16LE(5,4);b.writeUInt16LE(184,6);
 for(const s of c.slots){
  if(s.filmEffects&&!perFilmEffects)throw Error('逐卷胶片效果需要启用原生胶片效果');
  if(universal&&[33,67,327].includes(s.film)&&s.halo.gain)s.halo.profile=4;
  if(!universal&&s.halo.profile>3)throw Error('逐卷通用光晕需要启用光晕');
 }
 c.slots.forEach((s,i)=>{b.writeUInt16LE(s.film,12+i*8);b[14+i*8]=s.grain;b[15+i*8]=s.soft;b[16+i*8]=s.halo.gain;b[17+i*8]=s.halo.spread;b[18+i*8]=s.halo.threshold;b[19+i*8]=s.halo.profile;const e=s.effects;b[96+i*8]=e.grainSize;b[97+i*8]=e.leakGain;b[98+i*8]=e.leakPosition;b[99+i*8]=e.leakSpread;b[100+i*8]=e.leakVariation;b[101+i*8]=e.filmExposure;b[103+i*8]=e.charmeraColor??0;});
 c.slots.forEach((s,i)=>{
  if(!s.filmEffects)return;
  const {leakGain,leakPosition,leakSpread,blur}=s.filmEffects;
  b.set([Math.max(0,s.grain-1),leakGain,leakPosition,leakSpread,0x80|blur],96+i*8);
 });
 b[92]=c.stamp;b[93]=c.format;b[94]=c.corner;b[95]=c.color;
 b.writeUInt32LE(c.filmNameStamp?1:0,176);
 let crc=0xffffffff;for(const byte of b.subarray(0,180)){crc^=byte;for(let k=0;k<8;k++)crc=(crc>>>1)^(0xedb88320&-(crc&1));}
 b.writeUInt32LE(~crc>>>0,180);return b;
}
export function prepareNative(source,value,{debug_mode=false,adj_exit_trace=process.env.M10V_ADJ_EXIT_TRACE==='1',extensions:requestedExtensions,version_unlock:requestedUnlock,film_library=true,hdf_enabled,live_color,appended_slots,halation_enabled=false,border_enabled=false,ab_enabled=false,pure_isp_effects=false,torn_overlay=false,shutdown_album=false,roll_device=false,live_native=false,companion_identity,preserve_existing=false}={}){
 if(typeof torn_overlay!=='boolean')throw Error('撕纸叠映开关必须为布尔值');
 if(torn_overlay&&(!pure_isp_effects||!companion_identity))throw Error('撕纸叠映需要纯 ISP 与配套连接服务');
 if(typeof preserve_existing!=='boolean')throw Error('preserve_existing must be boolean');
 if(typeof pure_isp_effects!=='boolean')throw Error('纯 ISP 效果开关必须为布尔值');
 const report=inspectOfficial(source),extensions=normalizeExtensions(requestedExtensions),version_unlock=normalizeVersionUnlock(requestedUnlock,report.model==='GR IIIx'?'gr3x':'gr3');
 const camera_model=report.model==='GR IIIx'?'gr3x':'gr3',capabilities=modelCapabilities(camera_model);
 if(torn_overlay&&(camera_model!=='gr3'||!report.proof.identity))throw Error('撕纸叠映仅适配 GR III 2.10 官方固件');
 if(!report.proof.identity&&version_unlock.enabled)throw Error('旧版版本适配不适用于此上传固件；默认构建会保留上传版本。');
 if(camera_model==='gr3'&&!report.proof.identity&&(extensions.aspect||extensions.level))throw Error('此固件的原生 ABI 核验通过，但组合扩展运行时尚未适配该来源；请关闭画幅和水平仪扩展。');
 if(typeof film_library!=='boolean')throw Error('胶卷库开关必须为布尔值');
 if(typeof ab_enabled!=='boolean'||(ab_enabled&&!film_library))throw Error('A/B 快切需要启用胶卷库，开关必须为布尔值');
 if(typeof border_enabled!=='boolean'||(border_enabled&&!film_library))throw Error('边框需要原生胶卷库和布尔开关');
 if(appended_slots===undefined)appended_slots=capabilities.filmSlots===10&&film_library;
 if(typeof appended_slots!=='boolean')throw Error('追加胶卷槽开关必须为布尔值');
 if(appended_slots&&!film_library)throw Error('追加胶卷槽需要启用胶卷库');
 if(!film_library&&(value?.stamp||value?.filmNameStamp))throw Error('独立 HDF 暂不可组合胶卷时间戳，请关闭时间戳后构建');
 if(typeof debug_mode!=='boolean')throw Error('调试模式必须为布尔值');
 if(typeof adj_exit_trace!=='boolean'||(adj_exit_trace&&!debug_mode))throw Error('ADJ 日志需要显式开启调试模式');
 const integration_source_sha256=integrationFingerprint();
 const reference=JSON.parse(readFileSync(path.join(root,'native/gr3/5207-reference.json'),'utf8'));
 const configuration=normalizeConfiguration(value);
 if(configuration.zoom.write&&!film_library)throw Error('裁切焦距写入仅支持 GR III 胶卷库');
 if(configuration.zoom.write&&configuration.zoom.slots.some(mm=>mm<capabilities.zoom.min||mm>capabilities.zoom.max))throw Error(`裁切焦距需要 ${capabilities.zoom.min}–${capabilities.zoom.max} mm 整数`);
 if(film_library&&configuration.slots.some(s=>!directoryFilm(s.film)))throw Error('包含已停用的胶卷，请从当前目录重新选择');
 if(!appended_slots&&configuration.slots.length>5)throw Error('此机型仍使用五个胶卷位置，暂不支持导出超过 5 款胶卷');
 if(hdf_enabled===undefined)hdf_enabled=!film_library||configuration.hdf>0;
 if(typeof hdf_enabled!=='boolean'||(!hdf_enabled&&(configuration.hdf>0||!film_library)))throw Error('HDF 功能开关与配置不一致');

 if(live_color===undefined)live_color=capabilities.liveColor&&film_library;
 if(typeof live_color!=='boolean'||(live_color&&!film_library))throw Error('原生色调预览仅支持 GR III 胶卷方案');
 if(border_enabled&&!live_color&&!pure_isp_effects)throw Error('边框需要原生 ISP 成片与预览管线');
 if(typeof halation_enabled!=='boolean'||(halation_enabled&&(!film_library||!live_color)))throw Error('通用光晕仅支持 GR III 原生胶卷库，写入开关必须为布尔值');
 if(halation_enabled)configuration.slots.forEach(s=>{if(![33,67,327].includes(s.film)&&s.halo.profile<4){s.halo.gain=0;s.halo.profile=2;}});
 // Capture ISP preparation is independent of the optional live colour preview.
 const four_looks=film_library&&configuration.slots.some(s=>s.film>=318&&s.film<=321);
 const leica=film_library&&configuration.slots.some(s=>usesGr3Profile(s.film));
 const marlboro=film_library&&configuration.slots.some(s=>s.film===327);
 const rainbow=film_library&&configuration.slots.some(s=>s.film===329||s.film===330);
 const capture_pipeline=pure_isp_effects||live_color?'gr3-native-v8':(marlboro||(four_looks||leica)&&camera_model==='gr3')?'gr3-native-v7':hdf_enabled?'gr3-native-hdf':debug_mode?'gr3-native-v7':'software';
 if(typeof shutdown_album!=='boolean'||(shutdown_album&&(!report.proof.identity||camera_model!=='gr3'||!film_library||!live_color)))throw Error('关机图相册需要 GR III 2.10 原生胶卷设置');
 if(pure_isp_effects&&!report.proof.identity)throw Error('纯 ISP 效果仅适配已核验的 GR III 2.10 / GR IIIx 1.60 官方固件');
 if(pure_isp_effects&&(!['GR III','GR IIIx'].includes(report.model)||!film_library||!hdf_enabled||!border_enabled||!['gr3-native-v7','gr3-native-v8'].includes(capture_pipeline)))throw Error('纯 ISP 效果需要 GR III/IIIx 原生胶卷库、HDF 和边框组件');
 if(rainbow&&!pure_isp_effects)throw Error('KOLOR / Pegasus 必须启用纯 ISP 彩虹场，禁止缺层或 CPU 回退');
 const native_grain=capabilities.nativeGrain&&film_library&&['gr3-native-v7','gr3-native-v8'].includes(capture_pipeline);
 if(configuration.slots.some(s=>s.grain>0)&&!native_grain)throw Error('颗粒仅支持 GR III 原厂原生成像管线，请关闭颗粒后导出此方案');
 if(!pure_isp_effects&&configuration.slots.some(s=>s.grain>0&&[289,290].includes(s.film)))throw Error('Charmera / 方块世界颗粒需要启用逐卷胶片效果');
 if(configuration.slots.some(s=>s.film===294||(s.film>=306&&s.film<=317)||(s.film>=322&&s.film<=326)||(s.film>=328&&s.film<=330))&&!['gr3-native-v7','gr3-native-v8'].includes(capture_pipeline))throw Error('新滤镜需要 GR III/IIIx 已接入的 ISP 成片管线');
 if(marlboro&&!['gr3-native-v7','gr3-native-v8'].includes(capture_pipeline))throw Error('Marlboro 需要原生 ISP 成片管线');
 if(four_looks&&(camera_model!=='gr3'||!['gr3-native-v7','gr3-native-v8'].includes(capture_pipeline)))throw Error('四款新增滤镜需要 GR III 已验证的原生 ISP 成片管线');
 if(leica&&(camera_model!=='gr3'||!report.proof.identity||!['gr3-native-v7','gr3-native-v8'].includes(capture_pipeline)))throw Error('莱卡胶卷需要 GR III 2.10 原生 ISP 成片管线');
 if(preserve_existing&&(!report.proof.identity||!film_library||!appended_slots))throw Error('preserve_existing requires an exact official ten-slot library');
 if(companion_identity!==undefined){companion_identity=validateCompanionIdentity(companion_identity);if(report.sha256!==officialHash||camera_model!=='gr3'||!film_library||!appended_slots||!live_color||!['gr3-native-v7','gr3-native-v8'].includes(capture_pipeline))throw Error('companion requires exact GR III 2.10 native ten-slot build');}
 if(typeof roll_device!=='boolean'||(roll_device&&(!companion_identity||!pure_isp_effects||!extensions.aspect)))throw Error('机内胶卷模式需要 GR III 2.10、画幅组件和配套连接服务');
 if(typeof live_native!=='boolean'||(live_native&&!roll_device))throw Error('Live 模式需要机内胶卷与配套服务候选构建');
 const runtime_source_sha256=companion_identity?hash(nativeSourceFingerprint()+companionSourceFingerprint()):nativeSourceFingerprint(),configuration_sha256=hash(JSON.stringify({source:report.sha256,configuration,film_library,appended_slots,hdf_enabled,halation_enabled,border_enabled,ab_enabled,extensions,debug_mode,...(adj_exit_trace?{adj_exit_trace}:{}),version_unlock,runtime_source_sha256,integration_source_sha256,capture_pipeline,live_color,...(companion_identity?{companion_identity}:{}),...(preserve_existing?{preserve_existing:true}:{}),...(pure_isp_effects?{pure_isp_effects:true}:{}),...(torn_overlay?{torn_overlay:true}:{}),...(shutdown_album?{shutdown_album:true}:{}),...(roll_device?{roll_device:true}:{}),...(live_native?{live_native:true}:{})}));
 const zoom_seed=configuration.zoom.write?{id:hash(JSON.stringify({source:report.sha256,zoom:configuration.zoom,runtime_source_sha256})).slice(0,16),slots:configuration.zoom.slots}:null;
 return {camera_model,capabilities,zoom_seed,...(preserve_existing?{preserve_existing:true}:{}),...(companion_identity?{companion_identity}:{}),schema:'m10v-native-library-plan/v1',ready:true,torn_overlay,...(roll_device?{roll_device:true}:{}),...(live_native?{live_native:true}:{}),extensions,version_unlock,integration_source_sha256,film_library,appended_slots,slot_tone_ids:appended_slots?Array.from({length:10},(_,i)=>25+i):[12,18,19,20,21],hdf_enabled,halation_enabled,border_enabled,ab_enabled,...(pure_isp_effects?{pure_isp_effects:true}:{}),features:[...(roll_device?['digitalRoll']:[]),...(live_native?['livePhoto']:[]),...(torn_overlay?['tornOverlay']:[]),...(companion_identity?['companion']:[]),...(ab_enabled?['abCompare']:[]),...(halation_enabled?['halation']:[]),...(film_library?['film','800t','5207','phoenix-ii-200','harman-red-125',...(native_grain?['grain']:[]),'timestamp']:[]),...(hdf_enabled?['digitalHdf']:[]),...(border_enabled?['border']:[]),...(pure_isp_effects?['ispLightLeak','ispGrain','ispBlur','ispRainbow']:[]),...activeExtensions(extensions)],source_sha256:report.sha256,configuration,configuration_sha256,runtime_source_sha256,model:report.model,public_version:report.public_version,filename:report.model==='GR IIIx'?'fwdc243b.bin':'fwdc239b.bin',
  capture_pipeline,live_color,debug_mode,debug_log:debug_mode?{schema:'m10v-gr3-sd-debug/v1',build_id:configuration_sha256.slice(0,8),files:['M10VMN0.BIN','M10VMN1.BIN','M10VCP0.BIN','M10VCP1.BIN','M10VIO0.BIN','M10VIO1.BIN','M10VAK0.BIN','M10VAK1.BIN'],page_bytes:4096,records_per_channel:63,adj_exit_trace}:null,
  stock_detail:{ids:[18,19,20,...(native_grain?[21]:[]),...(halation_enabled?[22]:[]),...(pure_isp_effects?[23,24,25,26]:[]),28,29],fields:['gain','spread','threshold',...(native_grain?['grain']:[]),...(halation_enabled?['halationMode']:[]),...(pure_isp_effects?['leakGain','leakPosition','leakSpread','blur']:[]),'filmExposure','charmeraColor'],films:'all',halation_films:halation_enabled?'all':[33,67,327],halation_dedicated_films:[33,67,327],effect_scope:pure_isp_effects?'per-film':null,halation_modes:halation_enabled?['off','spill','streak']:null,charmera_color:{film:289,colors:['红','黄','蓝','灰']},film_exposure:{films:{67:[200,120],68:[125,64,250]}},slots:appended_slots?10:5,lifecycle:'stock immediate callback'},
  initial_state_hex:initialState(configuration,{universal:halation_enabled,perFilmEffects:pure_isp_effects}).toString('hex'),film_5207_reference:{table_sha256:reference.table_sha256,table_size:reference.table_size,table_bits:reference.table_bits,input:reference.input,camera_calibrated:false,film_calibrated:false,halation:false},visible_film_count:film_library?FILM_DIRECTORY.length:0,film_count:film_library?(camera_model==='gr3'&&['gr3-native-v7','gr3-native-v8'].includes(capture_pipeline)?114:110):0,active_slots:film_library?configuration.slots.length:0,camera_tested:false,external_film_pack:film_library,
  scope:film_library&&live_color?'原厂 ISP 胶卷色彩、取景色调预览、颗粒与静态照片效果；光晕与 HDF 不提供实时取景。':film_library?(hdf_enabled?'静态 JPEG 胶卷与时间戳；HDF 使用独立机内菜单。取景与 RAW 再开发未接入。':'静态 JPEG 胶卷与时间戳；取景与 RAW 再开发未接入。'):'独立数字 HDF 菜单与静态 JPEG 柔焦；原厂影像控制、名称、图标及 RAW 像素保持原样。',
  initial_settings_policy:preserve_existing?'升级保留有效机内胶卷存档与全部全局设置；仅无有效当前存档时执行原有初始化。':'网页胶卷配置变化后首次启动写入选卷（可覆盖自定义 LUT）；同配置后续启动保留机内调整，全局设置保持原存档。'};
}
let building=false;
export function validatePureIspEffectsManifest(manifest,enabled=false,runtime){
 if(enabled!==true){if(manifest.pure_isp_effects?.enabled===true)throw Error('纯 ISP 效果 ARM 开关回读不同');return;}
 if(manifest.pure_isp_effects?.enabled!==true)throw Error('纯 ISP 效果 ARM 开关回读不同');
 pureIspEffectPatches(runtime,manifest);
}
export function validateTornOverlayManifest(manifest,enabled,runtime){
 const m=manifest.torn_overlay;
 if(!enabled){if(m?.enabled===true)throw Error('撕纸叠映 ARM 开关回读不同');return;}
 if(m?.enabled!==true||m.camera_model!=='gr3'||m.backend!=='native-IIP'||m.cpu_pixel_processing!==false||
    m.owner_offset!==0x6d00||m.owner_bytes!==0x6e00||m.shot_offset!==0x57d8||m.shot_bytes!==32||m.recipe_bytes!==0x57f8||
    !m.core||!runtime)throw Error('撕纸叠映硬件与所有权清单不完整');
 const c=m.core,at=c.base-manifest.base,n=c.code_bytes;
 if(!Number.isSafeInteger(at)||at<0||!Number.isSafeInteger(n)||n<=0||at+n>runtime.length||
    hash(runtime.subarray(at,at+n))!==c.code_sha256)throw Error('撕纸叠映 ARM 代码回读不同');
 for(const name of ['init','destroy','state','set','busy','reserve','freeze','execute','encoder_admit']){
  const key='m10v_torn_'+name,p=c.symbols?.[key];
  if(!Number.isSafeInteger(p)||p<c.base||p>=c.base+n||manifest.symbols?.[key]!==p)
   throw Error('撕纸叠映 ARM 入口不完整');
 }
}
export async function generateNative(source,value,accepted,{signal,debug_mode=false,adj_exit_trace=process.env.M10V_ADJ_EXIT_TRACE==='1',extensions,version_unlock,film_library=true,hdf_enabled,live_color,appended_slots,halation_enabled=false,border_enabled=false,ab_enabled=false,pure_isp_effects=false,torn_overlay=false,shutdown_album=false,roll_device=false,live_native=false,companion_identity,preserve_existing=false}={}){
 const plan=prepareNative(source,value,{debug_mode,adj_exit_trace,extensions,version_unlock,film_library,hdf_enabled,live_color,appended_slots,halation_enabled,border_enabled,ab_enabled,pure_isp_effects,torn_overlay,shutdown_album,roll_device,live_native,companion_identity,preserve_existing});if(accepted!==plan.configuration_sha256)throw Error('配置已变化，请重新预检');
 if(building)throw Error('另一个 M10V 原生固件正在构建，请稍后重试');
 building=true;let folder;
 try{
  folder=await mkdtemp(path.join(os.tmpdir(),'m10v-native-export-'));
  let python=process.env.M10V_PYTHON||path.join(root,'.venv/bin/python');
  if(!process.env.M10V_PYTHON){try{await access(python);}catch{python='python3';}}
  // Child hooks invoke LLVM tools too; systemd may have only Node's absolute path.
  const compiler=process.env.M10V_LLVM_CLANG||['/opt/homebrew/opt/llvm/bin/clang','/usr/local/opt/llvm/bin/clang','/usr/bin/clang'].find(existsSync);
  const linker=[process.env.M10V_LLVM_LD,compiler&&path.join(path.dirname(compiler),'ld.lld'),'/opt/homebrew/opt/lld/bin/ld.lld','/usr/local/opt/lld/bin/ld.lld','/usr/bin/ld.lld'].find(p=>p&&existsSync(p));
  const toolPaths=[compiler&&path.dirname(compiler),linker&&path.dirname(linker),process.env.PATH].filter(Boolean);
  const buildEnv={...process.env,M10V_NODE:process.execPath,PATH:toolPaths.join(path.delimiter),...(compiler?{M10V_LLVM_CLANG:compiler}:{})};
  const commonSource=plan.model==='GR IIIx'?await readNativeOfficial('gr3'):source;
  const component=await buildCameraComponents(commonSource,plan.extensions,{signal,halfFrame:plan.camera_model==='gr3',compactCrop:plan.camera_model==='gr3'&&!!plan.companion_identity&&pure_isp_effects&&film_library});
  if(plan.companion_identity)await writeFile(path.join(folder,'companion-identity.json'),JSON.stringify(plan.companion_identity));
  await run(python,['scripts/build_gr3_m10v_library.py',...(plan.preserve_existing?['--preserve-existing']:[]),...(plan.companion_identity?['--companion-identity-file',path.join(folder,'companion-identity.json')]:[]),...(pure_isp_effects?['--pure-isp-effects']:[]),...(torn_overlay?['--torn-overlay']:[]),...(shutdown_album?['--shutdown-album']:[]),...(plan.roll_device?['--roll-device']:[]),...(plan.live_native?['--live-native']:[]),'--base','0x'+cameraComponentBase(commonSource,component).toString(16),'--out',folder,'--initial-state-hex',plan.initial_state_hex,'--sd-library',...(plan.ab_enabled?[]:['--no-ab-compare']),...(plan.halation_enabled?['--universal-halation']:[]),...(plan.zoom_seed?['--zoom-seed',JSON.stringify(plan.zoom_seed)]:[]),'--camera-model',plan.camera_model,...(plan.appended_slots?['--appended-slots']:[]),'--hdf-default',String(plan.configuration.hdf),...(film_library?[]:['--hdf-only']),...(plan.hdf_enabled?['--with-hdf']:['--no-hdf']),...(debug_mode?['--debug','--debug-build-id','0x'+plan.debug_log.build_id]:[]),...(adj_exit_trace?['--adj-exit-trace']:[]),...(plan.live_color?['--live-color']:[]),...(plan.border_enabled?['--border-enabled','--border-hardware']:[]),...(['gr3-native-v7','gr3-native-v8'].includes(plan.capture_pipeline)?[...(debug_mode?['--profile']:[]),'--candidate-color','--spatial-neon','--texture-neon','--lifecycle-trace','--save-chain-trace','--recipe-snapshot','--native-color','--native-grain','--view-deferred']:[])],{cwd:root,signal,env:buildEnv,timeout:120000,maxBuffer:2*1024*1024});
  const manifest=JSON.parse(await readFile(path.join(folder,'m10v-library-arm.json'),'utf8'));
  if(plan.companion_identity&&JSON.stringify(manifest.companion?.identity)!==JSON.stringify(plan.companion_identity))throw Error('ARM companion identity differs');
  if(!!manifest.roll_capture!==!!plan.roll_device||(plan.roll_device&&!manifest.menu_hub))throw Error('ARM 机内胶卷模式回读不同');
  if(!!manifest.preserve_existing!==!!plan.preserve_existing)throw Error('ARM upgrade preservation policy differs');
  if(manifest.ab_enabled!==plan.ab_enabled)throw Error('ARM A/B 开关回读不同');
  if(manifest.border?.enabled!==plan.border_enabled||manifest.border?.pixel_pipeline_enabled!==plan.border_enabled)throw Error('ARM 边框硬件组件回读不同');
  if(manifest.universal_halation!==plan.halation_enabled)throw Error('ARM 光晕写入开关回读不同');
  if(JSON.stringify(manifest.zoom?.seed)!==JSON.stringify(plan.zoom_seed))throw Error('ARM 焦距写入配置回读不同');
  if(manifest.zoom?.enabled!==film_library)throw Error('ARM 自定义焦距机型隔离回读不同');
  if(manifest.camera_model!==plan.camera_model)throw Error('ARM 目标机型回读不同');
  if(!!manifest.appended_slots!==plan.appended_slots)throw Error('ARM 胶卷槽布局回读不同');
  if(manifest.flags.includes('-DM10V_SHUTDOWN_ALBUM=1')!==shutdown_album)throw Error('ARM 关机图相册开关回读不同');
  if(manifest.initial_state_hex!==plan.initial_state_hex||manifest.hdf_default!==plan.configuration.hdf||manifest.hdf_enabled!==plan.hdf_enabled)throw Error('ARM 初始配置回读不同');
  if(!!manifest.capture_lifecycle?.snapshot?.live_color!==plan.live_color)throw Error('ARM 取景色彩接入回读不同');
  if(manifest.debug_mode!==debug_mode||(debug_mode&&(manifest.debug_log?.build_id!==plan.debug_log.build_id||manifest.debug_log?.adj_exit_trace!==adj_exit_trace)))throw Error('ARM 调试模式回读不同');
  const runtime=await readFile(path.join(folder,'m10v-library-arm.bin'));
  validatePureIspEffectsManifest(manifest,pure_isp_effects,runtime);
  validateTornOverlayManifest(manifest,torn_overlay,runtime);
  const result=buildNativeLibrary(commonSource,runtime,manifest);
  result.runtimeRelocations=JSON.parse(await readFile(path.join(folder,'m10v-target-relocations.json'),'utf8'));
  result.runtimeCoverage=JSON.parse(await readFile(path.join(folder,'m10v-target-coverage.json'),'utf8'));
  const joined=composeNative(commonSource,result.candidate,runtime,manifest,component,plan.extensions);
  const ported=plan.model==='GR IIIx'?portNativeToGr3x(commonSource,source,joined.candidate):null;
  const unlocked=applyVersionUnlock(ported?ported.candidate:joined.candidate,plan.version_unlock);
  return {...result,candidate:unlocked.candidate,nativeCandidate:result.candidate,component,manifest,runtime,receipt:{...result.receipt,...(plan.companion_identity?{companion_identity:plan.companion_identity}:{}),...(plan.preserve_existing?{preserve_existing:true}:{}),capture_pipeline:plan.capture_pipeline,live_color:plan.live_color,experimental_capture:manifest.experimental_capture??null,extensions:plan.extensions,version_unlock:unlocked.receipt,features:plan.features,torn_overlay,halation_enabled:plan.halation_enabled,border_enabled:plan.border_enabled,ab_enabled:plan.ab_enabled,...(pure_isp_effects?{pure_isp_effects:true,isp_effects:manifest.pure_isp_effects}:{}),border:manifest.border,film_5207_reference:plan.film_5207_reference,integration_source_sha256:plan.integration_source_sha256,composition:joined.composition,candidate_sha256:hash(unlocked.candidate),candidate_bytes:unlocked.candidate.length,rtos_growth:joined.structure.rtosGrowth,configuration:plan.configuration,configuration_sha256:plan.configuration_sha256,runtime_source_sha256:plan.runtime_source_sha256,
   camera_model:plan.camera_model,capabilities:plan.capabilities,source_sha256:plan.source_sha256,reference_source_sha256:hash(commonSource),gr3x_port:ported?.receipt??null,model:plan.model,public_version:plan.public_version,filename:plan.filename,initial_state_hex:plan.initial_state_hex,initial_settings_policy:plan.initial_settings_policy,zoom_seed:plan.zoom_seed}};
 }finally{if(folder)await rm(folder,{recursive:true,force:true});building=false;}
}
