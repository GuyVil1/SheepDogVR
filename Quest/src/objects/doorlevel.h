#ifndef SDW_DOORLEVEL_H
#define SDW_DOORLEVEL_H

class ScnObject;
class Wolf;
ScnObject *DoorLevel_Create(void *record);

#ifdef SDW_ENABLE_VR
bool DoorLevel_VrInfoEnabled();
void DoorLevel_ResetVrInfo();
bool DoorLevel_QueueVrInfo(Wolf *wolf, bool show);
void DoorLevel_FinishVrInfo();
#endif

#endif
