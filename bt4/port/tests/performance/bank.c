#include <assert.h>
#include <stdio.h>
#include <pthread.h>
#include "asset_bank.c"
enum { N=257 };
static void write_u32_le(FILE *f,uint32_t x){
    for(int i=0;i<4;i++)fputc((x>>(i*8))&255,f);
}
static void make_bank(const char *path,int malformed){
    FILE *f=fopen(path,"wb");assert(f);
    fwrite("BT4BANK1",1,8,f);write_u32_le(f,N);write_u32_le(f,0);
    for(int i=0;i<N;i++)write_u32_le(f,i);
    for(int i=0;i<N;i++){
        unsigned char px[4]={i&255,i>>8,0,0};
        write_u32_le(f,malformed&&i==128?127:i);write_u32_le(f,4);
        write_u32_le(f,16+4*i);write_u32_le(f,0);write_u32_le(f,4);
        write_u32_le(f,mz_crc32(0,px,4)+(i==256));
    }
    fclose(f);
}
static void *reader(void *arg){
    for(unsigned i=0;i<2048;i++){
        unsigned id=(i+(uintptr_t)arg)%256;
        char path[128];snprintf(path,sizeof(path),"./pzs4us0/%u.bin",id);
        long bytes=-1;uint8_t *p=Port_BankLoad(path,&bytes);
        assert(p&&bytes==4&&u32(p)==id);
        free(p);
    }
    return NULL;
}
int main(void){
    make_bank("assets.b4p",1);
    assert(Port_BankSize("./pzs4us0/9.bin")==-1);
    make_bank("assets.b4p",0);
    assert(Port_BankSize("./pzs4us0/0.bin")==4);
    long n;
    assert(!Port_BankLoad("./pzs4us0/256.bin",&n)&&n==-1);
    pthread_t th[4];
    for(uintptr_t i=0;i<4;i++)assert(!pthread_create(&th[i],NULL,reader,(void *)(i*55)));
    for(int i=0;i<4;i++)assert(!pthread_join(th[i],NULL));
    fclose(cache.file);free(cache.entries);
    puts("8192 reads on 4 threads OK, invalid CRC and duplicate keys rejected");
}
