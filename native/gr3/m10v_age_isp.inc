#include "m10v_isp_frame_color.h"
/* Both live and still consume this shot's ISP coefficients. No pixel loop.
 * Blend matrix rows toward luminance before gamma, then lift the toe and
 * compress highlights. Per-channel endpoints stay monotone in unsigned Q14. */
int m10v_adjust_isp_age(m10v_isp_frame_target *target,uint32_t word){
    uint32_t year=word&3u;
    if(!year)return 1;
    uint32_t cfg=m10v_age_config(word),fade=(cfg>>5)&3u,fog=(cfg>>7)&3u;
    uint32_t tint=(cfg>>2)&7u;
    static const int8_t casts[5][3]={{4,2,-3},{7,2,-6},{-5,5,3},{6,-4,5},{0,0,0}};
    if(tint>=5u)return 0;
    /* Convex combination keeps normalized neutral rows and bounded Q13. */
    int weight=(int)(fade*(14u+year*9u));
    if(weight)for(uint32_t j=0;j<3;j++){
        int16_t *m=target->matrix_q13+j;
        int y=(77*m[0]+150*m[3]+29*m[6]+128)>>8;
        for(uint32_t c=0;c<9;c+=3)m[c]=(int16_t)((m[c]*(256-weight)+y*weight+128)>>8);
    }
    for(uint32_t c=0;c<3;c++){
        int cast=casts[tint][c]*(int)(year*52u);
        int black=(int)(year*360u+fog*(180u+year*150u))+cast;
        int white=16383-(int)(year*410u+fog*130u)+cast;
        for(uint32_t i=0;i<256;i++)
            target->curves[c][i]=(uint16_t)(black+((target->curves[c][i]*(white-black)+8192)>>14));
    }
    return 1;
}
