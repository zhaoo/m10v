#include "m10v_dng_filter_store.h"
#define COMMIT_MAGIC 0x444e4700u
#define WRITE_UNCERTAIN 4u
static int valid(uint32_t word){return (word&~1u)==COMMIT_MAGIC;}
static int acquire(m10v_dng_filter_store *s){
 uint32_t expected=0;
 return __atomic_compare_exchange_n(&s->busy,&expected,1,0,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED);
}
static int release(m10v_dng_filter_store *s,int result){
 __atomic_store_n(&s->busy,0,__ATOMIC_RELEASE);return result;
}
static void publish(m10v_dng_filter_store *s,uint32_t sequence,uint32_t enabled){
 s->sequence=sequence;
 __atomic_store_n(&s->committed,COMMIT_MAGIC|enabled,__ATOMIC_RELEASE);
}
uint32_t m10v_dng_filter_store_value(const m10v_dng_filter_store *s){
 if(!s)return m10v_dng_filter_default();
 uint32_t word=__atomic_load_n(&s->committed,__ATOMIC_ACQUIRE);
 return valid(word)?word&1u:m10v_dng_filter_default();
}
int m10v_dng_filter_store_load(m10v_dng_filter_store *s,const m10v_dng_filter_io *io){
 if(!s||!io||!io->read)return -1;
 if(!acquire(s))return -3;
 uint8_t records[2][M10V_DNG_FILTER_RECORD_BYTES]={{0}};
 int read[2];
 for(uint32_t i=0;i<2;i++)read[i]=io->read(io->context,i,records[i]);
 if(read[0]<0||read[1]<0)return release(s,-4);
 uint32_t seq=0,enabled=0;
 int chosen=m10v_dng_filter_select(read[0]?records[0]:0,read[1]?records[1]:0,&seq,&enabled);
 uint32_t previous=__atomic_load_n(&s->committed,__ATOMIC_ACQUIRE);
 if(chosen<0){
  uint32_t a,b;
  int any=m10v_dng_filter_decode(read[0]?records[0]:0,&a,&b)||
          m10v_dng_filter_decode(read[1]?records[1]:0,&a,&b);
  if(any||(valid(previous)&&(s->sequence||(previous&1u))))return release(s,-2);
  enabled=m10v_dng_filter_default();
 }else if(valid(previous)){
  uint32_t delta=seq-s->sequence;
  if(delta>=0x80000000u||(!delta&&enabled!=(previous&1u)))return release(s,-2);
 }
 s->reserved=chosen<0?0u:(uint32_t)chosen+1u;
 publish(s,seq,enabled);return release(s,0);
}
int m10v_dng_filter_store_save(m10v_dng_filter_store *s,const m10v_dng_filter_io *io,uint32_t enabled){
 if(!s||!io||!io->read||!io->write||enabled>1)return -1;
 if(!acquire(s))return -3;
 uint32_t old=__atomic_load_n(&s->committed,__ATOMIC_ACQUIRE);
 if(!valid(old))return release(s,-2);
 if(s->reserved&WRITE_UNCERTAIN)return release(s,-5);
 if(enabled==(old&1u))return release(s,0);
 uint8_t record[M10V_DNG_FILTER_RECORD_BYTES],verified[M10V_DNG_FILTER_RECORD_BYTES]={0};
 uint32_t seq=s->sequence+1u,page=s->reserved?2u-s->reserved:seq&1u;
 if(!m10v_dng_filter_encode(record,seq,enabled))return release(s,-1);
 /* Preserve the old page, independently of the loaded sequence's parity. */
 if(io->write(io->context,page,record)!=1||io->read(io->context,page,verified)!=1){
  s->reserved|=WRITE_UNCERTAIN;return release(s,-5);
 }
 for(uint32_t i=0;i<sizeof(record);i++)if(record[i]!=verified[i]){
  s->reserved|=WRITE_UNCERTAIN;return release(s,-5);
 }
 s->reserved=page+1u;
 publish(s,seq,enabled);return release(s,0);
}
