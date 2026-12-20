/* Untrusted peer recipes: validate the entire bundle before touching the cache. */
#include "zw_recipe.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <errno.h>

uint32_t ZwRecipe_Get(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
void ZwRecipe_Put(uint8_t *p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static int no(char *why,size_t n,const char *s){if(why && n)snprintf(why,n,"%s",s);return 0;}
static int fixed(const uint8_t *p,size_t n){
    const uint8_t *end=memchr(p,0,n);size_t i;
    if(!end || end==p)return 0;
    for(i=0;i<(size_t)(end-p);++i)if(p[i]<32 || p[i]==127 || p[i]=='/' || p[i]=='\\' || p[i]==':')return 0;
    for(i=(size_t)(end-p);i<n;++i)if(p[i])return 0;
    return 1;
}
int ZwRecipe_Path(const char *p){
    int i;
    if(!p)return 0;
    if(!strcmp(p,"render.rgba"))return 3;
    if(!strcmp(p,"chip_photo.raw"))return 4;
    if(!strcmp(p,"hud_photo.raw"))return 5;
    if(!strncmp(p,"voices/slot_",12)){
        const char *n=p+12;
        int slot;
        if(n[0]<'0' || n[0]>'9')return 0;
        slot=*n++-'0';
        if(slot!=0 && *n>='0' && *n<='9')slot=slot*10+(*n++-'0');
        if(slot>=13)return 0;
        if(!strcmp(n,".bin") || !strcmp(n,".wav") || !strcmp(n,".mp3") || !strcmp(n,".flac"))return 7;
        if(!strcmp(n,".mute"))return 8;
        if(!strcmp(n,".volume"))return 9;
        return 0;
    }
    if(!strncmp(p,"costume",7) && p[7]>='1' && p[7]<='4' && p[8]=='/')p+=9;
    if(!strcmp(p,"warrior.txt"))return 1;
    if(!strncmp(p,"shapes/",7) && strlen(p+7)==20 && strspn(p+7,"0123456789abcdef")==16 && !strcmp(p+23,".obj"))return 6;
    if(strncmp(p,"paint/",6))return 0;
    p+=6;
    if(strlen(p)!=10 || strcmp(p+6,".bin"))return 0;
    for(i=0;i<6;++i)if(!isxdigit((unsigned char)p[i]))return 0;
    return 2;
}
int ZwRecipe_Asset(int kind,const uint8_t *b,uint32_t len){
    if(kind==2){
        uint32_t w,h,pal;
        if(len<16 || ZwRecipe_Get(b)!=0x3150575au)return 0;
        w=ZwRecipe_Get(b+4);h=ZwRecipe_Get(b+8);pal=ZwRecipe_Get(b+12);
        return w && h && w<=1024 && h<=1024 && pal<=1 && len==16+w*h+(pal?64:0);
    }
    if(kind==3)return len==256u*512u*4u;
    if(kind==4)return len==64u*64u*4u;
    if(kind==6){
        uint32_t i;
        if(!len || len>512u*1024u)return 0;
        for(i=0;i<len;++i)if((b[i]<32 && b[i]!='\n' && b[i]!='\r' && b[i]!='\t') || b[i]>=127)return 0;
        return 1;
    }
    if(kind==7){
        if(len<8 || len>6u*1024u*1024u)return 0;
        return !memcmp(b,"fLaC",4) || !memcmp(b,"ID3",3) ||
               (len>=12 && !memcmp(b,"RIFF",4) && !memcmp(b+8,"WAVE",4)) ||
               (b[0]==0xFF && (b[1]&0xE0)==0xE0);
    }
    if(kind==8)return len==0;
    if(kind==9){
        uint32_t i=0;
        unsigned volume=0;
        if(len<2 || len>5)return 0;
        while(i<len && b[i]>='0' && b[i]<='9')volume=volume*10+(unsigned)(b[i++]-'0');
        return volume>=10 && volume<=150 && (i==len ||
               (i+1==len && b[i]=='\n') || (i+2==len && b[i]=='\r' && b[i+1]=='\n'));
    }
    return kind==5 && (len==64u*40u*4u || len==64u*32u*4u);
}
int ZwRecipe_Text(const uint8_t *b,uint32_t n,char *why,size_t cap){
    uint32_t i,start=0;
    int body=0,moves=0;
    if(!b || !n || n>ZWR_MAX_TEXT)return no(why,cap,"Invalid warrior recipe size.");
    for(i=0;i<n;++i){
        if((b[i]<32 && b[i]!='\n' && b[i]!='\r' && b[i]!='\t') || b[i]==127)
            return no(why,cap,"Invalid control byte in warrior recipe.");
        if(b[i]=='\n' || i+1==n){
            uint32_t end=b[i]=='\n'?i:i+1,len=end-start;
            char line[256],*eq;
            if(len && b[start+len-1]=='\r')len--;
            if(len>=sizeof(line))return no(why,cap,"Warrior recipe line is too long.");
            memcpy(line,b+start,len);line[len]=0;start=i+1;
            if(!len || line[0]=='#')continue;
            eq=strchr(line,'=');
            if(!eq || eq==line)return no(why,cap,"Malformed warrior recipe setting.");
            *eq++=0;
            /* No file paths are accepted in a recipe. mod/ is a symbolic library
               reference, resolved only against records in this peer's bundle. */
            /* These fields are displayed as text and cannot resolve a dependency. */
            if(!strcmp(line,"name") || !strcmp(line,"title"))continue;
            if(strchr(line,'/') || strchr(line,'\\') || strstr(eq,"..") || strchr(eq,'\\'))
                return no(why,cap,"Unsafe path in warrior recipe.");
            const char *fusionMod = !strncmp(line, "fusion", 6) && line[6] >= '1' && line[6] <= '3' && !line[7] ?
                strstr(eq, ",mod/") : NULL;
            if(strchr(eq,'/') && strncmp(eq,"mod/",4) && strncmp(line,"extra",5) &&
               !(fusionMod && strchr(eq,'/') == fusionMod + 4 && !strchr(fusionMod + 5, '/')))
                return no(why,cap,"Only symbolic fighter references are accepted.");
            if(!strcmp(line,"body"))body=1;
            if(!strcmp(line,"moves"))moves=1;
        }
    }
    return body && moves ? 1:no(why,cap,"Warrior recipe needs a body and moves.");
}
static int parse(const uint8_t *b,size_t n,ZwRecipeVisit visit,void *ctx,char *why,size_t cap){
    uint32_t count,i,totalFiles=0;
    size_t at=12;
    char names[ZWR_MAX_WARRIORS][ZWR_NAME];
    if(!b || n<12 || n>ZWR_MAX_BYTES || ZwRecipe_Get(b)!=ZWR_MAGIC || ZwRecipe_Get(b+4)!=ZWR_VERSION)
        return no(why,cap,"Unsupported warrior recipe bundle.");
    count=ZwRecipe_Get(b+8);
    if(count>ZWR_MAX_WARRIORS)return no(why,cap,"The shared warrior roster is too large.");
    for(i=0;i<count;++i){
        uint32_t enabled,files,k,j;
        int recipe=0;
        char paths[ZWR_MAX_FILES][ZWR_PATH];
        if(n-at<ZWR_NAME+8 || !fixed(b+at,ZWR_NAME))return no(why,cap,"Invalid warrior identity.");
        memcpy(names[i],b+at,ZWR_NAME);at+=ZWR_NAME;
        for(j=0;j<i;++j)if(!strcmp(names[i],names[j]))return no(why,cap,"Duplicate warrior identity.");
        enabled=ZwRecipe_Get(b+at);files=ZwRecipe_Get(b+at+4);at+=8;
        if(enabled>1 || !files || files>ZWR_MAX_FILES || totalFiles>ZWR_MAX_FILES-files)
            return no(why,cap,"Invalid warrior file count.");
        totalFiles+=files;
        for(k=0;k<files;++k){
            const uint8_t *end;
            uint32_t len;
            int kind;
            if(n-at<ZWR_PATH+4 || !(end=memchr(b+at,0,ZWR_PATH)))return no(why,cap,"Invalid recipe path.");
            memcpy(paths[k],b+at,ZWR_PATH);at+=ZWR_PATH;
            for(j=(uint32_t)(end-(b+at-ZWR_PATH));j<ZWR_PATH;++j)if(paths[k][j])return no(why,cap,"Invalid recipe path padding.");
            kind=ZwRecipe_Path(paths[k]);
            if(!kind)return no(why,cap,"The bundle contains an unsupported file.");
            for(j=0;j<k;++j)if(!strcmp(paths[k],paths[j]))return no(why,cap,"Duplicate recipe file.");
            len=ZwRecipe_Get(b+at);at+=4;
            if(len>n-at)return no(why,cap,"Truncated warrior recipe bundle.");
            if(kind==1){
                if(!ZwRecipe_Text(b+at,len,why,cap))return 0;
                recipe|=!strcmp(paths[k],"warrior.txt");
            }else if(!ZwRecipe_Asset(kind,b+at,len)){
                return no(why,cap,"Invalid warrior artwork or paint data.");
            }
            if(visit && !visit(ctx,i,names[i],(int)enabled,paths[k],b+at,len))return no(why,cap,"Could not stage the warrior recipe.");
            at+=len;
        }
        if(!recipe)return no(why,cap,"A warrior has no base recipe.");
    }
    return at==n?1:no(why,cap,"Unexpected data after warrior recipes.");
}
int ZwRecipe_Read(const uint8_t *b,size_t n,ZwRecipeVisit visit,void *ctx,char *why,size_t cap){
    if(!parse(b,n,NULL,NULL,why,cap))return 0;
    return !visit || parse(b,n,visit,ctx,why,cap);
}
