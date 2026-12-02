#include "m10v_dng_filter_policy.h"
#define DNG_MAGIC 0x31474e44u
static uint32_t read32(const uint8_t *p){
 return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static void write32(uint8_t *p,uint32_t v){for(uint32_t i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
static uint32_t checksum(const uint8_t *p){
 uint32_t crc=0xffffffffu;
 for(uint32_t i=0;i<12;i++){
  crc^=p[i];for(uint32_t j=0;j<8;j++)crc=(crc>>1)^(0xedb88320u&(0u-(crc&1u)));
 }
 return ~crc;
}
uint32_t m10v_dng_filter_default(void){return 0;}
int m10v_dng_filter_encode(void *out,uint32_t sequence,uint32_t enabled){
 if(!out||enabled>1)return 0;
 uint8_t *p=out;write32(p,DNG_MAGIC);write32(p+4,sequence);write32(p+8,enabled);
 write32(p+12,checksum(p));return 1;
}
int m10v_dng_filter_decode(const void *in,uint32_t *sequence,uint32_t *enabled){
 if(!in||!sequence||!enabled||sequence==enabled)return 0;
 const uint8_t *p=in;uint32_t value=read32(p+8);
 if(read32(p)!=DNG_MAGIC||value>1||read32(p+12)!=checksum(p))return 0;
 *sequence=read32(p+4);*enabled=value;return 1;
}
uint32_t m10v_dng_filter_pack(uint32_t enabled,uint32_t mode,uint32_t gm,uint32_t ba,uint32_t tone,uint32_t clarity){
 if(enabled>1||mode>255||gm>28||ba>28||tone>255||clarity>8)return 0;
 return 0x80000000u|enabled|(mode<<1)|(gm<<9)|(ba<<14)|(tone<<19)|(clarity<<27);
}
int m10v_dng_filter_select(const void *a,const void *b,uint32_t *sequence,uint32_t *enabled){
 if(!sequence||!enabled||sequence==enabled)return -1;
 uint32_t seq[2],value[2];
 int good[2]={m10v_dng_filter_decode(a,&seq[0],&value[0]),
              m10v_dng_filter_decode(b,&seq[1],&value[1])};
 if(!good[0]&&!good[1])return -1;
 uint32_t selected=good[0]?0u:1u;
 if(good[0]&&good[1]){
  uint32_t delta=seq[1]-seq[0];
  if(delta==0x80000000u||(!delta&&value[0]!=value[1]))return -1;
  if(delta&&delta<0x80000000u)selected=1;
 }
 *sequence=seq[selected];*enabled=value[selected];return (int)selected;
}
