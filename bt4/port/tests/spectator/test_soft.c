/* Compile separately with the battle calling convention, without SSE. */
#include "../../src/gs/presentation.h"
int camera_from_battle(float *out,float *rot,float *zoom) {
    static const float eye[4]={0,-20,-100,1},angles[4]={0,0,0,1};
    static const float targets[8]={-20,-10,0,10,20,-10,0,10};
    static const float projection[2]={.517f,1.777f};
    return PortSpectator_Camera(eye,angles,targets,2,projection,out,rot,zoom);
}
