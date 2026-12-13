#include "m10v_tone.h"
#include "m10v_isp_recipe_color.h"
#include "m10v_dng_capture.h"
#include <stddef.h>
#include "m10v_custom_isp.h"
#include "m10v_film_identity.h"
#include "m10v_recorded_film.h"
#if M10V_PHOTO_RECIPE
#include "m10v_film_adjustments.h"
#endif
#if M10V_PURE_ISP_EFFECTS
#include "m10v_isp_effects_pipeline.h"
#endif
#if M10V_PHOTO_RECIPE
#define PHOTO_RECIPE_MAGIC 0x3252434du
#define PHOTO_RECIPE_TAG 0xc7f1u
extern uint32_t m10v_sd_crc(const uint8_t *,uint32_t);
extern int m10v_hdf_shot_read(uint32_t,uint32_t *);
extern int m10v_camera_library_custom_hash(const m10v_library_state *,uint32_t,uint8_t *);
extern uint32_t m10v_camera_library_adj_tone(void);
static const uint8_t photo_catalog[32]=M10V_COMPANION_CATALOG_BYTES;
static const uint8_t photo_renderer[32]=M10V_COMPANION_RENDERER_BYTES;
void m10v_isp_frame_photo_recipe_insert(void *ifd){
    uint32_t *entry=((void *(*)(uint32_t))0x535d0998u)(24);
    if(!entry)return;
    ((void *(*)(void *,uint32_t,uint32_t,uint32_t,uint32_t))0x535d0230u)(entry,PHOTO_RECIPE_TAG,7,M10V_PHOTO_RECIPE_BYTES,0);
    ((void (*)(void *,void *))0x535cfaa0u)(ifd,entry);
}
int m10v_isp_frame_photo_recipe_write(const uint32_t *setter,uint32_t *entry){
    uint32_t si=setter[6];
    m10v_film_identity *lease=m10v_film_identity_owned(si);
    const volatile uint32_t *payload=m10v_photo_recipe_owned(si,lease);
    uint32_t local[M10V_PHOTO_RECIPE_BYTES/4];
    /* Stock computes IFD offsets before the setter runs. Keep the fixed
     * entry active and clear unavailable values through its native API. */
    if(entry[1]!=(7u<<16|PHOTO_RECIPE_TAG)||entry[2]!=sizeof(local)||!entry[4])return 1;
    ((void (*)(void *))0x535d02f4u)(entry);
    if(!payload)return 1;
    if(__atomic_load_n(payload,__ATOMIC_ACQUIRE)!=PHOTO_RECIPE_MAGIC)return 1;
    uint32_t generation=__atomic_load_n(&lease->generation,__ATOMIC_ACQUIRE);
    for(uint32_t i=0;i<sizeof(local)/4;i++)local[i]=payload[i];
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if(payload[0]!=PHOTO_RECIPE_MAGIC||__atomic_load_n(&lease->generation,__ATOMIC_ACQUIRE)!=generation||
       local[0]!=PHOTO_RECIPE_MAGIC||local[1]!=generation||
       local[43]!=m10v_sd_crc((const uint8_t *)local,sizeof(local)-4))return 1;
    ((void (*)(void *,const void *,uint32_t))0x535d034cu)(entry,local,sizeof(local));
    return 1;
}
#endif
void m10v_isp_frame_identity_clear(uint32_t si){
 m10v_film_identity *p=m10v_film_identity_owned(si);if(!p)return;
#if M10V_PHOTO_RECIPE
 uint32_t *payload=m10v_photo_recipe_owned(si,p);
 if(payload)__atomic_store_n(payload,0,__ATOMIC_RELEASE);
 m10v_adjust_shot *adjust=m10v_adjust_shot_owned(si);
 if(adjust)__atomic_store_n(&adjust->magic,0,__ATOMIC_RELEASE);
#endif
 __atomic_store_n(&p->magic,0,__ATOMIC_RELEASE);p->generation++;p->code=0;p->check=0;
}
uint32_t m10v_isp_frame_identity_code(uint32_t si){return m10v_film_identity_read(si);}
static void identity_publish_code(m10v_film_identity *p,uint32_t code){
 if(!p||!code)return;
 p->code=code;p->check=~code^p->generation;
 __atomic_store_n(&p->magic,M10V_FILM_IDENTITY_MAGIC,__ATOMIC_RELEASE);
}
static void identity_publish(uint32_t si,const m10v_library_state *state,uint32_t tone){
 uint32_t slot=m10v_tone_slot(tone);
 if(slot>=M10V_SLOT_COUNT)return;
 uint32_t code=m10v_recorded_film_code(state->slots[slot].film,state->effects[slot].reserved[0]);
 identity_publish_code(m10v_film_identity_owned(si),code);
}
typedef struct {uint32_t magic;m10v_isp_frame_target target;} custom_isp_snapshot;
_Static_assert(sizeof(custom_isp_snapshot)==M10V_SAVE_CUSTOM_ISP_BYTES,"custom recipe extent");
static custom_isp_snapshot *custom_snapshot(m10v_isp_recipe_color *s){
 return (custom_isp_snapshot *)((uint8_t *)s-M10V_SAVE_COLOR_OFFSET+M10V_SAVE_CUSTOM_ISP_OFFSET);
}
#if M10V_BORDER_SHOT
#include "m10v_border_shot.h"
#endif
#if M10V_PHOTO_RECIPE
static void photo_recipe_freeze(uint32_t recipe,uint32_t si,const m10v_library_state *state,uint32_t tone){
    uint32_t slot=m10v_tone_slot(tone);
    if(slot>=M10V_SLOT_COUNT||!state->slots[slot].film)return;
    m10v_film_identity *lease=m10v_film_identity_owned(si);
    uint32_t *payload=m10v_photo_recipe_owned(si,lease);
    if(!payload||payload[0])return;
    m10v_isp_effects_shot_snapshot effects;
    if(!m10v_isp_effects_shot_read(recipe,&effects)||effects.source_si!=si)return;
    const uint8_t *shot=(const void *)(uintptr_t)si;
    uint32_t local[M10V_PHOTO_RECIPE_BYTES/4];
    local[0]=PHOTO_RECIPE_MAGIC;
    local[1]=lease->generation;
    local[2]=state->sequence;
    local[3]=tone;
    for(uint32_t i=0;i<8;i++){
        ((uint8_t *)local)[16+i]=((const uint8_t *)&state->slots[slot])[i];
        ((uint8_t *)local)[24+i]=((const uint8_t *)&state->effects[slot])[i];
    }
    local[8]=state->reserved;
    local[9]=state->stamp|((uint32_t)state->format<<8)|((uint32_t)state->corner<<16)|((uint32_t)state->color<<24);
    local[10]=effects.settings.reserved;
    local[11]=effects.rainbow;
    for(uint32_t i=0;i<4;i++)local[12+i]=((const uint32_t *)shot)[0xb60u/4+i];
    local[16]=shot[0x74f]|((uint32_t)shot[0x752]<<8)|((uint32_t)shot[0x76c]<<16)|
        ((uint32_t)shot[0x7b5]<<24);
    /* Backend WB setters commit Kelvin as a halfword and both adjustments
     * as bytes. All are captured in this exposure's ShootingInfo copy. */
    local[17]=*(const uint16_t *)(shot+0x770)|((uint32_t)shot[0x7b6]<<16);
#if M10V_BORDER_SHOT
    if(m10v_border_shot_read(recipe,&local[18])!=1)return;
#else
    local[18]=0;
#endif
    uint32_t hdf;
    if(!m10v_hdf_shot_read(recipe,&hdf))hdf=255;
    local[18]|=hdf<<8;
    local[18]|=((uint32_t)shot[0x76d]<<16)|((uint32_t)shot[0x76e]<<24);
    uint8_t *hash=(uint8_t *)(local+19);
    for(uint32_t i=0;i<32;i++){
        hash[i]=0;
        hash[32+i]=photo_catalog[i];
        hash[64+i]=photo_renderer[i];
    }
    if(M10V_CUSTOM(state->slots[slot].film)&&!m10v_camera_library_custom_hash(state,slot,hash))return;
    local[43]=m10v_sd_crc((const uint8_t *)local,sizeof(local)-4);
    for(uint32_t i=1;i<sizeof(local)/4;i++)payload[i]=local[i];
    __atomic_store_n(payload,PHOTO_RECIPE_MAGIC,__ATOMIC_RELEASE);
}
#endif
#if M10V_ISP_NATIVE_LOOK
#include "m10v_isp_native_look.h"
#endif
#ifndef M10V_ISP_RECIPE_COLOR_OBSERVER
#define M10V_ISP_RECIPE_COLOR_OBSERVER 1
#endif
#ifndef M10V_ISP_RECIPE_COLOR_PRODUCER
#define M10V_ISP_RECIPE_COLOR_PRODUCER 0
#endif
#if M10V_ISP_SHARED_HDF
extern void m10v_hdf_task_snapshot(uint32_t);
extern uint32_t m10v_hdf_settings(uint32_t,uint32_t);
extern void m10v_hdf_done(uint32_t,uint32_t,uint32_t);
#endif
_Static_assert(sizeof(m10v_isp_recipe_color)==M10V_SAVE_COLOR_BYTES,"recipe color extent");
_Static_assert(sizeof(m10v_stamp_recipe)==M10V_SAVE_STAMP_BYTES,"stamp extent");
_Static_assert(M10V_SAVE_COLOR_OFFSET+M10V_SAVE_COLOR_BYTES<=M10V_CAPTURE_RAW_TOKEN_OFFSET,"color before RAW token");
_Static_assert(M10V_CAPTURE_RAW_TOKEN_OFFSET+M10V_CAPTURE_RAW_TOKEN_BYTES<=M10V_SAVE_STAMP_OFFSET,"RAW and HDF before stamp owner");
_Static_assert(M10V_SAVE_STAMP_OFFSET+M10V_SAVE_STAMP_BYTES==M10V_SAVE_CUSTOM_ISP_OFFSET,"stamp before custom ISP");
#if M10V_PURE_ISP_EFFECTS
_Static_assert(M10V_SAVE_CUSTOM_ISP_OFFSET+M10V_SAVE_CUSTOM_ISP_BYTES==M10V_ISP_EFFECTS_SHOT_OFFSET&&
    M10V_ISP_EFFECTS_SHOT_OFFSET+M10V_ISP_EFFECTS_SHOT_BYTES+(M10V_TORN_ENABLED?32u:0u)==M10V_SAVE_RECIPE_CORE_BYTES,"pure ISP allocation extent");
#else
_Static_assert(M10V_SAVE_CUSTOM_ISP_OFFSET+M10V_SAVE_CUSTOM_ISP_BYTES==M10V_SAVE_RECIPE_EXTENDED_BYTES,"custom ISP allocation extent");
#endif
#if M10V_ISP_RECIPE_COLOR_PRODUCER || M10V_ISP_LIVE_COLOR
static int config_ram(uintptr_t p,uint32_t bytes){return !(p&3)&&p>=0x55000000u&&p<=0x80000000u-bytes;}
#endif
#if M10V_ISP_LIVE_COLOR
/* Original UI Property singleton: 5320b31c returns 55063f30 only after
 * guard55063ed0. Shooting setters5327b394/b3b4/b3d4 write data+1c2/4/6
 * synchronously; getter53244284 selects the bank via data+1c0. This UI
 * commit precedes the backend copy used by53549ee8, which camera logs show
 * can still describe the previous film on the first exposure. Borrow scalar
 * bytes only: no singleton initialization, mutex, allocation or retained data. */
static uint32_t ui_shooting_tone(void){
    if(!(*(const volatile uint32_t *)0x55063ed0u&1u))return 0;
    uintptr_t data=__atomic_load_n((const uint32_t *)0x55063f34u,__ATOMIC_ACQUIRE);
    if(!config_ram(data,0x1c8))return 0;
    const volatile uint8_t *p=(const volatile uint8_t *)data;
    uint32_t bank=p[0x1c0];if(bank>2)return 0;
    uint32_t tone=p[0x1c2+bank*2];
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if(data!=__atomic_load_n((const uint32_t *)0x55063f34u,__ATOMIC_RELAXED)||
       bank!=p[0x1c0]||tone!=p[0x1c2+bank*2]||
       !(*(const volatile uint32_t *)0x55063ed0u&1u))return 0;
    return m10v_tone_valid(tone)?tone:0;
}
/* Original active-tone getter 532bd6b4 -> 53549ee8 -> 5355155c.
 * Singleton53525d5c owns guard553458ac and backend553458b0; ctor53543198
 * installs vptr53d1a528 and config+518. Config[0] is committed after5355198c.
 * Its retained singleton owns the two configuration buffers; we borrow them
 * only during this read and never initialize or retain a backend pointer.
 * Only a fallback when the UI Property is unavailable. Never assume this
 * backend is newer than the front-end selection. Read without its mutex;
 * reject a concurrent buffer swap and preserve the frame's own tone on failure. */
static uint32_t committed_tone(uint32_t fallback){
    uint32_t ui=ui_shooting_tone();if(ui)return ui;
    if(!(*(const volatile uint32_t *)0x553458acu&1u))return fallback;
    uintptr_t backend=*(const volatile uint32_t *)0x553458b0u;
    if(!config_ram(backend,0x51c)||*(const volatile uint32_t *)backend!=0x53d1a528u)return fallback;
    uintptr_t config=*(const volatile uint32_t *)(backend+0x518u);
    if(!config_ram(config,8))return fallback;
    uintptr_t current=__atomic_load_n((const uint32_t *)config,__ATOMIC_ACQUIRE);
    if(!config_ram(current,0x1040))return fallback;
    uint32_t tone=*(const volatile uint8_t *)(current+0x77cu);
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if(current!=__atomic_load_n((const uint32_t *)config,__ATOMIC_RELAXED)||
       config!=*(const volatile uint32_t *)(backend+0x518u)||
       backend!=*(const volatile uint32_t *)0x553458b0u)return fallback;
    return m10v_tone_valid(tone)?tone:fallback;
}
#endif
static uint32_t selected_tone(const m10v_isp_recipe_color *s,uint32_t frame_tone){
    return s->selected_tone?s->selected_tone:frame_tone;
}
static m10v_isp_recipe_color *owned(void *recipe){
    uintptr_t address=(uintptr_t)recipe;
    if((address&3)||address<0x55000000u||address>0x80000000u-M10V_SAVE_RECIPE_EXTENDED_BYTES||
       *(uint32_t *)recipe!=0x53d0fc90u)return 0;
    /* Factory extension initializes trace first; never probe beyond stock
     * object based on a coincidental vptr alone. Integration installs the sole
     * factory allocation hook together with this module. */
    if(*(uint32_t *)((uint8_t *)recipe+M10V_SAVE_RECIPE_BYTES)!=M10V_SAVE_TRACE_MAGIC)return 0;
    return (m10v_isp_recipe_color *)((uint8_t *)recipe+M10V_SAVE_COLOR_OFFSET);
}
static m10v_isp_recipe_color *from_context(const void *context){
    if(!context)return 0;
    uintptr_t parameters=((const uint32_t *)context)[0x30/4];
    if(parameters<0x1a8)return 0;
    return owned((void *)(parameters-0x1a8));
}
#if M10V_RAW_DEVELOPMENT
#define M10V_ISP_RECIPE_RAW_MAGIC 0x31574152u
#define M10V_RAW_CARRIER_TONE 25u
static int raw_mode(uint32_t mode){return mode-9u<=3u;}
int m10v_isp_frame_raw_supported(uint32_t film){
 return !M10V_RAINBOW(film)&&film!=M10V_CHAR_ID&&film!=M10V_PIXEL_ID&&supported(film,0);
}
int m10v_isp_frame_raw_snapshot(void *recipe,uint32_t mode,uint32_t code){
 m10v_isp_recipe_color *s=owned(recipe);
 if(!s||!raw_mode(mode)||s->busy)return 0;
 s->magic=0;
 uint32_t si=*(const uint32_t *)((const uint8_t *)recipe+0x44c8u);
 m10v_film_identity *lease=m10v_film_identity_owned(si);
 if(!lease)return 0;
#if M10V_PHOTO_RECIPE
 /* RAW development owns its current native controls, even when a pool
  * lease previously carried a captured film's frozen adjustments. */
 m10v_adjust_isp_clear(si);
 uint32_t *payload=m10v_photo_recipe_owned(si,lease);
 if(payload)__atomic_store_n(payload,0,__ATOMIC_RELEASE);
#endif
 __atomic_store_n(&lease->magic,0,__ATOMIC_RELEASE);
 m10v_recorded_film film;
 if(!m10v_recorded_film_read(code,&film)||film.bank||
    !m10v_isp_frame_raw_supported(film.id))return 0;
 s->version=1;s->bytes=sizeof(*s);s->status=M10V_ISP_RECIPE_READY;
 s->si=si;s->info=0;s->tuning=0;s->tone=0;s->selected_tone=0;
 s->raw.code=code;s->raw.mode=mode;s->raw.generation=lease->generation;
 s->magic=M10V_ISP_RECIPE_RAW_MAGIC;
 return 1;
}
static m10v_film_identity *raw_lease(const m10v_isp_recipe_color *s,const void *context){
 uintptr_t recipe=(uintptr_t)s-M10V_SAVE_COLOR_OFFSET;
 if((uintptr_t)context!=recipe+0x96cu||
    *(const uint32_t *)(recipe+0x18u)!=s->raw.mode||
    *(const uint32_t *)(recipe+0x44c8u)!=s->si||
    ((const uint32_t *)context)[0x34/4]!=s->si)return 0;
 m10v_film_identity *lease=m10v_film_identity_owned(s->si);
 return lease&&lease->generation==s->raw.generation?lease:0;
}
static int raw_begin(m10v_isp_recipe_color *s,const void *context,void *tuning,void *info){
 if(s->version!=1||s->bytes!=sizeof(*s)||s->busy||!tuning||!info||
    *(const uint32_t *)tuning!=0x53dbd8a0u||
    ((const uint8_t *)info)[0x82acu]!=0||
    ((const uint32_t *)info)[0x82d0u/4]!=s->si)return 0;
 m10v_film_identity *lease=raw_lease(s,context);
 if(!lease)return 0;
 /* A repeated Make must earn its own completed identity again. */
 if(s->raw.mode==12u)__atomic_store_n(&lease->magic,0,__ATOMIC_RELEASE);
 uint8_t *shot=(void *)(uintptr_t)s->si;
 s->tone=shot[0x77c];
 s->info=(uint32_t)(uintptr_t)info;s->tuning=(uint32_t)(uintptr_t)tuning;
 s->busy=1;
 /* This synchronous Still Make call owns the recipe's leased SI. Only
  * its native parameter reads see the neutral carrier. Restore the stock
  * tone before any subsequent processing or original metadata writer. */
 shot[0x77c]=M10V_RAW_CARRIER_TONE;
 return 1;
}
static int raw_finish(m10v_isp_recipe_color *s,const void *context){
 if(!s->busy)return 0;
 m10v_film_identity *lease=raw_lease(s,context);
 void *info=(void *)(uintptr_t)s->info;
 const uint8_t *tuning=(const void *)(uintptr_t)s->tuning;
 s->busy=0;s->info=0;s->tuning=0;
 s->status=M10V_ISP_RECIPE_REJECTED;
 /* Even a rejected context must release the temporary carrier if this
  * exact SI lease is still valid. Never write to a returned or reused SI. */
 m10v_film_identity *owner=m10v_film_identity_owned(s->si);
 if(!owner||owner->generation!=s->raw.generation)return 0;
 uint8_t *shot=(void *)(uintptr_t)s->si;
 shot[0x77c]=(uint8_t)s->tone;
 if(!lease||((const uint8_t *)info)[0x82acu]!=0||
    ((const uint32_t *)info)[0x82d0u/4]!=s->si)return 0;
 uint32_t film=s->raw.code-M10V_RECORDED_BUILTIN_BASE;
 uint32_t generation=s->si^s->raw.generation^s->raw.code;
 if(!generation)generation=1;
 m10v_isp_native_look look;
 const void *gamma=*(const void *const *)(tuning+0x17c);
 if(!m10v_isp_native_look_prepare(&look,film,0,generation)||
    !m10v_isp_native_look_apply(&look,gamma,info,shot[0x7be]==1)||
    !m10v_isp_native_look_matches(&look,film,0,generation))return 0;
 s->status=M10V_ISP_RECIPE_APPLIED;
 if(s->raw.mode==12u)identity_publish_code(lease,s->raw.code);
 return 1;
}
#endif
int m10v_isp_frame_recipe_snapshot(void *recipe,const m10v_library_state *state){
    m10v_isp_recipe_color *s=owned(recipe);
    if(!s||!m10v_library_valid(state))return 0;
    if(s->magic==M10V_ISP_RECIPE_COLOR_MAGIC&&s->busy)return 0;
    s->magic=0;
    custom_snapshot(s)->magic=0;
    ((m10v_stamp_recipe *)((uint8_t *)recipe+M10V_SAVE_STAMP_OFFSET))->magic=0;
    for(uint32_t i=0;i<sizeof(*state);i++)((uint8_t *)&s->state)[i]=((const uint8_t *)state)[i];
    s->version=1;s->bytes=sizeof(*s);s->status=M10V_ISP_RECIPE_READY;
    s->sequence=state->sequence;s->tone=0;s->selected_tone=0;s->si=0;
    s->info=0;s->tuning=0;s->busy=0;
#if M10V_ISP_NATIVE_GRAIN_MODE
    s->native_grain.magic=0;
#endif
    s->magic=M10V_ISP_RECIPE_COLOR_MAGIC;
    return 1;
}
uint32_t m10v_isp_frame_recipe_direction(void *recipe,uint32_t shooting){
    m10v_isp_recipe_color *s=owned(recipe);
    if(!s||s->magic!=M10V_ISP_RECIPE_COLOR_MAGIC||s->version!=1||s->bytes!=sizeof(*s)||s->status==M10V_ISP_RECIPE_MUTATING)return 0;
    const m10v_stamp_recipe *stamp=(const m10v_stamp_recipe *)((const uint8_t *)recipe+M10V_SAVE_STAMP_OFFSET);
    if(stamp->magic!=M10V_SAVE_STAMP_MAGIC||stamp->owner!=(uint32_t)(uintptr_t)recipe||stamp->shooting!=shooting||stamp->direction>3)return 0;
    return stamp->direction;
}
int m10v_isp_frame_recipe_state(void *recipe,m10v_library_state *out){
    m10v_isp_recipe_color *s=owned(recipe);
    if(!s||!out||s->status==M10V_ISP_RECIPE_MUTATING||s->magic!=M10V_ISP_RECIPE_COLOR_MAGIC||s->version!=1||s->bytes!=sizeof(*s))return 0;
    for(uint32_t i=0;i<sizeof(*out);i++)((uint8_t *)out)[i]=((const uint8_t *)&s->state)[i];
    return m10v_library_valid(out);
}
static int producer_mutating(m10v_isp_recipe_color *s){
 s->version=1;s->bytes=sizeof(*s);s->status=M10V_ISP_RECIPE_MUTATING;s->busy=0;s->selected_tone=0;s->magic=M10V_ISP_RECIPE_COLOR_MAGIC;return 0;
}
#if M10V_ROLL_NATIVE_DEVICE
#include "m10v_roll_device.h"
#define M10V_RENDER_PREVIEW(out,tone) m10v_camera_library_roll_preview((out),(tone))
#else
#define M10V_RENDER_PREVIEW(out,tone) m10v_camera_library_preview((out))
#endif
static int recipe_producer(void *recipe){
#if M10V_ISP_RECIPE_COLOR_PRODUCER
#if M10V_ISP_SHARED_HDF
    m10v_hdf_task_snapshot((uint32_t)(uintptr_t)recipe);
#endif
    m10v_isp_recipe_color *s=owned(recipe);
    if(!s)return 0;
#if M10V_BORDER_SHOT
    /* Independent of film carriers: stock ImageControl also gets borders.
     * Freeze before this first processing task is enqueued. */
    m10v_border_shot_freeze((uint32_t)(uintptr_t)recipe);
#endif
    if(s->magic==M10V_ISP_RECIPE_COLOR_MAGIC)return 1;
    /* Original5351ea9c receives THIS recipe in r1 before constructing and
     * sending its first processing packet. 5351ae2c is buffer retirement,
     * not processing submission. Freeze once; later commands/UI cannot
     * retarget this shot. The scheduler may hold backend locks, so this
     * helper only reads the already published owner cache: no FS/alloc/lock. */
    m10v_library_state state;
    if(m10v_camera_library_mutation_busy())return producer_mutating(s);
    uintptr_t si=*(const uint32_t *)((const uint8_t *)recipe+0x44c8u);
    if(!config_ram(si,0x94c))return 0;
    uint32_t producer_tone=((const volatile uint8_t *)si)[0x77c];
    if(!M10V_RENDER_PREVIEW(&state,producer_tone))return 0;
    if(state.reserved&510u)return producer_mutating(s);
#if M10V_PHOTO_RECIPE
    uint32_t adjustments=0,adjust_slot=m10v_tone_slot(producer_tone);
    if(adjust_slot<M10V_SLOT_COUNT&&!m10v_camera_library_adjustments(&state,adjust_slot,&adjustments))return producer_mutating(s);
#endif
    m10v_isp_frame_identity_clear((uint32_t)si);
    if(!m10v_tone_valid(producer_tone))return 0;
    if(m10v_camera_library_mutation_busy())return producer_mutating(s);
    m10v_library_state verify;
    if(!M10V_RENDER_PREVIEW(&verify,producer_tone)||verify.sequence!=state.sequence||verify.crc!=state.crc)return producer_mutating(s);
    if(si!=*(const uint32_t *)((const uint8_t *)recipe+0x44c8u)||
       producer_tone!=((const volatile uint8_t *)si)[0x77c])return producer_mutating(s);
    if(!m10v_isp_frame_recipe_snapshot(recipe,&state))return 0;
    /* The exposed frame owns its tone. UI Property can already name a later
     * shot by task submission; never use it to recolor a queued exposure. */
    s->selected_tone=(uint16_t)producer_tone;
#if M10V_PHOTO_RECIPE
    if(!m10v_adjust_isp_freeze((uint32_t)(uintptr_t)recipe,(uint32_t)si,adjustments))return producer_mutating(s);
#endif
    identity_publish((uint32_t)si,&state,producer_tone);
    uint32_t slot=m10v_tone_slot(producer_tone);
    if(slot<M10V_SLOT_COUNT&&M10V_CUSTOM(state.slots[slot].film)){
        custom_isp_snapshot *custom=custom_snapshot(s);
        if(m10v_camera_library_custom_profile(&state,slot,&custom->target))custom->magic=0x31505343u;
    }
    if(state.stamp||(state.reserved&1u)){
        /* Read this recipe's ShootingInfo, precisely the byte bound by the
         * official EXIF setter535f63d0. Never sample the live/UI singleton:
         * its direction can belong to a later exposure at this task ingress. */
        m10v_stamp_recipe *stamp=(m10v_stamp_recipe *)((uint8_t *)recipe+M10V_SAVE_STAMP_OFFSET);
        uint32_t direction=((const uint8_t *)si)[0xc8];
        stamp->owner=(uint32_t)(uintptr_t)recipe;stamp->shooting=(uint32_t)si;
        stamp->direction=direction<=3?direction:0;
        stamp->magic=M10V_SAVE_STAMP_MAGIC;
    }
    return 1;
#else
    (void)recipe;return 0;
#endif
}
int m10v_isp_frame_recipe_producer(void *recipe){
    if(m10v_dng_capture_stock_inline((uint32_t)(uintptr_t)recipe))return 0;
#if M10V_RAW_DEVELOPMENT
    m10v_isp_recipe_color *s=owned(recipe);
    if(s&&raw_mode(*(const uint32_t *)((const uint8_t *)recipe+0x18u)))return 0;
#endif
    int result=recipe_producer(recipe);
#if M10V_PURE_ISP_EFFECTS
    m10v_isp_effects_shot_freeze((uint32_t)(uintptr_t)recipe);
#endif
#if M10V_PHOTO_RECIPE
    if(result&&s&&s->status!=M10V_ISP_RECIPE_MUTATING)
        photo_recipe_freeze((uint32_t)(uintptr_t)recipe,
            *(const uint32_t *)((const uint8_t *)recipe+0x44c8u),&s->state,s->selected_tone);
#endif
#if M10V_DNG_CAPTURE
    m10v_dng_capture_attach((uint32_t)(uintptr_t)recipe);
#endif
    return result;
}
int m10v_isp_frame_recipe_begin(const void *context,void *tuning,void *info){
    if(m10v_dng_capture_stock_inline((uint32_t)(uintptr_t)context-0x96cu))return 0;
    m10v_isp_recipe_color *s=from_context(context);
#if M10V_RAW_DEVELOPMENT
    if(s&&s->magic==M10V_ISP_RECIPE_RAW_MAGIC)return raw_begin(s,context,tuning,info);
#endif
    if(!s||s->magic!=M10V_ISP_RECIPE_COLOR_MAGIC||s->version!=1||s->bytes!=sizeof(*s)||
       (s->status!=M10V_ISP_RECIPE_READY&&s->status!=M10V_ISP_RECIPE_APPLIED&&s->status!=M10V_ISP_RECIPE_OBSERVED)||s->busy||!tuning||!info||
       *(uint32_t *)tuning!=0x53dbd8a0u)return 0;
#if M10V_ISP_NATIVE_LOOK
    /* Native completion is consumed by this recipe's own JPEG. Cross-recipe
     * configurations keep their original software route until the ownership
     * transfer itself supplies an explicit completion handoff. Stock setup
     * writes R+99c=C+30, R+9a0=C+34: C begins at R+96c. */
    if((uintptr_t)context!=(uintptr_t)s-M10V_SAVE_COLOR_OFFSET+0x96cu)return 0;
#endif
    const uint8_t *f=info;
    uint32_t si=*(const uint32_t *)(f+0x82d0);
    if(f[0x82ac]>1||!si||((const uint32_t *)context)[0x34/4]!=si){
        s->status=M10V_ISP_RECIPE_MISMATCH;return 0;
    }
    const uint8_t *shot=(const uint8_t *)(uintptr_t)si;
    if(f[0x82ac])shot+=0x71248;
    /* Stock base neutralization only owns carrier frames. Never turn an
     * unrelated stock frame into a custom recipe because UI selection is newer. */
    uint32_t raw_tone=shot[0x77c];
    if(m10v_tone_slot(raw_tone)>=M10V_SLOT_COUNT)return 0;
    uint32_t tone=selected_tone(s,raw_tone),slot;
    if(m10v_tone_slot(tone)<M10V_SLOT_COUNT)slot=m10v_tone_slot(tone);
    else return 0;
    if(!s->state.slots[slot].film)return 0;
    /* Encoder identity is base SI even when tuning uses a stage1 sub-shot. */
    if(!s->selected_tone)s->selected_tone=(uint16_t)tone;
    s->tone=((const uint8_t *)(uintptr_t)si)[0x77c];s->si=si;
#if !M10V_ISP_RECIPE_COLOR_OBSERVER && !M10V_ISP_NATIVE_LOOK
    uint32_t film=s->state.slots[slot].film;
    if(film<34||film>65){s->status=M10V_ISP_RECIPE_UNSUPPORTED;return 0;}
    uint16_t knots[99];
    if(m10v_library_tables(film,s->target.matrix_q13,s->target.post_q9,
                           &s->target.curves[0][0],knots)){
        s->status=M10V_ISP_RECIPE_REJECTED;return 0;
    }
#else
    (void)slot;
#endif
    s->info=(uint32_t)(uintptr_t)info;s->tuning=(uint32_t)(uintptr_t)tuning;
    s->busy=1;return 1;
}
#if M10V_ISP_NATIVE_LOOK
#if M10V_PHOTO_RECIPE || M10V_EXTERNAL_AGE
extern int m10v_adjust_isp_age(m10v_isp_frame_target *,uint32_t);
#else
#include "m10v_age_isp.inc"
#endif
#endif
int m10v_isp_frame_recipe_finish(const void *context){
    if(m10v_dng_capture_stock_inline((uint32_t)(uintptr_t)context-0x96cu))return 0;
    m10v_isp_recipe_color *s=from_context(context);
#if M10V_RAW_DEVELOPMENT
    if(s&&s->magic==M10V_ISP_RECIPE_RAW_MAGIC)return raw_finish(s,context);
#endif
    if(!s||s->magic!=M10V_ISP_RECIPE_COLOR_MAGIC||!s->busy)return 0;
    void *info=(void *)(uintptr_t)s->info;
    const uint8_t *tuning=(const uint8_t *)(uintptr_t)s->tuning;
    s->info=0;s->tuning=0;s->busy=0;
    if(!info||!tuning||*(const uint32_t *)tuning!=0x53dbd8a0u){s->status=M10V_ISP_RECIPE_MISMATCH;return 0;}
#if M10V_ISP_RECIPE_COLOR_OBSERVER
    s->status=M10V_ISP_RECIPE_OBSERVED;return 1;
#else
    const void *gamma=*(const void *const *)(tuning+0x17c);
    /* Original536dc474..494 derives context color space from shot+7be==1.
     * The temporary Still Make stack context has returned; retain no pointer. */
    const uint8_t *shot=(const uint8_t *)(uintptr_t)s->si;
    if(((const uint8_t *)info)[0x82ac])shot+=0x71248;
    uint32_t cs=shot[0x7be]==1;
#if M10V_ISP_NATIVE_LOOK
    uint32_t tone=selected_tone(s,s->tone);
    uint32_t slot=m10v_tone_slot(tone);
    uint32_t film=s->state.slots[slot].film;
    if(M10V_CUSTOM(film)){
        custom_isp_snapshot *custom=custom_snapshot(s);
        int result=custom->magic==0x31505343u&&m10v_isp_frame_apply(gamma,info,&custom->target,cs);
        s->status=result?M10V_ISP_RECIPE_APPLIED:M10V_ISP_RECIPE_UNSUPPORTED;
        return result;
    }
    /* Still and live color use the same fitted ISP profiles. Spatial Pixel
     * World and Charmera's exact pairwise palette remain software effects;
     * their live approximation must never authorize skipping those effects. */
    if(film==M10V_CHAR_ID||film==M10V_PIXEL_ID){s->status=M10V_ISP_RECIPE_UNSUPPORTED;return 0;}
    uint32_t exposure=(film==67||film==68)?s->state.effects[slot].film_exposure:0;
    uint32_t generation=(uint32_t)(uintptr_t)s^s->si^s->sequence;
    if(!generation)generation=1;
    m10v_isp_native_look look;
    int result=m10v_isp_native_look_prepare(&look,film,exposure,generation)&&
        m10v_adjust_isp_age(&look.target,M10V_EXPIRY(&s->state))&&
        m10v_isp_native_look_apply(&look,gamma,info,cs)&&
        m10v_isp_native_look_matches(&look,film,exposure,generation);
#else
    int result=m10v_isp_frame_apply(gamma,info,&s->target,cs);
#endif
    s->status=result?M10V_ISP_RECIPE_APPLIED:M10V_ISP_RECIPE_REJECTED;
    return result;
#endif
}

uint32_t m10v_isp_frame_recipe_completed(void *recipe,uint32_t shooting,uint32_t tone,const m10v_library_state *state){
#if M10V_ISP_NATIVE_LOOK
    m10v_isp_recipe_color *s=owned(recipe);
    if(!s||!state||!shooting||s->magic!=M10V_ISP_RECIPE_COLOR_MAGIC||s->version!=1||s->bytes!=sizeof(*s)||
       s->busy||
       !m10v_library_valid(state)||s->sequence!=state->sequence)return 0;
    for(uint32_t i=0;i<sizeof(*state);i++)if(((const uint8_t *)state)[i]!=((const uint8_t *)&s->state)[i])return 0;
    uint32_t completed=s->status==M10V_ISP_RECIPE_APPLIED&&s->si==shooting&&s->tone==tone?M10V_NATIVE_COLOR:0;
#if M10V_ISP_NATIVE_GRAIN_MODE
#if M10V_PURE_ISP_EFFECTS
    m10v_isp_effects_shot_snapshot pure;
    if(m10v_isp_effects_shot_read((uint32_t)(uintptr_t)recipe,&pure)&&pure.planned&&!pure.failed&&
       pure.source_si==shooting&&(pure.native_completed&M10V_ISP_EFFECTS_NATIVE_GRAIN))completed|=M10V_NATIVE_GRAIN;
#else
    uint32_t effective=selected_tone(s,tone);
    uint32_t slot=m10v_tone_slot(effective);
    if(slot<M10V_SLOT_COUNT&&s->native_grain.magic==0x374e5247u&&s->native_grain.si==shooting&&s->native_grain.tone==tone&&s->native_grain.done&&
       s->native_grain.grain==state->slots[slot].grain)completed|=M10V_NATIVE_GRAIN;
#endif
#endif
    return completed;
#else
    (void)recipe;(void)shooting;(void)tone;(void)state;return 0;
#endif
}

#if M10V_ISP_NATIVE_GRAIN_MODE
static int grain_ram(uintptr_t p,uint32_t bytes){return !(p&3)&&p>=0x55000000u&&p<=0x80000000u-bytes;}
static m10v_isp_recipe_color *grain_owner(const void *context){
    if(!grain_ram((uintptr_t)context,0x40)||*(const uint32_t *)context!=0x53d0fc60u)return 0;
    m10v_isp_recipe_color *s=from_context(context);
    uint32_t si=((const uint32_t *)context)[0x34/4];
    if(s&&(uintptr_t)context!=(uintptr_t)s-M10V_SAVE_COLOR_OFFSET+0x4320u)return 0;
    if(!s||s->magic!=M10V_ISP_RECIPE_COLOR_MAGIC||s->version!=1||s->bytes!=sizeof(*s)||s->busy||!grain_ram(si,0x94c)||!m10v_library_valid(&s->state))return 0;
    return s;
}
#endif
uint32_t m10v_isp_frame_recipe_grain_settings(const void *context,void *params,uint32_t execution){
    if(m10v_dng_capture_stock_inline((uint32_t)(uintptr_t)context-0x4320u)){
        /* Native constructors clear only this field's low byte. Remove all
         * four bytes of our previous private owner before native execution;
         * preserve the original body grain/clarity parameter values. */
        uintptr_t p=(uintptr_t)params;
        if(!(p&3u)&&p>=0x55000000u&&p<=0x80000000u-0x34u)
            *(uint32_t *)(p+0x20u)=0;
        return 0;
    }
#if M10V_ISP_NATIVE_GRAIN_MODE
#if M10V_PURE_ISP_EFFECTS
    /* Invalid ownership also fails closed with respect to the original RNG. */
    if(grain_ram((uintptr_t)params,0x34)){
        ((uint32_t*)params)[0x20/4]=0;
        uint32_t values=((const uint32_t*)params)[0x10/4];
        if(grain_ram(values,12))((int16_t*)(uintptr_t)values)[2]=0;
    }
#endif
    if(execution>1||!grain_ram((uintptr_t)context,0x40)||*(const uint32_t *)context!=0x53d0fc60u||!grain_ram((uintptr_t)params,0x34))return 0;
    uint32_t hdf=0;
#if M10V_ISP_SHARED_HDF
    hdf=m10v_hdf_settings((uint32_t)(uintptr_t)context,(uint32_t)(uintptr_t)params);
#endif
#if M10V_PURE_ISP_EFFECTS
    uint32_t source=((const uint32_t*)context)[0x30/4];
    if(source<0x1a8u)return hdf;
    uint32_t recipe=source-0x1a8u,si=((const uint32_t*)context)[0x34/4];
    if((uintptr_t)context!=recipe+0x4320u||!grain_ram(si,0x94c)||
       !grain_ram(recipe,M10V_SAVE_RECIPE_EXTENDED_BYTES)||
       *(const uint32_t*)(uintptr_t)(recipe+0x44c8u)!=si)return hdf;
    m10v_isp_recipe_color *s=grain_owner(context);
    uint32_t native_grain=*(const uint8_t*)(uintptr_t)(si+0x795u);
    /* Stock menu795 is already the native reversed argument:1 strong,
     * 3 weak. M10V slot data instead uses1 weak,3 strong. */
    uint32_t strength=native_grain>3u?4u:native_grain?4u-native_grain:0u;
    if(s){
        uint32_t tone=*(const uint8_t*)(uintptr_t)(si+0x77cu);
        uint32_t slot=m10v_tone_slot(selected_tone(s,tone));
        if(slot<M10V_SLOT_COUNT&&s->state.slots[slot].film){
            strength=s->state.slots[slot].grain;
        }
    }
    return hdf|m10v_isp_effects_pipeline_settings(recipe,si,params,strength);
#else
    uint32_t si=((const uint32_t *)context)[0x34/4];
    if(!grain_ram(si,0x94c))return hdf;
    m10v_isp_recipe_color *s=grain_owner(context);
    uint32_t tone=*(const uint8_t *)(uintptr_t)(si+0x77c);
    if(m10v_tone_slot(tone)>=M10V_SLOT_COUNT)return hdf;
    uint32_t effective=s?selected_tone(s,tone):tone,slot;
    slot=m10v_tone_slot(effective);if(slot>=M10V_SLOT_COUNT)return hdf;
    uintptr_t values=((const uint32_t *)params)[0x10/4];
    if(!grain_ram(values,12))return hdf;
    /* The carrier's original menu grain is not the queued custom grain. If
     * ownership/planning rejects, keep grain off; never run a CPU fallback. */
    ((int16_t *)values)[2]=0;
    if(!s||!s->state.slots[slot].film)return hdf;
    /* Palette/cell renderers overwrite upstream grain. No software fallback.
     * Imported old records remain readable; shared HDF remains independent. */
    if(s->state.slots[slot].film==M10V_PIXEL_ID||s->state.slots[slot].film==M10V_CHAR_ID){
        s->native_grain.planned=0;s->native_grain.armed=0;s->native_grain.done=0;
        return hdf;
    }
    uint32_t grain=s->state.slots[slot].grain,size=0;
    if(grain>3)return hdf;
    if(execution){
        if(s->native_grain.magic!=0x374e5247u||!s->native_grain.planned||s->native_grain.si!=si||s->native_grain.tone!=tone||s->native_grain.grain!=grain||s->native_grain.size!=size)return hdf;
        s->native_grain.armed=1;s->native_grain.done=0;s->native_grain.noise_ready=0;
    }else{
        s->native_grain.magic=0x374e5247u;s->native_grain.si=si;s->native_grain.tone=tone;s->native_grain.grain=grain;s->native_grain.size=size;
        s->native_grain.planned=1;s->native_grain.armed=0;s->native_grain.noise_ready=0;s->native_grain.done=0;
    }
    ((int16_t *)values)[2]=(int16_t)(grain?4-grain:0);
    return grain!=0||hdf;
#endif
#else
    (void)context;(void)params;(void)execution;return 0;
#endif
}
void m10v_isp_frame_recipe_grain_done(const void *context,const void *params,uint32_t result){
    if(m10v_dng_capture_stock_inline((uint32_t)(uintptr_t)context-0x4320u))return;
#if M10V_ISP_SHARED_HDF
    m10v_hdf_done((uint32_t)(uintptr_t)context,(uint32_t)(uintptr_t)params,result);
#endif
#if M10V_ISP_NATIVE_GRAIN_MODE
    m10v_isp_recipe_color *s=grain_owner(context);
#if M10V_PURE_ISP_EFFECTS
    if(!s)return;
    uint32_t source=((const uint32_t*)context)[0x30/4];
    m10v_isp_effects_shot_snapshot shot;
    s->native_grain.done=result==1&&source>=0x1a8u&&
        m10v_isp_effects_shot_read(source-0x1a8u,&shot)&&shot.planned&&!shot.failed&&
        shot.source_si==((const uint32_t*)context)[0x34/4]&&
        (shot.native_completed&M10V_ISP_EFFECTS_NATIVE_GRAIN)!=0;
#else
    if(!s||s->native_grain.magic!=0x374e5247u||!s->native_grain.armed)return;
    uintptr_t values=grain_ram((uintptr_t)params,0x34)?((const uint32_t *)params)[0x10/4]:0;
    s->native_grain.done=result==1&&s->native_grain.grain&&grain_ram(values,12)&&
      ((const int16_t *)values)[2]==(int16_t)(4-s->native_grain.grain)&&s->native_grain.si==((const uint32_t *)context)[0x34/4];
    s->native_grain.armed=0;
#endif
#else
    (void)context;(void)params;(void)result;
#endif
}

/* Original5365c13c selects Live Make for phases1 AND2; phases0/3 use
 * different tuning objects. Both Live phases read the embedded SI+71248.
 * Only the LiveView Make vtable callback calls this. It updates bounded ISP
 * parameter banks, never photo pixels, live buffers, filesystem or graph queues. */
int m10v_isp_frame_live_color(void *tuning,void *info){
#if M10V_ISP_LIVE_COLOR
    uintptr_t a=(uintptr_t)tuning,f=(uintptr_t)info;
    if((a&3)||(f&3)||a<0x55000000u||a>0x80000000u-0x400u||f<0x55000000u||f>0x80000000u-0x9000u||
       *(const uint32_t *)tuning!=0x53dbd938u)return 0;
    const uint8_t *frame=info;
    uint32_t si=*(const uint32_t *)(frame+0x82d0);
    if((frame[0x82ac]!=1&&frame[0x82ac]!=2)||!si||si<0x55000000u||si>0x80000000u-0x80000u)return 0;
    const uint8_t *shot=(const uint8_t *)(uintptr_t)si+(frame[0x82ac]?0x71248:0);
    uint32_t raw_tone=shot[0x77c];
#if M10V_PHOTO_RECIPE
    uint32_t *candidate=(uint32_t *)((uint8_t *)tuning+0x210);
    uint32_t preview=*candidate&255u;
    *candidate=preview?0x100u:0;
    if(preview){
        if(m10v_tone_slot(preview)>=M10V_SLOT_COUNT)return 0;
        raw_tone=preview;
    }
#endif
    /* Original base hook neutralizes only raw carrier frames. Preserve stock
     * routing until SI itself enters that range, even if UI has moved ahead. */
    if(m10v_tone_slot(raw_tone)>=M10V_SLOT_COUNT)return 0;
    uint32_t tone=committed_tone(raw_tone);
#if M10V_PHOTO_RECIPE
    if(preview)tone=preview;
#endif
    uint32_t slot=m10v_tone_slot(tone);
    if(slot>=M10V_SLOT_COUNT)return 0;
    m10v_library_state state;if(!M10V_RENDER_PREVIEW(&state,raw_tone))return 0;
    uint32_t film=state.slots[slot].film,exposure=(film==67||film==68)?state.effects[slot].film_exposure:0;
    if(M10V_CUSTOM(film)){
        m10v_isp_frame_target target;
        return m10v_camera_library_custom_profile(&state,slot,&target)&&
            m10v_isp_frame_apply(*(const void *const *)((const uint8_t *)tuning+0x17c),info,&target,shot[0x7be]==1);
    }
    if(film==M10V_CHAR_ID)exposure=state.effects[slot].reserved[1];
    m10v_isp_native_look look;
    return m10v_isp_native_look_prepare(&look,film,exposure,state.sequence+1u)&&
        m10v_adjust_isp_age(&look.target,M10V_EXPIRY(&state))&&
        m10v_isp_native_look_apply(&look,*(const void *const *)((const uint8_t *)tuning+0x17c),info,shot[0x7be]==1);
#else
    (void)tuning;(void)info;return 0;
#endif
}

void m10v_isp_frame_live_prepare(void *tuning,const void *info){
#if M10V_ISP_LIVE_COLOR
    uintptr_t a=(uintptr_t)tuning,f=(uintptr_t)info;
    if((a&3)||(f&3)||a<0x55000000u||a>0x80000000u-0x400u||f<0x55000000u||f>0x80000000u-0x9000u||*(const uint32_t *)tuning!=0x53dbd938u)return;
#if M10V_PHOTO_RECIPE
    uint32_t *slot=(uint32_t *)((uint8_t *)tuning+0x210);
    *slot&=0x100u;
    *(uint32_t *)((uint8_t *)tuning+0x214)=0;
#endif
    const uint8_t *frame=info;uint32_t si=*(const uint32_t *)(frame+0x82d0);
    if((frame[0x82ac]!=1&&frame[0x82ac]!=2)||si<0x55000000u||si>0x80000000u-0x80000u)return;
    uint32_t raw_tone=*((const uint8_t *)(uintptr_t)si+(frame[0x82ac]?0x71248:0)+0x77c);
    m10v_library_state state;
#if M10V_PHOTO_RECIPE
    uint32_t candidate=m10v_camera_library_adj_tone();
    if(m10v_tone_valid(candidate)){
        *slot|=candidate;
        if(candidate>=25)((uint8_t *)tuning)[0x1a8]=255;
        if(M10V_RENDER_PREVIEW(&state,candidate))m10v_adjust_isp_live(tuning,&state,candidate);
        return;
    }
#endif
    uint32_t raw_slot=m10v_tone_slot(raw_tone);
    /* Clear the previous custom banks even when current UI tone is stock.
     * Raw stock frames remain entirely outside our base-neutralization route. */
    if(raw_slot<M10V_SLOT_COUNT&&M10V_RENDER_PREVIEW(&state,raw_tone)&&state.slots[raw_slot].film>=33){
#if M10V_PHOTO_RECIPE
        m10v_adjust_isp_live(tuning,&state,raw_tone);
#endif
        /* Original Live Make otherwise reuses already written frame banks.
         * Invalidate only its internal cached-tone byte; original Make restores
         * it from unmodified SI and reconstructs clean base parameters. */
        ((uint8_t *)tuning)[0x1a8]=255;
    }
#else
    (void)tuning;(void)info;
#endif
}
