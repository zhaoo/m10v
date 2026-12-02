#include "m10v_dng_plan.h"
#include <stddef.h>
typedef char plan_size[(sizeof(m10v_dng_native_plan)==M10V_DNG_PLAN_BYTES)?1:-1];
typedef char kind_offset[(offsetof(m10v_dng_native_plan,kind)==4u)?1:-1];
typedef char module_offset[(offsetof(m10v_dng_native_plan,module)==0x204u)?1:-1];
typedef char extra_offset[(offsetof(m10v_dng_native_plan,extra)==0x304u)?1:-1];
static int overlaps(uintptr_t a,size_t an,uintptr_t b,size_t bn){
 return a<b?b-a<an:a-b<bn;
}
static void copy_step(m10v_dng_native_plan *out,uint32_t target,
                      const m10v_dng_native_plan *source,uint32_t index){
 out->kind[target]=source->kind[index];
 out->module[target]=source->module[index];
 out->extra[target]=source->extra[index];
}
int m10v_dng_plan_build(const m10v_dng_native_plan *source,m10v_dng_native_plan *out,
                        uint32_t mode,m10v_dng_plan_result *result){
 uintptr_t s=(uintptr_t)source,d=(uintptr_t)out,r=(uintptr_t)result;
 if(!source||!out||!result||((s|d|r)&3u)||
    overlaps(s,sizeof(*source),d,sizeof(*out))||
    overlaps(s,sizeof(*source),r,sizeof(*result))||
    overlaps(d,sizeof(*out),r,sizeof(*result)))return M10V_DNG_PLAN_ARGUMENT;
 if(mode>1u)return M10V_DNG_PLAN_MODE;
 if(source->header!=1u)return M10V_DNG_PLAN_CORRUPT;
 uint32_t count=0,first4=M10V_DNG_PLAN_CAPACITY,first6=M10V_DNG_PLAN_CAPACITY;
 uint32_t develops=0,encodes=0,stores=0;
 for(uint32_t i=0;i<M10V_DNG_PLAN_CAPACITY;i++){
  uint32_t kind=source->kind[i],module=source->module[i];
  if(kind==11u){
   if(module)return M10V_DNG_PLAN_CORRUPT;
   count=i+1u;break;
  }
  switch(kind){
  case 1u:
   if(module>23u)return M10V_DNG_PLAN_CORRUPT;
   if(module==4u){first4=i;develops++;}
   if(module==6u){first6=i;encodes++;}
   if(module==7u)stores++;
   /* Fall through: both processing and kind5 operations require a wait. */
  case 5u:
   if(kind==5u&&module>3u)return M10V_DNG_PLAN_CORRUPT;
   if(i+1u>=M10V_DNG_PLAN_CAPACITY||source->kind[i+1u]!=10u)
    return M10V_DNG_PLAN_CORRUPT;
   break;
  case 2u: case 3u:
   if(!module||module>23u)return M10V_DNG_PLAN_CORRUPT;
   break;
  case 4u:
   if(module)return M10V_DNG_PLAN_CORRUPT;
   break;
  case 6u:
   if(module>3u)return M10V_DNG_PLAN_CORRUPT;
   break;
  case 10u:
   if(module||!i||(source->kind[i-1u]!=1u&&source->kind[i-1u]!=5u))
    return M10V_DNG_PLAN_CORRUPT;
   break;
  default:return M10V_DNG_PLAN_CORRUPT;
  }
 }
 if(!count||develops!=1u||encodes!=1u||stores!=1u||first4>=first6||first6+1u>=count)
  return M10V_DNG_PLAN_CORRUPT;
 for(uint32_t i=0;i<=first6;i++)
  if(source->kind[i]==1u&&source->module[i]==7u)return M10V_DNG_PLAN_CORRUPT;
 static const uint16_t expected[2][7]={{4u,21u,12u,10u,11u,5u,6u},
                                      {4u,10u,11u,5u,6u,0u,0u}};
 uint32_t tasks=mode?5u:7u,selected=0;
 for(uint32_t i=first4;i<first6+2u;){
  uint32_t kind=source->kind[i];
  if(kind==1u){
   if(selected>=tasks||source->module[i]!=expected[mode][selected])
    return M10V_DNG_PLAN_CORRUPT;
   selected++;i+=2u;
  }else if(kind==3u||kind==4u||kind==6u)i++;
  else return M10V_DNG_PLAN_CORRUPT;
 }
 if(selected!=tasks)return M10V_DNG_PLAN_CORRUPT;
 uint32_t added=selected*2u;
 if(count>M10V_DNG_PLAN_CAPACITY-added)return M10V_DNG_PLAN_FULL;
 /* From here there are no failing operations and source cannot overlap out. */
 out->header=source->header;
 for(uint32_t i=0;i<M10V_DNG_PLAN_CAPACITY;i++){
  out->kind[i]=0;out->module[i]=0;out->extra[i]=0;
 }
 uint32_t target=0;
 for(uint32_t i=0;i<count;i++){
  if(i==first4){
   for(uint32_t j=first4;j<first6+2u;){
    if(source->kind[j]==1u){
     copy_step(out,target++,source,j++);
     copy_step(out,target++,source,j++);
    }else j++;
   }
  }
  copy_step(out,target++,source,i);
 }
 result->source_count=count;result->total_count=target;
 result->prefix_begin=first4;result->prefix_end=first4+added;
 return M10V_DNG_PLAN_OK;
}
