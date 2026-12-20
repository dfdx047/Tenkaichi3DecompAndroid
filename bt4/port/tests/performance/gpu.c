#include <assert.h>
#include "gs_gpu.c"
/* Verify all bytes, including two uploads in the same copy pass beyond the batch limit. */
static void batch(int size, int count) {
    SDL_GPUTextureCreateInfo t={0};
    t.type=SDL_GPU_TEXTURETYPE_2D;
    t.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    t.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;
    t.width=t.height=size;
    t.layer_count_or_depth=t.num_levels=1;
    unsigned bytes=size*size*4;
    SDL_GPUTransferBufferCreateInfo info={0};
    info.size=count*bytes;
    info.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    SDL_GPUTransferBuffer *out=SDL_CreateGPUTransferBuffer(sDev,&info);
    assert(out);
    for(int i=0;i<count;++i){
        sPending[i].tex=SDL_CreateGPUTexture(sDev,&t);
        assert(sPending[i].tex);
        sPending[i].w=sPending[i].h=size;
        sPending[i].bytes=i%2?bytes:0;
        sPending[i].px=malloc(bytes);
        memset(sPending[i].px,0x43+i,bytes);
    }
    sPendingCount=count;
    SDL_GPUCommandBuffer *cmd=SDL_AcquireGPUCommandBuffer(sDev);
    SDL_GPUCopyPass *cp=SDL_BeginGPUCopyPass(cmd);
    texture_uploads(cp);
    for(int i=0;i<count;++i){
        SDL_GPUTextureRegion src={0};
        src.texture=sPending[i].tex;
        src.w=src.h=size;src.d=1;
        SDL_GPUTextureTransferInfo dst={0};
        dst.transfer_buffer=out;dst.offset=i*bytes;
        SDL_DownloadFromGPUTexture(cp,&src,&dst);
    }
    SDL_EndGPUCopyPass(cp);
    assert(SDL_SubmitGPUCommandBuffer(cmd));
    assert(SDL_WaitForGPUIdle(sDev));
    Uint8 *data=SDL_MapGPUTransferBuffer(sDev,out,false);
    assert(data);
    for(unsigned i=0;i<count*bytes;++i)assert(data[i]==0x43+i/bytes);
    SDL_UnmapGPUTransferBuffer(sDev,out);
    SDL_ReleaseGPUTransferBuffer(sDev,out);
    for(int i=0;i<count;++i)SDL_ReleaseGPUTexture(sDev,sPending[i].tex);
    printf("verified %u bytes, transfer capacity %u\n",bytes*count,sTexCapacity);
}
int main(void){
    assert(SDL_Init(SDL_INIT_VIDEO));
    sDev=SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,false,"vulkan");
    if (!sDev) { fprintf(stderr,"%s\n",SDL_GetError());return 1; }
    batch(32,3);
    assert(sTexCapacity==262144);
    batch(1024,5);
    for(int i=0;i<240;i++)texture_uploads(NULL);
    assert(!sTexTransfer&&!sTexCapacity);
    batch(32,4);
    SDL_ReleaseGPUTransferBuffer(sDev,sTexTransfer);
    SDL_DestroyGPUDevice(sDev);
    SDL_Quit();
}
