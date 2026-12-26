#ifndef SDW_ENGINE_EMITTER_H
#define SDW_ENGINE_EMITTER_H

/* The functions and globals emitter.cpp defines, declared once for every file that uses them. */
#include "sdw_types.h"

void Sfx_CreateVertexBuffers(u32 count);
void Sfx_InitSpriteSheets();

#ifdef SDW_ENABLE_VR
class ParticleEmitter;
void Sfx_CapturePerfumeBillboards(const ParticleEmitter &emitter);
#endif

#endif
