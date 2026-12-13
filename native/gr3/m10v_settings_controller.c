/* Exact GR III 2.10 BaseController ownership adapter. Not enabled until the
 * separately audited root/factory patches and key mapping are installed. */
#include "m10v_tone.h"
#include "m10v_settings_controller.h"
#if M10V_COMPANION_ENABLED
#include "m10v_companion_owner.h"
#if M10V_LIVE_NATIVE_DEVICE
#include "m10v_live_camera.h"
#endif
#endif
#include "m10v_debug.h"
#if M10V_PHOTO_RECIPE && M10V_MENU_HUB
#include "m10v_film_wb.h"
#include "m10v_dng_filter_camera.h"
#endif
#include "m10v_sd_library.h"
#include "m10v_film_card.h"
#include "m10v_film_directory.h"
#include "m10v_zoom_camera.h"
#if M10V_ADJ_EXTRA_CAMERA
#include "m10v_adj_extra_camera.h"
#define M10V_SETTINGS_ADJ_EXTRA 10u
static const uint8_t adj_extra_functions[]={
 M10V_ADJ_EXTRA_GUIDES,M10V_ADJ_EXTRA_FILM,M10V_ADJ_EXTRA_EFFECTS,M10V_ADJ_EXTRA_ASPECT,20,
#if M10V_BORDER_ENABLED
 M10V_ADJ_EXTRA_BORDER,
#endif
};
static uint32_t adj_function(uint32_t index){
 const volatile uint8_t *stock=(const volatile uint8_t *)M10V_ADJ_EXTRA_STOCK_LIST;
 if(index<M10V_ADJ_EXTRA_STOCK_CHOICES)return stock[index];
 return adj_extra_functions[index-M10V_ADJ_EXTRA_STOCK_CHOICES];
}
#endif
#if M10V_GUIDES_CAMERA
#include "m10v_guides_camera.h"
#endif
#ifndef M10V_AB_ENABLED
#define M10V_AB_ENABLED 1
#endif
/* Keep one auditable ARM gate without optimizing away the shared lifecycle. */
__attribute__((noinline)) uint32_t m10v_settings_controller_ab_available(void){
 uint32_t value;__asm__ volatile("mov %0, %1":"=r"(value):"I"(M10V_AB_ENABLED));return value;
}
#ifndef M10V_HALF_PAIR_ENABLED
#define M10V_HALF_PAIR_ENABLED 0
#endif
#if M10V_HALF_PAIR_ENABLED
#include "m10v_half_pair_camera.h"
#endif
#if M10V_TORN_ENABLED
#include "m10v_torn_overlay.h"
#endif
#ifndef M10V_LIVE_COLOR
#define M10V_LIVE_COLOR 0
#endif
typedef uint32_t (*fn1)(uint32_t);
typedef uint32_t (*fn2)(uint32_t,uint32_t);
typedef uint32_t (*fn3)(uint32_t,uint32_t,uint32_t);
extern uint32_t m10v_settings_factory_original(uint32_t,uint32_t);
extern uint32_t m10v_settings_top_dtor_original(uint32_t);
extern uint32_t m10v_settings_controller_vtable(void);
static int load(void *ctx,m10v_library_state *s){(void)ctx;return m10v_camera_library_load(s);}
static uint32_t extent(void *ctx){(void)ctx;return m10v_sd_camera_directory_extent();}
static uint32_t item(void *ctx,uint32_t i){(void)ctx;return m10v_sd_camera_directory_item(i);}
static int install(void *ctx,uint32_t i,uint32_t id,uint32_t slot){
 (void)ctx;m10v_library_state state;
 if(m10v_camera_library_load(&state)<0||!m10v_camera_library_mutation_begin())return -1;
 int result=m10v_sd_camera_directory_install(i,id,slot);
 m10v_camera_library_load(&state);m10v_camera_library_mutation_end(&state);return result;
}
static int remove_film(void *ctx,uint32_t slot){
 (void)ctx;m10v_library_state fresh;
 if(m10v_camera_library_load(&fresh)<0)return -1;
 if(!m10v_camera_library_mutation_begin())return -1;
 int r=m10v_camera_library_remove(&fresh,slot);
 if(r){m10v_camera_library_mutation_end(&fresh);return r;}
 uint32_t root=((uint32_t (*)(void))0x5320ad88u)(),model=((fn1)0x5320ba9cu)(root);
 uint8_t *m=(uint8_t *)(uintptr_t)model;uint8_t prior=m[0x1b];m[0x1b]=0;
 uint32_t tone=((fn1)0x532bd6b4u)(model),bank=((fn1)0x532bd6d4u)(model),active=m10v_tone_slot(tone);
 if(!bank&&active<M10V_SLOT_COUNT&&active>=slot){
  if(M10V_APPENDED_SLOTS)((fn2)0x532bd61cu)(model,0);
  ((fn2)0x532c26c0u)(model,active==slot?11:m10v_slot_tone(active-1));
 }
 m[0x1b]=prior;m10v_camera_library_mutation_end(&fresh);return 0;
}
static int stamp(void *ctx,uint32_t enabled,uint32_t format,uint32_t corner,uint32_t color){
 (void)ctx;m10v_library_state fresh;
 if(m10v_camera_library_load(&fresh)<0)return -1;
 return m10v_camera_library_stamp(&fresh,enabled,format,corner,color);
}
static int film_name_stamp(void *ctx,uint32_t enabled){
 (void)ctx;m10v_library_state fresh;
 if(m10v_camera_library_load(&fresh)<0)return -1;
 return m10v_camera_library_film_name_stamp(&fresh,enabled);
}
extern unsigned m10v_zoom_live_slot(void);
extern int m10v_zoom_live_apply(unsigned);
#if M10V_MENU_HUB
/* Keep the size-optimized ARM operation table's relocations object-local. */
static int zoom_load(m10v_zoom_state *s){return m10v_zoom_camera_load(s);}
static int zoom_save(m10v_zoom_state *s,const m10v_zoom_editor *e){return m10v_zoom_camera_save(s,e);}
static int zoom_select(unsigned n){return m10v_zoom_live_apply(n);}
static unsigned zoom_current(void){return m10v_zoom_live_slot();}
static void zoom_ops(m10v_zoom_menu_ops *o){o->load=zoom_load;o->save=zoom_save;o->select=zoom_select;o->current=zoom_current;}
#else
static void zoom_ops(m10v_zoom_menu_ops *o){o->load=m10v_zoom_camera_load;o->save=m10v_zoom_camera_save;o->select=m10v_zoom_live_apply;o->current=m10v_zoom_live_slot;}
#endif
static void ops(m10v_settings_ops *o){o->context=0;o->load=load;o->item=item;o->install=install;o->remove=remove_film;o->stamp=stamp;o->film_name_stamp=film_name_stamp;o->extent=extent;}
#if M10V_SHUTDOWN_ALBUM
static void shutdown_restore(m10v_settings_controller *p);
#endif
static m10v_settings_controller *page(uint32_t owner,uint32_t i){
 return (m10v_settings_controller *)(uintptr_t)(owner+M10V_SETTINGS_OWNER_BYTES+i*M10V_SETTINGS_CONTROLLER_BYTES);
}
#if M10V_PHOTO_RECIPE
extern uint32_t m10v_camera_library_box_id(void);
extern int m10v_isp_effects_camera_copy_box(uint32_t,uint32_t);
extern int m10v_isp_effects_camera_reload_box(uint32_t);
#if M10V_BORDER_ENABLED
extern int m10v_border_camera_copy_box(uint32_t,uint32_t);
#endif
#if M10V_HDF_UI_CACHE
extern int m10v_hdf_copy_box(uint32_t);
extern int m10v_hdf_load(uint32_t *);
#endif
int m10v_camera_library_save_box(uint32_t);
int m10v_camera_library_reload_box(void);
void m10v_camera_library_adj_tone_set(uint32_t);
uint32_t m10v_camera_library_adj_tone(void);
#endif
#include "m10v_ab_camera.inc"
#if M10V_SHUTDOWN_ALBUM
#define M10V_SETTINGS_SHUTDOWN 11u
/* A checked resource build changes the count word after the native build. */
const uint32_t m10v_settings_controller_shutdown_config[2]={0x3141534du,0};
typedef struct {uint16_t width,height;const char *path;} shutdown_image;
static const shutdown_image shutdown_images[3]={
 {720,480,"A:\\Resource\\Jpeg\\GB_ING.jpg"},
 {720,480,"A:\\Resource\\Jpeg\\GB_Urban.jpg"},
 {720,480,"A:\\Resource\\Jpeg\\GB_Diary.jpg"},
};
const void *m10v_settings_controller_shutdown_descriptor(uint32_t request){
 return request>=13&&request<=15?&shutdown_images[request-13]:0;
}
static uint32_t shutdown_count(void){
 const volatile uint32_t *config=m10v_settings_controller_shutdown_config;
 uint32_t count=config[1];return count<=3?count:0;
}
typedef struct {uint32_t magic,sequence,choice,crc;} shutdown_record;
static const char shutdown_files[2][12]={"M10VSA0.BIN","M10VSA1.BIN"};
static int shutdown_read(uint32_t fs,uint32_t page,shutdown_record *out){
 return ((uint32_t (*)(uint32_t,const char *,uint32_t,void *))0x53825648u)(fs,shutdown_files[page],sizeof(*out),out)&&
  out->magic==0x3141534du&&out->sequence&&(out->sequence&1u)==page&&out->choice<=3&&
  out->crc==m10v_sd_crc((const uint8_t *)out,12);
}
static shutdown_record shutdown_latest(uint32_t fs){
 shutdown_record a={0},b={0};
 if(!shutdown_read(fs,0,&a))a.sequence=0;
 if(!shutdown_read(fs,1,&b))b.sequence=0;
 return b.sequence>a.sequence?b:a;
}
static void shutdown_restore(m10v_settings_controller *p){
 uint32_t fs=ab_fs(),count=shutdown_count();
 if(!fs||!count)return;
 shutdown_record record=shutdown_latest(fs);
 if(p==ab_owner())p->shutdown_album=record.sequence&&record.choice<=count?record.choice:0;
}
static int shutdown_save(uint32_t choice){
 m10v_settings_controller *p=ab_owner();uint32_t fs=ab_fs();
 if(!p||!fs||choice>shutdown_count())return 0;
 shutdown_record record=shutdown_latest(fs),back;
 if(record.sequence==UINT32_MAX)return 0;
 record.magic=0x3141534du;record.sequence++;record.choice=choice;
 record.crc=m10v_sd_crc((const uint8_t *)&record,12);
 uint32_t page=record.sequence&1u;
 if(!((uint32_t (*)(uint32_t,const char *,uint32_t,const void *))0x53825fa8u)(fs,shutdown_files[page],sizeof(record),&record)||
    !shutdown_read(fs,page,&back)||back.sequence!=record.sequence||back.choice!=choice||p!=ab_owner())return 0;
 p->shutdown_album=choice;
 M10V_LOG(140,choice,record.sequence,0,0);
 return 1;
}
uint32_t m10v_settings_controller_shutdown_render(uint32_t display,uint32_t request,uint32_t rect,uint32_t context){
 m10v_settings_controller *p=ab_owner();
 uint32_t choice=p?p->shutdown_album:0;
 if(choice&&choice<=shutdown_count())request=12+choice;
 return ((uint32_t (*)(uint32_t,uint32_t,uint32_t,uint32_t))0x5322e4a8u)(display,request,rect,context);
}
#endif
uint32_t m10v_settings_controller_owner_size(void){
#if M10V_PHOTO_RECIPE && M10V_MENU_HUB
 return M10V_DNG_FILTER_OWNER_OFFSET+M10V_DNG_FILTER_OWNER_BYTES;
#elif M10V_MENU_HUB
 return M10V_SETTINGS_HUB_BYTES;
#elif M10V_ADJ_EXTRA_CAMERA || M10V_GUIDES_CAMERA
#if M10V_TORN_ENABLED
 return 0x6e00;
#else
 return 0x6d00;
#endif
#elif M10V_COMPANION_ENABLED
 return M10V_COMPANION_DESCRIPTOR_OFFSET+M10V_COMPANION_DESCRIPTOR_BYTES;
#else
 return M10V_SETTINGS_OWNER_BYTES+2*M10V_SETTINGS_CONTROLLER_BYTES+(M10V_LIVE_COLOR?0x4000u:0u);
#endif
}
#if M10V_MENU_HUB
#include "m10v_hdf_state.h"
#include "m10v_isp_effects_camera.h"
#include "m10v_border_camera.h"
extern uint32_t m10v_zoom_live_slot(void);
extern int m10v_zoom_camera_snapshot(m10v_zoom_state *);
#include "m10v_roll_device.h"
enum { HUB_PAGE=12,HUB_HALF=5,HUB_ROLL_DISPLAY=6,HUB_ROLL_SETTINGS=7,HUB_LIVE=8,HUB_DNG=9,HUB_EXPIRY=10,HUB_ROLL_CARD=5 };
enum {
 ROLL_LIMIT_24=0,ROLL_LIMIT_36,ROLL_ASPECT,ROLL_CATALOG,ROLL_NEGATIVE,
 ROLL_CLOSE,ROLL_PAUSE,ROLL_PRIMARY,ROLL_OPTIONS
};
typedef struct {uint16_t x0,y0,x1,y1;} hub_box;
static const hub_box roll_fields[]={
 {262,130,360,174},{367,130,466,174},{481,130,686,174},
 {262,226,686,269},{262,277,470,320}
};
static const hub_box roll_primary={601,392,686,431},roll_options={650,13,694,62};
static const hub_box roll_pause={514,392,595,431};
static const hub_box roll_close[2]={{541,392,595,431},{453,392,507,431}};
static m10v_settings_controller *hub(uint32_t owner);
static m10v_settings_controller *roll_catalog_parent(m10v_settings_controller *p){
 return hub((uint32_t)(uintptr_t)p-M10V_SETTINGS_OWNER_BYTES);
}
static const uint8_t roll_ratio[]={0,2,5,4};
static int hub_extended(const m10v_settings_controller *p){
 uint32_t version=m10v_settings_view_hub_artwork(&p->view);
 return version==8||version==9||version==10||version==11;
}
static int hub_dng(const m10v_settings_controller *p){
#if M10V_PHOTO_RECIPE
 return m10v_settings_view_hub_artwork(&p->view)>=9;
#else
 (void)p;return 0;
#endif
}
static int hub_inside(hub_box b,uint32_t x,uint32_t y){
 return x>=b.x0&&x<b.x1&&y>=b.y0&&y<b.y1;
}
static void hub_focus_marker(m10v_hub_paint *paint,hub_box b){
 paint->marker_x=b.x0+2;
 paint->marker_y=(b.y0+b.y1)/2-8;
}
static void hub_patch(m10v_hub_paint *paint,uint32_t id){
 for(uint32_t i=0;i<sizeof(paint->patch)/sizeof(*paint->patch);i++){
  if(!paint->patch[i]){paint->patch[i]=id;return;}
 }
}
static uint32_t roll_ratio_index(uint32_t id){
 for(uint32_t i=0;i<4;i++)if(roll_ratio[i]==id)return i;
 return 0;
}
static int roll_open(const m10v_roll_record *r,int valid){
 return valid>0&&(r->status==M10V_ROLL_ACTIVE||r->status==M10V_ROLL_PAUSED);
}
static uint32_t roll_action_mask(int available,int open,int active){
 if(open)return (1u<<ROLL_CLOSE)|(1u<<ROLL_PRIMARY)|(active?(1u<<ROLL_PAUSE):0u);
 return ((1u<<ROLL_CLOSE)-1u)|(available>=0?(1u<<ROLL_PRIMARY):0u);
}
static hub_box roll_box(uint32_t choice,int active){
 if(choice<=ROLL_NEGATIVE)return roll_fields[choice];
 if(choice==ROLL_CLOSE)return roll_close[active];
 if(choice==ROLL_PAUSE)return roll_pause;
 if(choice==ROLL_OPTIONS)return roll_options;
 return roll_primary;
}
static void hub_roll_draw(m10v_settings_controller *p,m10v_hub_paint *paint){
 m10v_settings *s=&p->state;
 m10v_roll_record r={0};
 int available=m10v_roll_device_snapshot(&r),open=roll_open(&r,available);
 int active=open&&r.status==M10V_ROLL_ACTIVE;
 uint32_t count=available>0&&r.count<=36?r.count:0;
 int show_record=open||(s->screen==HUB_ROLL_DISPLAY&&available>0);
 uint32_t film=show_record?r.film:p->roll_film?p->roll_film:33;
 paint->film=film;
 paint->film_index=film==p->roll_film?p->roll_catalog_index:0;
 int short_roll=(show_record?r.target:(p->roll_short?24u:36u))==24u;
 paint->focus=~0u;
 paint->save_error=p->display_trace;
 if(s->screen==HUB_ROLL_DISPLAY){
  paint->frame=M10V_HUB_ROLL_FRAME;
  if(count>=10)hub_patch(paint,401+count/10);
  if(count%10)hub_patch(paint,404+count%10);
  if(short_roll)hub_patch(paint,414);
  if(s->value)hub_focus_marker(paint,roll_options);
 }else{
  paint->frame=active?M10V_HUB_ROLL_ACTIVE:open?M10V_HUB_ROLL_PAUSED:M10V_HUB_ROLL_NEW;
  if(open&&count)hub_patch(paint,420+count);
  if(short_roll){hub_patch(paint,457);hub_patch(paint,open?459:458);}
  uint32_t ratio=open?roll_ratio_index(r.aspect):p->roll_aspect&3u;
  if(ratio)hub_patch(paint,(open?462:459)+ratio);
  if(!open&&film==0x10016u)hub_patch(paint,478);
  if(available>0&&!open)hub_patch(paint,479);
  if(available<0){hub_patch(paint,480);paint->save_error=100u-(uint32_t)available;}
  if(s->value&&(roll_action_mask(available,open,active)&(1u<<s->focus)))
   hub_focus_marker(paint,roll_box(s->focus,active));
 }
}

static m10v_settings_controller *hub(uint32_t owner){
 return (m10v_settings_controller *)(uintptr_t)(owner+M10V_SETTINGS_HUB_OFFSET);
}
static uint32_t hub_mask(const m10v_settings_controller *p){
 if(p->state.screen==1)return 0x2fu|(M10V_TORN_ENABLED?16u:0u)|
  (m10v_settings_controller_ab_available()?64u:0u)|(hub_extended(p)?128u:0u)|
  (m10v_settings_view_hub_artwork(&p->view)>=10?256u:0u);
 if(p->state.screen==2){
  uint32_t dng=hub_dng(p)?64u:0u;
#if M10V_SHUTDOWN_ALBUM
  if(shutdown_count())return 63u|dng;
#endif
  return 61u|dng;
 }
 return 0;
}
static void hub_draw(m10v_settings_controller *p){
 m10v_settings *s=&p->state;
 m10v_hub_paint paint={0};
 uint32_t mask=hub_mask(p),number=0;
 paint.focus=s->value?s->focus:~0u;
 if(!s->screen){
  paint.frame=s->index>=3?(s->index==4?11:3):s->index;
  if(hub_extended(p)&&s->index>=3){
   paint.frame=s->index==HUB_ROLL_CARD?M10V_HUB_DECK_ROLL:M10V_HUB_DECK_EXTENDED;
   if(s->index!=HUB_ROLL_CARD){
    uint32_t first=s->index==3?499:503;
    for(uint32_t i=0;i<4;i++)hub_patch(&paint,first+i);
   }
   m10v_roll_record r;
   if(m10v_roll_device_snapshot(&r)>0){
    if(r.status==M10V_ROLL_ACTIVE)hub_patch(&paint,400);
    if(r.status==M10V_ROLL_PAUSED)hub_patch(&paint,401);
   }
  }
  uint32_t count=m10v_library_count(&s->saved);
  if(s->index<3&&count<10)paint.patch[0]=16+s->index*11+count;
 }else if(s->screen==1){
  uint32_t variant=((mask&16)?1u:0u)|((mask&64)?2u:0u);
  paint.frame=4+variant;
  if(mask&256u){
   uint32_t level=M10V_EXPIRY(&s->saved)&3u;
   if(level&&m10v_settings_view_hub_artwork(&p->view)==11)level=1;
   if(level)paint.marker_x=64+variant*48+43+level;
   if(s->slot==3u)paint.save_error=1;
  }
  uint32_t start=64+variant*48,seq;
  if(m10v_hdf_cached(&number)<0||number>3)number=4;
  if(number)paint.patch[0]=start+number;
  if(!m10v_border_camera_snapshot(&number)||number>2)number=3;
  if(number)paint.patch[1]=start+8+number;
  m10v_isp_effects_settings fx;
  if(m10v_isp_effects_camera_snapshot(&fx,&seq)){
   number=m10v_isp_effects_imprint(&fx);
   if(number&&number<8)paint.patch[2]=start+16+number;
   if(m10v_isp_vignette_enabled(fx.reserved)){
    number=m10v_isp_vignette_strength(fx.reserved);
    if(number&&number<=3)paint.patch[3]=start+24+number;
   }
  }
#if M10V_TORN_ENABLED
  if(!m10v_torn_state(&number,&seq))paint.patch[4]=start+34;
  else if(number==1||number==2)paint.patch[4]=start+33;
#endif
  m10v_settings_controller *cache=ab_owner();
  if(mask&64&&cache&&cache->ab.enabled)paint.patch[5]=start+41;
#if M10V_LIVE_NATIVE_DEVICE
  int mode=m10v_live_device_configured_mode();
  if(mask&128u)paint.film_index=start+36+(uint32_t)mode;
#else
  if(mask&128u)paint.film_index=start+39; /* Formal build: Live unavailable. */
#endif
#if M10V_HALF_PAIR_ENABLED
  if(m10v_settings_half_enabled())paint.patch[6]=start+35;
#endif
 }else if(s->screen==2){
  paint.frame=(mask&2)?9u:8u;
  uint32_t start=256+(paint.frame-8)*64;
  number=s->saved.stamp?s->saved.stamp:(s->saved.reserved&1u)?3u:0u;
  if(number&&number<=3)paint.patch[0]=start+number;
#if M10V_SHUTDOWN_ALBUM
  m10v_settings_controller *cache=ab_owner();
  if((mask&2)&&cache&&cache->shutdown_album&&cache->shutdown_album<=3)
   paint.patch[1]=start+8+cache->shutdown_album;
#endif
#if M10V_COMPANION_ENABLED
  if(m10v_settings_controller_remote_aspect_read(&number))number=7;
  if(number&&number<=7)paint.patch[2]=start+16+number;
#endif
  m10v_zoom_state zoom;
  if(!m10v_zoom_camera_snapshot(&zoom)){
   uint32_t slot=m10v_zoom_live_slot();
   if(slot<2&&zoom.mm[slot]>=28&&zoom.mm[slot]<=50)paint.patch[3]=start+25+zoom.mm[slot]-28;
  }
  number=m10v_guides_camera_mode();
  if(number&&number<=5)paint.patch[4]=start+49+number;
#if M10V_PHOTO_RECIPE
  if(hub_dng(p)&&m10v_dng_filter_camera_value())paint.patch[5]=paint.frame==8?509:510;
 }else if(s->screen==HUB_DNG){
  paint.frame=13+m10v_dng_filter_camera_value();
  paint.patch[0]=507;paint.patch[1]=508;paint.patch[2]=511;
  if(s->slot){
   int status=m10v_dng_filter_camera_status();
   paint.save_error=300u+(status<0?(uint32_t)-status:1u);
  }
#endif
#if M10V_LIVE_NATIVE_DEVICE
 }else if(s->screen==HUB_LIVE){
  paint.frame=13;
  for(uint32_t i=0;i<5;i++)paint.patch[i]=390+i;
  int mode=m10v_live_device_mode();
  if(mode)paint.patch[5]=mode<0?397:394+(uint32_t)mode;
  if(mode<0||s->slot)paint.save_error=200u+(mode<0?(uint32_t)(-mode):4u);
#endif
 }else if(s->screen==HUB_EXPIRY){
  uint32_t cfg=m10v_age_config(M10V_EXPIRY(&s->saved));
  paint.frame=(cfg&3u)?15:49;
  paint.patch[0]=49+m10v_age_year(cfg);
  paint.patch[1]=53+((cfg>>2)&7u);
  paint.patch[2]=58+((cfg>>5)&3u);
  static const uint8_t fog_ids[4]={62,63,69,70};
  paint.patch[3]=fog_ids[(cfg>>7)&3u];
  paint.save_error=s->slot==3u;
 }else if(s->screen==HUB_HALF){
  paint.frame=13;
#if M10V_HALF_PAIR_ENABLED
  paint.frame+=m10v_settings_half_enabled();
#endif
  paint.save_error=s->slot;
 }else if(s->screen==HUB_ROLL_DISPLAY||s->screen==HUB_ROLL_SETTINGS)
  hub_roll_draw(p,&paint);
 else paint.frame=s->screen==3?10:12;
 if(s->slot==2u&&(s->screen==1u||s->screen==2u||s->screen==HUB_HALF)&&
    m10v_roll_device_locked()){
  m10v_roll_record locked;
  if(m10v_roll_device_snapshot(&locked)>0&&locked.aspect<=6u)
   paint.save_error=M10V_HUB_ASPECT_LOCKED+locked.aspect;
 }
 uint32_t painted=m10v_settings_view_hub(&p->view,&paint);
 p->state.error=!painted;
#if M10V_R28
 if(paint.frame<4)M10V_LOG(432u,m10v_dng_filter_camera_assist(),0u,
       m10v_dng_filter_camera_value(),m10v_dng_filter_camera_generation());
#endif
 M10V_LOG(344,paint.frame,painted,paint.patch[0],paint.patch[1]);
}
/* Returns nonzero when stock navigation takes ownership of the page. */
static int hub_roll_action(m10v_settings_controller *p,uint32_t action){
 m10v_settings *s=&p->state;
 p->display_trace=0;
 if(s->screen==HUB_ROLL_DISPLAY){
  if(action==ROLL_OPTIONS){
   m10v_roll_device_prepare();
   s->screen=HUB_ROLL_SETTINGS;s->focus=s->value=0;
  }
  return 0;
 }
 m10v_roll_record r={0};
 int available=m10v_roll_device_snapshot(&r),open=roll_open(&r,available);
 int active=open&&r.status==M10V_ROLL_ACTIVE;
 if(!(roll_action_mask(available,open,active)&(1u<<action)))return 0;
 if(action==ROLL_LIMIT_24||action==ROLL_LIMIT_36)p->roll_short=action==ROLL_LIMIT_24;
 else if(action==ROLL_ASPECT)p->roll_aspect=(p->roll_aspect+1)&3u;
 else if(action==ROLL_CATALOG){
  p->roll_picker=1;
  ((fn3)0x5316c9d8u)((uint32_t)(uintptr_t)p,M10V_SETTINGS_FILMS_ROUTE,M10V_SETTINGS_HUB_ROUTE);
  return 1;
 }else if(action==ROLL_NEGATIVE)p->roll_film=0x10016u;
 else if(action==ROLL_CLOSE){
  if(!m10v_roll_device_change(M10V_ROLL_CLOSED))p->display_trace=1;
  else s->focus=0;
 }else if(action==ROLL_PAUSE){
  if(m10v_roll_device_change(M10V_ROLL_PAUSED))s->screen=0;
  else p->display_trace=1;
 }else if(action==ROLL_PRIMARY){
  if(active){
   s->screen=s->value=0;
   ((fn1)0x5316ca28u)((uint32_t)(uintptr_t)p);
   return 1;
  }else if(open?m10v_roll_device_change(M10V_ROLL_ACTIVE):
    m10v_roll_device_open(p->roll_film?p->roll_film:33,roll_ratio[p->roll_aspect&3u],p->roll_short?24u:36u))
   {s->screen=HUB_ROLL_DISPLAY;s->focus=s->value=0;}
  else p->display_trace=1;
 }
 return 0;
}
static uint32_t hub_roll_key(m10v_settings_controller *p,uint32_t key){
 m10v_settings *s=&p->state;
 if(key==M10V_KEY_BACK){
  s->screen=s->screen==HUB_ROLL_SETTINGS?HUB_ROLL_DISPLAY:0;
  s->value=p->display_trace=0;
 }else if(s->screen==HUB_ROLL_DISPLAY){
  if(key==M10V_KEY_OK||key==M10V_KEY_RIGHT)hub_roll_action(p,ROLL_OPTIONS);
 }else if(key==M10V_KEY_OK){
  if(hub_roll_action(p,s->focus))return 1;
 }else if(key==M10V_KEY_LEFT||key==M10V_KEY_RIGHT||key==M10V_KEY_UP||key==M10V_KEY_DOWN){
  m10v_roll_record r={0};
  int available=m10v_roll_device_snapshot(&r),open=roll_open(&r,available);
  uint32_t mask=roll_action_mask(available,open,open&&r.status==M10V_ROLL_ACTIVE);
  int previous=key==M10V_KEY_LEFT||key==M10V_KEY_UP;
  for(uint32_t i=0;i<=ROLL_PRIMARY;i++){
   if(s->value||i)s->focus=previous?(s->focus?s->focus-1:ROLL_PRIMARY):(s->focus==ROLL_PRIMARY?0:s->focus+1);
   if(mask&(1u<<s->focus))break;
  }
  s->value=1;
 }
 hub_draw(p);
 return 1;
}
static int hub_aspect_locked(m10v_settings_controller *p){
 if(!m10v_roll_device_locked())return 0;
 p->state.slot=2u;
 hub_draw(p);
 return 1;
}
extern int m10v_camera_library_expiry(m10v_library_state *,uint32_t);
static uint32_t age_change(uint32_t word,uint32_t row,int left){
 uint32_t cfg=m10v_age_config(word),year=m10v_age_year(cfg);
 if(row==0)return (cfg&~1539u)|((cfg&3u)?year<<9:year);
 if(row==5)return M10V_AGE_DEFAULT|((cfg&3u)?2u:1024u);
 if(!(cfg&3u)||row>4)return word;
 static const uint8_t shifts[]={0,0,2,5,7};
 uint32_t shift=shifts[row],mask=row==2?7u:3u,last=row==2?4u:3u;
 uint32_t value=(cfg>>shift)&mask,first=row==1;
 value=left?(value==first?last:value-1):(value==last?first:value+1);
 return (cfg&~(mask<<shift))|(value<<shift);
}
static void hub_expiry(m10v_settings *s,uint32_t row,int left){
 s->slot=3;
 if(!m10v_camera_library_mutation_begin())return;
 m10v_library_state fresh;
 int loaded=load(0,&fresh)>=0&&m10v_library_valid(&fresh);
 if(loaded){
  uint32_t prev=M10V_EXPIRY(&fresh);
  uint32_t level=row==6?((prev+1u)&3u):age_change(prev,row,left);
  int result=m10v_camera_library_expiry(&fresh,level);
  if(!result)s->slot=0;
  s->saved=fresh;
  M10V_LOG(433u,level,(uint32_t)result,fresh.sequence,fresh.crc);
 }
 m10v_camera_library_mutation_end(loaded?&fresh:0);
}
static void hub_activate(m10v_settings_controller *p,uint32_t item){
 static const uint32_t routes[2][7]={
  {0x0200f110u,0x0200f111u,0x0200f112u,0x0200f113u,0x0200f114u,0,M10V_SETTINGS_AB_ROUTE},
  {M10V_SETTINGS_STAMP_ROUTE,M10V_SETTINGS_SHUTDOWN_ROUTE,0x02000073u,M10V_SETTINGS_ADJ_ROUTE,
   0x020000a0u,M10V_SETTINGS_ZOOM_ROUTE,0}
 };
 uint32_t pane=p->state.screen,route=0;
 if(!pane){
  p->state.index=item;
  if(!item){p->roll_picker=0;route=M10V_SETTINGS_FILMS_ROUTE;}
  else {
   if(item==HUB_ROLL_CARD)m10v_roll_device_prepare();
   p->state.screen=item==HUB_ROLL_CARD?HUB_ROLL_DISPLAY:item;
   p->state.focus=p->state.value=0;
  }
 }else if(pane<=2){
  uint32_t mask=hub_mask(p);
  for(uint32_t slot=0;slot<9;slot++){
   uint32_t i=(mask&128u)&&slot>=6&&slot<8?13-slot:slot;
   if(!((mask>>i)&1u))continue;
   if(!item){
    M10V_LOG(408u,(uint32_t)(uintptr_t)p,pane,i,i<7u?routes[pane-1u][i]:0u);
    if(((pane==1&&i==5)||(pane==2&&i==2))&&hub_aspect_locked(p))return;
    if(pane==1&&i==8){
     if(m10v_settings_view_hub_artwork(&p->view)==11){
      p->state.group=p->state.focus;
      p->state.screen=HUB_EXPIRY;p->state.value=1;
      p->state.slot=p->state.focus=0;
     }else hub_expiry(&p->state,6,0);
    }else if(pane==1&&i==5){
     p->state.group=p->state.focus;
     p->state.screen=HUB_HALF;
     p->state.value=1;
     p->state.slot=p->state.focus=0;
#if M10V_HALF_PAIR_ENABLED
     p->state.focus=m10v_settings_half_enabled();
#endif
#if M10V_LIVE_NATIVE_DEVICE
    }else if(pane==1&&i==7){
     m10v_settings_controller *owner=ab_owner();
     if(owner)m10v_companion_ui_start((uint32_t)(uintptr_t)owner-M10V_SETTINGS_OWNER_BYTES);
     p->state.group=p->state.focus;
     p->state.screen=HUB_LIVE;
     p->state.value=1;
     int mode=m10v_live_device_mode();
     p->state.focus=mode<0?0:(uint32_t)mode;
     p->state.slot=0;
#endif
    }else if(pane==2&&i==6&&hub_dng(p)){
#if M10V_PHOTO_RECIPE
     p->state.group=p->state.focus;
     p->state.screen=HUB_DNG;p->state.value=1;
     int result=m10v_dng_filter_camera_refresh((uint32_t)(uintptr_t)p-M10V_SETTINGS_HUB_OFFSET);
     p->state.focus=m10v_dng_filter_camera_value();p->state.slot=result?1u:0u;
#endif
    }else if(i<7)route=routes[pane-1][i];
    break;
   }
   item--;
  }
 }
 M10V_LOG(340,pane,p->state.index,p->state.focus,route);
 if(route)((fn3)0x5316c9d8u)((uint32_t)(uintptr_t)p,route,M10V_SETTINGS_HUB_ROUTE);
 else hub_draw(p);
}
static uint32_t hub_key(m10v_settings_controller *p,uint32_t key){
 m10v_settings *s=&p->state;
 if(s->screen==HUB_ROLL_DISPLAY||s->screen==HUB_ROLL_SETTINGS)return hub_roll_key(p,key);
#if M10V_PHOTO_RECIPE
 if(s->screen==HUB_EXPIRY&&!s->error){
  if(key==M10V_KEY_BACK){
   s->screen=1;s->focus=s->group;s->slot=0;
  }else if(key==M10V_KEY_UP||key==M10V_KEY_DOWN){
   int up=key==M10V_KEY_UP;
   if(!(M10V_EXPIRY(&s->saved)&3u))s->focus=s->focus?0:5;
   else s->focus=up?(s->focus?s->focus-1:5):(s->focus<5?s->focus+1:0);
  }else if(key==M10V_KEY_OK||((key==M10V_KEY_LEFT||key==M10V_KEY_RIGHT)&&s->focus!=5)){
   hub_expiry(s,s->focus,key==M10V_KEY_LEFT);
  }
  hub_draw(p);return 1;
 }
 if(s->screen==HUB_DNG&&!s->error){
  if(key==M10V_KEY_OK){
   int result=m10v_dng_filter_camera_status();
   if(result<0)result=m10v_dng_filter_camera_refresh((uint32_t)(uintptr_t)p-M10V_SETTINGS_HUB_OFFSET);
   if(!result)result=m10v_dng_filter_camera_save(s->focus);
   if(result){s->slot=1;hub_draw(p);return 1;}
  }
  if(key==M10V_KEY_BACK||key==M10V_KEY_OK){
   s->screen=2;s->focus=s->group;s->slot=0;
  }else if(key==M10V_KEY_UP||key==M10V_KEY_LEFT){s->focus=0;s->slot=0;}
  else if(key==M10V_KEY_DOWN||key==M10V_KEY_RIGHT){s->focus=1;s->slot=0;}
  hub_draw(p);return 1;
 }
#endif
#if M10V_LIVE_NATIVE_DEVICE
 if(s->screen==HUB_LIVE&&!s->error){
  if(key==M10V_KEY_OK&&!m10v_live_device_set_mode(s->focus)){
   s->slot=1;hub_draw(p);return 1;
  }
  if(key==M10V_KEY_BACK||key==M10V_KEY_OK){
   s->screen=1;s->focus=s->group;s->slot=0;
  }else if(key==M10V_KEY_UP||key==M10V_KEY_LEFT){
   if(s->focus)s->focus--;
   s->slot=0;
  }else if(key==M10V_KEY_DOWN||key==M10V_KEY_RIGHT){
   if(s->focus<2)s->focus++;
   s->slot=0;
  }
  hub_draw(p);return 1;
 }
#endif
 if(s->screen==HUB_HALF&&!s->error){
  if(key==M10V_KEY_OK){
   M10V_LOG(409u,(uint32_t)(uintptr_t)p,s->focus,s->screen,m10v_roll_device_locked());
   if(hub_aspect_locked(p))return 1;
#if M10V_HALF_PAIR_ENABLED
   if(m10v_settings_half_set(s->focus)){
    s->slot=1;hub_draw(p);return 1;
   }
#else
   if(s->focus){s->slot=1;hub_draw(p);return 1;}
#endif
  }
  if(key==M10V_KEY_BACK||key==M10V_KEY_OK){
   s->screen=1;s->focus=s->group;s->slot=0;
  }else if(key==M10V_KEY_UP||key==M10V_KEY_LEFT){s->focus=0;s->slot=0;}
  else if(key==M10V_KEY_DOWN||key==M10V_KEY_RIGHT){s->focus=1;s->slot=0;}
  hub_draw(p);return 1;
 }
 if(key==M10V_KEY_BACK){
  if(s->screen){s->screen=s->focus=s->value=0;hub_draw(p);}
  else {s->index=0;((fn1)0x5316ca28u)((uint32_t)(uintptr_t)p);}
 }else if(s->error)hub_draw(p);
 else if(key==M10V_KEY_OK)hub_activate(p,s->screen?s->focus:s->index);
 else if(!s->screen){
  if(key==M10V_KEY_RIGHT||key==M10V_KEY_LEFT){
   static const uint8_t adjacent[2][5]={{1,3,0,4,4},{2,0,2,1,3}};
   static const uint8_t extended[2][6]={{1,3,0,5,4,4},{2,0,2,1,5,3}};
   s->index=hub_extended(p)?extended[key==M10V_KEY_LEFT][s->index]:
    adjacent[key==M10V_KEY_LEFT][s->index%5];
   hub_draw(p);
  }
 }else if(s->screen<=2&&(key==M10V_KEY_UP||key==M10V_KEY_DOWN)){
  uint32_t total=0;
  for(uint32_t bits=hub_mask(p);bits;bits>>=1)total+=bits&1u;
  if(key==M10V_KEY_UP)s->focus=s->focus?s->focus-1:total-1;
  else s->focus=s->focus+1<total?s->focus+1:0;
  s->value=1;
  hub_draw(p);
 }
 return 1;
}
#endif
uint32_t m10v_settings_controller_top_ctor(uint32_t owner){
 ((fn1)0x5319aa68u)(owner);
#if M10V_PHOTO_RECIPE && M10V_MENU_HUB
 m10v_wb_init(owner);
 m10v_dng_filter_camera_init(owner);
#endif
 for(uint32_t i=0;i<2;i++){
  m10v_settings_controller *p=page(owner,i);uint8_t *b=(uint8_t *)p;
  for(uint32_t n=0;n<sizeof(*p);n++)b[n]=0;
  ((fn1)0x5316c8d4u)((uint32_t)(uintptr_t)p);
  *(uint32_t *)p=m10v_settings_controller_vtable();
  p->page=i?M10V_SETTINGS_STAMP:M10V_SETTINGS_FILMS;
  p->ab.a=M10V_APPENDED_SLOTS?12:1;p->ab.b=5;
 }
#if M10V_MENU_HUB
 {
  m10v_settings_controller *p=hub(owner);
  for(uint32_t n=0;n<sizeof(*p);n++)((uint8_t *)p)[n]=0;
  ((fn1)0x5316c8d4u)((uint32_t)(uintptr_t)p);
  *(uint32_t *)p=m10v_settings_controller_vtable();p->page=HUB_PAGE;
 }
#endif
#if M10V_LIVE_COLOR
 m10v_camera_library_preview_init(owner);
#endif
#if M10V_COMPANION_ENABLED
 m10v_companion_ui_init(owner);
#endif
#if M10V_ADJ_EXTRA_CAMERA
 m10v_adj_extra_camera_init(owner);
#endif
#if M10V_GUIDES_CAMERA
 m10v_guides_camera_init(owner);
#endif
 #if M10V_HALF_PAIR_ENABLED
 m10v_half_pair_init(owner);
 #endif
#if M10V_TORN_ENABLED
 m10v_torn_init(owner);
#endif
 return owner;
}
uint32_t m10v_settings_controller_destroy(m10v_settings_controller *p){
 ((fn1)0x5316ce8cu)((uint32_t)(uintptr_t)p);
 m10v_settings_view_destroy(&p->view);
 ((fn1)0x5316c774u)((uint32_t)(uintptr_t)p);
 return (uint32_t)(uintptr_t)p;
}
uint32_t m10v_settings_controller_top_dtor(uint32_t owner){
#if M10V_PHOTO_RECIPE && M10V_MENU_HUB
 m10v_wb_dispose(owner);
#endif
#if M10V_TORN_ENABLED
 m10v_torn_destroy(owner);
#endif
#if M10V_ADJ_EXTRA_CAMERA
 m10v_adj_extra_camera_dispose(owner);
#endif
#if M10V_GUIDES_CAMERA
 m10v_guides_camera_dispose(owner);
#endif
#if M10V_COMPANION_ENABLED
 m10v_companion_ui_stop(owner);
#endif
#if M10V_HALF_PAIR_ENABLED
 m10v_half_pair_destroy(owner);
#endif
 ab_clear(&page(owner,0)->ab);
#if M10V_LIVE_COLOR
 m10v_camera_library_preview_clear(owner);
#endif
 for(uint32_t i=0;i<2;i++)m10v_settings_controller_destroy(page(owner,i));
#if M10V_MENU_HUB
 m10v_settings_controller *menu=hub(owner);
 m10v_settings_controller_destroy(menu);
 uint32_t theme=menu->theme_heap;menu->theme_heap=0;
 if(theme)((fn1)0x536af2e4u)(theme);
#endif
 return m10v_settings_top_dtor_original(owner);
}
uint32_t m10v_settings_controller_factory(uint32_t factory,uint32_t route){
#if M10V_PHOTO_RECIPE && M10V_MENU_HUB
 if(route==M10V_WB_ROUTE)return m10v_wb_factory();
#endif
#if M10V_MENU_HUB
 if(route==M10V_SETTINGS_HUB_ROUTE){
  uint32_t owner=m10v_settings_factory_original(factory,0x0200004au);
  return owner?(uint32_t)(uintptr_t)hub(owner):0;
 }
#endif
#if M10V_SHUTDOWN_ALBUM
 if(route==M10V_SETTINGS_SHUTDOWN_ROUTE){
  uint32_t owner=m10v_settings_factory_original(factory,0x0200004au);
  return owner&&shutdown_count()?(uint32_t)(uintptr_t)page(owner,1):0;
 }
#endif
#if M10V_ADJ_EXTRA_CAMERA
 if(route==M10V_SETTINGS_ADJ_ROUTE){
  uint32_t owner=m10v_settings_factory_original(factory,0x0200004au);
  return owner?(uint32_t)(uintptr_t)page(owner,1):0;
 }
#endif
 if(route==M10V_SETTINGS_AB_ROUTE&&!m10v_settings_controller_ab_available())return m10v_settings_factory_original(factory,route);
 if(route!=M10V_SETTINGS_FILMS_ROUTE&&route!=M10V_SETTINGS_STAMP_ROUTE&&route!=M10V_SETTINGS_NAME_ROUTE&&route!=M10V_SETTINGS_AB_ROUTE&&route!=M10V_SETTINGS_ZOOM_ROUTE)
  return m10v_settings_factory_original(factory,route);
 uint32_t owner=m10v_settings_factory_original(factory,0x0200004au);
 return owner?(uint32_t)(uintptr_t)page(owner,route==M10V_SETTINGS_STAMP_ROUTE||route==M10V_SETTINGS_NAME_ROUTE):0;
}
uint32_t m10v_settings_controller_ready(m10v_settings_controller *p,uint32_t route){
 p->display_trace=0;
 p->pending_source=0;
 p->film_touch_start=p->film_touch_last=0;
#if M10V_MENU_HUB
 if(route==M10V_SETTINGS_HUB_ROUTE){
  p->base[0x12b]=p->base[0x137]=2;
  return m10v_settings_view_hub_create(&p->view)==0;
 }
#endif
 p->page=route==M10V_SETTINGS_ZOOM_ROUTE?M10V_SETTINGS_ZOOM:route==M10V_SETTINGS_AB_ROUTE?M10V_SETTINGS_AB:route==M10V_SETTINGS_NAME_ROUTE?M10V_SETTINGS_NAME:route==M10V_SETTINGS_STAMP_ROUTE?M10V_SETTINGS_WATERMARK:M10V_SETTINGS_FILMS;m10v_settings_ops o;ops(&o);
 /* AB is a shooting ImageControl child, not a generic Setup controller.
  * Match stock 531ab0f8 / 531ab160(route02000012): mode0 waits for the
  * shooting transition before presentation; parameter137=0 keeps the active
  * ImageControl system mode instead of restoring the saved mode (value2).
  * ready runs before BaseController enter/5316dec0 applies these parameters.
  * The same owner is also used by Setup, so restore its original defaults. */
 p->base[0x12b]=p->page==M10V_SETTINGS_AB?0:2;
 p->base[0x137]=p->page==M10V_SETTINGS_AB?0:2;
 int opened=0;
#if M10V_SHUTDOWN_ALBUM
 if(route==M10V_SETTINGS_SHUTDOWN_ROUTE){
  m10v_settings_controller *cache=ab_owner();
  if(!cache||!shutdown_count())return 0;
  shutdown_restore(cache);
  if(cache!=ab_owner())return 0;
  p->page=M10V_SETTINGS_SHUTDOWN;
  p->state.screen=M10V_SETTINGS_SHUTDOWN;
  p->state.focus=p->state.value=cache->shutdown_album;
  p->state.error=0;
 }else
#endif
#if M10V_ADJ_EXTRA_CAMERA
 if(route==M10V_SETTINGS_ADJ_ROUTE){
  m10v_adj_extra_assignments a;
  m10v_adj_extra_camera_load(&a);
  p->page=M10V_SETTINGS_ADJ_EXTRA;
  p->state.focus=0;p->state.error=0;p->state.value=a.function[0];
  p->state.expected=(uint32_t)a.function[0]|((uint32_t)a.function[1]<<8)|
      ((uint32_t)a.function[2]<<16)|((uint32_t)a.function[3]<<24);
 }else
#endif
 if(p->page==M10V_SETTINGS_ZOOM){m10v_zoom_menu_ops z;zoom_ops(&z);m10v_zoom_menu_open(&p->zoom,&z);}
 else opened=m10v_settings_open(&p->state,&o,p->page);
 #if M10V_MENU_HUB
 if(p->page==M10V_SETTINGS_FILMS&&route==M10V_SETTINGS_FILMS_ROUTE){
  m10v_settings_controller *parent=roll_catalog_parent(p);
  p->roll_picker=parent->roll_picker;
  parent->roll_picker=0;
  if(p->roll_picker&&!opened){
   uint32_t film=parent->roll_film?parent->roll_film:33;
   uint32_t i=parent->roll_catalog_index;
   if(!M10V_CUSTOM(film))
    for(i=0;i<M10V_DIRECTORY_COUNT&&m10v_directory[i].id!=film;i++){}
   if(i<p->state.group&&item(0,i)==film){p->state.index=i;p->state.expected=film;}
   p->state.slot=M10V_ROLL_CATALOG_MODE;
  }
 }
 #endif
 if(route==M10V_SETTINGS_AB_ROUTE)M10V_LOG(92,route,(uint32_t)opened,p->state.screen,p->view.count);
 if(opened)return 0;
 if(p->page==M10V_SETTINGS_AB){p->ab.down=0;ab_pair(&p->ab);p->state.slot=p->ab.a;p->state.index=p->ab.b;}
 uint32_t result=p->view.count==M10V_VIEW_COUNT&&p->view.widgets[0] ? 1 : m10v_settings_view_create(&p->view)==0;
 if(route==M10V_SETTINGS_AB_ROUTE)M10V_LOG(93,route,result,p->view.count,p->view.widgets[0]);
 return result;
}
void m10v_settings_controller_enter(m10v_settings_controller *p,uint32_t route,uint32_t flags){
#if M10V_MENU_HUB
 if(p->page==HUB_PAGE){
  (void)load(0,&p->state.saved);
#if M10V_SHUTDOWN_ALBUM
  m10v_settings_controller *cache=ab_owner();
  if(cache&&p->state.screen==2)shutdown_restore(cache);
#endif
  p->state.value=0;
  hub_draw(p);
  ((fn3)0x5316d354u)((uint32_t)(uintptr_t)p,0,p->view.widgets[0]);
  M10V_LOG(341,route,p->state.screen,p->state.index,flags);
  return;
 }
#endif
 if(route==M10V_SETTINGS_AB_ROUTE)M10V_LOG(94,(uint32_t)(uintptr_t)p,route,p->state.screen,flags);
 (void)route;(void)flags;m10v_settings_ops o;ops(&o);
 M10V_LOG(80,p->page,route,p->state.screen,p->state.focus);
#if M10V_SHUTDOWN_ALBUM
 if(p->page==M10V_SETTINGS_SHUTDOWN)m10v_settings_view_shutdown(&p->view,&p->state,shutdown_count());
 else
#endif
#if M10V_ADJ_EXTRA_CAMERA
 if(p->page==M10V_SETTINGS_ADJ_EXTRA)m10v_settings_view_adj(&p->view,&p->state);
 else
#endif
 if(p->page==M10V_SETTINGS_ZOOM)m10v_settings_view_zoom(&p->view,&p->zoom);
 else m10v_settings_view_draw(&p->view,&p->state,&o);
 ((fn3)0x5316d354u)((uint32_t)(uintptr_t)p,0,p->view.widgets[0]);
 M10V_LOG(81,p->page,route,p->state.screen,p->state.focus);
}
/* Observe the real UI-loop draw boundary. Keep the stock renderer and its
 * display selection intact; at most two snapshots per A/B entry (first frame
 * and first non-busy frame), never an SD write on every preview frame. */
void m10v_settings_controller_ab_render(m10v_settings_controller *p){
#if M10V_DEBUG_MODE
 uint32_t trace=0,root=0;
 if(p->page==M10V_SETTINGS_AB&&p->display_trace!=3){
  uint32_t model=((fn1)0x5320b13cu)(((fn1)0x5320ad88u)(0));
  uint32_t busy=((fn1)0x53233574u)(model);
  trace=!p->display_trace||(!busy&&!(p->display_trace&2));
  if(trace){
   uint32_t records[25*5],count=0;
#define DISPLAY_RECORD(t,a,b,c) do{uint32_t *r=records+5*count++;r[0]=97;r[1]=(t);r[2]=(a);r[3]=(b);r[4]=(c);}while(0)
   p->display_trace|=1u|(!busy?2u:0u);
   DISPLAY_RECORD(0,(uint32_t)(uintptr_t)p,*(uint32_t *)(p->base+0x124),p->base[0x14e]);
   for(uint32_t i=0;i<6;i++){
    uint8_t *slot=p->base+i*0x30;uint32_t w=*(uint32_t *)(slot+4);
    DISPLAY_RECORD(i+1,w,slot[8]|((uint32_t)slot[9]<<8),w?((uint8_t *)(uintptr_t)w)[0xa0]|((uint32_t)((uint8_t *)(uintptr_t)w)[0xa2]<<8):0);
    if(w){
     root=w;
     uint32_t gate=((fn3)0x532334d0u)(model,slot[8],slot[9]);
     DISPLAY_RECORD(8,busy,gate,model);
     DISPLAY_RECORD(7,w,*(uint32_t *)(uintptr_t)(w+0x28),*(uint32_t *)(uintptr_t)(w+0x2c));
     DISPLAY_RECORD(9,w,*(uint32_t *)(uintptr_t)(w+0xec),(uint32_t)(uintptr_t)(slot+0xc));
    }
   }
   (void)m10v_debug_batch(records,count);
#undef DISPLAY_RECORD
  }
 }
#endif
 ((fn1)0x5316d0f0u)((uint32_t)(uintptr_t)p);
#if M10V_DEBUG_MODE
 if(trace)M10V_LOG(98,(uint32_t)(uintptr_t)p,root,root?((uint8_t *)(uintptr_t)root)[0xa0]|((uint32_t)((uint8_t *)(uintptr_t)root)[0xa2]<<8):0,p->base[0x14e]);
#endif
}
#if !M10V_CAMERA_GR3X
#if M10V_MENU_HUB
extern int m10v_camera_library_grain(m10v_library_state *,uint32_t,uint32_t,uint32_t);
static uint32_t catalog_slot(const m10v_settings *s){
 for(uint32_t i=0;s->expected&&i<M10V_SLOT_COUNT;i++)
  if(s->saved.slots[i].film==s->expected)return i;
 return M10V_SLOT_COUNT;
}
static uint32_t detail_value(const m10v_settings *s){
 const m10v_slot *film=&s->saved.slots[s->slot];
 if(!s->focus)return film->grain;
 if(s->focus==2)return film->halo_gain;
 const m10v_film_effects *fx=&s->saved.effects[s->slot];
 return m10v_film_fx_tagged(fx)?fx->grain_size:film->grain?film->grain-1u:0;
}
#if M10V_DEBUG_MODE
static uint32_t film_trace_active_tone(void){
 uint32_t root=((fn1)0x5320ad88u)(0);
 if(!root)return 0;
 uint32_t model=((fn1)0x5320ba9cu)(root);
 return ab_ram(model,0x20)?((fn1)0x532bd6b4u)(model):0;
}
#endif
static uint32_t film_detail_open(m10v_settings_controller *p){
 m10v_settings *s=&p->state;
 m10v_library_state fresh;
 uint32_t id=s->expected?item(0,s->index):0;
 M10V_LOG(368,(uint32_t)(uintptr_t)p,s->index,s->expected,id);
 if(!s->expected||id!=s->expected||
    load(0,&fresh)<0||!m10v_library_valid(&fresh)){
  M10V_LOG(369,(uint32_t)(uintptr_t)p,s->expected,0xffffffffu,1);return 0;
 }
 M10V_LOG(373,(uint32_t)(uintptr_t)p,fresh.sequence,fresh.crc,s->expected);
 s->saved=fresh;
 uint32_t slot=catalog_slot(s);
 if(slot==M10V_SLOT_COUNT){M10V_LOG(369,(uint32_t)(uintptr_t)p,s->expected,slot,2);return 0;}
 M10V_LOG(369,(uint32_t)(uintptr_t)p,s->expected,slot,0);
 s->slot=slot;s->screen=M10V_SETTINGS_FILM_DETAIL;
 s->focus=s->value=s->error=0;
 return 1;
}
static int film_detail_save(m10v_settings *s){
 m10v_library_state fresh;
 M10V_LOG(370,(uint32_t)(uintptr_t)s,s->expected,s->slot,(s->focus<<16)|(s->value&65535u));
 if(!m10v_camera_library_mutation_begin()){
  M10V_LOG(371,(uint32_t)(uintptr_t)s,s->expected,0xffffffffu,0);return -1;
 }
 int loaded=load(0,&fresh)>=0&&m10v_library_valid(&fresh),result=-1;
 uint32_t i=s->slot;
 M10V_LOG(374,(uint32_t)(uintptr_t)s,loaded?fresh.sequence:0,loaded?fresh.crc:0,loaded&&i<M10V_SLOT_COUNT?fresh.slots[i].film:0);
 if(loaded&&i<M10V_SLOT_COUNT&&fresh.slots[i].film==s->expected&&
    fresh.effects[i].reserved[0]==s->saved.effects[i].reserved[0]){
  const m10v_slot *film=&fresh.slots[i];
  uint32_t value=s->value&255u,profile=film->halo_profile;
  if(s->focus==2){
   if(value&&!m10v_halo_enabled(film->film,1,profile))profile=M10V_UNIVERSAL_HALATION?M10V_HALO_SPILL:2;
   result=m10v_camera_library_halation(&fresh,i,value,film->halo_spread,film->halo_threshold,profile);
  }else result=m10v_camera_library_grain(&fresh,i,s->focus,value);
  if(!result)s->saved=fresh;
 }
 m10v_camera_library_mutation_end(loaded?&fresh:0);
 M10V_LOG(371,(uint32_t)(uintptr_t)s,s->expected,(uint32_t)result,loaded?fresh.sequence:0);
 return result;
}
static uint32_t film_detail_key(m10v_settings_controller *p,uint32_t key){
 m10v_settings *s=&p->state;
 uint32_t rows=m10v_film_detail_rows(s);
 s->error=0;
 if(key==M10V_KEY_BACK){
  if(s->value&M10V_FILM_DETAIL_EDIT)s->value=0;
  else {s->screen=M10V_SETTINGS_CATALOG;s->focus=0;}
 }else if(s->value&M10V_FILM_DETAIL_EDIT){
  uint32_t maximum=s->focus==2?8:s->focus==1?2:3;
  if(key==M10V_KEY_LEFT&&(s->value&255u))s->value--;
  if(key==M10V_KEY_RIGHT&&(s->value&255u)<maximum)s->value++;
  if(key==M10V_KEY_OK){
   if(film_detail_save(s))s->error=M10V_SETTINGS_SAVE_FAILED;
   else s->value=0;
  }
 }else if(key==M10V_KEY_OK)s->value=M10V_FILM_DETAIL_EDIT|detail_value(s);
 else if(key==M10V_KEY_UP)s->focus=s->focus?s->focus-1:rows-1;
 else if(key==M10V_KEY_DOWN)s->focus=s->focus+1<rows?s->focus+1:0;
 m10v_settings_ops o;ops(&o);
 m10v_settings_view_draw(&p->view,s,&o);
 return 1;
}
#endif
static uint32_t catalog_tile(uint32_t x,uint32_t y){
 if(x<M10V_FILM_GRID_X||y<M10V_FILM_GRID_Y)return 10;
 x-=M10V_FILM_GRID_X;y-=M10V_FILM_GRID_Y;
 uint32_t column=x/M10V_FILM_GRID_DX,row=y/M10V_FILM_GRID_DY;
 if(column>=5||row>=2||x%M10V_FILM_GRID_DX>=M10V_CARD_WIDTH||
    y%M10V_FILM_GRID_DY>=M10V_CARD_TILE_HEIGHT)return 10;
 return row*5+column;
}
#if M10V_MENU_HUB
static uint32_t roll_catalog_pick(m10v_settings_controller *p,uint32_t index){
 uint32_t id=index<p->state.group?item(0,index):0;
 if(M10V_CUSTOM(id)&&!m10v_roll_device_film_available(id)){
  p->state.error=M10V_SETTINGS_SAVE_FAILED;
  m10v_settings_ops o;ops(&o);m10v_settings_view_draw(&p->view,&p->state,&o);
  return 1;
 }
 if(id){
  m10v_settings_controller *parent=roll_catalog_parent(p);
  parent->roll_film=id;parent->roll_catalog_index=index;
  ((fn1)0x5316ca28u)((uint32_t)(uintptr_t)p);
 }
 return 1;
}
#endif
static uint32_t catalog_touch(m10v_settings_controller *p,uint32_t payload){
 if(p->page!=M10V_SETTINGS_FILMS||p->state.screen!=M10V_SETTINGS_CATALOG)return 0;
 /* Stock GR III 2.10 TouchModel (5323e768) publishes a 0x58-byte packet.
  * Its current point is at +8/+12 and the gesture kind at +0x50.
  * A single finger produces down (1), drag (5), optional fling (7),
  * and release (10). The prior sample copied to +0x28 retains the
  * last contact coordinates when the release sample clears them. */
 if(!ab_ram(payload,0x58)){
  p->film_touch_start=p->film_touch_last=0;
  return 0;
 }
 const uint8_t *packet=(const uint8_t *)(uintptr_t)payload;
 uint32_t kind=packet[0x50],fingers=packet[0];
 if((kind==1||kind==5)&&fingers==1){
  uint32_t x=*(const uint32_t *)(packet+8),y=*(const uint32_t *)(packet+12);
  if(x>720||y>480){p->film_touch_start=p->film_touch_last=0;return 0;}
  uint32_t point=(y<<16)|(x+1);
  if(kind==1){
   p->film_touch_start=p->film_touch_last=point;
   p->film_touch_dragged=0;
   M10V_LOG(76,x,y,p->state.index,0);
  }else if(p->film_touch_start){
   p->film_touch_last=point;
   p->film_touch_dragged=1;
  }
  return 0;
 }
 /* The stock touch model may queue a tap or double tap notification
  * before release. Commit exclusively on release to avoid a double toggle. */
 if((kind==2||kind==4||kind==7)&&fingers==0){
  if(kind==7)p->film_touch_dragged=1;
  return 0;
 }
 uint32_t start=p->film_touch_start,last=p->film_touch_last;
 p->film_touch_start=p->film_touch_last=0;
 if(!start)return 0;
 if(kind!=10||fingers){
  M10V_LOG(78,kind,fingers,p->state.index,0);
  return 0;
 }
 int32_t dx=(int32_t)(last&0xffffu)-(int32_t)(start&0xffffu);
 int32_t dy=(int32_t)(last>>16)-(int32_t)(start>>16);
 uint32_t width=(uint32_t)(dx<0?-dx:dx),height=(uint32_t)(dy<0?-dy:dy);
 uint32_t before=p->state.index,end=p->state.group;
 if(!p->film_touch_dragged&&packet[0x28]==1){
  uint32_t x=(start&0xffffu)-1,y=start>>16,tile=catalog_tile(x,y);
  uint32_t end_x=*(const uint32_t *)(packet+0x30),end_y=*(const uint32_t *)(packet+0x34);
#if M10V_MENU_HUB
  if(x>=21&&x<65&&y>=5&&y<49&&end_x+12>=x&&x+12>=end_x&&end_y+12>=y&&y+12>=end_y){
   uint32_t key=0x89;return m10v_settings_controller_key(p,(uint32_t)(uintptr_t)&key);
  }
#endif
  if(tile<10&&catalog_tile(end_x,end_y)==tile&&end_x+12>=x&&x+12>=end_x&&end_y+12>=y&&y+12>=end_y){
   m10v_settings_ops o;ops(&o);
   uint32_t index=(before/10)*10+tile;
#if M10V_MENU_HUB
   if(p->roll_picker)return roll_catalog_pick(p,index);
   if((y-M10V_FILM_GRID_Y)%M10V_FILM_GRID_DY>=M10V_CARD_HEIGHT){
    uint32_t id=index<end?item(0,index):0;
    for(uint32_t i=0;id&&i<M10V_SLOT_COUNT;i++)if(p->state.saved.slots[i].film==id){
     p->state.index=index;p->state.expected=id;p->state.focus=p->state.error=0;
     M10V_LOG(367,(uint32_t)(uintptr_t)p,index,id,0x10001u);
     m10v_settings_view_draw(&p->view,&p->state,&o);return 1;
    }
    return 1;
   }
#endif
   if(m10v_settings_catalog_tap(&p->state,&o,index)){
    M10V_LOG(367,(uint32_t)(uintptr_t)p,p->state.index,p->state.expected,0x10002u);
    M10V_LOG(79,x,y,index,(m10v_library_count(&p->state.saved)<<16)|p->state.error);
    m10v_settings_view_draw(&p->view,&p->state,&o);
    return 1;
   }
  }
 }else if(width>=60&&width>=2*height&&
    ((dx>0&&before>=10)||(dx<0&&before/10+1<(end+9)/10))){
  m10v_settings_ops o;ops(&o);
  m10v_settings_key(&p->state,&o,dx>0?M10V_KEY_PREVIOUS:M10V_KEY_NEXT);
  m10v_settings_view_draw(&p->view,&p->state,&o);
 }
 M10V_LOG(77,(uint32_t)dx,(uint32_t)dy,before,p->state.index);
 return p->state.index!=before;
}
#if M10V_MENU_HUB
static uint32_t hub_touch(m10v_settings_controller *p,uint32_t payload){
 if(!ab_ram(payload,0x58)){p->film_touch_start=0;return 0;}
 const uint8_t *packet=(const uint8_t *)(uintptr_t)payload;
 uint32_t kind=packet[0x50],fingers=packet[0];
 if((kind==1||kind==5)&&fingers==1){
  uint32_t x=*(const uint32_t *)(packet+8),y=*(const uint32_t *)(packet+12);
  if(x>=720||y>=480){p->film_touch_start=0;return 0;}
  if(kind==1)p->film_touch_start=(y<<16)|(x+1);
  if(p->film_touch_start)p->film_touch_last=(y<<16)|(x+1);
  return 1;
 }
 if((kind==2||kind==4||kind==7)&&!fingers)return 1;
 uint32_t start=p->film_touch_start,last=p->film_touch_last;
 p->film_touch_start=0;
 if(!start||kind!=10||fingers)return 0;
 int dx=(int)(last&65535)-(int)(start&65535),dy=(int)(last>>16)-(int)(start>>16);
 if(dy<0)dy=-dy;
 uint32_t x=(start&65535)-1,y=start>>16,pane=p->state.screen;
 M10V_LOG(342,pane,x,y,(uint32_t)dx);
 if(p->state.error){
  if(dx<=12&&dx>=-12&&dy<=12&&y>=248&&y<320)return hub_key(p,M10V_KEY_BACK);
  return 1;
 }
 uint32_t info=p->state.index>=3;
 if(!pane&&dy<35&&(dx>=60||dx<=-60)){
  if((info&&dx>=60)||(!info&&dx<=-60)){p->state.index=info?0:3;hub_draw(p);}
  return 1;
 }
 if(dx>12||dx<-12||dy>12)return 1;
 if(x>=32&&x<79&&y>=18&&y<64)return hub_key(p,M10V_KEY_BACK);
 if(!pane){
  if(y>=258&&y<312&&((info&&x<38)||(!info&&x>=682))){
   p->state.index=info?0:3;hub_draw(p);
  }else if(info&&y>=151&&y<397){
   if(hub_extended(p)){
    if(x>=247&&x<473)hub_activate(p,HUB_ROLL_CARD);
    else if(y>=169&&y<380&&x>=38&&x<233)hub_activate(p,3);
    else if(y>=169&&y<380&&x>=487&&x<682)hub_activate(p,4);
   }else{
    if(x>=124&&x<350)hub_activate(p,3);
    else if(x>=370&&x<596)hub_activate(p,4);
   }
  }else if(x>=247&&x<473&&y>=151&&y<397)hub_activate(p,0);
  else if(!info&&y>=169&&y<380){
   if(x>=38&&x<233)hub_activate(p,2);
   else if(x>=487&&x<682)hub_activate(p,1);
  }
 }else if(pane==HUB_ROLL_DISPLAY){
  if(hub_inside(roll_options,x,y)){hub_roll_action(p,ROLL_OPTIONS);hub_draw(p);}
 }else if(pane==HUB_ROLL_SETTINGS){
  m10v_roll_record r={0};
  int available=m10v_roll_device_snapshot(&r),open=roll_open(&r,available);
  int active=open&&r.status==M10V_ROLL_ACTIVE;
  uint32_t mask=roll_action_mask(available,open,active);
  for(uint32_t i=0;i<=ROLL_PRIMARY;i++){
   if((mask&(1u<<i))&&hub_inside(roll_box(i,active),x,y)){
    if(!hub_roll_action(p,i))hub_draw(p);
    break;
   }
  }
 }else if(pane==HUB_EXPIRY){
  if(x>=34&&x<686&&y>=86&&y<404){
   uint32_t row=(y-86)/53;
   if(row&&row<5&&!(M10V_EXPIRY(&p->state.saved)&3u))return 1;
   p->state.focus=row;
   return hub_key(p,row&&row<5&&x>=480&&x<600?M10V_KEY_LEFT:M10V_KEY_OK);
  }
 }else if(pane==HUB_HALF||pane==HUB_LIVE||pane==HUB_DNG){
  if(x>=34&&x<686&&y>=86&&y<(pane==HUB_LIVE?245u:192u)){p->state.focus=(y-86)/53;p->state.slot=0;hub_draw(p);}
  else if(y>=419&&y<464){
   if(x>=460&&x<568)return hub_key(p,M10V_KEY_BACK);
   if(x>=578&&x<686)return hub_key(p,M10V_KEY_OK);
  }
 }else if(pane<=2){
  if(x>=34&&x<686&&y>=M10V_HUB_ROW_Y){
   uint32_t height=pane==1&&hub_extended(p)?(m10v_settings_view_hub_artwork(&p->view)>=10?40u:M10V_HUB_EFFECT_R6_HEIGHT):M10V_HUB_ROW_HEIGHT;
   uint32_t row=(y-M10V_HUB_ROW_Y)/height,total=0;
   for(uint32_t bits=hub_mask(p);bits;bits>>=1)total+=bits&1u;
   if(row<total){p->state.focus=row;hub_activate(p,row);}
  }
 }
 return 1;
}
static uint32_t settings_touch(m10v_settings_controller *p,uint32_t payload){
 if(!ab_ram(payload,0x58)){p->film_touch_start=0;return 0;}
 const uint8_t *packet=(const uint8_t *)(uintptr_t)payload;
 uint32_t kind=packet[0x50],fingers=packet[0];
 if(kind==1&&fingers==1){
  uint32_t x=*(const uint32_t *)(packet+8),y=*(const uint32_t *)(packet+12);
  p->film_touch_start=x<720&&y<480?(y<<16)|(x+1):0;return 1;
 }
 if((kind==2||kind==4)&&!fingers)return 1;
 uint32_t point=p->film_touch_start;p->film_touch_start=0;
 if(!point||kind!=10||fingers||packet[0x28]!=1)return 0;
 uint32_t x=(point&65535)-1,y=point>>16,ex=*(const uint32_t *)(packet+0x30),ey=*(const uint32_t *)(packet+0x34);
 if(ex>=720||ey>=480||ex+12<x||x+12<ex||ey+12<y||y+12<ey)return 1;
 uint32_t key=0;
 m10v_settings *s=&p->state;
 if(x>=32&&x<77&&y>=18&&y<62)key=0x89;
 else if(x>=33&&x<687&&y>=86&&y<298){
  uint32_t row=(y-86)/53;
  if(p->page==M10V_SETTINGS_ZOOM){
   if(row>=3||p->zoom.error==2)return 1;
   m10v_zoom_menu_ops z;zoom_ops(&z);
   while(p->zoom.focus!=row)m10v_zoom_menu_key(&p->zoom,&z,M10V_KEY_DOWN);
   key=row&&x>=480?(x<600?0xce:0xcf):0xd8;
#if M10V_SHUTDOWN_ALBUM
  }else if(p->page==M10V_SETTINGS_SHUTDOWN){
   if(row>shutdown_count())return 1;
   s->focus=row;key=0xd8;
#endif
#if M10V_ADJ_EXTRA_CAMERA
  }else if(p->page==M10V_SETTINGS_ADJ_EXTRA){
   if(s->focus!=row){s->focus=row;s->value=(s->expected>>(8*row))&255u;}
   key=x>=480?(x<600?0xce:0xcf):0xd8;
#endif
  }else if(s->screen==M10V_SETTINGS_WATERMARK||s->screen==M10V_SETTINGS_STAMP||s->screen==M10V_SETTINGS_AB){
   if(s->screen==M10V_SETTINGS_WATERMARK&&row>=2)return 1;
   s->focus=row;key=s->screen==M10V_SETTINGS_AB&&row<2?(x>=480?0xcf:0xce):0xd8;
  }else if(s->screen==M10V_SETTINGS_VALUE||s->screen==M10V_SETTINGS_NAME)
   key=x>=480?(x<600?0xce:0xcf):0xd8;
  else if(s->screen==M10V_SETTINGS_FILM_DETAIL&&row<m10v_film_detail_rows(s)){
   if(!(s->value&M10V_FILM_DETAIL_EDIT)){s->focus=row;key=0xd8;}
   else if(s->focus==row&&x>=480)key=x<600?0xce:0xcf;
  }
 }
 if(s->screen==M10V_SETTINGS_FILM_DETAIL&&(s->value&M10V_FILM_DETAIL_EDIT)&&
    y>=419&&y<464){
  if(x>=460&&x<568)key=0x89;
  if(x>=578&&x<686)key=0xd8;
 }
 M10V_LOG(343,p->page,x,y,key);
 return key?m10v_settings_controller_key(p,(uint32_t)(uintptr_t)&key):1;
}
#endif
#endif
uint32_t m10v_settings_controller_key(m10v_settings_controller *p,uint32_t event){
 uint32_t raw=*(const uint16_t *)(uintptr_t)event,key;
#if M10V_MENU_HUB
 /* A physical MENU press backs out one owned level, like the on-screen
  * arrow. Release/hold packets remain for the original dispatcher. */
 if(raw==4u){
  uint32_t payload=*(const uint32_t *)(uintptr_t)(event+4);
  if(!ab_ram(payload,8u)||*(const uint8_t *)(uintptr_t)payload!=1u||
     *(const uint32_t *)(uintptr_t)(payload+4u)!=1u)return 0;
  p->pending_source=event;
  raw=0x89u;
 }
#endif
#if M10V_DEBUG_MODE && !M10V_CAMERA_GR3X && M10V_MENU_HUB
 if((p->page==M10V_SETTINGS_FILMS
#if M10V_ADJ_EXTRA_CAMERA
     ||p->page==M10V_SETTINGS_ADJ_EXTRA
#endif
    )&&raw!=0x30){
  M10V_LOG(365,(uint32_t)(uintptr_t)p,raw,p->state.index,p->state.expected);
  M10V_LOG(366,(uint32_t)(uintptr_t)p,*(const uint32_t *)(p->base+0x124),
    (p->state.screen<<16)|(p->state.slot&65535u),
    film_trace_active_tone());
 }
#endif
#if !M10V_CAMERA_GR3X
#if M10V_MENU_HUB
 if(raw==0x30&&p->page==HUB_PAGE)return hub_touch(p,*(const uint32_t *)(uintptr_t)(event+4));
 if(raw==0x30&&((p->page!=M10V_SETTINGS_FILMS&&p->page!=AB_HOST_PAGE)||
     p->state.screen==M10V_SETTINGS_FILM_DETAIL))
  return settings_touch(p,*(const uint32_t *)(uintptr_t)(event+4));
#endif
 if(raw==0x30)return catalog_touch(p,*(const uint32_t *)(uintptr_t)(event+4));
#endif
 M10V_LOG(82,raw,p->state.screen,p->state.focus,p->state.value);
 /* Physical MENU/DISP can be filtered before this virtual handler. The
  * dispatch adapter retries only an unhandled first press on this owned page. */
 if(raw==4||raw==5||raw==0x1b){
#if M10V_MENU_HUB
  if(p->page==M10V_SETTINGS_FILMS&&p->roll_picker&&raw==0x1b)return 1;
  if(raw==5&&p->page==M10V_SETTINGS_FILMS&&p->state.screen==M10V_SETTINGS_FILM_DETAIL){
   uint32_t payload=*(const uint32_t *)(uintptr_t)(event+4);
   if(!ab_ram(payload,8)||*(const uint8_t *)(uintptr_t)payload!=1||
      *(const uint32_t *)(uintptr_t)(payload+4)!=1)return 0;
   p->pending_source=event;
   return film_detail_key(p,M10V_KEY_BACK);
  }
#endif
  if(p->page!=M10V_SETTINGS_FILMS||p->state.screen!=M10V_SETTINGS_CATALOG)return 0;
  uint32_t payload=*(const uint32_t *)(uintptr_t)(event+4);
  if(!ab_ram(payload,8)||*(const uint8_t *)(uintptr_t)payload!=1||
     *(const uint32_t *)(uintptr_t)(payload+4)!=1)return 0;
  if(raw==0x1b){
#if M10V_MENU_HUB
   if(film_detail_open(p)){
    p->pending_source=event;
    m10v_settings_ops o;ops(&o);
    m10v_settings_view_draw(&p->view,&p->state,&o);return 1;
   }
#endif
   uint32_t retired=0;
   for(uint32_t i=0;i<M10V_SLOT_COUNT;i++)if(p->state.saved.slots[i].film&&!M10V_CUSTOM(p->state.saved.slots[i].film)&&!m10v_directory_name(p->state.saved.slots[i].film))retired=1;
   if(!retired)return 0;
  }
  p->pending_source=event;
  if(raw==4){
   p->state.screen=M10V_SETTINGS_CLOSED;
   ((fn3)0x5316c9d8u)((uint32_t)(uintptr_t)p,0x08000000u,0x10000000u);
   return 1;
  }
  key=raw==5?M10V_KEY_BACK:M10V_KEY_CLEAN;
 }else switch(raw){
 case 0xce:key=M10V_KEY_LEFT;break;
 case 0xcf:case 0xd3:key=M10V_KEY_RIGHT;break;
 case 0xd0:case 0xd4:key=M10V_KEY_UP;break;
 case 0xd1:case 0xd5:key=M10V_KEY_DOWN;break;
 case 0xd8:key=M10V_KEY_OK;break;
 case 0x86:case 0x89:case 0xda:key=M10V_KEY_BACK;break;
 default:return 0;
 }
#if M10V_MENU_HUB
 if(p->page==HUB_PAGE)return hub_key(p,key);
#if !M10V_CAMERA_GR3X
 if(p->page==M10V_SETTINGS_FILMS&&p->roll_picker&&p->state.screen==M10V_SETTINGS_CATALOG&&key==M10V_KEY_OK)
  return roll_catalog_pick(p,p->state.index);
 if(p->page==M10V_SETTINGS_FILMS&&p->state.screen==M10V_SETTINGS_FILM_DETAIL)return film_detail_key(p,key);
#endif
#endif
#if M10V_SHUTDOWN_ALBUM
 if(p->page==M10V_SETTINGS_SHUTDOWN){
  m10v_settings *s=&p->state;uint32_t count=shutdown_count();
  if(key==M10V_KEY_BACK){((fn1)0x5316ca28u)((uint32_t)(uintptr_t)p);return 1;}
  if(key==M10V_KEY_UP)s->focus=s->focus?s->focus-1:count;
  if(key==M10V_KEY_DOWN)s->focus=s->focus<count?s->focus+1:0;
  if(key==M10V_KEY_OK){
   if(shutdown_save(s->focus)){s->value=s->focus;s->error=0;}
   else s->error=M10V_SETTINGS_SAVE_FAILED;
  }
  m10v_settings_view_shutdown(&p->view,s,count);return 1;
 }
#endif
#if M10V_ADJ_EXTRA_CAMERA
 if(p->page==M10V_SETTINGS_ADJ_EXTRA){
  m10v_settings *s=&p->state;
  s->error=0;
  if(key==M10V_KEY_BACK){
   ((fn1)0x5316ca28u)((uint32_t)(uintptr_t)p);
   return 1;
  }
  if(key==M10V_KEY_UP||key==M10V_KEY_DOWN){
   s->focus=(s->focus+(key==M10V_KEY_UP?3u:1u))&3u;
   s->value=(s->expected>>(8*s->focus))&255u;
  }else if(key==M10V_KEY_LEFT||key==M10V_KEY_RIGHT){
   uint32_t index=0,count=M10V_ADJ_EXTRA_STOCK_CHOICES+sizeof(adj_extra_functions);
   for(uint32_t i=1;i<count;i++)if(adj_function(i)==s->value)index=i;
   index=key==M10V_KEY_LEFT?(index?index-1:count-1):(index+1==count?0:index+1);
   s->value=adj_function(index);
  }else if(key==M10V_KEY_OK){
   uint32_t shift=8*s->focus,old=(s->expected>>shift)&255u;
   if(s->value!=old){
    if(m10v_adj_extra_camera_assign(s->focus+6,s->value))
     s->expected=(s->expected&~(255u<<shift))|(s->value<<shift);
    else s->error=M10V_SETTINGS_SAVE_FAILED;
   }
  }
  m10v_settings_view_adj(&p->view,s);
  return 1;
 }
#endif
 if(p->page==M10V_SETTINGS_ZOOM){
  m10v_zoom_menu_ops z;zoom_ops(&z);
  m10v_zoom_menu_key(&p->zoom,&z,key);
  if(p->zoom.closed)((fn1)0x5316ca28u)((uint32_t)(uintptr_t)p);
  else m10v_settings_view_zoom(&p->view,&p->zoom);
  return 1;
 }
 p->film_touch_start=p->film_touch_last=0;
 m10v_settings_ops o;ops(&o);uint32_t before=p->state.screen;
 if(before==M10V_SETTINGS_CATALOG&&key<=M10V_KEY_OK)p->state.focus=0;
 m10v_settings_key(&p->state,&o,key);
 if(before==M10V_SETTINGS_CATALOG&&p->state.screen==M10V_SETTINGS_FILMS&&key==M10V_KEY_OK){p->ab.enabled=0;ab_clear(&p->ab);}
 if(p->state.screen==M10V_SETTINGS_AB&&p->state.value){
  if(p->state.value==2){p->ab.enabled=0;ab_clear(&p->ab);p->state.screen=M10V_SETTINGS_CLOSED;}
  else{
   uint32_t a=p->state.slot,b=p->state.index; m10v_library_state fresh;
   if(a==b){p->state.error=M10V_SETTINGS_CHANGED;}
   else if(a>=M10V_TONE_CHOICES||b>=M10V_TONE_CHOICES||m10v_camera_library_load(&fresh)<0||ab_save(a,b))p->state.error=M10V_SETTINGS_SAVE_FAILED;
   else{
    uint32_t current=ab_current(),target=current==b?b:a;
    if(current!=target&&ab_apply(target))p->state.error=M10V_SETTINGS_SAVE_FAILED;
    else{
     for(uint32_t i=0;i<sizeof(fresh);i++)((uint8_t *)&p->state.saved)[i]=((const uint8_t *)&fresh)[i];
     uint32_t sa=m10v_ab_slot(a),sb=m10v_ab_slot(b);
     m10v_ab_start(&p->ab,a,b,target,sa<M10V_SLOT_COUNT?fresh.slots[sa].film:0,sb<M10V_SLOT_COUNT?fresh.slots[sb].film:0);
     p->state.screen=M10V_SETTINGS_CLOSED;
    }
   }
  }
  p->state.value=0;
 }
 if(p->page==M10V_SETTINGS_FILMS)M10V_LOG(367,(uint32_t)(uintptr_t)p,p->state.index,p->state.expected,raw);
 M10V_LOG(83,raw,p->state.screen,p->state.focus,(p->state.error<<16)|p->state.value);
 if(p->state.screen==M10V_SETTINGS_CLOSED)((fn1)0x5316ca28u)((uint32_t)(uintptr_t)p);
 else m10v_settings_view_draw(&p->view,&p->state,&o);
 M10V_LOG(84,raw,p->state.screen,p->state.focus,(p->state.error<<16)|p->state.value);
 return 1;
}

/* Scoped to the original key dispatch call site, never the global route getter. */
uint32_t m10v_settings_controller_key_route(uint32_t model){
 uint32_t route=((fn1)0x53228c4cu)(model);
#if M10V_PHOTO_RECIPE && M10V_MENU_HUB
 if(route==M10V_WB_ROUTE)return 0x02000052u;
#endif
#if M10V_MENU_HUB
 if(route==M10V_SETTINGS_HUB_ROUTE)return 0x0200004au;
#endif
#if M10V_SHUTDOWN_ALBUM
 if(route==M10V_SETTINGS_SHUTDOWN_ROUTE&&shutdown_count())return 0x0200004au;
#endif
#if M10V_ADJ_EXTRA_CAMERA
 if(route==M10V_SETTINGS_ADJ_ROUTE)return 0x0200004au;
#endif
 return route==M10V_SETTINGS_FILMS_ROUTE||route==M10V_SETTINGS_STAMP_ROUTE||route==M10V_SETTINGS_NAME_ROUTE||route==M10V_SETTINGS_AB_ROUTE||route==M10V_SETTINGS_ZOOM_ROUTE?0x0200004au:route;
}

/* Dynamic bitmap metadata belongs to the same heap allocation as its pixels.
 * Only the five private icon IDs call this provider. No ROM writes or retained
 * global heap pointers; original TopMenu/root lifetime owns the lookup. */
uint32_t m10v_settings_controller_card_directory(uint32_t id){
 (void)id;
 if(!(*(const volatile uint32_t *)0x55063910u&1u))return 0;
 uint32_t owner=*(const volatile uint32_t *)0x55063988u;
 if((owner&3)||owner<0x55000000u||owner>0x80000000u-0x213cu)return 0;
#if M10V_MENU_HUB
 if(id==M10V_HUB_BITMAP_ID||id==M10V_THEME_BITMAP_ID){
  if(owner>0x80000000u-M10V_SETTINGS_HUB_BYTES)return 0;
  m10v_settings_controller *p=hub(owner);
  if(*(uint32_t *)p!=m10v_settings_controller_vtable())return 0;
  return id==M10V_THEME_BITMAP_ID?m10v_settings_view_theme_directory(p->theme_heap):
    m10v_settings_view_hub_directory(&p->view);
 }
#endif
 m10v_settings_controller *p=page(owner,0);
 if(*(uint32_t *)p!=m10v_settings_controller_vtable()||p->view.count!=M10V_VIEW_COUNT)return 0;
 uint32_t heap=p->view.widgets[M10V_VIEW_HEAP];
 if((heap&3)||heap<0x55000000u||heap>0x80000000u-M10V_CARD_HEAP_BYTES)return 0;
 return heap+M10V_CARD_DIRECTORY_OFFSET-M10V_CARD_FIRST*4u;
}
