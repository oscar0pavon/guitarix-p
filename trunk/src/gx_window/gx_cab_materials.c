#include "gx_cab_materials.h"

#include <stdio.h>
#include <string.h>

#include <pengine/images.h>
#include <pengine/renderer/descriptor_set.h>

//what a studio3d_tex_<name>_<kind>.png holds
typedef struct Textures {
  PTexture color, rough, normal;
} Textures;

enum Texture { TOLEX, CROC, TWEED, VINYL, WOVEN, SALTPEPPER, TEXTURES };
static const char *const texture_names[TEXTURES] = {
    "tolex", "croc", "tweed", "vinyl", "woven", "saltpepper"};
static Textures textures[TEXTURES];

//the coverings and cloths to choose, after the cabinet's own
static const enum Texture coverings[GX_CAB_COVERINGS - 1] = {TOLEX, CROC,
                                                             TWEED, VINYL};

typedef struct Cloth {
  enum Texture texture;
  float color[3];
} Cloth;

#define CLOTH_METALLIC 0.75f

enum { CLOTH_BLACK, CLOTH_TAN, CLOTH_SALT, CLOTH_OXBLOOD };
static const Cloth cloths[GX_CAB_CLOTHS - 1] = {
    [CLOTH_BLACK] = {WOVEN, {0.05f, 0.05f, 0.055f}},
    [CLOTH_TAN] = {WOVEN, {0.75f, 0.50f, 0.20f}},
    [CLOTH_SALT] = {SALTPEPPER, {0.30f, 0.30f, 0.31f}},
    [CLOTH_OXBLOOD] = {WOVEN, {0.22f, 0.035f, 0.025f}},
};

static const struct Own {
  enum Texture covering;
  int cloth;
  float color[3], piping[3];
} own[GX_CAB_SHAPES] = {
    [GX_CAB_SLANT] = {TOLEX, CLOTH_BLACK, {0.009f, 0.009f, 0.010f},
                      {0.65f, 0.65f, 0.62f}},
    [GX_CAB_VERTICAL] = {TOLEX, CLOTH_TAN, {0.62f, 0.13f, 0.003f},
                         {0.75f, 0.62f, 0.38f}},
    [GX_CAB_WIDE] = {VINYL, CLOTH_SALT, {0.010f, 0.010f, 0.011f},
                     {0.05f, 0.05f, 0.055f}},
    [GX_CAB_SMALL] = {TWEED, CLOTH_OXBLOOD, {0.48f, 0.31f, 0.11f},
                      {0.45f, 0.45f, 0.47f}},
};

//the colors to choose, in the order of cab_color_names
static const float colors[GX_CAB_COLORS - 1][3] = {
    {0.008f, 0.008f, 0.009f}, {0.65f, 0.64f, 0.60f},  {0.22f, 0.008f, 0.008f},
    {0.008f, 0.045f, 0.22f},  {0.008f, 0.12f, 0.045f}, {0.65f, 0.16f, 0.004f},
};

//the colour is read as sRGB, the roughness and the normals as they are
static bool load_texture(PTexture *texture, const char *directory,
                         const char *name, const char *kind, bool linear) {
  char path[1024];
  snprintf(path, sizeof(path), "%s/studio3d_tex_%s_%s.png", directory, name,
           kind);
  if ((linear ? pe_load_texture_linear(path, texture)
              : pe_load_texture(path, texture)) != -1)
    return true;
  fprintf(stderr, "pengine window: can not read %s\n", path);
  return false;
}

bool gx_cab_materials_load(const char *art_directory) {
  for (int i = 0; i < TEXTURES; i++) {
    const char *name = texture_names[i];
    if (!load_texture(&textures[i].color, art_directory, name, "color", false) ||
        !load_texture(&textures[i].rough, art_directory, name, "rough", true) ||
        !load_texture(&textures[i].normal, art_directory, name, "normal", true))
      return false;
  }
  return true;
}

//black leather is lifted a little, or its scales would not show
static void covering_color(const float *chosen, enum Texture covering,
                           float *out) {
  bool dark = chosen[0] < 0.05f && chosen[1] < 0.05f && chosen[2] < 0.05f;
  for (int i = 0; i < 3; i++)
    out[i] = covering == CROC && dark ? 2.2f * chosen[i] + 0.022f : chosen[i];
}

void gx_cab_materials_apply(PModel *cab, enum GxCabShape shape, int color,
                            int covering, int cloth) {
  //the textures each shape's model was last given, none to begin with
  static const Textures *shown[GX_CAB_SHAPES][2];

  enum Texture skin = covering ? coverings[covering - 1] : own[shape].covering;
  const Cloth *front = &cloths[cloth ? cloth - 1 : own[shape].cloth];

  for (u32 i = 0; i < cab->parts.count; i++) {
    PModelPart *part = array_get(&cab->parts, i);
    const Textures *wanted = NULL;
    int slot = 0;

    if (strcmp(part->material_name, "covering") == 0) {
      covering_color(color ? colors[color - 1] : own[shape].color, skin,
                     part->material.color);
      wanted = &textures[skin];
    } else if (strcmp(part->material_name, "cloth") == 0) {
      memcpy(part->material.color, front->color, sizeof(front->color));
      //a cloth reflects less than a flat surface would: part metal, which
      //reflects its own colour, keeps a black one black
      part->material.metallic = CLOTH_METALLIC;
      wanted = &textures[front->texture];
      slot = 1;
    } else if (strcmp(part->material_name, "piping") == 0) {
      memcpy(part->material.color, own[shape].piping, sizeof(own->piping));
    }

    if (wanted && shown[shape][slot] != wanted) {
      pe_vk_model_part_set_textures(cab, i, &wanted->color, &wanted->rough,
                                    &wanted->normal);
      shown[shape][slot] = wanted;
    }
  }
}
