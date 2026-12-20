/* Multiplayer recipes. Included after the native builder in plat_mods.c so
   reconstruction follows exactly the editor's code, without a second maker. */
#include "gs/zw_recipe.h"
#include "gs/zw_modnet.h"
#include "../third_party/monocypher/monocypher.h"

enum { ZWN_LOCAL_BYTES=(ZWR_MAX_BYTES-20)/2, ZWN_ART_BYTES=ZWN_LOCAL_BYTES/2 };
typedef struct ZwNetBlob{uint8_t *bytes;uint32_t size,files,artBytes;char *why;size_t whySize;int workshop;} ZwNetBlob;
typedef struct ZwNetSource{char name[64];int enabled;uint32_t flagsAt;unsigned costumes;} ZwNetSource;

static int zwn_no(ZwNetBlob *b,const char *s){if(b->why && b->whySize)snprintf(b->why,b->whySize,"%s",s);return 0;}
static int zwn_append(ZwNetBlob *b,const void *p,uint32_t n){
    if(n>ZWN_LOCAL_BYTES-b->size)return zwn_no(b,"The character recipes exceed the transfer budget.");
    memcpy(b->bytes+b->size,p,n);b->size+=n;return 1;
}
static int zwn_word(ZwNetBlob *b,uint32_t value){uint8_t p[4];ZwRecipe_Put(p,value);return zwn_append(b,p,4);}
static int zwn_name(ZwNetBlob *b,const char *s){
    char name[64]={0};if(!s[0] || strlen(s)>=sizeof(name))return zwn_no(b,"A character identity is too long.");
    snprintf(name,sizeof(name),"%s",s);return zwn_append(b,name,sizeof(name));
}
static int zwn_add_source(ZwNetSource *sources,int *count,const char *name,int enabled,ZwNetBlob *b){
    int k;
    for(k=0;k<*count;++k)if(!strcmp(sources[k].name,name)){sources[k].enabled|=enabled;return 1;}
    if(*count>=ZWR_MAX_WARRIORS || !name[0] || strlen(name)>=64 || name[0]=='.' || strchr(name,'/') || strchr(name,'\\'))
        return zwn_no(b,"Invalid character recipe dependency.");
    sources[*count]=(ZwNetSource){0};
    snprintf(sources[*count].name,64,"%s",name);sources[*count].enabled=enabled;(*count)++;return 1;
}
static int zwn_has_recipe(const char *name){
    char path[800];struct stat st;
    if(!name[0] || name[0]=='.' || strchr(name,'/') || strchr(name,'\\') || strchr(name,':'))return 0;
    snprintf(path,sizeof(path),"%s/mods/%s/warrior.txt",mods_root(),name);
    return !stat(path,&st) && S_ISREG(st.st_mode);
}
static int zwn_source_ref(ZwNetSource *sources,int *count,int who,ZwNetBlob *b){
    const char *name;
    if (bt3_appearance(who)) return 1;
    if(who<MOD_REF_BASE)return who>=-2 && who<CHARA_COUNT;
    if(!is_mod_ref(who))return zwn_no(b,"Invalid character recipe dependency.");
    name=sModRef[who-MOD_REF_BASE];
    /* The editor's generated-mod lookup excludes the last warrior it built.
       Export needs only the donor recipe, even if that warrior was just edited. */
    if (!zwn_has_recipe(name)) return !b->workshop;
    return zwn_add_source(sources,count,name,0,b);
}
static int zwn_dependencies_one(ZwNetSource *sources,int *count,const char *folder,ZwNetBlob *b){
    PortWarrior w;int k;
    warrior_read(folder,&w);
    if(w.body<0 || w.moves<0 || w.moves>=CHARA_COUNT)
        return zwn_no(b,"A character has an invalid body or base move set.");
    if(!zwn_source_ref(sources,count,w.body,b))return 0;
    if(!zwn_source_ref(sources,count,w.effects,b) || !zwn_source_ref(sources,count,w.render,b) || !zwn_source_ref(sources,count,w.hud,b))return 0;
    if(!zwn_source_ref(sources,count,w.voice,b) || !zwn_source_ref(sources,count,w.style,b) || !zwn_source_ref(sources,count,w.finishers,b))return 0;
    for(k=0;k<12;++k)if(!zwn_source_ref(sources,count,w.part[k],b) || !zwn_source_ref(sources,count,w.layer[k],b))return 0;
    for(k=0;k<2;++k)if(!zwn_source_ref(sources,count,w.skill[k],b) || !zwn_source_ref(sources,count,w.skillFx[k],b))return 0;
    for(k=0;k<3;++k)if(!zwn_source_ref(sources,count,w.tech[k],b) || !zwn_source_ref(sources,count,w.techFx[k],b))return 0;
    for(k=0;k<3;++k)if(zwn_has_recipe(w.fusionTo[k])){
        int partner=w.fusionPartner[k]-1;
        if(!zwn_add_source(sources,count,w.fusionTo[k],1,b))return 0;
        if(is_mod_ref(partner) && zwn_has_recipe(sModRef[partner-MOD_REF_BASE]) &&
           !zwn_add_source(sources,count,sModRef[partner-MOD_REF_BASE],1,b))return 0;
    }
    for(k=0;k<4;++k){
        if(!zwn_source_ref(sources,count,w.xlayer[k],b) || !zwn_source_ref(sources,count,w.camFrom[k],b))return 0;
        if(zwn_has_recipe(w.formTo[k]) && !zwn_add_source(sources,count,w.formTo[k],1,b))return 0;
        if(strcmp(w.look[k],"#own") && zwn_has_recipe(w.look[k]) && !zwn_add_source(sources,count,w.look[k],0,b))return 0;
    }
    if(!zwn_source_ref(sources,count,w.stance,b) || !zwn_source_ref(sources,count,w.aura,b) || !zwn_source_ref(sources,count,w.shadeFrom,b))return 0;
    for(k=0;k<6;++k)if(!zwn_source_ref(sources,count,w.anim[k],b))return 0;
    for(k=0;k<3;++k)if(!zwn_source_ref(sources,count,w.anim2[k],b))return 0;
    return 1;
}
static int zwn_dependencies(ZwNetSource *sources,int *count,int index,ZwNetBlob *b){
    ZwNetSource trial[ZWR_MAX_WARRIORS];
    char folder[96],path[800];struct stat st;int c;
    if(!zwn_dependencies_one(sources,count,sources[index].name,b))return 0;
    for(c=1;c<=4;c++){
        snprintf(folder,sizeof(folder),"%s/costume%d",sources[index].name,c);
        snprintf(path,sizeof(path),"%s/mods/%s/warrior.txt",mods_root(),folder);
        if(!stat(path,&st)){
            int n=*count;
            memcpy(trial,sources,(size_t)n*sizeof(*sources));
            if(zwn_dependencies_one(trial,&n,folder,b)){
                memcpy(sources,trial,(size_t)n*sizeof(*sources));
                *count=n;
                sources[index].costumes|=1u<<c;
            } else if (b->workshop) return 0;
        }
    }
    return 1;
}

/* A mod-provided fighter can have a move number or costume after its name. */
static const char *zwn_donor_name(const char *ref,char name[64]){
    const char *start=ref+4,*end=start+strlen(start);
    const char *suffix=strstr(start,", costume "),*slot=strrchr(start,':');
    if(suffix)end=suffix;
    if(slot && slot<end)end=slot;
    size_t n=(size_t)(end-start);
    while(n && start[n-1]==' ')n--;
    if(!n || n>=64)return NULL;
    memcpy(name,start,n);name[n]=0;
    return end;
}

/* Adapt only the wire copy. Assets from non-warrior mods cannot be sent as
   recipes; use their stock template, or the moves fighter for a missing body. */
static int zwn_export_text(ZwNetBlob *b,FILE *fp){
    char line[256],output[256];
    int base=-1;
    uint32_t begin=b->size;
    while(fgets(line,sizeof(line),fp)){
        if(!strchr(line,'\n')&&!feof(fp))return 0;
        if(!strncmp(line,"moves=",6)){base=warrior_fighter(line+6);break;}
    }
    if(fseek(fp,0,SEEK_SET))return 0;
    while(fgets(line,sizeof(line),fp)){
        char *value,*ref;
        if(!strchr(line,'\n')&&!feof(fp))return 0;
        line[strcspn(line,"\r\n")]=0;
        value=strchr(line,'=');
        if(value && line[0]!='#'){
            int cost,kind,fields;
            char form[64],fusion[64],partner[80];
            *value=0;
            const int formIndex=warrior_form_of(line,value+1,&cost,&kind,form);
            const int look=warrior_look_key(line);
            const int fusionIndex=warrior_fusion_fields(line,value+1,&fields,&cost,&kind,fusion,partner);
            *value='=';
            if ((formIndex>=0 && !zwn_has_recipe(form)) ||
                (fusionIndex>=0 && (fields & ZW_FUSION_TARGET) && !zwn_has_recipe(fusion)) ||
                (look>=0 && strcmp(value+1,"#own") && !zwn_has_recipe(value+1))) {
                if (b->workshop) return 0;
                continue;
            }
        }
        if(value && line[0]!='#' && strncmp(line,"name=",5) && strncmp(line,"title=",6) &&
           (ref=strstr(value+1,"mod/"))!=NULL){
            char name[64];
            const char *end=zwn_donor_name(ref,name);
            if(!end)return 0;
            if(!zwn_has_recipe(name)){
                if (b->workshop) return 0;
                int fallback=mod_ref_chara(mod_ref_id(name));
                if(fallback<0 || fallback>=CHARA_COUNT){
                    if(strncmp(line,"body=",5))continue;
                    if(base<0 || base>=CHARA_COUNT)return 0;
                    fallback=base;
                }
                *ref=0;
                if(snprintf(output,sizeof(output),"%s%d%s",line,fallback,end)>=(int)sizeof(output))return 0;
                snprintf(line,sizeof(line),"%s",output);
            }
        }
        if(!zwn_append(b,line,(uint32_t)strlen(line)) || !zwn_append(b,"\n",1))return 0;
    }
    return !ferror(fp) && ZwRecipe_Text(b->bytes+begin,b->size-begin,b->why,b->whySize);
}

static int zwn_export_file(ZwNetBlob *b,const char *dir,const char *relative,int required){
    char path[800];FILE *fp;long length;uint32_t at,begin=b->size;
    int kind=ZwRecipe_Path(relative),portrait=kind>=3 && kind<=5;
    snprintf(path,sizeof(path),"%s/%s",dir,relative);
    fp=fopen(path,"rb");if(!fp)return required?zwn_no(b,"A character recipe file could not be read."):1;
    if(fseek(fp,0,SEEK_END) || (length=ftell(fp))<0 || fseek(fp,0,SEEK_SET) ||
        (uint64_t)length+ZWR_PATH+4>ZWN_LOCAL_BYTES-b->size || b->files>=ZWR_MAX_FILES ||
        (portrait && (uint64_t)length>ZWN_ART_BYTES-b->artBytes))goto skip;
    if(!zwn_name(b,relative) || !zwn_word(b,(uint32_t)length))goto skip;
    at=b->size;
    if(kind==1){
        if(!zwn_export_text(b,fp))goto skip;
        ZwRecipe_Put(b->bytes+at-4,b->size-at);
        fclose(fp);b->files++;
        return 1;
    }
    if(fread(b->bytes+at,1,(size_t)length,fp)!=(size_t)length)goto skip;
    if(!ZwRecipe_Asset(kind,b->bytes+at,(uint32_t)length))goto skip;
    if(portrait)b->artBytes+=(uint32_t)length;
    fclose(fp);b->size+=(uint32_t)length;b->files++;return 1;
skip:
    fclose(fp);b->size=begin;
    return !required || zwn_no(b,"A required character recipe is invalid or exceeds the transfer budget.");
}
static int zwn_export_paint(ZwNetBlob *b,const char *dir,const char *prefix){
    char path[800],relative[64];struct dirent *e;DIR *d;int ok=1;
    snprintf(path,sizeof(path),"%s/%spaint",dir,prefix);d=opendir(path);if(!d)return 1;
    while(ok && (e=readdir(d))!=NULL){
        if(strlen(e->d_name)!=10)continue;
        snprintf(relative,sizeof(relative),"%spaint/%s",prefix,e->d_name);
        if(ZwRecipe_Path(relative)==2)ok=zwn_export_file(b,dir,relative,b->workshop);
    }
    closedir(d);return ok;
}
static int zwn_export_shapes(ZwNetBlob *b,const char *dir,const char *prefix){
    char recipe[850],line[256],relative[64];
    char seen[WARRIOR_SHAPE_SLOTS][17];
    FILE *fp;
    int count=0,ok=1;

    snprintf(recipe,sizeof(recipe),"%s/%swarrior.txt",dir,prefix);
    fp=fopen(recipe,"r");
    if(!fp)return 0;
    while(ok && fgets(line,sizeof(line),fp)){
        char *eq=strchr(line,'='),id[17];
        int32_t shape[ZW_SHAPE_WORDS];
        int i;

        if(!eq)continue;
        *eq++=0;eq[strcspn(eq,"\r\n")]=0;
        if(warrior_obj_recipe(line,eq,id,shape)<0)continue;
        /* Two slots may use the same geometry. Each file may only occur once. */
        for(i=0;i<count && strcmp(id,seen[i]);++i){}
        if(i<count)continue;
        if(count>=WARRIOR_SHAPE_SLOTS){ok=0;break;}
        memcpy(seen[count++],id,sizeof(id));
        snprintf(relative,sizeof(relative),"%sshapes/%s.obj",prefix,id);
        ok=zwn_export_file(b,dir,relative,1);
    }
    fclose(fp);return ok;
}
static int zwn_export_voices(ZwNetBlob *b,const char *dir){
    char voices[850],path[950],relative[64];
    unsigned slot;

    snprintf(voices,sizeof(voices),"%s/voices",dir);
    for(slot=0;slot<WARRIOR_VOICE_SLOTS;++slot){
        struct stat st;
        int status=warrior_voice_status(voices,(int)slot,path,sizeof(path));
        if(!status)continue;
        snprintf(relative,sizeof(relative),"%s",path+strlen(dir)+1);
        if(!zwn_export_file(b,dir,relative,1))return 0;
        if(status==2)continue;
        snprintf(relative,sizeof(relative),"voices/slot_%u.volume",slot);
        snprintf(path,sizeof(path),"%s/%s",dir,relative);
        if(!stat(path,&st) && !zwn_export_file(b,dir,relative,1))return 0;
    }
    return 1;
}
static int zwn_export_render(ZwNetBlob *b,const char *name){
    int at=mod_by_name(name),w,h;uint8_t *source,*rgba;Mod *m;
    if(at<0 || !sMod[at].artSet)return 1;
    if(b->files>=ZWR_MAX_FILES || ART_W*ART_H*4>ZWN_ART_BYTES-b->artBytes ||
       ART_W*ART_H*4+ZWR_PATH+4>ZWN_LOCAL_BYTES-b->size)return !b->workshop;
    m=&sMod[at];source=art_source(m,&w,&h);if(!source)return !b->workshop;
    rgba=malloc(ART_W*ART_H*4);if(!rgba){free(source);return !b->workshop;}
    art_render(source,w,h,m->art[0],m->art[1],m->art[2],m->art[3],rgba);free(source);
    at=zwn_name(b,"render.rgba") && zwn_word(b,ART_W*ART_H*4) && zwn_append(b,rgba,ART_W*ART_H*4);
    free(rgba);if(at){b->files++;b->artBytes+=ART_W*ART_H*4;}return at;
}
static int zwn_export_source(ZwNetBlob *b,ZwNetSource *source){
        char dir[800],relative[64],prefix[16];uint32_t filesAt,firstFile;
        int k;
        snprintf(dir,sizeof(dir),"%s/mods/%s",mods_root(),source->name);
        if(!zwn_name(b,source->name))return 0;
        source->flagsAt=b->size;
        if(!zwn_word(b,source->enabled))return 0;
        filesAt=b->size;if(!zwn_word(b,0))return 0;firstFile=b->files;
        if(!zwn_export_file(b,dir,"warrior.txt",1) || !zwn_export_paint(b,dir,"") || !zwn_export_shapes(b,dir,""))return 0;
        if(!zwn_export_file(b,dir,"hud_photo.raw",0) || !zwn_export_file(b,dir,"chip_photo.raw",0) || !zwn_export_render(b,source->name))return 0;
        for(k=1;k<=4;++k)if(source->costumes&(1u<<k)){
            snprintf(relative,sizeof(relative),"costume%d/warrior.txt",k);
            snprintf(prefix,sizeof(prefix),"costume%d/",k);
            if(!zwn_export_file(b,dir,relative,b->workshop) || !zwn_export_paint(b,dir,prefix) || !zwn_export_shapes(b,dir,prefix))return 0;
        }
        if(!zwn_export_voices(b,dir))return 0;
        ZwRecipe_Put(b->bytes+filesAt,b->files-firstFile);
        return 1;
}

int PortZw_NetExport(uint8_t **out,uint32_t *size,char *why,size_t whySize){
    ZwNetBlob b={0};ZwNetSource sources[ZWR_MAX_WARRIORS],trial[ZWR_MAX_WARRIORS];
    char problem[160];
    int count=0,i;
    if(out)*out=NULL;if(size)*size=0;if(!out || !size)return 0;
    ensure();b.why=why;b.whySize=whySize;b.bytes=malloc(ZWN_LOCAL_BYTES);
    if(!b.bytes)return zwn_no(&b,"Not enough memory to prepare character recipes.");
    if(!zwn_word(&b,ZWR_MAGIC) || !zwn_word(&b,ZWR_VERSION) || !zwn_word(&b,0))goto fail;
    b.why=problem;b.whySize=sizeof(problem);
    for(i=0;i<sWarriorCount;++i){
        int n=count,k;
        uint32_t previousSize=b.size,previousFiles=b.files,previousArt=b.artBytes;
        problem[0]=0;
        memcpy(trial,sources,(size_t)count*sizeof(*trial));
        if(!zwn_add_source(trial,&n,sWarrior[i],1,&b))goto skip;
        for(k=count;k<n;++k)if(!zwn_dependencies(trial,&n,k,&b))goto skip;
        for(k=count;k<n;++k)if(!zwn_export_source(&b,&trial[k]))goto skip;
        ZwRecipe_Put(b.bytes+8,(uint32_t)n);
        if(!ZwRecipe_Read(b.bytes,b.size,NULL,NULL,problem,sizeof(problem)))goto skip;
        for(k=0;k<count;++k)ZwRecipe_Put(b.bytes+trial[k].flagsAt,trial[k].enabled);
        memcpy(sources,trial,(size_t)n*sizeof(*sources));
        count=n;
        continue;
skip:
        fprintf(stderr,"bt3: warriors net: skipped %s: %s\n",sWarrior[i],
                problem[0]?problem:"Could not prepare the character recipe.");
        b.size=previousSize;b.files=previousFiles;b.artBytes=previousArt;
        ZwRecipe_Put(b.bytes+8,(uint32_t)count);
    }
    if(!ZwRecipe_Read(b.bytes,b.size,NULL,NULL,why,whySize))goto fail;
    {uint8_t *small=realloc(b.bytes,b.size);if(small)b.bytes=small;}
    *out=b.bytes;*size=b.size;return 1;
fail:
    free(b.bytes);return 0;
}

typedef struct ZwNetEntry {
    char name[64];
    char label[64];
    int enabled, built; /* 0 pending, 1 ready, -1 unavailable */
    unsigned owners;
} ZwNetEntry;
static ZwNetEntry sZnEntry[MAX_MODS];
static int sZnCount,sZnActive,sZnPending;
static int sZnBalance=1;
void PortZw_NetPolicy(int balanced){sZnBalance=!!balanced;}
int PortZw_NetBalanced(void){return sZnBalance;}
static Mod *sZnMade;
static char sZnCatalogPath[800];

typedef const char *(*ZwNetResolve)(void *context,const char *name);

/* Use the same reference parser for staging and for comparing dependencies. */
static int zwn_text(ZwNetResolve resolve,void *context,const uint8_t *input,uint32_t size,uint8_t **out,uint32_t *outSize,int balance){
    uint8_t *made=out ? malloc(ZWR_MAX_TEXT) : NULL;uint32_t at=0,start=0,pos;
    if(out && !made)return 0;
    for(pos=0;pos<=size;++pos)if(pos==size || input[pos]=='\n'){
        char line[256],next[256],*value,*key,*ref;size_t len=pos-start;
        const char *alias=NULL;
        if(len && input[start+len-1]=='\r')len--;
        if(len>=sizeof(line))goto fail;
        memcpy(line,input+start,len);line[len]=0;start=pos+1;
        key=line;value=strchr(line,'=');
        if(value && line[0]!='#'){
            *value++=0;
            /* Only session copies are normalized. Personal creations stay intact.
               Remove lab damage/cost/heal/stat edits and inherent Z-items. */
            if(balance && (!strncmp(key,"lab_",4) || !strcmp(key,"items")))continue;
            if(warrior_look_key(key)>=0 && value[0] && strcmp(value,"#own")){
                alias=resolve(context,value);if(!alias){if(out)continue;goto fail;}
                snprintf(next,sizeof(next),"%s=%s",key,alias);
            }else if(!strncmp(key,"form",4) && key[4]>='1' && key[4]<='4' && !key[5]){
                char *second=strchr(value,',');if(second)second=strchr(second+1,',');if(!second)goto fail;
                alias=resolve(context,second+1);if(!alias){if(out)continue;goto fail;}*second=0;
                snprintf(next,sizeof(next),"%s=%s,%s",key,value,alias);
            }else if(!strncmp(key,"fusion",6) && key[6]>='1' && key[6]<='3' && !key[7]){
                char target[64], partner[80], player[88];
                int fields,cost,type;

                if(warrior_fusion_fields(key,value,&fields,&cost,&type,target,partner)<0)goto fail;
                alias=resolve(context,target);
                if(!alias){if(out)continue;goto fail;}
                if (!(fields & ZW_FUSION_PARTNER)) {
                    snprintf(next,sizeof(next),"%s=%s",key,alias);
                } else {
                    if(!strncmp(partner,"mod/",4)){
                        const char *mapped=resolve(context,partner+4);
                        if(!mapped){if(out)continue;goto fail;}
                        snprintf(player,sizeof(player),"mod/%s",mapped);
                    }else snprintf(player,sizeof(player),"%s",partner);
                    snprintf(next,sizeof(next),"%s=%d,%d,%s,%s",key,cost,type,alias,player);
                }
            }else if((ref=strstr(value,"mod/"))!=NULL && strcmp(key,"name") && strcmp(key,"title")){
                char old[64];
                const char *end=zwn_donor_name(ref,old);
                if(!end)goto fail;
                alias=resolve(context,old);if(!alias)goto fail;
                *ref=0;snprintf(next,sizeof(next),"%s=%smod/%s%s",key,value,alias,end);
            }else snprintf(next,sizeof(next),"%s=%s",key,value);
        }else snprintf(next,sizeof(next),"%s",line);
        if(!out)continue;
        len=strlen(next);
        if(at+len+1>ZWR_MAX_TEXT)goto fail;
        memcpy(made+at,next,len);at+=(uint32_t)len;made[at++]='\n';
    }
    if(out){*out=made;*outSize=at;}
    return 1;
fail:free(made);return 0;
}

typedef struct ZwNetInput {
    char name[ZWR_NAME];
    uint8_t digest[32];
    const uint8_t *recipe[5];
    uint32_t recipeSize[5];
    int enabled, slot, duplicate;
} ZwNetInput;

typedef struct ZwNetLibrary {
    ZwNetInput fighter[ZWR_MAX_WARRIORS];
    unsigned count;
} ZwNetLibrary;

typedef struct ZwNetPlan {
    ZwNetLibrary library[8];
    int owner;
    uint8_t files[ZWR_MAX_FILES][32];
    unsigned fileCount;
} ZwNetPlan;

static int zwn_digest_order(const void *a,const void *b) {
    return memcmp(a,b,32);
}

static void zwn_finish_input(ZwNetPlan *plan,ZwNetInput *input) {
    /* The exporter can enumerate paint files in a different order on each PC. */
    qsort(plan->files,plan->fileCount,sizeof(plan->files[0]),zwn_digest_order);
    crypto_blake2b(input->digest,sizeof(input->digest),(const uint8_t *)plan->files,
                  plan->fileCount*sizeof(plan->files[0]));
    plan->fileCount=0;
}

static int zwn_collect(void *context,unsigned index,const char *name,int enabled,const char *path,
                       const uint8_t *bytes,uint32_t size) {
    ZwNetPlan *plan=context;
    ZwNetLibrary *library=&plan->library[plan->owner];
    ZwNetInput *input=&library->fighter[index];
    crypto_blake2b_ctx hash;
    if(index==library->count) {
        if(index)zwn_finish_input(plan,&library->fighter[index-1]);
        snprintf(input->name,sizeof(input->name),"%s",name);
        input->enabled=enabled;
        library->count++;
    }
    crypto_blake2b_init(&hash,32);
    crypto_blake2b_update(&hash,(const uint8_t *)path,strlen(path)+1);
    if(ZwRecipe_Path(path)==1) {
        unsigned costume=path[0]=='c' ? (unsigned)(path[7]-'0') : 0;
        uint32_t start=0,i;
        input->recipe[costume]=bytes;
        input->recipeSize[costume]=size;
        for(i=0;i+1<size;i++) {
            if(bytes[i]=='\r' && bytes[i+1]=='\n') {
                crypto_blake2b_update(&hash,bytes+start,i-start);
                start=i+1;
            }
        }
        crypto_blake2b_update(&hash,bytes+start,size-start);
    } else {
        crypto_blake2b_update(&hash,bytes,size);
    }
    crypto_blake2b_final(&hash,plan->files[plan->fileCount++]);
    return 1;
}

static int zwn_find(const ZwNetLibrary *library,const char *name) {
    unsigned i;
    for(i=0;i<library->count;i++) {
        if(!strcmp(library->fighter[i].name,name))return (int)i;
    }
    return -1;
}

typedef struct ZwNetCompare {
    const ZwNetLibrary *left,*right;
    unsigned count;
    unsigned queue[ZWR_MAX_WARRIORS];
    int paired[ZWR_MAX_WARRIORS];
} ZwNetCompare;

static const char *zwn_compare_ref(void *context,const char *name) {
    ZwNetCompare *compare=context;
    int left=zwn_find(compare->left,name),right=zwn_find(compare->right,name);
    if(left<0 || right<0)return NULL;
    if(compare->left==compare->right)return name;
    if(compare->paired[left]<0) {
        compare->paired[left]=right;
        compare->queue[compare->count++]=(unsigned)left;
    }
    return compare->paired[left]==right ? name : NULL;
}

/* The files can match while a named donor or form refers to a different
   creation on the other PC. Walk the referenced pairs, including cycles. */
static int zwn_equal(const ZwNetLibrary *left,unsigned first,const ZwNetLibrary *right,unsigned second) {
    ZwNetCompare compare;
    unsigned i,j;
    if(memcmp(left->fighter[first].digest,right->fighter[second].digest,32))return 0;
    compare.left=left;
    compare.right=right;
    compare.count=1;
    for(i=0;i<left->count;i++)compare.paired[i]=-1;
    compare.paired[first]=(int)second;
    compare.queue[0]=first;
    for(i=0;i<compare.count;i++) {
        unsigned at=compare.queue[i];
        const ZwNetInput *a=&left->fighter[at];
        const ZwNetInput *b=&right->fighter[compare.paired[at]];
        if(memcmp(a->digest,b->digest,32))return 0;
        for(j=0;j<5;j++) {
            if(a->recipe[j] && !zwn_text(zwn_compare_ref,&compare,a->recipe[j],a->recipeSize[j],NULL,NULL,sZnBalance))return 0;
        }
    }
    return 1;
}

static const char *zwn_cache_reference(void *context,const char *name) {
    *(int *)context=1;
    return name;
}

/* An independent recipe can keep its generated files across opponents.
   Linked recipes still use the full catalog because aliases depend on it. */
static int zwn_independent(const ZwNetInput *input) {
    int linked=0;
    for(int i=0;i<5;i++){
        if(input->recipe[i] &&
           !zwn_text(zwn_cache_reference,&linked,input->recipe[i],input->recipeSize[i],NULL,NULL,sZnBalance)) return 0;
    }
    return !linked;
}

static int zwn_assign_slots(ZwNetPlan *plan,int peers,int limit,const char *tag) {
    extern int Port_NetZwOwnerRoster(void);
    const ZwNetLibrary *owners[MAX_MODS];
    unsigned positions[MAX_MODS];
    int peer;
    for(peer=0;peer<peers;peer++) {
        ZwNetLibrary *library=&plan->library[peer];
        unsigned i;
        for(i=0;i<library->count;i++) {
            ZwNetInput *input=&library->fighter[i];
            int slot;
            for(slot=0;slot<sZnCount;slot++) {
                if(zwn_equal(library,i,owners[slot],positions[slot]))break;
            }
            input->slot=slot;
            input->duplicate=slot<sZnCount;
            if(input->duplicate) {
                sZnEntry[slot].enabled|=input->enabled;
                if(input->enabled)sZnEntry[slot].owners|=1u<<peer;
                continue;
            }
            if(sZnCount>=limit)return 0;
            owners[slot]=library;
            positions[slot]=i;
            if(Port_NetZwOwnerRoster() && zwn_independent(input)){
                char digest[25];
                for(int byte=0;byte<12;byte++) snprintf(digest+2*byte,3,"%02x",input->digest[byte]);
                snprintf(sZnEntry[slot].name,sizeof(sZnEntry[slot].name),".zwnet-s%d-%s",sZnBalance,digest);
            } else {
                snprintf(sZnEntry[slot].name,sizeof(sZnEntry[slot].name),".zwnet-%s-%03d",tag,slot);
            }
            snprintf(sZnEntry[slot].label,sizeof(sZnEntry[slot].label),"%s",input->name);
            sZnEntry[slot].enabled=input->enabled;
            sZnEntry[slot].owners=input->enabled ? 1u<<peer : 0;
            sZnEntry[slot].built=0;
            sZnCount++;
        }
    }
    return 1;
}

static const char *zwn_alias(void *context,const char *name) {
    const ZwNetLibrary *library=context;
    int index=zwn_find(library,name);
    return index<0 ? NULL : sZnEntry[library->fighter[index].slot].name;
}
static int zwn_write_same(const char *path,const uint8_t *bytes,uint32_t size){
    FILE *fp=fopen(path,"rb");uint32_t at=0;int same=fp!=NULL;
    if(fp){
        uint8_t block[4096];size_t n;
        while((n=fread(block,1,sizeof(block),fp))>0){
            if(n>size-at || memcmp(block,bytes+at,n)){same=0;break;}at+=(uint32_t)n;
        }
        if(at!=size || ferror(fp))same=0;fclose(fp);
    }
    if(same)return 1;
    fp=fopen(path,"wb");if(!fp)return 0;
    same=fwrite(bytes,1,size,fp)==size && !ferror(fp);if(fclose(fp))same=0;return same;
}
static int zwn_stage(void *context,unsigned index,const char *name,int enabled,const char *relative,const uint8_t *bytes,uint32_t size){
    const ZwNetLibrary *library=context;
    const ZwNetInput *input=&library->fighter[index];
    const char *alias=sZnEntry[input->slot].name;char path[800],parent[800],*slash;uint8_t *text=NULL;int ok;
    (void)name;(void)enabled;
    if(input->duplicate)return 1;
    snprintf(path,sizeof(path),"%s/mods/%s/%s",mods_root(),alias,relative);
    snprintf(parent,sizeof(parent),"%s",path);slash=strrchr(parent,'/');if(!slash)return 0;*slash=0;make_dir(parent);
    if(ZwRecipe_Path(relative)==1){if(!zwn_text(zwn_alias,(void *)library,bytes,size,&text,&size,sZnBalance))return 0;bytes=text;}
    ok=zwn_write_same(path,bytes,size);free(text);return ok;
}
int PortZw_NetPrepare(const uint8_t *const *bundles,const uint32_t *sizes,int peers,char *why,size_t cap){
    crypto_blake2b_ctx hashState;uint8_t digest[32];char tag[17];int i,k,kept=0;
    ZwNetPlan *plan;
    if(sZnActive || sZnPending || !bundles || !sizes || peers<1 || peers>8)return 0;
    ensure();sZnCount=0;
    for(i=0;i<sModCount;i++)kept+=!sMod[i].warrior;
    plan=calloc(1,sizeof(*plan));
    if(!plan)return 0;
    crypto_blake2b_init(&hashState,32);
    /* A different slot order must never reuse the older staged directories. */
    crypto_blake2b_update(&hashState,(const uint8_t *)"unique-roster4",14);
    {uint8_t policy=(uint8_t)sZnBalance;crypto_blake2b_update(&hashState,&policy,1);}
    for(i=0;i<peers;i++){
        unsigned count;
        uint8_t length[4];ZwRecipe_Put(length,sizes[i]);crypto_blake2b_update(&hashState,length,4);
        plan->owner=i;
        if(!ZwRecipe_Read(bundles[i],sizes[i],zwn_collect,plan,why,cap))goto plan_failed;
        count=plan->library[i].count;
        if(count)zwn_finish_input(plan,&plan->library[i].fighter[count-1]);
        crypto_blake2b_update(&hashState,bundles[i],sizes[i]);
    }
    crypto_blake2b_final(&hashState,digest);
    for(k=0;k<8;k++)snprintf(tag+k*2,3,"%02x",digest[k]);tag[16]=0;
    if(!zwn_assign_slots(plan,peers,MAX_MODS-kept,tag)){
        if(why && cap)snprintf(why,cap,"The combined lobby roster exceeds the engine's mod slots.");
        goto plan_failed;
    }
    for(i=0;i<peers;i++){
        if(!ZwRecipe_Read(bundles[i],sizes[i],zwn_stage,&plan->library[i],why,cap))goto plan_failed;
    }
    free(plan);
    /* Keep the tiny recipe catalog on disk for spectators arriving after the
       match started; don't retain an extra full transfer in gameplay RAM. */
    if(peers==2){
        uint8_t header[20];FILE *fp;int ok;
        ZwRecipe_Put(header,0x3143575Au);ZwRecipe_Put(header+4,3);ZwRecipe_Put(header+16,(uint32_t)sZnBalance);ZwRecipe_Put(header+8,sizes[0]);ZwRecipe_Put(header+12,sizes[1]);
        snprintf(sZnCatalogPath,sizeof(sZnCatalogPath),"%s/mods/.zwnet-%s.catalog",mods_root(),tag);
        fp=fopen(sZnCatalogPath,"wb");if(!fp)return 0;
        ok=fwrite(header,1,20,fp)==20 && fwrite(bundles[0],1,sizes[0],fp)==sizes[0] && fwrite(bundles[1],1,sizes[1],fp)==sizes[1];
        if(fclose(fp))ok=0;if(!ok)return 0;
    }
    /* No editor is open during lobby preparation. Its donor IDs must not keep
       names from an earlier room, or a later room can exhaust this table. */
    sModRefN=0;memset(sModRefRead,0,sizeof(sModRefRead));
    free(sLookMdl);free(sLookTex);sLookMdl=sLookTex=NULL;
    sZnMade=calloc((size_t)(sZnCount?sZnCount:1),sizeof(Mod));if(!sZnMade)return 0;
    sZnPending=1;return 1;
plan_failed:
    free(plan);
    sZnCount=0;
    return 0;
}
/* Build native-disc recipes first, then donors that refer to their completed
   session copies. A cycle is reported rather than substituted with another fighter. */
static int zwn_dependencies_ready(int i){
    char path[800],line[256],name[64];FILE *fp;int k,c;
    for(c=0;c<=4;c++){
    if(c)snprintf(path,sizeof(path),"%s/mods/%s/costume%d/warrior.txt",mods_root(),sZnEntry[i].name,c);
    else snprintf(path,sizeof(path),"%s/mods/%s/warrior.txt",mods_root(),sZnEntry[i].name);
    fp=fopen(path,"r");if(!fp){if(!c)return -1;continue;}
    while(fgets(line,sizeof(line),fp)){
        char *p;
        line[strcspn(line,"\r\n")]=0;
        p=strchr(line,'=');
        if(!p || line[0]=='#' || !strncmp(line,"name=",5) || !strncmp(line,"title=",6) ||
           !strncmp(line,"form",4) || !strncmp(line,"fusion",6))continue;
        p=strstr(p+1,"mod/");
        if(!p)continue;
        if(!zwn_donor_name(p,name)){fclose(fp);return -1;}
        for(k=0;k<sZnCount;k++)if(!strcmp(name,sZnEntry[k].name) && sZnEntry[k].built!=1){
            fclose(fp);return sZnEntry[k].built;
        }
    }
    fclose(fp);}
    return 1;
}
int PortZw_NetRemaining(void){int i,n=0;for(i=0;sZnPending && i<sZnCount;i++)n+=!sZnEntry[i].built;return n;}
int PortZw_NetActive(void){return sZnActive;}
int PortZw_NetSkinOwned(int skin,int peer){
    const Mod *mod=skin_mod(skin);
    if(!sZnActive || !mod || !mod->warrior || peer<0 || peer>=8)return 0;
    const int entry=mod->rank-100000;
    return entry>=0 && entry<sZnCount && (sZnEntry[entry].owners & (1u<<peer));
}
int PortZw_NetBusy(void){return sZnActive || sZnPending;}
int PortZw_NetCatalog(uint8_t **out,uint32_t *size){
    FILE *fp;long n;uint8_t *p;*out=NULL;*size=0;
    if(!sZnActive || !sZnCatalogPath[0] || !(fp=fopen(sZnCatalogPath,"rb")))return 0;
    if(fseek(fp,0,SEEK_END) || (n=ftell(fp))<16 || n>ZWR_MAX_BYTES || fseek(fp,0,SEEK_SET)){fclose(fp);return 0;}
    p=malloc((size_t)n);if(!p){fclose(fp);return 0;}
    if(fread(p,1,(size_t)n,fp)!=(size_t)n){free(p);fclose(fp);return 0;}
    fclose(fp);*out=p;*size=(uint32_t)n;return 1;
}
static int zwn_render(Mod *m){
    char path[800];long len;uint8_t *rgba,*idx,*pal;int k,ok=0;
    static const int tries[4]={83,56,36,20};
    /* The session folder's name includes the full input catalog and balance.
       Reuse a previously validated portrait instead of quantizing it again. */
    snprintf(path,sizeof(path),"%s/portrait_custom.bin",m->dir);
    len=file_size(path);
    if(m->artSet && !m->problem && len>0 && len<=ART_PACK_MAX)return 1;
    snprintf(path,sizeof(path),"%s/render.rgba",m->dir);rgba=read_all(path,&len);
    if(!rgba)return 1;
    if(len!=ART_W*ART_H*4){free(rgba);return 0;}
    idx=malloc(ART_W*ART_H);pal=malloc(1024);if(!idx || !pal){free(rgba);free(idx);free(pal);return 0;}
    for(k=0;k<4 && !ok;k++){
        uint8_t *raw,*packed;uint32_t n,pn;
        art_quantize(rgba,idx,pal,tries[k],3);raw=art_file(m,idx,pal,&n);if(!raw)break;
        packed=bpe_pack(raw,n,&pn);free(raw);if(!packed)break;
        if(pn<=ART_PACK_MAX){snprintf(path,sizeof(path),"%s/portrait_custom.bin",m->dir);ok=zwn_write_same(path,packed,pn);}
        free(packed);
    }
    free(rgba);free(idx);free(pal);
    if(ok){m->artSet=1;m->art[2]=m->art[3]=100;write_settings(m);}
    return ok;
}
static void zwn_skip(int index, const char *reason) {
    fprintf(stderr, "bt3: warriors net: skipping %s: %s\n", sZnEntry[index].label, reason);
    sZnEntry[index].built = -1;
}

int PortZw_NetBuildStep(char *why,size_t cap){
    int i,k,waiting=-1;
    if(sZnActive)return 1;
    if(!sZnPending){
        if(why && cap)snprintf(why,cap,"There is no prepared character catalog.");
        return -1;
    }
    for(i=0;i<sZnCount;i++)if(!sZnEntry[i].built){
        char dir[800],error[840],marker[840],reason[160];
        FILE *fp;
        int ready=zwn_dependencies_ready(i);
        if(ready==0){waiting=i;continue;}
        if(ready<0){zwn_skip(i,"a required character donor is unavailable");return 0;}
        snprintf(dir,sizeof(dir),"%s/mods/%s",mods_root(),sZnEntry[i].name);
        snprintf(error,sizeof(error),"%s/warrior_error.txt",dir);
        snprintf(marker,sizeof(marker),"%s/.warrior_built",dir);
        warrior_build(dir,sZnEntry[i].name);
        if((fp=fopen(error,"r"))!=NULL){
            reason[0]=0;
            if(fgets(reason,sizeof(reason),fp)) reason[strcspn(reason,"\r\n")]=0;
            fclose(fp);
            zwn_skip(i,reason[0]?reason:"the model could not be rebuilt");
            return 0;
        }
        if(!warrior_cache_current(dir,marker,warrior_recipe_stamp(dir)) ||
           !load_mod(&sZnMade[i],dir,sZnEntry[i].name)){
            zwn_skip(i,"the reconstructed model files are incomplete");
            return 0;
        }
        read_settings(&sZnMade[i]);sZnMade[i].problem=check_files(&sZnMade[i]);
        if(sZnMade[i].problem && sZnMade[i].problem!=PROBLEM_PORTRAIT){
            zwn_skip(i,"the reconstructed game files are invalid");
            return 0;
        }
        if(!zwn_render(&sZnMade[i]))fprintf(stderr,"bt3: warriors net: using the base portrait for %s\n",sZnEntry[i].name);
        sZnMade[i].warrior=1;sZnMade[i].on=sZnEntry[i].enabled;sZnEntry[i].built=1;return 0;
    }
    if(waiting>=0){
        zwn_skip(waiting,"the character depends on an unresolved model");
        return 0;
    }
    /* Publish all valid entries together. The peers compare the final roster hash before GO. */
    for(i=0,k=0;i<sModCount;i++){
        free(sMod[i].chipData);sMod[i].chipData=NULL;
        if(!sMod[i].warrior)sMod[k++]=sMod[i];
    }
    sModCount=k;
    for(i=0;i<sZnCount;i++)if(sZnEntry[i].built==1){sZnMade[i].rank=100000+i;sMod[sModCount++]=sZnMade[i];}
    fprintf(stderr,"bt3: warriors net: roster ready, %d of %d shared characters, balance %s\n",
            sModCount-k,sZnCount,sZnBalance?"on":"off");
    free(sZnMade);sZnMade=NULL;sPreview=NULL;rebuild();
    sZnPending=0;sZnActive=1;return 1;
}
void PortZw_NetRestore(void){
    free(sZnMade);sZnMade=NULL;
    sZnPending=0;
    if(sZnActive){sZnActive=0;Port_ModRescan();}
    sZnPending=0;sZnCount=0;
}
