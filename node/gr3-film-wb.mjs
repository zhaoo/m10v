// Independent final-byte audit for the private original capture WB controller.
export const filmWbSources=['native/gr3/m10v_film_wb.c','native/gr3/m10v_film_wb.h','scripts/build_gr3_film_wb.py','node/gr3-film-wb.mjs'];
const need=(ok,m)=>{if(!ok)throw Error('per-film WB: '+m);};
const branch=(a,b,link=false)=>{const d=b-a-8;need(Number.isInteger(b)&&!(d&3)&&d>=-(2**25)&&d<2**25,'branch range');return((link?0xeb000000:0xea000000)|((d>>2)&0xffffff))>>>0;};
export function filmWbPatches(runtime,m){
 const w=m.per_film_white_balance;if(!w)return [];
 need(m.camera_model==='gr3'&&!!m.film_adjustments&&!!m.menu_hub&&[0x540b6000,0x540ba000,0x540bc000,0x540be000].includes(m.base)&&
  w.schema==='m10v-gr3-per-film-wb/v1'&&w.route===0x0200f10b&&w.owner_offset===0x74c0&&w.owner_bytes===0x200&&
  JSON.stringify(w.range)==='[-14,14]'&&w.neutral===14&&w.final_axes===true&&w.unset_inherits_body===true&&
  w.body_bank_writes===0&&w.capture_before_native_gain===true&&w.live_before_native_gain===true&&w.live_history_axes===true&&w.camera_tested===false,'contract differs');
 const inside=(at,n=4)=>Number.isInteger(at)&&!(at&3)&&at>=w.base&&at+n<=w.base+w.bytes;
 need(inside(w.base)&&w.base>=m.base&&w.bytes>0&&w.bytes<=8192&&w.base+w.bytes<=m.base+runtime.length,'component range');
 const read=at=>runtime.readUInt32LE(at-m.base);
 const names=['init','dispose','factory','open','ready','enter','leave','event','mode','pad','label','move_ba','move_gm','is_custom','is_kelvin','is_transfer','accept','cancel','finish','axis'];
 for(const name of names){const n='m10v_wb_'+name;need(inside(w.exports?.[n])&&m.symbols[n]===w.exports[n],'entry differs: '+name);}
 const sites=[['pad',0x531c1dac,0xe1a0c00d],['label',0x531c1df0,0xe1a0c00d],['move_ba',0x531c1ac4,0xe5902188],['move_gm',0x531c1afc,0xe5902188],['is_custom',0x531c2010,0xe1a0c00d],['is_kelvin',0x531c22a0,0xe1a0c00d],['is_transfer',0x531c1fe0,0xe1a0c00d],['accept',0x531c2040,0xe1a0c00d],['cancel',0x531c20a4,0xe1a0c00d],['finish',0x531c1610,0xe1a0c00d]];
 need(w.patches?.length===18,'patch count');
 const result=sites.map(([name,address,expected],i)=>{
  const stock=w.stock_exports?.['m10v_wb_stock_'+name],entry=m.symbols['m10v_wb_'+name];
  need(inside(stock,8)&&read(stock)===(expected>>>0)&&read(stock+4)===branch(stock+4,address+4),'stock trampoline differs: '+name);
  const replacement=branch(address,entry),p=w.patches[i];
  need(p.address===address&&p.expected===(expected>>>0)&&p.replacement===replacement&&p.entry===entry,'scoped hook differs: '+name);
  return {address,expected,replacement,name:'private native WB '+name};
 });
 for(const [i,address,axis,expected,source,target] of [
  [10,0x53702778,1,0xe5da19b6,10,1],[11,0x537027a8,0,0xe5da29b5,10,2],
  [12,0x536fedd8,1,0xe5d329b6,3,2],[13,0x536fede0,0,0xe5d339b5,3,3],
  [14,0x536fef38,1,0xe5d329b6,3,2],[15,0x536fef40,0,0xe5d339b5,3,3],
  [16,0x536fef78,1,0xe5d329b6,3,2],[17,0x536fef80,0,0xe5d339b5,3,3]]){
  const p=w.patches[i],a=p.entry;
  need(p.address===address&&p.expected===expected&&inside(a,44)&&p.replacement===branch(address,a),'native axis hook differs');
  const words=[0xe92d5fff,0xe10fc000,0xe92d5000,0xe2800f92|(source<<16),0xe3a01000|axis,branch(a+20,m.symbols.m10v_wb_axis,true),0xe58d0000|(8+target*4),0xe8bd5000,0xe128f00c,0xe8bd5fff,branch(a+40,address+4)];
  words.forEach((v,j)=>need(read(a+j*4)===(v>>>0),'axis register-preserving shim differs'));
  result.push({address,expected,replacement:p.replacement,name:'native WB axis '+axis});
 }
 const s=m.symbols,table=[0x5316c7e0,s.m10v_wb_leave,s.m10v_wb_leave,0x5316c740,0x531c131c,0x5316dfa8,s.m10v_wb_ready,s.m10v_wb_enter,s.m10v_wb_leave,0x5316c758,s.m10v_wb_event,0x5316c768,0x5316d0f0,s.m10v_wb_mode,0x5316cec8];
 const bytes=Buffer.alloc(60);table.forEach((v,i)=>bytes.writeUInt32LE(v,i*4));
 const at=runtime.indexOf(bytes,w.base-m.base);
 need(at>=w.base-m.base&&at+60<=w.base+w.bytes-m.base&&runtime.indexOf(bytes,at+1)===-1,'private immutable vtable differs');
 return result;
}
