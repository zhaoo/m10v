/* Bounded native parameter component; no writable globals or image loops. */
#include "m10v_tone.h"
#include "m10v_library.h"
#include "m10v_film_identity.h"
#include "m10v_film_adjustments_isp.inc"

#if M10V_PHOTO_RECIPE
#include "m10v_age_isp.inc"
#endif
