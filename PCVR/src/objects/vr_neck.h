#pragma once
// Updated by the simulation thread during collection, then shared by both eyes.
struct VrNeckPose {
    float xyz[3], lift;
    int scene;
    bool valid;
};
inline VrNeckPose &VrNeck() {
    static VrNeckPose pose{};
    return pose;
}
