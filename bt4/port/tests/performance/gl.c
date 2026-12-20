#include <assert.h>
#include "gs_gl.c"
#undef getenv
const char *Port_GetEnv(const char *s){return getenv(s);}
float gsScale = 2, gsZMax = 1;
GsDraw *gsDraws;
uint32_t gsDrawCount, gsVuUniCount;
Vu0Uniform *gsVuUni;
int Port_Setting(const char *k,int def){return def;}
int Port_PageAspectMilli(void){return 1333;}
SDL_Window *GsDraw_WindowCreate(int gl){return SDL_CreateWindow("test", 64,64, SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);}
void GsDraw_WindowDestroy(void){}
int Ui_Init(SDL_Window *w,SDL_GPUDevice *d,void *c,const char *n){return 1;}
int main(void) {
    assert(gl_init());
    printf("GL initial geometry bytes = %zu\n",sGsBytes+sVuBytes+sIdxBytes);
    void (*readback)(GLenum,GLintptr,GLsizeiptr,void *)=(void *)SDL_GL_GetProcAddress("glGetBufferSubData");
    assert(readback);
    glBindBuffer(GL_ARRAY_BUFFER,sVboGs);
    for(unsigned n=1;n<=MAX_VERTS;n*=2) {
        size_t bytes=n*sizeof(Vtx);
        stream_reserve(GL_ARRAY_BUFFER,&sGsBytes,bytes,MAX_VERTS*sizeof(Vtx));
        unsigned val=0;
        glBufferSubData(GL_ARRAY_BUFFER,bytes-4,4,&n);
        readback(GL_ARRAY_BUFFER,bytes-4,4,&val);
        assert(val==n && glGetError()==0);
    }
    gsDrawCount=11;
    gsVuUniCount=4;
    gsDraws=calloc(gsDrawCount,sizeof(GsDraw));
    gsVuUni=calloc(gsVuUniCount,sizeof(Vu0Uniform));
    memset(gsVuUni,0x53,gsVuUniCount*sizeof(Vu0Uniform));
    for (int step=0;step<2;++step) {
        gsDraws[1].native=step?4:2;
        sUStride=sizeof(Vu0Uniform)+step*256;
        prepare_uniforms();
        assert(sUniformBatch);
        for(int i=0;i<4;i++) {
            Vu0Uniform got;
            readback(GL_UNIFORM_BUFFER,i*sUStride,sizeof(got),&got);
            assert(!memcmp(&got,gsVuUni+i,sizeof(got)));
        }
        glBindBuffer(GL_UNIFORM_BUFFER,sUboParams);
        for(int i=0;i<11;i++) {
            GlParams want={0},got;
            if(gsDraws[i].native<4)draw_params(gsDraws+i,&want);
            readback(GL_UNIFORM_BUFFER,i*sParamStride,sizeof(got),&got);
            assert(!memcmp(&got,&want,sizeof(got)));
        }
        assert(glGetError()==0);
    }
    puts("GL shaders, geometry and constants OK");
    SDL_GL_DestroyContext(sCtx);
    SDL_DestroyWindow(sWindow);
    SDL_Quit();
}
