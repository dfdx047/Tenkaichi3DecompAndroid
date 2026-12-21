#include <assert.h>
#include <stdio.h>
static unsigned seeks;
static int counting_seek(FILE *fp,long offset,int whence){seeks++;return fseek(fp,offset,whence);}
#define fseek counting_seek
#include "plat_fcache.c"
#undef fseek
const char *Port_FileRoot(void){return ".";}
void Port_GokuCostumePath(const char *s,char *p,unsigned n){abort();}
int PortStages_Alias(const char*s,char*p,unsigned n){return 0;}
int PortSongs_Alias(const char*s,char*p,unsigned n){return 0;}
int Port_StageFits(const char *s,long n){return 1;}
int Port_StageBufSize(void){return 0;}
void Port_StateTouch(void *p,unsigned long n){}
static int mod;
const char *Port_ModRedirect(const char *s){return mod?"override":NULL;}
uint8_t *Port_BankLoad(const char *p,long *n){*n=3;return (uint8_t *)strdup("xyz");}
int main(void){
    unsigned char data[8192],got[256];
    for(int i=0;i<sizeof(data);i++)data[i]=i%251;
    FILE *fp=fopen("original","wb");assert(fp);
    assert(fwrite(data,1,sizeof(data),fp)==sizeof(data));fclose(fp);
    fp=fopen("override","wb");assert(fp);fputs("mod",fp);fclose(fp);
    assert(Port_FileSize("original")==sizeof(data));seeks=0;
    for(int i=0;i<8192;i+=64){
        assert(Port_FileReadAt("original",i,got,64)==64);
        assert(!memcmp(data+i,got,64));
    }
    assert(seeks==1);
    assert(Port_FileReadAt("original",8189,got,64)==3);
    assert(Port_FileReadAt("original",8192,got,64)==0);
    assert(Port_FileReadAt("original",0,got,64)==64&&!memcmp(got,data,64));
    mod=1;assert(Port_FileReadAt("original",0,got,3)==3&&!memcmp(got,"mod",3));mod=0;
    for(int i=0;i<40;i++){
        char path[32];snprintf(path,sizeof(path),"packed%d",i);
        assert(Port_FileReadAt(path,1,got,8)==2&&!memcmp(got,"yz",2));
    }
    assert(Port_FileReadAt("original",64,got,64)==64&&!memcmp(got,data+64,64));
    puts("128 sequential reads, 1 seek. Rewind, EOF, mod, packed and eviction OK");
}
