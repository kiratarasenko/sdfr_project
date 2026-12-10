#ifndef SDFR_BUILDING_H
#define SDFR_BUILDING_H

#include "scene/scene.h"

typedef enum RoofType {
    ROOF_FLAT = 0,
    ROOF_GABLE,
    ROOF_HIP,
} RoofType;

typedef struct BuildingParams {
    int      floors;
    float    floor_h;
    float    width;
    float    depth;
    int      win_front;
    int      win_side;
    float    win_w;
    float    win_h;
    bool     plinth;
    RoofType roof;
    float    roof_h;
    bool     door;
    int      balcony_every;
    bool     cornices;
    int      columns;
    bool     bound;
} BuildingParams;

void        building_defaults(BuildingParams *bp);
bool        building_validate(const BuildingParams *bp, char *err, size_t err_len);
void        building_build(Scene *sc, const BuildingParams *bp);
float       building_total_height(const BuildingParams *bp);
const char *roof_name(RoofType r);

#endif
