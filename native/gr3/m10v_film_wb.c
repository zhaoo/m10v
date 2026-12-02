/* Private instance of the original capture WhiteBalanceDetailController.
 * Original native pad geometry, coordinate mapping and formatting are reused.
 * No native WB setters are called for this instance. Body WB banks stay owned
 * by their original controller; only the private composite journal is saved. */
#include "m10v_film_wb.h"
#include "m10v_film_adjustments.h"
#include "m10v_tone.h"
#include "m10v_debug.h"
typedef uint32_t (*fn1)(uint32_t);
typedef uint32_t (*fn2)(uint32_t,uint32_t);
typedef uint32_t (*fn3)(uint32_t,uint32_t,uint32_t);
typedef struct {
 uint8_t native[0x1ac];
 uint32_t magic,constructed,pending,active,slot,film,bank,box,packed;
} wb_page;
_Static_assert(sizeof(wb_page)<=M10V_WB_OWNER_BYTES,"private WB owner tail");
extern uint32_t m10v_camera_library_box_id(void);
extern uint32_t m10v_camera_library_adj_tone(void);
#if M10V_ROLL_NATIVE_DEVICE
extern int m10v_camera_library_roll_preview(m10v_library_state *,uint32_t);
#endif
extern uint32_t m10v_wb_stock_pad(uint32_t),m10v_wb_stock_label(uint32_t);
extern uint32_t m10v_wb_stock_move_ba(uint32_t),m10v_wb_stock_move_gm(uint32_t);
extern uint32_t m10v_wb_stock_is_custom(uint32_t),m10v_wb_stock_is_kelvin(uint32_t);
extern uint32_t m10v_wb_stock_is_transfer(uint32_t);
extern uint32_t m10v_wb_stock_accept(uint32_t),m10v_wb_stock_cancel(uint32_t),m10v_wb_stock_finish(uint32_t);
static const uint32_t table[15];
static int ram(uint32_t p,uint32_t n){return !(p&3)&&p>=0x55000000u&&p<=0x80000000u-n;}
static wb_page *owner(void){
 if(!(*(const volatile uint32_t *)0x55063910u&1u))return 0;
 uint32_t p=*(const volatile uint32_t *)(0x55063914u+0x74u);
 if(!ram(p,M10V_WB_OWNER_OFFSET+M10V_WB_OWNER_BYTES))return 0;
 wb_page *w=(wb_page *)(uintptr_t)(p+M10V_WB_OWNER_OFFSET);
 return w->magic==0x3142574du?w:0;
}
static wb_page *page(uint32_t ui){
 wb_page *w=owner();
 return w&&(uint32_t)(uintptr_t)w==ui&&w->constructed&&
  *(const uint32_t *)(uintptr_t)ui==(uint32_t)(uintptr_t)table?w:0;
}
void m10v_wb_init(uint32_t p){
 if(!ram(p,M10V_WB_OWNER_OFFSET+M10V_WB_OWNER_BYTES))return;
 wb_page *w=(wb_page *)(uintptr_t)(p+M10V_WB_OWNER_OFFSET);
 for(uint32_t i=0;i<M10V_WB_OWNER_BYTES;i++)((uint8_t *)w)[i]=0;
 w->magic=0x3142574du;
}
void m10v_wb_dispose(uint32_t p){
 wb_page *w=owner();if(!w||p+M10V_WB_OWNER_OFFSET!=(uint32_t)(uintptr_t)w)return;
 w->active=w->pending=0;
 if(w->constructed){((fn1)0x531c1328u)((uint32_t)(uintptr_t)w);w->constructed=0;}
 w->magic=0;
}
uint32_t m10v_wb_factory(void){
 /* The original asynchronous return resolves its source controller again
  * after pending/active clear. Retain it for the whole TopMenu lifetime. */
 wb_page *w=owner();if(!w||(!w->pending&&!w->constructed))return 0;
 if(!w->constructed){
  ((fn1)0x531c1d20u)((uint32_t)(uintptr_t)w);
  *(uint32_t *)w=(uint32_t)(uintptr_t)table;w->constructed=1;
 }
 return (uint32_t)(uintptr_t)w;
}
static uint32_t body_si(void){
 if(!(*(const volatile uint32_t *)0x553458acu&1u))return 0;
 uint32_t b=*(const volatile uint32_t *)0x553458b0u;
 if(!ram(b,0x51c))return 0;
 uint32_t h=*(const uint32_t *)(uintptr_t)(b+0x518);
 if(!ram(h,4))return 0;
 uint32_t si=*(const uint32_t *)(uintptr_t)h;
 /* Same still/movie byte as original53549958 ->53551458. The UI WB
  * singleton is lazy and can be absent until its stock menu is opened. */
 return ram(si,0x800)&&!*(const uint8_t *)(uintptr_t)(si+0x74e)?si:0;
}
uint32_t m10v_wb_open(uint32_t ui,uint32_t slot){
 wb_page *w=owner();m10v_library_state s;uint32_t p=0;
 M10V_LOG(426,ui,slot,(uint32_t)(uintptr_t)w,0);
 if(!w||!ram(ui,0x1a0)||slot>=M10V_SLOT_COUNT||
    *(const uint32_t *)(uintptr_t)(ui+0x124)!=0x02000014u||
    ((const uint8_t *)(uintptr_t)ui)[0x198]!=m10v_slot_tone(slot)||
    ((const uint8_t *)(uintptr_t)ui)[0x19a]||((const uint8_t *)(uintptr_t)ui)[0x19b]||
    ((const uint8_t *)(uintptr_t)ui)[0x19d]||m10v_camera_library_load(&s)<0||
    !s.slots[slot].film||!m10v_camera_library_adjustments(&s,slot,&p))return 0;
 uint32_t si=body_si();if(!si)return 0;
 if(!(p&M10V_WB_ENABLED)){
  uint32_t gm=*(const uint8_t *)(uintptr_t)(si+0x76d),ba=*(const uint8_t *)(uintptr_t)(si+0x76e);
  if(gm>28||ba>28)return 0;
  p=(p&0xfffffu)|M10V_WB_ENABLED|(gm<<20)|(ba<<25);
 }
 w->slot=slot;w->film=s.slots[slot].film;w->bank=s.effects[slot].reserved[0];
 w->box=m10v_camera_library_box_id();w->packed=p;w->active=0;w->pending=1;
 M10V_LOG(420,slot,w->film,w->box,p);
 M10V_LOG(424,slot,w->film,s.sequence,s.crc);
 return ((fn3)0x5316c9d8u)(ui,M10V_WB_ROUTE,*(const uint32_t *)(uintptr_t)(ui+0x124));
}
uint32_t m10v_wb_ready(uint32_t ui,uint32_t parameters){
 if(!page(ui)||!ram(parameters,0x28))return 0;
 *(uint8_t *)(uintptr_t)(parameters+0x13)=0;
 return ((fn2)0x53234ec8u)(parameters+0x14,1);
}
uint32_t m10v_wb_is_custom(uint32_t ui){return page(ui)?0:m10v_wb_stock_is_custom(ui);}
uint32_t m10v_wb_is_kelvin(uint32_t ui){return page(ui)?0:m10v_wb_stock_is_kelvin(ui);}
uint32_t m10v_wb_is_transfer(uint32_t ui){return page(ui)?0:m10v_wb_stock_is_transfer(ui);}
uint32_t m10v_wb_pad(uint32_t ui){
 wb_page *w=page(ui);if(!w)return m10v_wb_stock_pad(ui);
 return ((fn3)0x533a0c84u)(*(const uint32_t *)(uintptr_t)(ui+0x188),m10v_wb_ba(w->packed),m10v_wb_gm(w->packed));
}
uint32_t m10v_wb_label(uint32_t ui){
 wb_page *w=page(ui);if(!w)return m10v_wb_stock_label(ui);
 uint32_t text[3]={0,0,*(const uint32_t *)0x5405577cu};
 uint32_t model=((fn1)0x5320b67cu)(((fn1)0x5320ad88u)(0));
 ((uint32_t (*)(uint32_t,uint32_t *,uint32_t,uint32_t,uint32_t))0x532adbb0u)(model,text,m10v_wb_gm(w->packed),m10v_wb_ba(w->packed),1);
 return ((uint32_t (*)(uint32_t,const uint32_t *))0x53390ef8u)(*(const uint32_t *)(uintptr_t)(ui+0x194),text);
}
static uint32_t move(uint32_t ui,uint32_t gm){
 wb_page *w=page(ui);if(!w)return gm?m10v_wb_stock_move_gm(ui):m10v_wb_stock_move_ba(ui);
 uint32_t pad=*(const uint32_t *)(uintptr_t)(ui+0x188);
 if(!ram(pad,0xfc)||!w->active)return 0;
 uint32_t index=*(const uint32_t *)(uintptr_t)(pad+(gm?0xf8:0xf4));
 if(index>28)return 0;
 uint32_t v=((const uint8_t *)(gm?0x53b59340u:0x53b59030u))[index];
 if(v>28)return 0;
 uint32_t shift=gm?20u:25u,p=w->packed;
 __atomic_store_n(&w->packed,(p&~(31u<<shift))|(v<<shift),__ATOMIC_RELEASE);
 return 1;
}
uint32_t m10v_wb_move_ba(uint32_t ui){return move(ui,0);}
uint32_t m10v_wb_move_gm(uint32_t ui){return move(ui,1);}
uint32_t m10v_wb_enter(uint32_t ui,uint32_t route,uint32_t flags){
 (void)flags;wb_page *w=page(ui);if(!w||route!=M10V_WB_ROUTE||!w->pending)return 0;
 for(uint32_t i=0x1a6;i<=0x1aa;i++)((uint8_t *)(uintptr_t)ui)[i]=0;
 /* Original UI-only still/movie context and custom-bank list refresh. This
  * initializes a lazy/stale WB view model; it does not write any WB bank. */
 ((fn1)0x531c1b70u)(ui);
 __atomic_store_n(&w->active,1,__ATOMIC_RELEASE);
 ((fn1)0x531c1668u)(ui);((fn1)0x531c16fcu)(ui);((fn1)0x531c19d0u)(ui);((fn1)0x531c296cu)(ui);
 return ((fn3)0x5316d354u)(ui,0,*(const uint32_t *)(uintptr_t)(ui+0x158));
}
uint32_t m10v_wb_leave(uint32_t ui){
 wb_page *w=page(ui);if(!w)return 0;
 __atomic_store_n(&w->active,0,__ATOMIC_RELEASE);w->pending=0;return 0;
}
static uint32_t finish(uint32_t ui,uint32_t save){
 wb_page *w=page(ui);if(!w||!w->active)return 0;
 int result=0;m10v_library_state s;
 if(save){
  if(m10v_camera_library_box_id()!=w->box||m10v_camera_library_load(&s)<0||
     s.slots[w->slot].film!=w->film||s.effects[w->slot].reserved[0]!=w->bank)result=-1;
  else result=m10v_camera_library_adjust(&s,w->slot,5,w->packed>>20);
 }
 M10V_LOG(save?422:423,w->slot,w->film,w->packed,(uint32_t)result);
 if(result){((fn3)0x53396f80u)(*(const uint32_t *)(uintptr_t)(ui+0x160),824,0);return 0;}
 __atomic_store_n(&w->active,0,__ATOMIC_RELEASE);w->pending=0;
 M10V_LOG(427,w->slot,w->film,*(const uint32_t *)(uintptr_t)(ui+0x150),w->constructed);
 return ((fn1)0x5316ca28u)(ui);
}
uint32_t m10v_wb_accept(uint32_t ui){return page(ui)?finish(ui,1):m10v_wb_stock_accept(ui);}
uint32_t m10v_wb_cancel(uint32_t ui){return page(ui)?finish(ui,0):m10v_wb_stock_cancel(ui);}
uint32_t m10v_wb_finish(uint32_t ui){return page(ui)?finish(ui,1):m10v_wb_stock_finish(ui);}
uint32_t m10v_wb_event(uint32_t ui,uint32_t event){
 if(!page(ui)||!ram(event,2))return 0;
 uint32_t code=*(const uint16_t *)(uintptr_t)event;
 /* The fine-tune entry edits the pad only. WB-bank/temperature-navigation
  * controls stay in the original WB page, never redirect this private route. */
 if(code==0x15e&&!body_si())return finish(ui,0);
 if(code==0x88||code==0x16b||code==0x8f||code==4)return 0;
 return ((fn2)0x531c30a4u)(ui,event);
}
uint32_t m10v_wb_mode(uint32_t ui,uint32_t parameters){
 /* The native virtual34 is a pure property/type gate, not a WB setter. */
 return ((fn2)0x532ca218u)(ui,parameters);
}
static const uint32_t table[15]={0x5316c7e0u,(uint32_t)(uintptr_t)m10v_wb_leave,(uint32_t)(uintptr_t)m10v_wb_leave,
 0x5316c740u,0x531c131cu,0x5316dfa8u,(uint32_t)(uintptr_t)m10v_wb_ready,(uint32_t)(uintptr_t)m10v_wb_enter,
 (uint32_t)(uintptr_t)m10v_wb_leave,0x5316c758u,(uint32_t)(uintptr_t)m10v_wb_event,0x5316c768u,0x5316d0f0u,
 (uint32_t)(uintptr_t)m10v_wb_mode,0x5316cec8u};
/* Called only by the original Live WB gain/history axis loads, with its
 * embedded SI. Still WB uses its independent frozen-exposure hook. Reading
 * the cache here never mutates the body SI, its banks or the Live SI copy. */
uint32_t m10v_wb_axis(uint32_t si,uint32_t axis){
 if(axis>1||!ram(si,0x800))return 14;
 uint32_t native=*(const uint8_t *)(uintptr_t)(si+0x76d+axis);
 if(*(const uint8_t *)(uintptr_t)(si+0x74e)!=0)return native;
 uint32_t tone=*(const uint8_t *)(uintptr_t)(si+0x77c),candidate=m10v_camera_library_adj_tone(),p=0;
 if(m10v_tone_valid(candidate))tone=candidate;
 uint32_t slot=m10v_tone_slot(tone);
 m10v_library_state s;
 if(slot>=M10V_SLOT_COUNT||
#if M10V_ROLL_NATIVE_DEVICE
    !m10v_camera_library_roll_preview(&s,tone)||
#else
    !m10v_camera_library_preview(&s)||
#endif
    !m10v_camera_library_adjustments(&s,slot,&p))return native;
 wb_page *w=owner();
 if(w&&__atomic_load_n(&w->active,__ATOMIC_ACQUIRE)&&w->slot==slot&&
    w->box==m10v_camera_library_box_id()&&w->film==s.slots[slot].film&&w->bank==s.effects[slot].reserved[0])p=__atomic_load_n(&w->packed,__ATOMIC_ACQUIRE);
 return (p&M10V_WB_ENABLED)&&m10v_adjust_valid(p)?(axis?m10v_wb_ba(p):m10v_wb_gm(p)):native;
}
