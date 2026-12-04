#ifndef GX_CAB_MATERIALS_H
#define GX_CAB_MATERIALS_H

#include <stdbool.h>

#include <pengine/model.h>

#include "gx_amp_selector.h"
#include "gx_window.h"

/* What covers the cabinets: a model's parts named "covering", "cloth" and
 * "piping" are painted and textured as chosen. */

bool gx_cab_materials_load(const char *art_directory);

/* Makes the cabinet of a shape look as chosen, 0 standing for its own. Waits
 * for the gpu when textures change, so call it before the frame is recorded. */
void gx_cab_materials_apply(PModel *cab, enum GxCabShape shape, int color,
                            int covering, int cloth);

#endif
