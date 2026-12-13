#ifndef M10V_LIBRARY_H
#define M10V_LIBRARY_H
#include <stdint.h>

#ifndef M10V_PURE_ISP_EFFECTS
#define M10V_PURE_ISP_EFFECTS 0
#endif
#ifndef M10V_UNIVERSAL_HALATION
#define M10V_UNIVERSAL_HALATION 0
#endif
/* Legacy 0..3 never opts an old journal into the new capability. */
#define M10V_MARLBORO_ID 327u
#define M10V_MARLBORO_ICON 887u
#define M10V_MARLBORO_NAME 1202u
#define M10V_SHD50_ID 328u
#define M10V_KOLOR_ID 329u
#define M10V_PEGASUS_ID 330u
#define M10V_SHD50_ICON 888u
#define M10V_KOLOR_ICON 889u
#define M10V_PEGASUS_ICON 890u
#define M10V_SHD50_NAME 1203u
#define M10V_KOLOR_NAME 1204u
#define M10V_PEGASUS_NAME 1205u
#define M10V_RAINBOW(id) ((id)==M10V_KOLOR_ID||(id)==M10V_PEGASUS_ID)
#define M10V_THREE_FILM(id) ((id)>=M10V_SHD50_ID&&(id)<=M10V_PEGASUS_ID)
#define M10V_THREE_FILM_ICON(id) (M10V_SHD50_ICON+(id)-M10V_SHD50_ID)
#define M10V_THREE_FILM_NAME(id) (M10V_SHD50_NAME+(id)-M10V_SHD50_ID)
#ifndef M10V_MARLBORO_NATIVE
#define M10V_MARLBORO_NATIVE 0
#endif
#ifndef M10V_THREE_FILM_NATIVE
#define M10V_THREE_FILM_NATIVE 0
#endif
static inline uint32_t m10v_800t_halation_film(uint32_t film){return film==33||film==M10V_MARLBORO_ID;}
#define M10V_HALO_OFF 6u
#define M10V_HALO_SPILL 4u
#define M10V_HALO_STREAK 5u
static inline uint32_t m10v_halo_enabled(uint32_t film,uint32_t gain,uint32_t profile){
    if(m10v_800t_halation_film(film)||film==67)return gain && profile!=M10V_HALO_OFF;
#if M10V_UNIVERSAL_HALATION
    return gain && (profile==M10V_HALO_SPILL||profile==M10V_HALO_STREAK);
#else
    return 0;
#endif
}
static inline uint32_t m10v_halo_workspace_planes(uint32_t film,uint32_t profile){
#if M10V_UNIVERSAL_HALATION
    if(m10v_800t_halation_film(film)||film==67)return 6;
    if(profile==M10V_HALO_STREAK || (profile==M10V_HALO_SPILL&&!m10v_800t_halation_film(film)&&film!=67))return 4;
#else
    (void)film;(void)profile;
#endif
    return 6;
}
#define M10V_FILM_COUNT 78u
/* Library journal word: bit 0 name stamp, bits 1..8 legacy migration. */
/* Low two bits keep the R29 level. Tagged words add tint (2..4),
 * fade (5..6), fog (7..8), and last year while disabled (9..10). */
#define M10V_EXPIRY_MASK (4095u<<9)
#define M10V_EXPIRY(state) ((state)->reserved>>9)
#define M10V_AGE_DEFAULT (2048u|(2u<<5)|(1u<<7))
static inline int m10v_age_valid(uint32_t v){
    return v<=3u||(v>=2048u&&v<4096u&&((v>>2)&7u)<=4u&&
        ((v&3u)?!(v&1536u):(v&1536u)!=0));
}
static inline uint32_t m10v_age_config(uint32_t v){
    return v<=3u?M10V_AGE_DEFAULT|(v?v:1024u):v;
}
static inline uint32_t m10v_age_year(uint32_t v){
    return (v&3u)?v&3u:(v>>9)&3u;
}
#define M10V_CUSTOM_MAX_ID 288u
/* 79..288 are existing custom identities. Never reuse them. */
#define M10V_CHAR_ID 289u
#define M10V_PIXEL_ID 290u
#define M10V_5213_ID 298u
#define M10V_STYLE_FIRST 291u
#define M10V_STYLE_LAST 297u
#define M10V_STYLE(id) ((id)>=M10V_STYLE_FIRST && (id)<=M10V_STYLE_LAST)
#define M10V_D76_FIRST 299u
#define M10V_D76_LAST 305u
#define M10V_D76(id) ((id)>=M10V_D76_FIRST && (id)<=M10V_D76_LAST)
#define M10V_ANIME_FIRST 306u
#define M10V_ANIME_LAST 308u
#define M10V_ANIME(id) ((id)>=306u && (id)<=308u)
#define M10V_E6(id) ((id)>=309u && (id)<=311u)
#define M10V_LEICA_FIRST 331u
/* The same packed GR III ISP bank holds Leica (331–334) and series (335–344). */
#define M10V_SERIES(id) ((id)>=335u && (id)<=344u)
#define M10V_LEICA(id) ((id)>=M10V_LEICA_FIRST && (id)<=344u)
#define M10V_LEICA_NAME(id) (M10V_SERIES(id)?1261u+(id)-335u:1226u+(id)-M10V_LEICA_FIRST)
#ifndef M10V_LEICA_NATIVE
#define M10V_LEICA_NATIVE M10V_FOUR_LOOKS_NATIVE
#endif
#define M10V_LEICA_ICON(id) (M10V_LEICA_NATIVE?891u+(id)-M10V_LEICA_FIRST:876u)
#define M10V_FOUR_LOOKS(id) ((id)>=318u && (id)<=321u)
#ifndef M10V_FOUR_LOOKS_NATIVE
#define M10V_FOUR_LOOKS_NATIVE 0
#endif
#define M10V_FOUR_LOOKS_ICON(id) (878u+(id)-318u)
#define M10V_FOUR_LOOKS_NAME(id) (1159u+(id)-318u)
#define M10V_EXTRA_FILM(id) ((id)>=314u && (id)<=317u)
#define M10V_EXTRA_FILM_ICON(id) ((id)==317u?875u:M10V_EXTRA_FILM_ICON_FIRST+(id)-314u)
#define M10V_EXTRA_FILM_NAME(id) ((id)==317u?1158u:M10V_EXTRA_FILM_NAME_FIRST+(id)-314u)
#define M10V_EXTRA_FILM_ICON_FIRST 871u
#define M10V_EXTRA_FILM_NAME_FIRST 1152u
#define M10V_C41(id) (((id)>=312u && (id)<=313u)||((id)>=322u && (id)<=326u))
#define M10V_C41_INDEX(id) ((id)>=322u?(id)-322u+2u:(id)-312u)
#define M10V_C41_ICON(id) ((id)>=322u?882u+(id)-322u:M10V_C41_ICON_FIRST+(id)-312u)
#define M10V_C41_NAME(id) ((id)>=322u?1186u+(id)-322u:M10V_C41_NAME_FIRST+(id)-312u)
#define M10V_C41_ICON_FIRST 869u
#define M10V_C41_NAME_FIRST 1150u
#define M10V_ANIME_E6(id) ((id)>=306u && (id)<=311u)
#define M10V_ANIME_E6_ICON_FIRST 858u
#define M10V_ANIME_VALUE_FIRST 864u
#define M10V_ANIME_SCALE_ICON 868u
#define M10V_ANIME_CAPTION 1148u
#define M10V_BUILTIN(id) ((id)>0 && ((id)<=M10V_FILM_COUNT || (id)==M10V_MARLBORO_ID || M10V_THREE_FILM(id) || (id)==M10V_CHAR_ID || (id)==M10V_PIXEL_ID || (id)==M10V_5213_ID || M10V_STYLE(id) || M10V_D76(id) || M10V_ANIME_E6(id)||M10V_C41(id)||M10V_EXTRA_FILM(id)||M10V_FOUR_LOOKS(id)||M10V_LEICA(id)))
#define M10V_CUSTOM(id) ((id)>M10V_FILM_COUNT && (id)<=M10V_CUSTOM_MAX_ID)
#define M10V_SLOT_COUNT 10u
#define M10V_CUSTOM_IMMUTABLE_FIRST 21u
#define M10V_CUSTOM_MAX_BANK 254u
#define M10V_LIBRARY_OK 0
#define M10V_LIBRARY_INVALID -1
#define M10V_LIBRARY_STORE_FAILED -2

typedef struct { uint16_t film; uint8_t grain, soft, halo_gain, halo_spread, halo_threshold, halo_profile; } m10v_slot;
static inline void m10v_slot_default_halation(m10v_slot *slot) {
    slot->halo_gain=m10v_800t_halation_film(slot->film)?7:0;
    slot->halo_spread=m10v_800t_halation_film(slot->film)?7:3;
    slot->halo_threshold=5;
    slot->halo_profile=m10v_800t_halation_film(slot->film)&&M10V_UNIVERSAL_HALATION?M10V_HALO_SPILL:slot->film==66?1:2;
}

/* The high bit in the legacy variation byte marks per-film ISP settings.
 * The low nibble stores blur strength and migrated range. */
#define M10V_FILM_FX_TAG 0x80u
typedef struct { uint8_t grain_size, leak_gain, leak_position, leak_spread, leak_variation, film_exposure, reserved[2]; } m10v_film_effects;
static inline uint32_t m10v_film_fx_tagged(const m10v_film_effects *e){
    return (e->leak_variation & 0xf0u)==M10V_FILM_FX_TAG&&(e->leak_variation & 12u)!=12u;
}
static inline void m10v_film_fx_set(m10v_film_effects *e,uint32_t size,uint32_t gain,
        uint32_t position,uint32_t spread,uint32_t blur){
    e->grain_size=(uint8_t)size;e->leak_gain=(uint8_t)gain;
    e->leak_position=(uint8_t)position;e->leak_spread=(uint8_t)spread;
    e->leak_variation=(uint8_t)(M10V_FILM_FX_TAG|blur);
}
typedef struct {
    uint32_t magic;
    uint16_t version, size;
    uint32_t sequence;
    m10v_slot slots[M10V_SLOT_COUNT];
    uint8_t stamp, format, corner, color;
    m10v_film_effects effects[M10V_SLOT_COUNT];
    uint32_t reserved, crc;
} m10v_library_state;
typedef struct {
    uint8_t *y, *chroma;
    uint32_t y_bytes, chroma_bytes, width, height, stride;
} m10v_library_image;
typedef struct { uint16_t year; uint8_t month, day, hour, minute; } m10v_library_date;
typedef int (*m10v_library_store)(void *, const m10v_library_state *);

int m10v_library_effects(m10v_library_state *,uint32_t slot,uint32_t field,uint32_t value,m10v_library_store,void *);
int m10v_camera_library_effects(m10v_library_state *,uint32_t slot,uint32_t field,uint32_t value);
int m10v_library_reset(m10v_library_state *,uint32_t slot,m10v_library_store,void *);
int m10v_camera_library_reset(m10v_library_state *,uint32_t slot);
uint32_t m10v_library_count(const m10v_library_state *);
int m10v_library_remove(m10v_library_state *,uint32_t,m10v_library_store,void *);
int m10v_camera_library_remove(m10v_library_state *,uint32_t);
void m10v_library_init(m10v_library_state *);
int m10v_library_valid(const m10v_library_state *);
const char *m10v_library_name(uint32_t film);
int m10v_library_select(m10v_library_state *, uint32_t slot, uint32_t film,
                        m10v_library_store, void *);
int m10v_library_select_custom(m10v_library_state *,uint32_t slot,uint32_t film,uint32_t bank,m10v_library_store,void *);
int m10v_library_texture(m10v_library_state *, uint32_t slot, uint32_t grain, uint32_t soft,
                         m10v_library_store, void *);
int m10v_library_halation(m10v_library_state *, uint32_t slot, uint32_t gain, uint32_t spread, uint32_t threshold, uint32_t profile, m10v_library_store, void *);
int m10v_library_detail(m10v_library_state *, uint32_t slot, uint32_t gain, uint32_t spread, uint32_t threshold, uint32_t grain, uint32_t soft, m10v_library_store, void *);
int m10v_library_tables(uint32_t film, int16_t *, int16_t *, uint16_t *, uint16_t *);
int m10v_library_stamp(m10v_library_state *, uint32_t enabled, uint32_t format,
                       uint32_t corner, uint32_t color, m10v_library_store, void *);
int m10v_library_film_name_stamp(m10v_library_state *,uint32_t enabled,m10v_library_store,void *);
/* Upstream completion is per recipe; callers must validate generation and
 * frame identity before supplying this mask. These bits never disable an
 * effect that the native owner has not actually executed. */
enum { M10V_NATIVE_COLOR=1u, M10V_NATIVE_GRAIN=2u, M10V_NATIVE_SOFT=4u,
       M10V_NATIVE_HALO=8u, M10V_NATIVE_LEAK=16u, M10V_NATIVE_ALL=31u };
/* CPU residual plan after the recipe owner has authenticated completion.
 * No pixel access and no state mutation. A disabled halo has no spatial pass;
 * color retains its exact fallback. Grain is native-only and leak is retired. */
#define M10V_CPU_STAMP 32u
#define M10V_CPU_ANIME 64u
static inline uint32_t m10v_library_cpu_stages(const m10v_library_state *state,uint32_t slot,uint32_t completed){
    if(!state||slot>=M10V_SLOT_COUNT||!state->slots[slot].film)return 0;
    const m10v_slot *v=&state->slots[slot];
    uint32_t software_color=v->film==M10V_CHAR_ID||v->film==M10V_PIXEL_ID;
    uint32_t stages=(software_color||!(completed&M10V_NATIVE_COLOR))?M10V_NATIVE_COLOR:0;
    if(m10v_halo_enabled(v->film,v->halo_gain,v->halo_profile)&&!(completed&M10V_NATIVE_HALO))stages|=M10V_NATIVE_HALO;
    if(state->stamp||(state->reserved&1u))stages|=M10V_CPU_STAMP;
    return stages;
}
/* Transient per-exposure render context; serialized state and image ABI stay
 * unchanged. Direction follows official ShootingInfo+0xc8 (1/2/3 => EXIF8/3/6).
 * Out-of-range directions retain landscape layout. */
typedef struct {
    uint32_t direction,completed;
    const uint8_t *lut;
    const char *name;
} m10v_library_render_context;
int m10v_library_render_oriented(m10v_library_image *,const m10v_library_state *,uint32_t,
        const m10v_library_date *,uint32_t,uint8_t *,uint32_t,const m10v_library_render_context *);
int m10v_library_render_native(m10v_library_image *,const m10v_library_state *,uint32_t,
        const m10v_library_date *,uint32_t,uint8_t *,uint32_t,uint32_t completed);
int m10v_library_render_custom(m10v_library_image *,const m10v_library_state *,uint32_t,
        const m10v_library_date *,uint32_t,uint8_t *,uint32_t,uint32_t completed,const uint8_t *lut,const char *name);
int m10v_library_render(m10v_library_image *, const m10v_library_state *, uint32_t slot,
                        const m10v_library_date *, uint32_t seed, uint8_t *scratch,
                        uint32_t scratch_bytes);
/* Nonnegative load provenance: 0=new journal, 1=defaults, 2=v2 migration,
 * 3=v1 migration. All are usable validated states; negative is failure. */
int m10v_camera_library_preview(m10v_library_state *);
int m10v_camera_library_reconcile_legacy_selection(uint32_t model);
int m10v_camera_library_mutation_begin(void);
void m10v_camera_library_mutation_end(const m10v_library_state *);
int m10v_camera_library_mutation_busy(void);
void m10v_camera_library_preview_init(uint32_t);
void m10v_camera_library_preview_clear(uint32_t);
int m10v_camera_library_load(m10v_library_state *);
int m10v_camera_library_select(m10v_library_state *, uint32_t slot, uint32_t film);
int m10v_camera_library_select_custom(m10v_library_state *,uint32_t slot,uint32_t film,uint32_t bank);
int m10v_camera_library_texture(m10v_library_state *, uint32_t slot, uint32_t grain, uint32_t soft);
int m10v_camera_library_halation(m10v_library_state *, uint32_t slot, uint32_t gain, uint32_t spread, uint32_t threshold, uint32_t profile);
int m10v_camera_library_detail(m10v_library_state *, uint32_t slot, uint32_t gain, uint32_t spread, uint32_t threshold, uint32_t grain, uint32_t soft);
int m10v_camera_library_stamp(m10v_library_state *, uint32_t enabled, uint32_t format,
                             uint32_t corner, uint32_t color);
int m10v_camera_library_film_name_stamp(m10v_library_state *,uint32_t enabled);
#endif
