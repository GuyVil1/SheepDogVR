#ifndef SDW_OBJECTS_BATTERY_H
#define SDW_OBJECTS_BATTERY_H

/* The functions and globals battery.cpp defines, declared once for every file that uses them. */
#include "sdw_types.h"

class ScnObject;

ScnObject *Battery_Create(void *record);

#ifdef SDW_ENABLE_VR
bool Battery_VrHudEnabled();
void Battery_ResetVrHud();
void Battery_FinishVrHud();
#endif

#endif
