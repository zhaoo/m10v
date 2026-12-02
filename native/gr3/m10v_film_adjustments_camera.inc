/* Included by the camera ABI adapter. UI/storage lifecycle only. */
#include "m10v_film_adjustments.h"
typedef struct {
 uint32_t magic,version;
 m10v_library_state state;
 uint32_t values[M10V_SLOT_COUNT],crc;
} adjust_record;
_Static_assert(sizeof(adjust_record)==236,"five-control journal ABI");
static uint32_t state_crc(const void *,uint32_t);
static void adjust_path(char name[12],uint32_t box,uint32_t page){
 static const char pattern[12]="M10VT0A.BIN";
 for(uint32_t i=0;i<12;i++)name[i]=pattern[i];
 name[5]=(char)('0'+box);name[6]=(char)('A'+page);
}
static int adjust_record_valid(const adjust_record *r){
 if(r->magic!=0x3141544du||(r->version!=1&&r->version!=2)||!m10v_library_valid(&r->state)||
    r->crc!=state_crc(r,offsetof(adjust_record,crc)))return 0;
 for(uint32_t i=0;i<M10V_SLOT_COUNT;i++)if(!m10v_adjust_valid(r->values[i])||
    (r->version==1&&(r->values[i]>>20))||
    (!r->state.slots[i].film&&r->values[i]))return 0;
 return 1;
}
static int adjust_read(uint32_t fs,uint32_t box,adjust_record *out){
 if(box>6)return 0;
 adjust_record r[2];int good[2]={0,0};
 for(uint32_t i=0;i<sizeof(r);i++)((uint8_t *)r)[i]=0;
 for(uint32_t i=0;i<2;i++){char name[12];adjust_path(name,box,i);good[i]=((read_fn)0x53825648u)(fs,name,sizeof(r[i]),&r[i])&&adjust_record_valid(&r[i]);}
 if(!good[0]&&!good[1])return 0;
 uint32_t chosen=!good[0]||(good[1]&&r[1].state.sequence>r[0].state.sequence);
 for(uint32_t i=0;i<sizeof(*out);i++)((uint8_t *)out)[i]=((const uint8_t *)&r[chosen])[i];
 return 1;
}
static int adjust_write(uint32_t fs,uint32_t box,adjust_record *next){
 adjust_record back;
 next->crc=state_crc(next,offsetof(adjust_record,crc));
 char name[12];adjust_path(name,box,next->state.sequence&1u);
 if(!adjust_record_valid(next)||!((write_fn)0x53825fa8u)(fs,name,sizeof(*next),next))return -1;
 for(uint32_t i=0;i<sizeof(back);i++)((uint8_t *)&back)[i]=0;
 if(!((read_fn)0x53825648u)(fs,name,sizeof(back),&back)||!adjust_record_valid(&back))return -1;
 for(uint32_t i=0;i<sizeof(*next);i++)if(((const uint8_t *)&back)[i]!=((const uint8_t *)next)[i])return -1;
 return 0;
}
static int adjust_store(uint32_t fs,uint32_t box,const m10v_library_state *state,int changed,uint32_t packed){
 adjust_record prior,next;
 int found=adjust_read(fs,box,&prior)||(box&&adjust_read(fs,0,&prior));
 next.magic=0x3141544du;next.version=2;copy(&next.state,state);
 for(uint32_t i=0;i<M10V_SLOT_COUNT;i++){
  next.values[i]=0;
  if(found&&state->slots[i].film){
   /* Same-index priority retains independently configured duplicate banks. */
   for(uint32_t n=0;n<M10V_SLOT_COUNT;n++){
    uint32_t j=n?((i+n)%M10V_SLOT_COUNT):i;
    if(state->slots[i].film==prior.state.slots[j].film&&
       state->effects[i].reserved[0]==prior.state.effects[j].reserved[0]){next.values[i]=prior.values[j];break;}
   }
  }
 }
 if(changed>=0&&(uint32_t)changed<M10V_SLOT_COUNT)next.values[changed]=packed;
 return adjust_write(fs,box,&next);
}
