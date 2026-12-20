/* Editor UI only. Original disc strings, fighter names and game fonts are not rewritten. */
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "zw_language.h"

extern int Port_Setting(const char *,int);
extern void Port_SettingSave(const char *,int);
extern void Port_SettingsWrite(void);
extern int Port_GameProfileLanguage(void);

#define ZWL_MAX 4096
#define ZWL_BYTES (1024u*1024u)
typedef struct { const char *key,*es,*pt; } ZwLine;
static ZwLine sLines[ZWL_MAX];
static char *sStorage;
static int sCount,sLoaded,sActive,sLanguage;

static void load(void) {
    char path[1024];
    FILE *fp;
    size_t n;
    char *p,*end;
    if(sLoaded) return;
    sLoaded=1;
    sLanguage=Port_Setting("zw_language_override",0);
    if(sLanguage<0 || sLanguage>3) sLanguage=0;
    snprintf(path,sizeof(path),"%s/translations/zwarriors.tsv",SDL_GetBasePath());
    fp=fopen(path,"rb");
    if(!fp) fp=fopen("translations/zwarriors.tsv","rb");
    if(!fp) return;
    sStorage=malloc(ZWL_BYTES+1);
    if(!sStorage){fclose(fp);return;}
    n=fread(sStorage,1,ZWL_BYTES,fp);
    if(!feof(fp) || ferror(fp)){fclose(fp);free(sStorage);sStorage=NULL;return;}
    fclose(fp);sStorage[n]=0;
    p=sStorage;
    while(*p && sCount<ZWL_MAX){
        char *a,*b;
        end=strchr(p,'\n');if(end)*end=0;
        if(*p!='#' && (a=strchr(p,'\t')) && (b=strchr(a+1,'\t'))){
            char *cr=strchr(b+1,'\r');if(cr)*cr=0;
            *a++=0;*b++=0;
            if(*p && *a && *b) sLines[sCount++]=(ZwLine){p,a,b};
        }
        if(!end)break;p=end+1;
    }
}

void PortZw_LanguageBegin(int active){load();__atomic_store_n(&sActive,active!=0,__ATOMIC_RELEASE);}
int PortZw_Language(void){load();return sLanguage;}
int PortZw_LanguageActive(void){return __atomic_load_n(&sActive,__ATOMIC_ACQUIRE);}
void PortZw_LanguageChoose(int language){
    load();
    if(language<0 || language>3 || language==sLanguage)return;
    sLanguage=language;
    Port_SettingSave("zw_language_override",language);
    Port_SettingsWrite();
}

static const char *translate(const char *text,int force){
    int i;
    static char formatted[8][512];
    static unsigned which;
    int language;
    load();
    if(!text || (!force && !PortZw_LanguageActive()))return text;
    language = sLanguage > 0 ? sLanguage - 1 : Port_GameProfileLanguage() == 0 ? 1 : Port_GameProfileLanguage() == 2 ? 2 : 0;
    if(language==0)return text;
    for(i=0;i<sCount;++i)if(strcmp(text,sLines[i].key)==0)
        return language==1?sLines[i].es:sLines[i].pt;
    /* Labels followed by player-defined names keep the name verbatim. */
    for(i=0;i<sCount;++i){
        size_t n=strlen(sLines[i].key);
        if(n>=2 && sLines[i].key[n-2]==':' && sLines[i].key[n-1]==' ' && strncmp(text,sLines[i].key,n)==0){
            char *out=formatted[which++%8];
            snprintf(out,512,"%s%s",language==1?sLines[i].es:sLines[i].pt,text+n);
            return out;
        }
    }
    return text;
}

const char *PortZw_Translate(const char *text){return translate(text,0);}
const char *PortZw_Localize(const char *text){return translate(text,1);}

void PortZw_CopyUi16(const char *text,uint16_t *out,int capacity){
    const unsigned char *p=(const unsigned char *)translate(text,1);
    int n=0;
    if(!out || capacity<=0)return;
    while(p && *p && n<capacity-1){
        unsigned c=*p++;
        if(c>=0xc2 && c<0xe0 && (*p&0xc0)==0x80){c=((c&31)<<6)|(*p++&63);}
        else if(c>=0xe0 && c<0xf0 && p[0] && (p[0]&0xc0)==0x80 && p[1] && (p[1]&0xc0)==0x80){
            c=((c&15)<<12)|((p[0]&63)<<6)|(p[1]&63);p+=2;
        }else if(c>=0x80)c='?';
        out[n++]=(uint16_t)c;
    }
    out[n]=0;
}

void PortZw_TranslateCopy(const char *text,char *out,int size){
    if(out && size>0)SDL_strlcpy(out,PortZw_Translate(text ? text : ""),(size_t)size);
}

/* Translate templates before inserting values, including their static string
   arguments. The caller supplies its real destination size, so longer localized
   labels cannot overwrite adjacent game state. Names not in the UI catalog stay
   verbatim. This formatter intentionally accepts the menu's integer/string
   conversions; unsupported formats use libc's original, unmodified template. */
int PortZw_Format(char *out,uint32_t capacity,const char *format, ...){
    const char *p,*q,*translated;
    char spec[40],piece[2048];
    size_t used=0,total=0;
    va_list args,original;
    int fallback=0;
    if(!out || !capacity || !format)return 0;
    va_start(args,format);
    va_copy(original,args);
    translated=PortZw_Translate(format);
    for(p=translated;*p;){
        size_t n;
        if(*p!='%'){
            piece[0]=*p++;piece[1]=0;n=1;
        }else{
            q=p++;
            if(*p=='%'){piece[0]='%';piece[1]=0;p++;n=1;}
            else{
                while(*p && strchr("-+ #0.0123456789",*p))p++;
                if(!*p || p-q+2>sizeof(spec) || !strchr("sdiuoxXc",*p)){fallback=1;break;}
                memcpy(spec,q,(size_t)(p-q+1));spec[p-q+1]=0;
                switch(*p++){
                    case 's':{const char *s=va_arg(args,const char *);snprintf(piece,sizeof(piece),spec,PortZw_Translate(s?s:""));break;}
                    case 'd':case 'i':case 'c':snprintf(piece,sizeof(piece),spec,va_arg(args,int));break;
                    default:snprintf(piece,sizeof(piece),spec,va_arg(args,unsigned));break;
                }
                n=strlen(piece);
            }
        }
        total+=n;
        if(used<capacity-1){
            size_t take=n<capacity-1-used?n:capacity-1-used;
            memcpy(out+used,piece,take);used+=take;
        }
    }
    out[used]=0;
    if(fallback){int result=vsnprintf(out,capacity,format,original);va_end(original);va_end(args);return result;}
    /* A truncated UTF-8 glyph must not become a visible replacement character. */
    if(total>=capacity && used){
        size_t start=used-1;
        unsigned char c;
        while(start && ((unsigned char)out[start]&0xc0)==0x80)start--;
        c=(unsigned char)out[start];
        if((c>=0xc0 && used-start<(c<0xe0?2u:c<0xf0?3u:4u)))out[start]=0;
    }
    va_end(original);va_end(args);return (int)total;
}
