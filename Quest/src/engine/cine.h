#ifndef SDW_ENGINE_CINE_H
#define SDW_ENGINE_CINE_H

/* The functions and globals cine.cpp defines, declared once for every file that uses them. */
#include "sdw_types.h"

class Cine;

extern Cine g_cinePlayer; /* the one player */

/* Small read-only bridge used by renderers which must mirror the historical
 * cinematic state without taking ownership of the Cine object. */
int Cine_IsActiveBridge();
int Cine_IsTravellingBridge();

#endif
