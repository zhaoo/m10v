#include "http_server.h"
/* Includes global request/staging/receipt memory plus a conservative nested
 * scalar call-stack allowance; no heap allocation or raw JSON receipt copies. */
_Static_assert(sizeof(m10v_companion_server)+sizeof(m10v_companion_server_config)+4096<=65536,"companion staging/stack budget exceeds 64 KiB");
static int equal(const char*a,const char*b){unsigned i=0;while(a[i]&&a[i]==b[i])i++;return a[i]==b[i];}
static unsigned text_length(const char*s){unsigned n=0;while(s[n])n++;return n;}
static void copy(void*out,const void*in,unsigned bytes){for(unsigned i=0;i<bytes;i++)((uint8_t*)out)[i]=((const uint8_t*)in)[i];}
typedef struct {uint8_t*out;unsigned size;int failed;} writer;
static void text(writer*w,const char*value){for(unsigned i=0;value[i];i++){if(w->size>=M10V_HTTP_RESPONSE_BYTES){w->failed=1;return;}w->out[w->size++]=(uint8_t)value[i];}}
static void number(writer*w,uint32_t value){char digits[11];unsigned n=0;do{digits[n++]=(char)('0'+value%10);value/=10;}while(value);while(n){char one[2]={digits[--n],0};text(w,one);}}
static void quoted(writer*w,const char*value){text(w,"\"");text(w,value);text(w,"\"");}
static void hex(writer*w,const uint8_t*value,unsigned bytes){char encoded[65];m10v_hex(value,bytes,encoded);quoted(w,encoded);}
static writer begin(m10v_companion_server*s,unsigned status){s->status=status;writer w={s->output.bytes,0,0};return w;}
static int finish(m10v_companion_server*s,writer*w){
 if(w->failed){s->status=500;s->output_bytes=0;return 1;}s->output_bytes=w->size;
 return 0;
}
static int error(m10v_companion_server*s,unsigned status,unsigned code){writer w=begin(s,status);text(&w,"{\"error\":{\"code\":");quoted(&w,m10v_error_name(code));text(&w,"}}");return finish(s,&w);}
static unsigned field(const m10v_library_state*state,unsigned slot,unsigned key){
 const m10v_slot*v=&state->slots[slot];const m10v_film_effects*e=&state->effects[slot];switch(key){
 case M10V_FIELD_FILMID:return v->film;case M10V_FIELD_GRAIN:return v->grain;case M10V_FIELD_GRAINSIZE:return e->grain_size;
 case M10V_FIELD_HALOGAIN:return v->halo_gain;case M10V_FIELD_HALOSPREAD:return v->halo_spread;case M10V_FIELD_HALOTHRESHOLD:return v->halo_threshold;case M10V_FIELD_HALOPROFILE:return v->halo_profile;
 case M10V_FIELD_LEAKGAIN:return e->leak_gain;case M10V_FIELD_LEAKPOSITION:return e->leak_position;case M10V_FIELD_LEAKSPREAD:return e->leak_spread;/* The v1 wire field is legacy variation. Tagged bytes store on-camera blur. */
 case M10V_FIELD_LEAKVARIATION:return m10v_film_fx_tagged(e)?0:e->leak_variation;case M10V_FIELD_FILMEXPOSURE:return e->film_exposure;case M10V_FIELD_CHARMERACOLOR:return e->reserved[1];default:return 0;}
}
static void snapshot_json(m10v_companion_server*s,writer*w,const m10v_companion_snapshot*snap){
 text(w,"{\"protocol\":1,\"schemaVersion\":2,\"bootId\":");hex(w,s->auth.boot,16);text(w,",\"instanceId\":");hex(w,s->config->instance_id,16);
 text(w,",\"catalogHash\":");hex(w,s->config->catalog_hash,32);text(w,",\"rendererHash\":");hex(w,s->config->renderer_hash,32);text(w,",\"revision\":");hex(w,snap->revision,32);text(w,",\"configHash\":");hex(w,snap->config_hash,32);text(w,",\"journalSequence\":");number(w,snap->state.sequence);
 text(w,",\"activeSlot\":");if(snap->active_slot<0)text(w,"null");else number(w,(unsigned)snap->active_slot);
 text(w,",\"busy\":");text(w,snap->busy?"true":"false");text(w,",\"fresh\":true,\"config\":{\"slots\":[");
 for(unsigned slot=0;slot<M10V_SLOT_COUNT;slot++){if(slot)text(w,",");unsigned id=snap->state.slots[slot].film;text(w,"{\"filmId\":");number(w,id);text(w,",\"parameters\":{");unsigned count=0;for(unsigned key=1;key<M10V_FIELD_COUNT;key++)if(m10v_field_supported(key,id)||m10v_field_readonly(key)){if(count++)text(w,",");quoted(w,m10v_field_names[key]);text(w,":");number(w,field(&snap->state,slot,key));}text(w,"},\"customHash\":");if(M10V_CUSTOM(id))hex(w,snap->custom_hashes[slot],32);else text(w,"null");text(w,"}");}
 text(w,"],\"globals\":{\"stamp\":");number(w,snap->state.stamp);text(w,",\"format\":");number(w,snap->state.format);text(w,",\"corner\":");number(w,snap->state.corner);text(w,",\"color\":");number(w,snap->state.color);text(w,",\"filmNameStamp\":");number(w,snap->state.reserved&1u);text(w,"}}}");
}
static void extension_json(m10v_companion_server*s,writer*w,const m10v_extension_snapshot*snap){
 text(w,"{\"schema\":\"" M10V_EXTENSIONS_SCHEMA "\",\"contractHash\":\"" M10V_EXTENSIONS_HASH "\",\"instanceId\":");hex(w,s->config->instance_id,16);text(w,",\"buildId\":");hex(w,s->config->build_id,32);text(w,",\"bootId\":");hex(w,s->auth.boot,16);text(w,",\"revision\":");hex(w,snap->revision,32);
#if M10V_R28
 text(w,",\"activeFilmId\":");number(w,snap->film_id);
#endif
 text(w,",\"busy\":");text(w,snap->busy?"true":"false");text(w,",\"supported\":[");unsigned count=0;
 for(unsigned i=0;i<M10V_EXTENSION_FIELDS;i++)if(snap->available&(1u<<i)){if(count++)text(w,",");quoted(w,m10v_extension_names[i]);}text(w,"],\"values\":{");count=0;
 for(unsigned i=0;i<M10V_EXTENSION_FIELDS;i++)if(snap->available&(1u<<i)){if(count++)text(w,",");quoted(w,m10v_extension_names[i]);text(w,":");number(w,snap->values[i]);}text(w,"}}");
}
static int receipt_json(m10v_companion_server*s,const m10v_operation_receipt*r){
 writer w=begin(s,r->status==M10V_OPERATION_QUEUED||r->status==M10V_OPERATION_APPLYING?202:200);static const char*states[]={"queued","applying","committed","rejected","unknown"};text(&w,"{\"requestId\":");hex(&w,r->request_id,16);text(&w,",\"bootId\":");hex(&w,s->auth.boot,16);text(&w,",\"status\":");quoted(&w,states[r->status]);
 if(r->error){if(r->extension){text(&w,",\"code\":");quoted(&w,m10v_error_name(r->error));}else {text(&w,",\"error\":{\"code\":");quoted(&w,m10v_error_name(r->error));text(&w,"}");}}
 if(r->status==M10V_OPERATION_COMMITTED&&r->has_snapshot){text(&w,",\"snapshot\":");if(r->extension)extension_json(s,&w,&r->extension_snapshot);else snapshot_json(s,&w,&r->snapshot);}text(&w,"}");return finish(s,&w);
}
int m10v_companion_server_init(m10v_companion_server*s,const m10v_companion_server_config*cfg,const m10v_companion_backend*backend){
 if(!s||!cfg||!backend||!backend->exchange||!cfg->random||!cfg->now_ms||!cfg->operation_timeout_ms)return 1;for(unsigned i=0;i<sizeof(*s);i++)((uint8_t*)s)[i]=0;s->config=cfg;s->backend=*backend;s->pending_index=-1;uint8_t boot[16];if(!cfg->random(cfg->random_ctx,boot,16))return 1;if(!cfg->hotspot_pairing)return m10v_auth_init(&s->auth,cfg->key,cfg->key_id,boot,cfg->random,cfg->random_ctx);
 uint8_t key[32],digest[32];char key_id[33];
 if(!cfg->wifi_verified||!cfg->random(cfg->random_ctx,key,sizeof(key)))return 1;
 m10v_sha256(key,sizeof(key),digest);m10v_hex(digest,16,key_id);
 return m10v_auth_init(&s->auth,key,key_id,boot,cfg->random,cfg->random_ctx);
}
void m10v_companion_tick(m10v_companion_server*s){
 if(s->pending_index<0)return;m10v_operation_receipt*r=&s->receipts[s->pending_index];unsigned command=r->status==M10V_OPERATION_QUEUED?M10V_BACKEND_SUBMIT:M10V_BACKEND_POLL;
 if(r->extension)command=command==M10V_BACKEND_SUBMIT?M10V_BACKEND_SUBMIT_EXTENSIONS:M10V_BACKEND_POLL_EXTENSIONS;
 m10v_backend_request request={.command=command,.patch=r->extension?(const void*)&s->pending_extension:&s->pending_patch};m10v_backend_response response={M10V_OPERATION_UNKNOWN,0,r->extension?(void*)&r->extension_snapshot:&r->snapshot};int code=s->backend.exchange(s->backend.ctx,&request,&response);
 /* A READ already in flight must finish before SUBMIT. Retain QUEUED:
  * POLL is never a substitute for an unsubmitted APPLY. */
 if(code==M10V_ERROR_BUSY&&(command==M10V_BACKEND_SUBMIT||command==M10V_BACKEND_SUBMIT_EXTENSIONS)){
  m10v_backend_request read={.command=r->extension?M10V_BACKEND_READ_EXTENSIONS:M10V_BACKEND_READ_STATE};m10v_backend_response discard={M10V_OPERATION_UNKNOWN,0,&r->snapshot};
  int drained=s->backend.exchange(s->backend.ctx,&read,&discard);
  /* Drain the actual read domain when a tab switched while a read was pending.
   * This never publishes an APPLY and cannot replay an uncertain mutation. */
  if(drained==M10V_ERROR_BUSY){read.command=read.command==M10V_BACKEND_READ_STATE?M10V_BACKEND_READ_EXTENSIONS:M10V_BACKEND_READ_STATE;drained=s->backend.exchange(s->backend.ctx,&read,&discard);}
  uint64_t now=s->config->now_ms(s->config->clock_ctx);
  if(drained==M10V_ERROR_BRIDGE_UNAVAILABLE||now<s->pending_since||now-s->pending_since>=s->config->operation_timeout_ms){r->status=M10V_OPERATION_UNKNOWN;r->error=M10V_ERROR_RESULT_UNKNOWN;}
  return;
 }
 if(code==M10V_ERROR_NONE&&response.status==M10V_OPERATION_COMMITTED&&response.has_snapshot){r->status=M10V_OPERATION_COMMITTED;r->has_snapshot=1;r->error=0;s->pending_index=-1;return;}
 if(response.status==M10V_OPERATION_REJECTED&&code>=M10V_ERROR_UNAUTHORIZED&&code<=M10V_ERROR_RESULT_UNKNOWN){r->status=M10V_OPERATION_REJECTED;r->error=(uint8_t)code;s->pending_index=-1;return;}
 uint64_t now=s->config->now_ms(s->config->clock_ctx);
 if(r->status==M10V_OPERATION_UNKNOWN||response.status==M10V_OPERATION_UNKNOWN||code==M10V_ERROR_BRIDGE_UNAVAILABLE||now<s->pending_since||now-s->pending_since>=s->config->operation_timeout_ms){r->status=M10V_OPERATION_UNKNOWN;r->error=code==M10V_ERROR_READBACK_MISMATCH?M10V_ERROR_READBACK_MISMATCH:M10V_ERROR_RESULT_UNKNOWN;}
 else r->status=M10V_OPERATION_APPLYING;
}
static int seen(m10v_companion_server*s,const uint8_t*id,int insert){uint8_t hash[32];m10v_sha256(id,16,hash);unsigned found=1;for(unsigned i=0;i<4;i++){unsigned bit=((unsigned)hash[i*2]|((unsigned)hash[i*2+1]<<8))%2048;uint8_t mask=(uint8_t)(1u<<(bit%8));if(!(s->seen_operations[bit/8]&mask))found=0;if(insert)s->seen_operations[bit/8]|=mask;}return (int)found;}
void m10v_companion_bad_request(m10v_companion_server*s){s->authenticated=0;s->response_signature[0]=0;error(s,400,M10V_ERROR_INVALID_RECIPE);}
int m10v_companion_process(m10v_companion_server*s,const char*head,uint32_t head_bytes,const uint8_t*body,uint32_t body_bytes){
 if(m10v_http_parse_head(head,head_bytes,&s->request)){m10v_companion_bad_request(s);return 0;}
 return m10v_companion_process_parsed(s,body,body_bytes);
}
static int upload_json(m10v_companion_server*s){
 m10v_film_upload*u=&s->film.upload;writer w=begin(s,u->state==M10V_UPLOAD_VERIFYING?202:200);static const char*states[]={"empty","receiving","verifying","verified","failed","unknown"};
 text(&w,"{\"uploadId\":");hex(&w,u->id,16);text(&w,",\"status\":");quoted(&w,states[u->state]);text(&w,",\"receivedBytes\":");number(&w,u->received);text(&w,",\"targetSlot\":");number(&w,u->metadata.target_slot);text(&w,",\"stableId\":");number(&w,u->metadata.stable_id);text(&w,",\"contentHash\":");hex(&w,u->metadata.content_hash,32);if(u->state==M10V_UPLOAD_VERIFIED){text(&w,",\"bank\":");number(&w,u->bank);}if(u->error){text(&w,",\"error\":{\"code\":");quoted(&w,m10v_error_name(u->error));text(&w,"}");}text(&w,"}");return finish(s,&w);
}
static __attribute__((noinline)) int route_upload(m10v_companion_server*s,const uint8_t*body,uint32_t body_bytes){
 const char*method=s->request.method,*path=s->request.path,*stage="/m10v/v1/films/stage";unsigned stage_bytes=text_length(stage),path_bytes=text_length(path);m10v_film_upload*u=&s->film.upload;
 if(equal(method,"POST")&&equal(path,stage)){
  if(!s->config->upload_film)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);
  m10v_film_upload_metadata meta;int code=m10v_companion_upload_parse(body,body_bytes,s->output.tokens,&meta);if(code)return error(s,400,(unsigned)code);uint8_t id[16];if(!s->config->random(s->config->random_ctx,id,16))return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);
  code=m10v_companion_stage_begin(u,&meta,id,s->config->renderer_hash);return code?error(s,code==M10V_ERROR_BUSY?409:400,(unsigned)code):upload_json(s);
 }
 if(path_bytes>=stage_bytes+33){unsigned match=1;for(unsigned i=0;i<stage_bytes;i++)if(path[i]!=stage[i])match=0;uint8_t id[16];
  if(match&&path[stage_bytes]=='/'&&m10v_unhex(path+stage_bytes+1,16,id)){
   const char*suffix=path+stage_bytes+33;
   if(equal(method,"GET")&&!*suffix){
    if(!s->config->upload_film)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);
    if(!u->state||!m10v_constant_equal(id,u->id,16))return error(s,404,M10V_ERROR_RESULT_UNKNOWN);
    if(u->state==M10V_UPLOAD_VERIFYING||u->state==M10V_UPLOAD_UNKNOWN){m10v_film_backend_request film={u,s->staging};m10v_backend_request request={.command=M10V_BACKEND_FILM_POLL,.film=&film};m10v_backend_response response={0};s->backend.exchange(s->backend.ctx,&request,&response);}
    return upload_json(s);
   }
const char*chunks="/chunks/";unsigned n=text_length(chunks);match=text_length(suffix)>n;for(unsigned i=0;i<n&&match;i++)if(suffix[i]!=chunks[i])match=0;
   if(equal(method,"PUT")&&match){unsigned index=0,count=0;for(const char*p=suffix+n;*p;p++){if(*p<'0'||*p>'9'||count++>=5){match=0;break;}index=index*10+(unsigned)(*p-'0');}
    if(match&&index<12288){if(!s->config->upload_film)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);uint8_t hash[32];if(text_length(s->request.chunk_hash)!=64||!m10v_unhex(s->request.chunk_hash,32,hash))return error(s,400,M10V_ERROR_INVALID_RECIPE);int code=m10v_companion_stage_chunk(u,s->staging,id,index,body,body_bytes,hash);return code?error(s,400,(unsigned)code):upload_json(s);}
   }
   if(equal(method,"POST")&&equal(suffix,"/verify")){
    if(!s->config->upload_film)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);if(body_bytes)return error(s,400,M10V_ERROR_INVALID_RECIPE);
    int code=m10v_companion_stage_validate(u,s->staging,id);if(code)return error(s,400,(unsigned)code);if(u->state==M10V_UPLOAD_VERIFIED)return upload_json(s);if(s->pending_index>=0)return error(s,409,M10V_ERROR_BUSY);
    m10v_film_backend_request film={u,s->staging};m10v_backend_request request={.command=u->state==M10V_UPLOAD_RECEIVING?M10V_BACKEND_FILM_VERIFY:M10V_BACKEND_FILM_POLL,.film=&film};m10v_backend_response response={0};
    if(u->state==M10V_UPLOAD_RECEIVING)s->pending_since=s->config->now_ms(s->config->clock_ctx);
    code=s->backend.exchange(s->backend.ctx,&request,&response);
    if(code==M10V_ERROR_BUSY)return error(s,409,M10V_ERROR_BUSY);
    if(code&&u->state==M10V_UPLOAD_RECEIVING)return error(s,503,(unsigned)code);
    if(u->state!=M10V_UPLOAD_VERIFIED&&u->state!=M10V_UPLOAD_FAILED&&u->state!=M10V_UPLOAD_UNKNOWN)u->state=M10V_UPLOAD_VERIFYING;
    uint64_t now=s->config->now_ms(s->config->clock_ctx);if(u->state==M10V_UPLOAD_VERIFYING&&(now<s->pending_since||now-s->pending_since>=s->config->operation_timeout_ms)){u->state=M10V_UPLOAD_UNKNOWN;u->error=M10V_ERROR_RESULT_UNKNOWN;}
    return upload_json(s);
   }
  }
 }
 return error(s,404,M10V_ERROR_INVALID_RECIPE);
}

static __attribute__((noinline)) int route_extensions(m10v_companion_server*s,const uint8_t*body,uint32_t body_bytes){
 const char*method=s->request.method,*path=s->request.path;
 if(equal(method,"GET")&&(equal(path,"/m10v/v1/extensions/state")||equal(path,"/m10v/v1/extensions/capabilities"))){
  if(body_bytes)return error(s,400,M10V_ERROR_INVALID_RECIPE);if(!s->config->read_state)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);
  m10v_extension_snapshot snap;m10v_backend_request request={.command=M10V_BACKEND_READ_EXTENSIONS};m10v_backend_response response={M10V_OPERATION_UNKNOWN,0,(void*)&snap};int code=s->backend.exchange(s->backend.ctx,&request,&response);
  if(code||!response.has_snapshot)return error(s,503,code?code:response.status==M10V_OPERATION_APPLYING?M10V_ERROR_BUSY:M10V_ERROR_BRIDGE_UNAVAILABLE);
  if(!m10v_extensions_valid(&snap))return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);writer w=begin(s,200);
  if(equal(path,"/m10v/v1/extensions/state")){extension_json(s,&w,&snap);return finish(s,&w);}
  text(&w,"{\"schema\":\"" M10V_EXTENSIONS_SCHEMA "\",\"contractHash\":\"" M10V_EXTENSIONS_HASH "\",\"fields\":[");
  for(unsigned i=0;i<M10V_EXTENSION_FIELDS;i++){if(i)text(&w,",");text(&w,"{\"key\":");quoted(&w,m10v_extension_names[i]);text(&w,",\"min\":");number(&w,m10v_extension_min[i]);text(&w,",\"max\":");number(&w,m10v_extension_max[i]);text(&w,",\"supported\":");text(&w,snap.available&(1u<<i)?"true":"false");text(&w,",\"persistence\":");quoted(&w,m10v_extension_persistent[i]?"persistent":"runtime");text(&w,"}");}
  text(&w,"],\"powerImages\":{\"supported\":false,\"reason\":\"firmwareBuildRequired\"}}");return finish(s,&w);
 }
 const char*prefix="/m10v/v1/extensions/operations/";unsigned len=text_length(prefix),n=text_length(path),match=n>=len;for(unsigned i=0;i<len&&match;i++)if(path[i]!=prefix[i])match=0;
 if(equal(method,"GET")&&match){uint8_t id[16];if(body_bytes||n!=len+32||!m10v_unhex(path+len,16,id))return error(s,400,M10V_ERROR_INVALID_RECIPE);for(unsigned i=0;i<32;i++)if(s->receipts[i].occupied&&s->receipts[i].extension&&m10v_constant_equal(id,s->receipts[i].request_id,16))return receipt_json(s,&s->receipts[i]);return error(s,404,M10V_ERROR_RESULT_UNKNOWN);}
 if(equal(method,"POST")&&equal(path,"/m10v/v1/extensions/operations")){
  m10v_extension_patch patch;int code=m10v_extensions_parse(body,body_bytes,s->output.tokens,&patch);if(code)return error(s,400,(unsigned)code);
  uint8_t hash[32];m10v_unhex(M10V_EXTENSIONS_HASH,32,hash);if(!m10v_constant_equal(hash,patch.contract_hash,32))return error(s,409,M10V_ERROR_INCOMPATIBLE_RENDERER);if(!m10v_constant_equal(patch.boot_id,s->auth.boot,16))return error(s,409,M10V_ERROR_REVISION_CONFLICT);
  if(!s->config->write_state)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);uint8_t digest[32];m10v_sha256((const uint8_t*)&patch,sizeof(patch),digest);
  for(unsigned i=0;i<32;i++)if(s->receipts[i].occupied&&m10v_constant_equal(patch.request_id,s->receipts[i].request_id,16)){if(!s->receipts[i].extension||!m10v_constant_equal(digest,s->receipts[i].digest,32))return error(s,409,M10V_ERROR_INVALID_RECIPE);return receipt_json(s,&s->receipts[i]);}
  if(seen(s,patch.request_id,0))return error(s,409,M10V_ERROR_RESULT_UNKNOWN);
  if(s->pending_index>=0||s->film.upload.state==M10V_UPLOAD_VERIFYING||s->film.upload.state==M10V_UPLOAD_UNKNOWN)return error(s,409,M10V_ERROR_BUSY);
  unsigned index=s->receipt_cursor++%32;m10v_operation_receipt*r=&s->receipts[index];for(unsigned i=0;i<sizeof(*r);i++)((uint8_t*)r)[i]=0;copy(r->request_id,patch.request_id,16);copy(r->digest,digest,32);r->occupied=r->extension=1;r->status=M10V_OPERATION_QUEUED;s->pending_extension=patch;s->pending_index=(int)index;s->pending_since=s->config->now_ms(s->config->clock_ctx);seen(s,patch.request_id,1);return receipt_json(s,r);
 }
 return route_upload(s,body,body_bytes);
}

#if defined(M10V_COMPANION_HOST_TEST) || M10V_COMPANION_LIVE_SOURCE
static int path_char(char c){
 return (c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='_'||c=='-';
}
static const char *live_segment(const char *path,char *out,unsigned limit){
 unsigned used=0;
 while(path_char(*path)){
  if(used==limit)return 0;
  out[used++]=*path++;
 }
 out[used]=0;
 return used?path:0;
}
static int live_pair_valid(const m10v_live_pair *pair){
 char stem[17];
 if(pair->clip_directory[16]||pair->clip_file[22]||
    !pair->bytes||pair->bytes>M10V_LIVE_HTTP_BYTES||pair->presentation_us>10000000u)return 0;
 const char *dir=live_segment(pair->clip_directory,stem,16);
 const char *ext=live_segment(pair->clip_file,stem,16);
 if(!dir||*dir||!ext||!((pair->kind==1&&equal(ext,".M10L"))||
    (pair->kind==2&&equal(ext,".MP4"))))return 0;
 uint32_t jpeg=0,clip=0;
 for(unsigned i=0;i<32;i++){jpeg|=pair->jpeg_sha256[i];clip|=pair->clip_sha256[i];}
 return jpeg&&clip;
}
static void base64(writer *w,const uint8_t *bytes,unsigned count){
 static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
 for(unsigned at=0;at<count;at+=3){
  unsigned remaining=count-at;
  uint32_t value=(uint32_t)bytes[at]<<16;
  if(remaining>=2)value|=(uint32_t)bytes[at+1]<<8;
  if(remaining>=3)value|=bytes[at+2];
  char chars[5]={alphabet[value>>18],alphabet[(value>>12)&63],
    remaining>=2?alphabet[(value>>6)&63]:'=',remaining>=3?alphabet[value&63]:'=',0};
  text(w,chars);
 }
}
static __attribute__((noinline)) int route_live(m10v_companion_server *s,const char *path){
 const m10v_live_source *source=s->config->live;
 if(!source||!source->lookup||!source->read)return error(s,404,M10V_ERROR_RESULT_UNKNOWN);
 char directory[17],file[22],ext[5];
 const char *end=live_segment(path,directory,16);
 if(!end||*end!='/')return error(s,400,M10V_ERROR_INVALID_RECIPE);
 end=live_segment(end+1,file,16);
 if(!end||*end!='/')return error(s,400,M10V_ERROR_INVALID_RECIPE);
 end=live_segment(end+1,ext,4);
 unsigned length=end?text_length(ext):0;
 char uppercase[5]={0};
 for(unsigned i=0;i<length;i++)uppercase[i]=(char)(ext[i]&~32);
 if(!end||!(equal(uppercase,"JPG")||equal(uppercase,"JPEG")))
  return error(s,400,M10V_ERROR_INVALID_RECIPE);
 unsigned stem_length=text_length(file);
 file[stem_length]='.';
 copy(file+stem_length+1,ext,length+1);

 uint32_t offset=0;
 int chunk=*end!=0;
 if(chunk){
  const char part[]="/clip/";
  for(unsigned i=0;i<sizeof(part)-1;i++){
   if(*end++!=part[i])return error(s,400,M10V_ERROR_INVALID_RECIPE);
  }
  if(*end<'0'||*end>'9')return error(s,400,M10V_ERROR_INVALID_RECIPE);
  for(;*end&&offset<=M10V_LIVE_HTTP_BYTES;end++){
   if(*end<'0'||*end>'9')return error(s,400,M10V_ERROR_INVALID_RECIPE);
   offset=offset*10u+(uint32_t)(*end-'0');
  }
  if(*end||offset>M10V_LIVE_HTTP_BYTES)return error(s,400,M10V_ERROR_INVALID_RECIPE);
 }
 m10v_live_pair pair={0};
 int found=source->lookup(source->context,directory,file,&pair);
 if(found==0)return error(s,404,M10V_ERROR_RESULT_UNKNOWN);
 if(found!=1||!live_pair_valid(&pair))return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);
 if(chunk){
  if(offset>=pair.bytes)return error(s,400,M10V_ERROR_INVALID_RECIPE);
  _Static_assert(M10V_LIVE_HTTP_CHUNK <= M10V_HTTP_MAX_BODY, "Live uses the empty request buffer");
  uint8_t *data=s->input;
  uint32_t bytes=pair.bytes-offset;
  if(bytes>M10V_LIVE_HTTP_CHUNK)bytes=M10V_LIVE_HTTP_CHUNK;
  if(source->read(source->context,&pair,offset,data,bytes)!=1)
   return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);
  writer w=begin(s,200);
  text(&w,"{\"offset\":");number(&w,offset);
  text(&w,",\"bytes\":");number(&w,pair.bytes);
  text(&w,",\"data\":\"");base64(&w,data,bytes);text(&w,"\"}");
  return finish(s,&w);
 }
 writer w=begin(s,200);
 text(&w,"{\"version\":1,\"jpeg\":{\"directory\":");quoted(&w,directory);
 text(&w,",\"file\":");quoted(&w,file);
 text(&w,",\"sha256\":");hex(&w,pair.jpeg_sha256,32);
 text(&w,"},\"clip\":{\"format\":");quoted(&w,pair.kind==1?"m10l":"mp4");
 text(&w,",\"directory\":");quoted(&w,pair.clip_directory);
 text(&w,",\"file\":");quoted(&w,pair.clip_file);
 text(&w,",\"sha256\":");hex(&w,pair.clip_sha256,32);
 text(&w,",\"bytes\":");number(&w,pair.bytes);
 text(&w,"},\"presentationTimestampUs\":");number(&w,pair.presentation_us);
 text(&w,"}");
 return finish(s,&w);
}

#endif

#if defined(M10V_COMPANION_HOST_TEST) || M10V_ROLL_LINUX_SERVICE
static __attribute__((noinline)) int route_rolls(m10v_companion_server *s, const char *path) {
 const m10v_roll_index_source *source=s->config->rolls;
 if(!source||!source->latest||!source->photos)return error(s,404,M10V_ERROR_RESULT_UNKNOWN);
 writer w;
 if(equal(path,"latest")) {
  m10v_roll_record roll={0};int found=source->latest(source->context,&roll);
  if(found<0)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);
  w=begin(s,200);text(&w,"{\"version\":1,\"latest\":");
  if(!found)text(&w,"null");
  else {text(&w,"{\"id\":");hex(&w,roll.id,16);text(&w,",\"sequence\":");number(&w,roll.sequence);text(&w,",\"filmId\":");number(&w,roll.film);text(&w,",\"aspect\":");number(&w,roll.aspect);text(&w,",\"target\":");number(&w,roll.target);text(&w,",\"count\":");number(&w,roll.count);text(&w,",\"status\":");number(&w,roll.status);text(&w,"}");}
  text(&w,"}");return finish(s,&w);
 }
 const char prefix[]="photos/";unsigned i=0;while(i<sizeof(prefix)-1&&path[i]==prefix[i])++i;
 if(i!=sizeof(prefix)-1||!path[i])return error(s,400,M10V_ERROR_INVALID_RECIPE);
 uint32_t cursor=0;unsigned digits=0;
 while(path[i]){unsigned digit=(unsigned)(path[i++]-'0');if(digit>9||++digits>10||cursor>(UINT32_MAX-digit)/10)return error(s,400,M10V_ERROR_INVALID_RECIPE);cursor=cursor*10+digit;}
 if(digits>1&&path[sizeof(prefix)-1]=='0')return error(s,400,M10V_ERROR_INVALID_RECIPE);
 /* Authenticated GET has no body; reuse its exhausted input workspace. */
 _Static_assert(sizeof(m10v_roll_index_page)<=M10V_HTTP_MAX_BODY,"roll page fits HTTP input");
 m10v_roll_index_page *page=&s->roll_index_page;int found=source->photos(source->context,cursor,page);
 if(found<0)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);
 if(!found)return error(s,409,M10V_ERROR_REVISION_CONFLICT);
 if(page->count>M10V_ROLL_INDEX_PAGE)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);
 w=begin(s,200);text(&w,"{\"version\":1,\"nextCursor\":");number(&w,page->next_cursor);text(&w,",\"hasMore\":");text(&w,page->has_more?"true":"false");text(&w,",\"truncated\":");text(&w,page->truncated?"true":"false");text(&w,",\"checked\":");number(&w,page->checked);text(&w,",\"skipped\":");number(&w,page->skipped);text(&w,",\"photos\":[");
 for(unsigned n=0;n<page->count;++n){const m10v_roll_index_photo *photo=&page->photos[n];if(n)text(&w,",");text(&w,"{\"id\":");hex(&w,photo->marker.id,16);text(&w,",\"frame\":");number(&w,photo->marker.frame);text(&w,",\"target\":");number(&w,photo->marker.target);text(&w,",\"filmCode\":");number(&w,photo->marker.film_code);text(&w,",\"directory\":");quoted(&w,photo->directory);text(&w,",\"file\":");quoted(&w,photo->file);text(&w,"}");}
 text(&w,"]}");return finish(s,&w);
}
#endif

static __attribute__((noinline)) int route_authenticated(m10v_companion_server*s,const uint8_t*body,uint32_t body_bytes){
 const char*method=s->request.method,*path=s->request.path;
#if defined(M10V_COMPANION_HOST_TEST) || M10V_ROLL_LINUX_SERVICE
 const char rolls_prefix[]="/m10v/v1/rolls/";unsigned rolls=0;
 while(rolls<sizeof(rolls_prefix)-1&&path[rolls]==rolls_prefix[rolls])++rolls;
 if(rolls==sizeof(rolls_prefix)-1&&equal(method,"GET")){
  if(body_bytes)return error(s,400,M10V_ERROR_INVALID_RECIPE);
  return route_rolls(s,path+rolls);
 }
#endif
#if defined(M10V_COMPANION_HOST_TEST) || M10V_COMPANION_LIVE_SOURCE
 const char live_prefix[]="/m10v/v1/live/";
 unsigned live=0;
 while(live<sizeof(live_prefix)-1&&path[live]==live_prefix[live])live++;
 if(live==sizeof(live_prefix)-1&&equal(method,"GET")){
  if(body_bytes)return error(s,400,M10V_ERROR_INVALID_RECIPE);
  return route_live(s,path+live);
 }
#endif
 if(equal(method,"GET")&&equal(path,"/m10v/v1/capabilities")){
  writer w=begin(s,200);text(&w,"{\"protocol\":1,\"model\":\"GR III\",\"recipeSchema\":1,\"stateSchema\":2,\"slotCount\":10,\"firmwareIdentity\":\"d6a3c9c288d784080e7b283222ecdd8752adfeed6faa36dab44f73115354bfd4\",\"bootId\":");hex(&w,s->auth.boot,16);text(&w,",\"sessionId\":");quoted(&w,s->session);text(&w,",\"instanceId\":");hex(&w,s->config->instance_id,16);text(&w,",\"buildId\":");hex(&w,s->config->build_id,32);text(&w,",\"catalogHash\":");hex(&w,s->config->catalog_hash,32);text(&w,",\"rendererHash\":");hex(&w,s->config->renderer_hash,32);
  text(&w,",\"capabilities\":{\"readState\":");text(&w,s->config->read_state?"true":"false");text(&w,",\"writeState\":");text(&w,s->config->write_state?"true":"false");text(&w,",\"uploadFilm\":");text(&w,s->config->upload_film?"true":"false");text(&w,",\"captureEvidence\":");text(&w,s->config->capture_evidence?"true":"false");text(&w,",\"live\":");text(&w,s->config->live?"true":"false");text(&w,"},\"parameters\":");text(&w,M10V_PARAMETERS_JSON);text(&w,",\"readOnlyParameters\":");text(&w,M10V_READONLY_JSON);text(&w,",\"limits\":");text(&w,M10V_LIMITS_JSON);text(&w,"}");return finish(s,&w);
 }
 if(equal(method,"GET")&&equal(path,"/m10v/v1/state")){
  if(!s->config->read_state)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);m10v_companion_snapshot snapshot;m10v_backend_request request={.command=M10V_BACKEND_READ_STATE};m10v_backend_response response={M10V_OPERATION_UNKNOWN,0,&snapshot};int code=s->backend.exchange(s->backend.ctx,&request,&response);if(code||!response.has_snapshot)return error(s,503,code?code:response.status==M10V_OPERATION_APPLYING?M10V_ERROR_BUSY:M10V_ERROR_BRIDGE_UNAVAILABLE);writer w=begin(s,200);snapshot_json(s,&w,&snapshot);return finish(s,&w);
 }
 const char *prefix="/m10v/v1/operations/";unsigned prefix_bytes=text_length(prefix),path_bytes=text_length(path);unsigned prefix_match=path_bytes>=prefix_bytes;for(unsigned i=0;i<prefix_bytes&&prefix_match;i++)if(path[i]!=prefix[i])prefix_match=0;
 if(equal(method,"GET")&&prefix_match){uint8_t id[16];if(path_bytes!=prefix_bytes+32||!m10v_unhex(path+prefix_bytes,16,id))return error(s,400,M10V_ERROR_INVALID_RECIPE);for(unsigned i=0;i<32;i++)if(s->receipts[i].occupied&&!s->receipts[i].extension&&m10v_constant_equal(id,s->receipts[i].request_id,16))return receipt_json(s,&s->receipts[i]);return error(s,404,M10V_ERROR_RESULT_UNKNOWN);}
 if(equal(method,"POST")&&equal(path,"/m10v/v1/operations")){
  m10v_companion_patch patch;int code=m10v_operation_parse_tokens(body,body_bytes,s->output.tokens,&patch);if(code)return error(s,400,(unsigned)code);
  if(!m10v_constant_equal(patch.boot_id,s->auth.boot,16))return error(s,409,M10V_ERROR_REVISION_CONFLICT);
  if(!m10v_constant_equal(patch.catalog_hash,s->config->catalog_hash,32)||!m10v_constant_equal(patch.renderer_hash,s->config->renderer_hash,32))return error(s,409,M10V_ERROR_INCOMPATIBLE_RENDERER);
  if(!s->config->write_state)return error(s,503,M10V_ERROR_BRIDGE_UNAVAILABLE);uint8_t digest[32];m10v_operation_digest(&patch,digest);
  for(unsigned i=0;i<32;i++)if(s->receipts[i].occupied&&m10v_constant_equal(s->receipts[i].request_id,patch.request_id,16)){if(s->receipts[i].extension||!m10v_constant_equal(s->receipts[i].digest,digest,32))return error(s,409,M10V_ERROR_INVALID_RECIPE);return receipt_json(s,&s->receipts[i]);}
  if(seen(s,patch.request_id,0))return error(s,409,M10V_ERROR_RESULT_UNKNOWN);
  if(s->pending_index>=0||s->film.upload.state==M10V_UPLOAD_VERIFYING||s->film.upload.state==M10V_UPLOAD_UNKNOWN)return error(s,409,M10V_ERROR_BUSY);
  unsigned index=s->receipt_cursor++%32;m10v_operation_receipt*r=&s->receipts[index];for(unsigned i=0;i<sizeof(*r);i++)((uint8_t*)r)[i]=0;copy(r->request_id,patch.request_id,16);copy(r->digest,digest,32);r->status=M10V_OPERATION_QUEUED;r->occupied=1;s->pending_patch=patch;s->pending_index=(int)index;s->pending_since=s->config->now_ms(s->config->clock_ctx);seen(s,patch.request_id,1);return receipt_json(s,r);
 }
 return route_extensions(s,body,body_bytes);
}

int m10v_companion_process_parsed(m10v_companion_server*s,const uint8_t*body,uint32_t body_bytes){
 s->authenticated=0;s->session[0]=0;s->response_signature[0]=0;
 if(equal(s->request.path,"/m10v/v1/hotspot")){
  const m10v_http_request*r=&s->request;
  if(!s->config->hotspot_pairing||!s->config->wifi_verified||!r->hotspot_host||
     !r->hotspot_client||r->browser_origin||r->fields||body_bytes||!equal(r->method,"GET"))
   return error(s,401,M10V_ERROR_UNAUTHORIZED);
  writer w=begin(s,200);
  text(&w,"{\"schema\":\"m10v.companion-pairing/v1\",\"protocol\":1,\"model\":\"GR III\",\"instanceId\":");
  hex(&w,s->config->instance_id,16);text(&w,",\"keyId\":");quoted(&w,s->auth.key_id);
  text(&w,",\"keyHex\":");hex(&w,s->auth.key,32);text(&w,"}");
  return finish(s,&w);
 }
 if(m10v_auth_accept(&s->auth,&s->request,body,body_bytes,s->session))return error(s,401,M10V_ERROR_UNAUTHORIZED);
 s->authenticated=1;m10v_companion_tick(s);
 int result=route_authenticated(s,body,body_bytes);
 if(result)return result;
 return m10v_auth_sign_response(&s->auth,&s->request,s->session,s->status,s->output.bytes,s->output_bytes,s->response_signature);
}
