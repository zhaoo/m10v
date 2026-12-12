/* Global DNG policy: native SD ABI, UI-only I/O, capture reads committed RAM. */
#include "m10v_dng_filter_camera.h"
#include "m10v_dng_filter_store.h"
#include "m10v_debug.h"
typedef uint32_t (*fn1)(uint32_t);
typedef uint32_t (*fn2)(uint32_t,uint32_t);
typedef uint32_t (*fn3)(uint32_t,uint32_t,uint32_t);
typedef int (*roll_sd_volume_fn)(uint32_t,const char *);
typedef int (*open_fn)(uint32_t,const char *,uint32_t,uint32_t *,uint32_t *);
typedef int (*transfer_fn)(uint32_t,uint32_t,void *,uint32_t,uint32_t *);
typedef int (*position_fn)(uint32_t,uint32_t,uint32_t *,uint32_t *);
typedef int (*close_fn)(uint32_t,uint32_t,uint32_t *);
typedef struct {m10v_dng_filter_store store;int status;uint32_t owner,magic,reserved;} dng_cache;
_Static_assert(sizeof(dng_cache)==M10V_DNG_FILTER_OWNER_BYTES,"DNG owner extent");
static int roll_sd_ram(uint32_t p,uint32_t n){return !(p&3u)&&p>=0x55000000u&&p<=0x80000000u-n;}
static dng_cache *cache(uint32_t owner){
 return roll_sd_ram(owner,M10V_DNG_FILTER_OWNER_OFFSET+sizeof(dng_cache))?
  (dng_cache *)(uintptr_t)(owner+M10V_DNG_FILTER_OWNER_OFFSET):0;
}
static dng_cache *current(void){
 if(!(*(const volatile uint32_t *)0x55063910u&1u))return 0;
 uint32_t owner=*(const volatile uint32_t *)0x55063988u;
 dng_cache *c=cache(owner);
 return c&&c->magic==0x31434744u&&c->owner==owner?c:0;
}
#if M10V_R28
/* The last owner word is session-only; it is never serialized in DNGFLT.
 * Bits 0/1 select dim AF drive and the charge overlay. Upper bits are an
 * edit generation for remote compare-and-swap. */
uint32_t m10v_dng_filter_camera_assist(void){
 dng_cache *c=current();return c?__atomic_load_n(&c->reserved,__ATOMIC_ACQUIRE)&3u:4u;
}
uint32_t m10v_dng_filter_camera_assist_generation(void){
 dng_cache *c=current();return c?__atomic_load_n(&c->reserved,__ATOMIC_ACQUIRE)>>2:0;
}
uint32_t m10v_dng_filter_camera_generation(void){
 dng_cache *c=current();return c?c->store.sequence:0;
}
int m10v_dng_filter_camera_set_assist(uint32_t mode){
 dng_cache *c=current();if(!c||mode>3)return -1;
 uint32_t v=__atomic_load_n(&c->reserved,__ATOMIC_RELAXED);
 __atomic_store_n(&c->reserved,((v+4u)&~3u)|mode,__ATOMIC_RELEASE);
 return 0;
}
/* This is reached only on the unsigned-high drive level 3 path. The stock
 * peak, rise, motor limits and every bright-light path are unchanged. */
uint32_t m10v_dng_filter_camera_af_drive(void){
 return (m10v_dng_filter_camera_assist()&1u)?2u:3u;
}
/* GR III 2.10 power telemetry. Treat a racing producer, invalid report,
 * native warning level or external supply as unavailable. No UI writes here. */
uint32_t m10v_dng_filter_camera_charge(void){
 const volatile uint32_t *holder=(const volatile uint32_t *)0x55348f70u;
 if(!(*(const volatile uint8_t *)0x55349090u&1))return 0;
 uint32_t service=*holder;
 if(!roll_sd_ram(service,0xb0))return 0;
 const volatile uint32_t *s=(const volatile uint32_t *)(uintptr_t)service;
 uint32_t index=s[0xac/4];
 if(index&0x8000u)return 0;
 uint32_t buffer=s[0x5c/4+(index&1u)];
 if(!roll_sd_ram(buffer,8))return 0;
 uint32_t report=*(const volatile uint32_t *)(uintptr_t)(buffer+4);
 if(s[0xac/4]!=index||*holder!=service)return 0;
 uint32_t level=(report>>16)&15u,pct=report>>24;
 return (report&15u)==1u&&level>=2&&level<=4&&pct<=100?pct:0;
}
/* Both callers validate a 720x480 or 360x240 RGBA surface first. */
void m10v_dng_filter_camera_digits(volatile uint32_t *dst,uint32_t stride,uint32_t scale,uint32_t value){
 static const uint8_t rows[11][7]={
  {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
  {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
  {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
  {14,17,17,15,1,1,14},{17,21,2,4,8,21,17}};
 if(!value||value>100||(scale!=1&&scale!=2)||stride<360*scale)return;
 uint32_t tens=value*205u>>11;
 uint8_t digits[4]={value==100?1:11,tens==10?0:tens,value-10*tens,10};
 for(uint32_t y=0;y<11;y++)for(uint32_t x=0;x<31;x++){
  uint32_t d=x/8,k=x%8,n=digits[d];
  uint32_t ink=(n<11&&k>=1&&k<=5&&y>=2&&y<=8&&(rows[n][y-2]&(32u>>k)))?
   (value<=20?0xff7ac4eau:0xffffffffu):0xd0202020u;
  for(uint32_t j=0;j<scale;j++)for(uint32_t i=0;i<scale;i++)
   dst[(y*scale+j)*stride+x*scale+i]=ink;
 }
}
#endif
static uint32_t filesystem(void){
 uint32_t manager=((uint32_t (*)(void))0x535847d8u)();
 if(!roll_sd_ram(manager,24))return 0;
 uint32_t fs=*(const uint32_t *)(uintptr_t)(manager+20);
 return roll_sd_ram(fs,32)&&*(const uint32_t *)(uintptr_t)fs==0x53d252d0u?fs:0;
}
/* Same hash-pinned concrete FAT/alternate absence proof as roll journal.
 * A mapped FileMaster open error must never be interpreted as no record. */
static int dng_absent(uint32_t fs, const char *path) {
    const uint32_t *master = (const void *)(uintptr_t)fs;
    roll_sd_volume_fn volume = (roll_sd_volume_fn)0x535964c4u;
    if (!roll_sd_ram(master[2],36u)) return 0;
    unsigned drive = (unsigned)volume(master[2],path);
    uint32_t drivers = master[6], mutexes = master[7];
    if (drive >= 26u || !roll_sd_ram(drivers,4u*(drive+1u)) ||
        !roll_sd_ram(mutexes,4u*(drive+1u))) return 0;
    uint32_t master_lock = ((const uint32_t *)(uintptr_t)mutexes)[drive];
    fn2 lock = (fn2)0x536ae71cu;
    fn1 unlock = (fn1)0x536ae870u;
    if (!roll_sd_ram(master_lock,20u) || !lock(master_lock,0)) return 0;
    uint32_t driver = master[6]==drivers && master[7]==mutexes ?
        ((const uint32_t *)(uintptr_t)drivers)[drive] : 0;
    if (roll_sd_ram(driver,32u) &&
        *(const uint32_t *)(uintptr_t)driver==0x53d24f34u) {
        uint32_t info[8];
        /* Stock alternate filesystem has no backend mutex. Its native
         * file-info helper returns the original positive media error before
         * FileError translation. The directory search uses 5 for no entry
         * (0x53888c6c), while unrelated failures retain their distinct code. */
        int missing = ((fn2)0x5358e924u)(driver-4u,(uint32_t)(uintptr_t)path) &&
            ((fn3)0x5358ed2cu)(driver-4u,(uint32_t)(uintptr_t)path,
                (uint32_t)(uintptr_t)info)==5u;
        return unlock(master_lock) && missing;
    }
    /* The master calls the concrete FAT secondary vtable (open 0x535899ec).
     * Its thunk subtracts four from this, so the +0x18 mutex is at +0x14. */
    uint32_t backend_lock = roll_sd_ram(driver,40u) &&
        *(const uint32_t *)(uintptr_t)driver==0x53d2201cu ? driver+0x14u : 0;
    int missing = 0;
    if (backend_lock && lock(backend_lock,0)) {
        uint32_t volumes = *(const uint32_t *)0x55349b1cu;
        if (roll_sd_ram(volumes,36u)) {
            unsigned fat_drive = (unsigned)volume(volumes,path);
            uint32_t stat[16];
            /* The concrete driver resolves C: against its own volume
             * directory at 0x55349b1c (stock 0x53589940). */
            missing = fat_drive <= 1u &&
                ((int (*)(unsigned,const char *,void *))0x5389faf4u)(fat_drive,path+2,stat)==-15;
        }
        if (!unlock(backend_lock)) missing = 0;
    }
    return unlock(master_lock) && missing;
}

static int page_io(uint32_t fs,uint32_t page,void *record,int write){
 static const char names[2][16]={"C:\\DNGFLT0.BIN","C:\\DNGFLT1.BIN"};
 if(page>1||!fs||filesystem()!=fs)return -1;
 if(!write&&dng_absent(fs,names[page]))return filesystem()==fs?0:-1;
 uint32_t handle=0,error=0,length=0,position=0;
 int opened=((open_fn)0x53593e90u)(fs,names[page],write?0:1,&handle,&error);
 if(!handle)return -1;
 int result=-1;
 if(opened&&!error){
  if(!write&&((position_fn)0x535948c4u)(fs,handle,&length,&error)&&!error&&length!=16){
   for(uint32_t i=0;i<16;i++)((uint8_t *)record)[i]=0;
   result=1; /* Present but damaged; codec may choose the other valid page. */
  }else if(!error&&(write||length==16)&&
    ((transfer_fn)(write?0x53592888u:0x5359279cu))(fs,handle,record,16,&error)&&!error&&
    ((position_fn)0x53592a60u)(fs,handle,&position,&error)&&!error&&position==16)result=1;
 }
 error=0;
 if(!((close_fn)0x53593cecu)(fs,handle,&error)||error||filesystem()!=fs)return -1;
 return result;
}
static int read_page(void *ctx,uint32_t page,void *out){return page_io((uint32_t)(uintptr_t)ctx,page,out,0);}
static int write_page(void *ctx,uint32_t page,const void *in){return page_io((uint32_t)(uintptr_t)ctx,page,(void *)in,1);}
int m10v_dng_filter_camera_refresh(uint32_t owner){
 dng_cache *c=cache(owner);
 if(!c||c->owner!=owner||c->magic!=0x31434744u)return -1;
 uint32_t fs=filesystem();
 m10v_dng_filter_io io={(void *)(uintptr_t)fs,read_page,write_page};
 int result=fs?m10v_dng_filter_store_load(&c->store,&io):-4;
 c->status=result;
 return result;
}
void m10v_dng_filter_camera_init(uint32_t owner){
 dng_cache *c=cache(owner);if(!c)return;
 for(uint32_t i=0;i<sizeof(*c)/4;i++)((uint32_t *)c)[i]=0;
#if M10V_R28
 c->reserved=3;
#endif
 c->owner=owner;c->magic=0x31434744u;
 (void)m10v_dng_filter_camera_refresh(owner);
}
uint32_t m10v_dng_filter_camera_value(void){
 dng_cache *c=current();return m10v_dng_filter_store_value(c?&c->store:0);
}
int m10v_dng_filter_camera_status(void){dng_cache *c=current();return c?c->status:-2;}
int m10v_dng_filter_camera_save(uint32_t enabled){
 dng_cache *c=current();if(!c)return -2;
 uint32_t fs=filesystem();
 m10v_dng_filter_io io={(void *)(uintptr_t)fs,read_page,write_page};
 int result=fs?m10v_dng_filter_store_save(&c->store,&io,enabled):-4;
 c->status=result;
 /* One event per explicit save, never per key step or Live frame. */
 M10V_LOG(430u,c->owner,enabled,(uint32_t)result,c->store.sequence);
 return result;
}
