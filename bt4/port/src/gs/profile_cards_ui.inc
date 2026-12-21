static const char *profile_label(const char *en, const char *es, const char *pt) {
    const int language = Port_GameProfileLanguage();
    return language == 0 ? es : language == 2 ? pt : en;
}

struct ProfileCountry { const char *code, *en, *es, *pt; };
static const ProfileCountry profileCountries[] = {
#include "profile_countries.inc"
};

static int profile_country_index(const char *code) {
    if (!*code) return -1;
    for (int i=0;i<IM_ARRAYSIZE(profileCountries);++i)
        if (!strcmp(profileCountries[i].code,code)) return i;
    return -1;
}

static const char *profile_country_name(int index) {
    if (index<0) return profile_label("No flag","Sin bandera","Sem bandeira");
    const auto &country=profileCountries[index];
    return profile_label(country.en,country.es,country.pt);
}

static bool profile_country_flag(ImDrawList *dl,int index,ImVec2 p,float width) {
    if (index<0 || index>=IM_ARRAYSIZE(profileCountries)) return false;
    static SDL_GPUTexture *texture=nullptr;
    static bool triedLoad=false;
    constexpr int columns=16, rows=(IM_ARRAYSIZE(profileCountries)+columns-1)/columns;
    if (!triedLoad) {
        triedLoad=true;
        SDL_Surface *source=SDL_LoadPNG("tbo/ui/profile_flags.png");
        if (source) {
            SDL_Surface *rgba=SDL_ConvertSurface(source,SDL_PIXELFORMAT_RGBA32);
            if (rgba && rgba->w==columns*80 && rgba->h==rows*60) {
                const size_t rowBytes=size_t(rgba->w)*4;
                auto *pixels=static_cast<uint8_t *>(malloc(rowBytes*rgba->h));
                if (pixels) {
                    for (int y=0;y<rgba->h;++y)
                        memcpy(pixels+y*rowBytes,static_cast<const uint8_t *>(rgba->pixels)+y*rgba->pitch,rowBytes);
                    // Ui_Texture owns the buffer, independently of the SDL surface.
                    texture=Ui_Texture(pixels,rgba->w,rgba->h);
                }
            }
            if (rgba) SDL_DestroySurface(rgba);
            SDL_DestroySurface(source);
        }
    }
    const ImVec2 end(p.x+width,p.y+width*0.75f);
    if (texture) {
        const int x=index%columns,y=index/columns;
        dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)texture),p,end,
            ImVec2((x+0.5f/80)/columns,(y+0.5f/60)/rows),
            ImVec2((x+1-0.5f/80)/columns,(y+1-0.5f/60)/rows));
    } else {
        dl->AddRectFilled(p,end,IM_COL32(19,42,58,255),2);
        dl->AddText(ImGui::GetFont(),width*0.48f,ImVec2(p.x+width*0.15f,p.y+width*0.12f),
                    IM_COL32_WHITE,profileCountries[index].code);
    }
    return texture!=nullptr;
}

static void profile_frame(ImDrawList *dl,ImVec2 p,ImVec2 q,float cut,ImU32 fill,ImU32 rim,float stroke=1.0f) {
    const ImVec2 edges[]={
        {p.x+cut,p.y},{q.x-cut,p.y},{q.x,p.y+cut},{q.x,q.y-cut},
        {q.x-cut,q.y},{p.x+cut,q.y},{p.x,q.y-cut},{p.x,p.y+cut}
    };
    dl->AddConvexPolyFilled(edges,8,fill);
    dl->AddPolyline(edges,8,rim,ImDrawFlags_Closed,stroke);
}

static void profile_tbo_panel(ImDrawList *dl,ImVec2 p,ImVec2 q,float u) {
    profile_frame(dl,ImVec2(p.x+4*u,p.y+6*u),ImVec2(q.x+4*u,q.y+6*u),15*u,
                  IM_COL32(0,9,16,185),IM_COL32(3,16,24,200),2*u);
    profile_frame(dl,p,q,14*u,IM_COL32(12,43,55,250),IM_COL32(9,23,28,255),4*u);
    profile_frame(dl,ImVec2(p.x+2*u,p.y+2*u),ImVec2(q.x-2*u,q.y-2*u),13*u,
                  IM_COL32(23,64,73,250),IM_COL32(144,204,206,255),1.6f*u);
    profile_frame(dl,ImVec2(p.x+6*u,p.y+6*u),ImVec2(q.x-6*u,q.y-6*u),10*u,
                  IM_COL32(19,52,65,248),IM_COL32(87,137,139,255),u);
    const ImU32 gold=IM_COL32(248,209,109,255);
    for(int i=0;i<2;++i) {
        const float y=i?q.y-9*u:p.y+9*u;
        dl->AddLine(ImVec2(p.x+24*u,y),ImVec2(p.x+56*u,y),gold,1.5f*u);
        dl->AddLine(ImVec2(q.x-56*u,y),ImVec2(q.x-24*u,y),gold,1.5f*u);
    }
}

static void profile_heading(ImDrawList *dl,ImVec2 p,float w,float h,const char *title) {
    const float s=h/44.0f;
    profile_frame(dl,p,ImVec2(p.x+w,p.y+h),10*s,IM_COL32(17,44,56,255),IM_COL32(176,202,183,255),1.3f*s);
    const ImVec2 strip[]={{p.x+8*s,p.y+7*s},{p.x+18*s,p.y+7*s},
                          {p.x+29*s,p.y+h-7*s},{p.x+19*s,p.y+h-7*s}};
    dl->AddConvexPolyFilled(strip,4,IM_COL32(245,161,47,255));
    dl->AddLine(ImVec2(p.x+36*s,p.y+h-3*s),ImVec2(p.x+w-12*s,p.y+h-3*s),IM_COL32(218,172,76,255),1.3f*s);
    const float size=26*s;
    ImFont *font=Ui_FontBold();
    if(!font)font=ImGui::GetFont();
    dl->AddText(font,size,ImVec2(p.x+41*s,p.y+(h-size)*0.5f),IM_COL32(255,234,178,255),title);
}

struct ProfileTexture {
    char id[37]={};
    SDL_GPUTexture *texture=nullptr;
    int used=-1;
    int width=0,height=0,count=0,columns=1,delays[BT4_PROFILE_ANIMATION_FRAMES]={};
    size_t bytes=0;
};

static SDL_GPUTexture *profile_texture_upload(ProfileTexture &asset,uint8_t *pixels){
    const int w=asset.width*asset.columns;
    const int h=asset.height*((asset.count+asset.columns-1)/asset.columns);
    asset.bytes=size_t(w)*h*4;
    return make_strip(pixels,asset.bytes,w,h,1);
}

static const ProfileTexture *profile_texture(const char *id) {
    static ProfileTexture cache[48];
    if (!*id) return nullptr;
    const int now=ImGui::GetFrameCount();
    ProfileTexture *slot=&cache[0];
    for (auto &entry:cache) {
        if (entry.texture&&strcmp(entry.id,id)==0) {
            entry.used=now;
            return &entry;
        }
        if (entry.used<slot->used) slot=&entry;
    }
    if (slot->used==now) return nullptr;
    uint8_t *pixels=nullptr;
    ProfileTexture next;
    if (!Port_ProfileMediaRead(id,&pixels,&next.width,&next.height,&next.count,&next.columns,next.delays))return nullptr;
    next.texture=profile_texture_upload(next,pixels);
    if (!next.texture) return nullptr;
    Ui_TextureFree(slot->texture);
    *slot=next;
    SDL_strlcpy(slot->id,id,sizeof(slot->id));
    slot->used=now;
    size_t bytes=0;
    for(const auto &entry:cache)bytes+=entry.bytes;
    while(bytes>160u*1024*1024){
        ProfileTexture *old=nullptr;
        for(auto &entry:cache)
            if(entry.texture&&entry.used!=now&&(!old||entry.used<old->used))old=&entry;
        if(!old)break;
        bytes-=old->bytes;
        Ui_TextureFree(old->texture);
        *old={};
    }
    return slot;
}

static void profile_image_draw(ImDrawList *dl,const ProfileTexture &asset,ImVec2 p,ImVec2 q,float rounding,ImU32 tint) {
    int cycle=0;
    for (int i=0;i<asset.count;i++) cycle+=asset.delays[i];
    int time=cycle?int(SDL_GetTicks()%Uint64(cycle)):0,frame=0;
    while (frame+1<asset.count&&time>=asset.delays[frame]) time-=asset.delays[frame++];
    const int rows=(asset.count+asset.columns-1)/asset.columns;
    const int x=frame%asset.columns,y=frame/asset.columns;
    const float u=0.5f/asset.width,v=0.5f/asset.height;
    dl->AddImageRounded(ImTextureRef((ImTextureID)(intptr_t)asset.texture),p,q,
        ImVec2((x+u)/asset.columns,(y+v)/rows),ImVec2((x+1-u)/asset.columns,(y+1-v)/rows),tint,rounding);
}

static constexpr ImU32 profileBannerColors[] = {
        IM_COL32(94, 47, 37, 255), IM_COL32(27, 58, 92, 255),
        IM_COL32(65, 39, 78, 255), IM_COL32(24, 75, 65, 255),
        IM_COL32(64, 68, 78, 255), IM_COL32(18, 25, 37, 255),
        IM_COL32(33, 93, 104, 255), IM_COL32(100, 67, 25, 255)
};
static constexpr ImU32 profileNameColors[] = {
        IM_COL32(255, 246, 228, 255), IM_COL32(255, 182, 114, 255), IM_COL32(148, 225, 255, 255),
        IM_COL32(201, 246, 151, 255), IM_COL32(241, 182, 255, 255), IM_COL32(255, 233, 152, 255),
        IM_COL32(255, 168, 166, 255), IM_COL32(202, 218, 232, 255)
};
static ImU32 profile_name_ink(const Bt4ProfileCard &card) {
    if(!card.hasNameRgb)return profileNameColors[card.nameColor];
    return IM_COL32((card.nameRgb>>16)&255,(card.nameRgb>>8)&255,card.nameRgb&255,255);
}
static ImU32 profile_banner_ink(const Bt4ProfileCard &card) {
    if(!card.hasBannerRgb)return profileBannerColors[card.background];
    return IM_COL32((card.bannerRgb>>16)&255,(card.bannerRgb>>8)&255,card.bannerRgb&255,255);
}
static bool profile_color_edit(const char *id,ImU32 ink,unsigned &color) {
    const ImVec4 current=ImGui::ColorConvertU32ToFloat4(ink);
    float rgb[]={current.x,current.y,current.z};
    if(!ImGui::ColorEdit3(id,rgb,ImGuiColorEditFlags_DisplayRGB|ImGuiColorEditFlags_Uint8))return false;
    const ImU32 packed=ImGui::ColorConvertFloat4ToU32(ImVec4(rgb[0],rgb[1],rgb[2],1));
    color=((packed&255)<<16)|(packed&0xff00)|((packed>>16)&255);
    return true;
}
static void profile_header_card(ImDrawList *dl,ImVec2 p,float w,float h,const char *name,const Bt4ProfileCard &card,bool dragonBall) {
    const float photo=h*0.92f, radius=h*0.09f;
    const ImVec2 end(p.x+w,p.y+h), face(p.x+h*0.04f,p.y+h*0.04f);
    const ImVec2 faceEnd(face.x+photo,face.y+photo);
    dl->AddRectFilled(ImVec2(p.x+h*0.08f,p.y+h*0.10f),end,IM_COL32(8,18,31,115),radius);
    dl->AddRectFilled(p,ImVec2(end.x-h*0.05f,end.y-h*0.06f),IM_COL32(12,27,43,250),radius);
    const ImVec2 bannerStart(faceEnd.x+h*0.10f,p.y+h*0.12f),bannerEnd(end.x-h*0.12f,end.y-h*0.13f);
    dl->AddRectFilled(bannerStart,bannerEnd,profile_banner_ink(card),radius*0.75f);
    const auto *banner=profile_texture(card.bannerMotion);
    if(!banner)banner=profile_texture(card.banner);
    if(banner)profile_image_draw(dl,*banner,bannerStart,bannerEnd,radius*0.75f,IM_COL32_WHITE);
    dl->AddRectFilled(bannerStart,bannerEnd,IM_COL32(6,13,25,105),radius*0.75f);
    dl->AddRectFilled(face,faceEnd,IM_COL32(27,48,68,255),radius);
    const auto *avatar=profile_texture(card.motion);
    if(!avatar)avatar=profile_texture(card.avatar);
    auto *font=Ui_FontBold();
    if(!font)font=ImGui::GetFont();
    if(avatar)profile_image_draw(dl,*avatar,face,faceEnd,radius,IM_COL32_WHITE);
    else{
        const char initial[]={*name>=32&&*name<127?*name:'?',0};
        const float size=h*0.39f;
        const float width=font->CalcTextSizeA(size,FLT_MAX,0,initial).x;
        dl->AddText(font,size,ImVec2(face.x+(photo-width)/2,face.y+(photo-size)/2),profile_name_ink(card),initial);
    }
    const ImU32 accent=card.premium?IM_COL32(251,215,140,255):IM_COL32(151,216,228,255);
    dl->AddRect(face,faceEnd,accent,radius,0,fmaxf(1,h*0.014f));
    const ImVec2 textStart(bannerStart.x+h*0.12f,bannerStart.y),textEnd(bannerEnd.x-h*0.1f,bannerEnd.y);
    const float size=h*0.34f, y=(textStart.y+textEnd.y-size)*0.5f;
    const char *endName=nullptr;
    const int country=profile_country_index(card.country);
    const float countryWidth=h*0.34f;
    const float reserved=(card.decoration?h*0.20f:0)+(dragonBall?h*0.37f:0);
    if (country>=0) profile_country_flag(dl,country,
        ImVec2(textEnd.x-reserved-countryWidth,(bannerStart.y+bannerEnd.y-countryWidth*0.75f)*0.5f),countryWidth);
    font->CalcTextSizeA(size,fmaxf(0,textEnd.x-textStart.x-reserved-(country>=0?countryWidth+h*0.09f:0)),0,name,nullptr,&endName);
    if(endName&&endName>name){
        dl->AddText(font,size,ImVec2(textStart.x,y+1),IM_COL32(0,0,0,220),name,endName);
        dl->AddText(font,size,ImVec2(textStart.x,y),profile_name_ink(card),name,endName);
    }
    if(card.decoration){
        const ImVec2 center(textEnd.x-h*0.10f,(bannerStart.y+bannerEnd.y)/2);
        const float r=h*0.07f;
        dl->AddQuadFilled(ImVec2(center.x,center.y-r),ImVec2(center.x+r,center.y),
                         ImVec2(center.x,center.y+r),ImVec2(center.x-r,center.y),accent);
    }
    if(dragonBall){
        const ImVec2 center(textEnd.x-h*(card.decoration?0.43f:0.15f),(bannerStart.y+bannerEnd.y)/2);
        dl->AddCircleFilled(center,h*0.135f,IM_COL32(255,170,38,255));
        dl->AddCircleFilled(ImVec2(center.x-h*0.034f,center.y-h*0.047f),h*0.036f,IM_COL32(255,228,151,255));
        dl->AddCircleFilled(ImVec2(center.x+h*0.024f,center.y+h*0.017f),h*0.041f,IM_COL32(176,55,24,255),5);
    }
}
static void profile_card_draw(ImDrawList *dl, ImVec2 p, float w, float h, const char *name, const Bt4ProfileCard &card,
                              float nameScale=0.48f) {
    const ImU32 ink = profile_name_ink(card);
    const ImVec2 bottom(p.x + w, p.y + h);
    const float cut=h*0.17f;
    profile_frame(dl,p,bottom,cut,IM_COL32(9,32,40,255),IM_COL32(4,17,24,255),h*0.06f);
    const ImVec2 inner(p.x+h*0.05f,p.y+h*0.05f),end(bottom.x-h*0.05f,bottom.y-h*0.05f);
    profile_frame(dl,inner,end,cut*0.78f,profile_banner_ink(card),IM_COL32(163,217,217,230),h*0.023f);
    const auto *banner=profile_texture(card.bannerMotion);
    if(!banner)banner=profile_texture(card.banner);
    if (banner)
        profile_image_draw(dl,*banner,inner,end,cut*0.90f,IM_COL32(151,157,157,180));
    dl->AddLine(ImVec2(p.x+cut,p.y+h*0.09f),ImVec2(bottom.x-cut,p.y+h*0.09f),IM_COL32(217,249,239,148),h*0.018f);

    const ImVec2 portrait(p.x + h * 0.56f, p.y + h * 0.50f);
    const float r=h*0.35f;
    profile_frame(dl,ImVec2(portrait.x-r-h*0.04f,portrait.y-r-h*0.04f),
                  ImVec2(portrait.x+r+h*0.04f,portrait.y+r+h*0.04f),h*0.12f,
                  IM_COL32(11,34,49,255),card.premium?IM_COL32(250,206,119,255):IM_COL32(149,212,220,240),h*0.024f);
    const auto *photo=profile_texture(card.motion);
    if (!photo) photo=profile_texture(card.avatar);
    if (photo) {
        profile_image_draw(dl,*photo,ImVec2(portrait.x-r,portrait.y-r),ImVec2(portrait.x+r,portrait.y+r),h*0.10f,IM_COL32_WHITE);
    } else {
        dl->AddCircleFilled(portrait, h * 0.25f, IM_COL32(255, 238, 214, 36));
        dl->AddCircleFilled(ImVec2(portrait.x, portrait.y - h * 0.06f), h * 0.068f, ink);
        dl->AddRectFilled(ImVec2(portrait.x - h * 0.12f, portrait.y + h * 0.025f),
            ImVec2(portrait.x + h * 0.12f, portrait.y + h * 0.13f), ink, h * 0.05f);
    }

    const float textSize = h * nameScale;
    const ImVec2 clipFrom(p.x + h * 1.05f, p.y);
    const ImVec2 clipTo(bottom.x - h * (card.decoration ? 0.56f : 0.16f), bottom.y);
    if (clipTo.x > clipFrom.x) {
        dl->PushClipRect(clipFrom, clipTo, true);
        const float ty=p.y+(h-textSize)*0.5f;
        dl->AddText(ImGui::GetFont(),textSize,ImVec2(clipFrom.x+1.0f,ty+1.5f),IM_COL32(1,14,22,245),name);
        dl->AddText(ImGui::GetFont(),textSize,ImVec2(clipFrom.x,ty),ink,name);
        dl->PopClipRect();
    }
    if (card.decoration) {
        const ImVec2 center(bottom.x - h * 0.30f, p.y + h * 0.50f);
        const float radius = h * 0.15f;
        const ImU32 gold = IM_COL32(255, 202, 130, 255);
        if (card.decoration == 1)
            dl->AddQuadFilled(ImVec2(center.x, center.y - radius), ImVec2(center.x + radius, center.y),
                ImVec2(center.x, center.y + radius), ImVec2(center.x - radius, center.y), gold);
        else if (card.decoration == 2) {
            dl->AddCircle(center, radius, gold, 0, h * 0.035f);
            dl->AddCircleFilled(center, radius * 0.42f, gold);
        } else if(card.decoration==3)
            dl->AddTriangleFilled(ImVec2(center.x, center.y - radius), ImVec2(center.x + radius, center.y + radius),
                ImVec2(center.x - radius, center.y + radius), gold);
        else if(card.decoration==4) {
            dl->AddRectFilled(ImVec2(center.x-radius,center.y-radius*0.6f),ImVec2(center.x+radius,center.y+radius*0.6f),gold,radius*0.5f);
            dl->AddLine(ImVec2(center.x,center.y-radius*0.55f),ImVec2(center.x,center.y+radius*0.55f),IM_COL32(74,53,26,255),h*0.027f);
        } else if(card.decoration==5) {
            ImVec2 star[10];
            for(int i=0;i<10;++i){
                const float angle=0.62831853f*i-1.5707963f,r=i&1?radius*0.47f:radius;
                star[i]=ImVec2(center.x+cosf(angle)*r,center.y+sinf(angle)*r);
            }
            for(int i=0;i<10;++i)dl->AddTriangleFilled(center,star[i],star[(i+1)%10],gold);
        } else {
            dl->AddCircleFilled(center,radius,gold);
            dl->AddLine(ImVec2(center.x-radius*0.5f,center.y),ImVec2(center.x+radius*0.5f,center.y),IM_COL32(74,53,26,255),h*0.032f);
        }
    }
}

static void profile_card_player(ImDrawList *dl, ImVec2 p, float w, float h, const char *name) {
    Bt4ProfileCard card={};
    Port_ProfileCardForPlayer(name, &card);
    profile_card_draw(dl, p, w, h, name, card);
}

#include "bt4_rank_art.h"

static void profile_rank_badge(ImDrawList *dl, ImVec2 pos, float width, float height, int tier) {
    static SDL_GPUTexture *texture=nullptr;
    static bool attempted=false;
    if (!attempted) {
        attempted=true;
        SDL_Surface *source=SDL_LoadPNG("tbo/ui/ranked_cards.png");
        if (source) {
            SDL_Surface *surface=SDL_ConvertSurface(source,SDL_PIXELFORMAT_RGBA32);
            SDL_DestroySurface(source);
            constexpr int w=BT4_RANK_ART_COLUMNS*BT4_RANK_ART_WIDTH;
            constexpr int h=BT4_RANK_ART_ROWS*BT4_RANK_ART_HEIGHT;
            if (surface && surface->w==w && surface->h==h) {
                auto *pixels=static_cast<uint8_t *>(malloc(w*h*4));
                if (pixels) {
                    for (int y=0;y<h;++y)
                        memcpy(pixels+y*w*4,static_cast<const uint8_t *>(surface->pixels)+y*surface->pitch,w*4);
                    texture=Ui_Texture(pixels,w,h);
                }
            }
            if (surface) SDL_DestroySurface(surface);
        }
    }
    if (!texture) return;
    const float frame=(float)Bt4RankArt_Frame(tier,(unsigned)SDL_GetTicks());
    dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)texture),pos,ImVec2(pos.x+width,pos.y+height),
                 ImVec2(frame/BT4_RANK_ART_COLUMNS,(float)tier/BT4_RANK_ART_ROWS),
                 ImVec2((frame+1)/BT4_RANK_ART_COLUMNS,(float)(tier+1)/BT4_RANK_ART_ROWS));
}

static void profile_combat_card(ImDrawList *dl, float anchor, float y, float width, float h,
                                const char *name, const Bt4ProfileCard &card, bool mirror, int ping,
                                bool showLatency=true) {
    const float badgeWidth=showLatency?h*2.12f:0.0f;
    if (width < h*2.7f+badgeWidth)
        return;

    ImFont *font=Ui_FontBold();
    if (!font) font=ImGui::GetFont();
    const float x=mirror?anchor-width:anchor;
    const float right=x+width,cy=y+h*0.50f;
    const float avatarSize=h*0.90f;
    const float avatarCenter=mirror?right-h*0.54f:x+h*0.54f;
    const float bandLeft=mirror?x+h*0.13f:x+h*0.71f;
    const float bandRight=mirror?right-h*0.71f:right-h*0.13f;
    const ImU32 silver=IM_COL32(214,230,229,255),gold=IM_COL32(255,203,110,255);
    const ImU32 rim=card.premium?gold:silver;

    // A low rail echoes the health gauge. Both badges use the same placement and width.
    dl->AddRectFilled(ImVec2(bandLeft,y+h*0.22f),ImVec2(bandRight,y+h*0.87f),
                      IM_COL32(11,22,34,225),h*0.13f);
    dl->AddRectFilledMultiColor(ImVec2(bandLeft+h*0.11f,y+h*0.28f),ImVec2(bandRight-h*0.11f,y+h*0.76f),
                      IM_COL32(43,66,81,240),IM_COL32(43,66,81,240),
                      IM_COL32(17,28,43,240),IM_COL32(17,28,43,240));
    const ImVec2 ribbonStart(bandLeft+h*0.15f,y+h*0.77f),ribbonEnd(bandRight-h*0.15f,y+h*0.86f);
    dl->AddRectFilled(ribbonStart,ribbonEnd,profile_banner_ink(card));
    const auto *banner=profile_texture(card.bannerMotion);
    if (!banner) banner=profile_texture(card.banner);
    if (banner) {
        profile_image_draw(dl,*banner,ImVec2(ribbonStart.x,y+h*0.31f),ribbonEnd,
                           h*0.05f,IM_COL32(113,136,148,105));
    }
    dl->AddLine(ImVec2(ribbonStart.x,y+h*0.22f),ImVec2(ribbonEnd.x,y+h*0.22f),
                IM_COL32(202,228,231,115),h*0.029f);

    const ImVec2 avatar(avatarCenter,cy);
    dl->AddCircleFilled(avatar,avatarSize*0.56f,IM_COL32(9,16,26,255));
    dl->AddCircle(avatar,avatarSize*0.50f,rim,0,h*0.048f);
    const float radius=avatarSize*0.405f;
    const auto *photo=profile_texture(card.motion);
    if (!photo) photo=profile_texture(card.avatar);
    if (photo) {
        profile_image_draw(dl,*photo,ImVec2(avatar.x-radius,cy-radius),
                           ImVec2(avatar.x+radius,cy+radius),radius,IM_COL32_WHITE);
    } else {
        dl->AddCircleFilled(avatar,radius,profile_banner_ink(card));
        dl->AddCircleFilled(ImVec2(avatar.x,cy-h*0.08f),h*0.09f,silver);
        dl->AddRectFilled(ImVec2(avatar.x-h*0.15f,cy+h*0.043f),
                          ImVec2(avatar.x+h*0.15f,cy+h*0.18f),silver,h*0.06f);
    }
    if (card.decoration) {
        const float notch=mirror?avatar.x+radius*0.8f:avatar.x-radius*0.8f;
        const float bottom=cy+radius*0.84f,mark=h*0.095f;
        dl->AddQuadFilled(ImVec2(notch,bottom-mark),ImVec2(notch+mark,bottom),
                          ImVec2(notch,bottom+mark),ImVec2(notch-mark,bottom),gold);
    }

    const float badgeLeft=mirror?x+h*0.10f:right-h*0.10f-badgeWidth;
    const float nameLeft=mirror?x+(showLatency?h*0.25f+badgeWidth:h*0.25f):x+h*1.16f;
    const float nameRight=mirror?right-h*1.16f:right-(showLatency?h*0.25f+badgeWidth:h*0.25f);
    const float nameSize=h*0.56f;
    const char *nameEnd=nullptr;
    const ImVec2 nameExtent=font->CalcTextSizeA(nameSize,nameRight-nameLeft,0,name,nullptr,&nameEnd);
    if (nameEnd && nameEnd>name) {
        const float nameX=mirror?nameRight-nameExtent.x:nameLeft;
        const float nameY=cy-nameSize*0.45f;
        dl->PushClipRect(ImVec2(nameLeft,y),ImVec2(nameRight,y+h),true);
        dl->AddText(font,nameSize,ImVec2(nameX,nameY+h*0.045f),IM_COL32(2,10,22,240),name,nameEnd);
        dl->AddText(font,nameSize,ImVec2(nameX,nameY),profile_name_ink(card),name,nameEnd);
        dl->PopClipRect();
    }
    if (!showLatency)
        return;

    char latency[16];
    if (ping>=0) SDL_snprintf(latency,sizeof(latency),"%d ms",ping);
    else SDL_strlcpy(latency,"-- ms",sizeof(latency));
    const ImVec2 badgeMin(badgeLeft,y+h*0.24f),badgeMax(badgeLeft+badgeWidth,y+h*0.79f);
    dl->AddRectFilled(badgeMin,badgeMax,IM_COL32(12,27,41,254),h*0.11f);
    dl->AddRect(badgeMin,badgeMax,IM_COL32(165,207,221,224),h*0.11f,0,fmaxf(1,h*0.03f));
    const ImU32 tone=ping<0?IM_COL32(151,167,183,255):ping<85?IM_COL32(117,235,160,255):
                     ping<150?IM_COL32(255,213,127,255):IM_COL32(255,142,142,255);
    const float dotX=badgeLeft+h*0.23f,dotY=(badgeMin.y+badgeMax.y)*0.5f;
    dl->AddCircleFilled(ImVec2(dotX,dotY),h*0.065f,tone,10);
    const float pingSize=h*0.43f;
    const float available=badgeWidth-h*0.47f;
    const float measured=font->CalcTextSizeA(pingSize,FLT_MAX,0,latency).x;
    const float fit=measured>available?pingSize*available/measured:pingSize;
    dl->AddText(font,fit,ImVec2(badgeLeft+h*0.38f+(available-fminf(measured,available))*0.5f,dotY-fit*0.50f),
                IM_COL32(239,251,255,255),latency);
}

static void profile_duel_cards_draw(float x,float y,float w,float h,float narrow,bool centered,bool team,bool modernHud,
                                    const char *left,const char *right,int leftPing,int rightPing,bool latency,bool preview=false) {
    const float sx=w/512.0f,sy=h/448.0f;
    const float in=centered?256.0f+(106.0f-256.0f)*narrow:106.0f*narrow;
    const float width=fminf(111.0f*sx,fmaxf(0.0f,(249.0f-in)*sx));
    const float row=team?(modernHud?94.0f:76.0f):(modernHud?60.0f:57.0f);
    const float cardY=y+row*sy;
    ImDrawList *dl=ImGui::GetBackgroundDrawList();
    const bool ranked=!preview && Port_RankedActive();
    Bt4RankedView view={};
    if (ranked) Port_RankedView(&view);
    if (*left) {
        Bt4ProfileCard card={};
        if(preview)SDL_strlcpy(card.avatar,"preview-local",sizeof(card.avatar));
        else Port_ProfileCardForPlayer(left,&card);
        const ImVec2 p=hud_placement_position(HUD_PLACE_ONLINE_1,ImVec2(x+in*sx,cardY),sx,sy);
        profile_combat_card(dl,p.x,p.y,width,23.0f*sy,left,card,false,leftPing,latency);
        profile_country_flag(dl,profile_country_index(card.country),ImVec2(p.x+2*sx,p.y+23*sy),14*sx);
        if (ranked) {
            const int rating=Port_ProfileRankedRating(left);
            if (rating>=0) profile_rank_badge(dl,ImVec2(p.x+width,p.y+2*sy),27*sx,18*sy,
                                              Bt4RankArt_Tier(rating));
        }
    }
    if (*right) {
        Bt4ProfileCard card={};
        if(preview)SDL_strlcpy(card.avatar,"preview-rival",sizeof(card.avatar));
        else Port_ProfileCardForPlayer(right,&card);
        const ImVec2 p=hud_placement_position(HUD_PLACE_ONLINE_2,ImVec2(x+(512.0f-in)*sx,cardY),sx,sy);
        profile_combat_card(dl,p.x,p.y,width,23.0f*sy,right,card,true,rightPing,latency);
        profile_country_flag(dl,profile_country_index(card.country),ImVec2(p.x-16*sx,p.y+23*sy),14*sx);
        if (ranked) {
            const int rating=Port_ProfileRankedRating(right);
            if (rating>=0) profile_rank_badge(dl,ImVec2(p.x-width-27*sx,p.y+2*sy),27*sx,18*sy,
                                              Bt4RankArt_Tier(rating));
        }
    }
}

static void profile_ranked_encounter(ImDrawList *dl, ImVec2 p, float u, const char *name, int rating, const Bt4ProfileCard &card) {
    ImFont *font=ImGui::GetFont();
    profile_frame(dl,p,ImVec2(p.x+285*u,p.y+154*u),11*u,
                  IM_COL32(9,29,43,253),IM_COL32(87,154,169,255),1.5f*u);
    const ImVec2 photo(p.x+23*u,p.y+11*u), end(photo.x+108*u,photo.y+108*u);
    dl->AddRectFilled(photo,end,profile_banner_ink(card),8*u);
    const ProfileTexture *image=profile_texture(card.motion);
    if(!image)image=profile_texture(card.avatar);
    if(image)profile_image_draw(dl,*image,photo,end,8*u,IM_COL32_WHITE);
    else {
        char initial[]={*name>=32&&*name<127?*name:'?',0};
        dl->AddText(font,42*u,ImVec2(photo.x+39*u,photo.y+31*u),profile_name_ink(card),initial);
    }
    dl->AddRect(photo,end,IM_COL32(235,197,107,255),8*u,0,1.4f*u);
    const float size=18*u, textWidth=font->CalcTextSizeA(size,FLT_MAX,0,name).x;
    dl->PushClipRect(ImVec2(p.x+8*u,p.y+121*u),ImVec2(p.x+146*u,p.y+149*u),true);
    dl->AddText(font,size,ImVec2(p.x+fmaxf(8*u,77*u-textWidth/2),p.y+128*u),profile_name_ink(card),name);
    dl->PopClipRect();
    if (rating>=0) {
        Bt4RankedView view={};
        Port_RankedView(&view);
        profile_rank_badge(dl,ImVec2(p.x+211*u,p.y+9*u),63*u,42*u,
                           Bt4RankArt_Tier(rating));
    }
    const char *labels[]={
        profile_label("Ranked points","Puntos Ranked","Pontos ranqueados"),
        profile_label("Wins","Victorias","Vitórias"),
        profile_label("Losses","Derrotas","Derrotas")
    };
    const int values[]={rating,card.hasRankedRecord?card.rankedWins:-1,card.hasRankedRecord?card.rankedLosses:-1};
    for(int i=0;i<3;i++){
        const float y=p.y+(16+i*42)*u;
        char value[24]="—";
        if(values[i]>=0)SDL_snprintf(value,sizeof(value),"%d",values[i]);
        dl->AddText(font,13*u,ImVec2(p.x+153*u,y),IM_COL32(173,214,224,255),labels[i]);
        dl->AddText(font,21*u,ImVec2(p.x+153*u,y+14*u),i?IM_COL32(236,249,255,255):IM_COL32(255,221,145,255),value);
        if(i<2) dl->AddLine(ImVec2(p.x+153*u,y+38*u),ImVec2(p.x+267*u,y+38*u),IM_COL32(73,122,145,200));
    }
}

static std::atomic<int> sProfilePicker{0};
static std::atomic<unsigned> sProfileCropSequence{0};
static bool sRosterCrop=false;
struct ProfileCropUpload {float x,y,zoom;};

static int SDLCALL profile_upload_crop(void *data) {
    auto *crop=static_cast<ProfileCropUpload *>(data);
    const int result=Port_ProfileDraftUpload(crop->x,crop->y,crop->zoom);
    delete crop;
    Port_ProfileDraftReset();
    sProfilePicker=result?0:BT4_PROFILE_IMPORT_INVALID;
    return 0;
}
static const char *profile_donors_only() {
    return profile_label("You must be a member of the supporters club to do this.",
        "Debes formar parte del club de donadores para realizar esta acción.",
        "Você precisa fazer parte do clube de doadores para realizar esta ação.");
}
static void profile_crop_editor(float u) {
    static float x=0.5f,y=0.5f,zoom=1.0f;
    static ProfileTexture preview;
    static unsigned sequence=0;
    const unsigned current=sProfileCropSequence.load();
    if(sequence!=current) {
        sequence=current;Ui_TextureFree(preview.texture);preview={};
        x=0.5f;y=sRosterCrop?0.08f:0.5f;zoom=sRosterCrop?1.65f:1.0f;
    }
    ImGui::TextUnformatted(profile_label("Frame your image","Encuadra tu imagen","Enquadre sua imagem"));
    ImGui::TextDisabled("%s",profile_label("Drag the preview to reposition it.","Arrastra la vista previa para mover la imagen.",
        "Arraste a prévia para reposicionar a imagem."));
    ImGui::SetNextItemWidth(fminf(320*u,ImGui::GetContentRegionAvail().x*0.68f));
    bool update=ImGui::SliderFloat(profile_label("Zoom","Zoom","Zoom"),&zoom,1.0f,3.0f,"%.2fx");
    ImGui::SetNextItemWidth(fminf(320*u,ImGui::GetContentRegionAvail().x*0.68f));
    update|=ImGui::SliderFloat(profile_label("Horizontal","Horizontal","Horizontal"),&x,0.0f,1.0f,"%.2f");
    ImGui::SetNextItemWidth(fminf(320*u,ImGui::GetContentRegionAvail().x*0.68f));
    update|=ImGui::SliderFloat(profile_label("Vertical","Vertical","Vertical"),&y,0.0f,1.0f,"%.2f");
    static bool dragged=false;
    update|=dragged;
    dragged=false;
    if (!preview.texture||update) {
        auto *rgba=(uint8_t *)malloc(BT4_PROFILE_PIXEL_CAPACITY);
        ProfileTexture next;
        if(rgba&&Port_ProfileDraftPreview(x,y,zoom,rgba,&next.width,&next.height,&next.count,&next.columns,next.delays)) {
            next.texture=profile_texture_upload(next,rgba);
            if(next.texture){Ui_TextureFree(preview.texture);preview=next;}
        }else free(rgba);
    }
    if(preview.texture) {
        const float width=fminf((preview.width>preview.height?340:150)*u,ImGui::GetContentRegionAvail().x);
        const ImVec2 p=ImGui::GetCursorScreenPos(),viewport(width,width*preview.height/preview.width);
        ImGui::InvisibleButton("##drag-photo",viewport);
        profile_image_draw(ImGui::GetWindowDrawList(),preview,p,ImGui::GetItemRectMax(),0,IM_COL32_WHITE);
        if(ImGui::IsItemActive()&&ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            const ImVec2 delta=ImGui::GetIO().MouseDelta;
            x=fminf(1.0f,fmaxf(0.0f,x-delta.x/viewport.x));
            y=fminf(1.0f,fmaxf(0.0f,y-delta.y/viewport.y));
            dragged=true;
        }
    }
    const bool cancel=ImGui::Button(profile_label("Cancel","Cancelar","Cancelar"));
    ImGui::SameLine();
    const bool use=ImGui::Button(profile_label("Apply image","Aplicar imagen","Aplicar imagem"));
    if(cancel) {
        sProfilePicker=0;
        Port_ProfileDraftReset();
        sRosterCrop=false;
    }
    if(use) {
        sProfilePicker=1;
        auto *crop=new ProfileCropUpload{x,y,zoom};
        if(auto *thread=SDL_CreateThread(profile_upload_crop,"Profile image upload",crop)){
            sRosterCrop=false;
            SDL_DetachThread(thread);
        }else{
            delete crop;
            sProfilePicker=2;
        }
    }
}
struct ProfileImport {const char *kind;char *path;};
static int SDLCALL profile_decode_selected(void *data) {
    auto *file=static_cast<ProfileImport *>(data);
    const int status=Port_ProfileDraftFile(file->kind,file->path);
    SDL_free(file->path);
    delete file;
    if(status>0)++sProfileCropSequence;
    sProfilePicker=status>0?2:status;
    return 0;
}
static void SDLCALL profile_media_selected(void *kind,const char *const *paths,int) {
    if(!paths||!*paths){sProfilePicker=paths?0:BT4_PROFILE_IMPORT_INVALID;return;}
    auto *file=new ProfileImport{static_cast<const char *>(kind),SDL_strdup(*paths)};
    if(file->path){
        if(auto *thread=SDL_CreateThread(profile_decode_selected,"Profile image import",file)){
            SDL_DetachThread(thread);
            return;
        }
    }
    SDL_free(file->path);
    delete file;
    sProfilePicker=BT4_PROFILE_IMPORT_INVALID;
}

static void profile_roster_picker(float u) {
    struct Entry {int id;char name[80];};
    static Entry entries[256];
    static int count=0;
    static ImGuiTextFilter filter;
    if(ImGui::Button(profile_label("Choose BT4 character","Elegir personaje de BT4","Escolher personagem do BT4"))) {
        filter.Clear();count=0;
        for(int id=0;id<256;++id)if(Port_ProfileRosterName(id,entries[count].name,sizeof(entries[count].name)))
            entries[count++].id=id;
        std::stable_sort(entries,entries+count,[](const Entry &a,const Entry &b){
            return SDL_strcasecmp(a.name,b.name)<0;
        });
        ImGui::OpenPopup("##bt4-roster-photo");
    }
    ImGui::SetNextWindowSize(ImVec2(320*u,0),ImGuiCond_Appearing);
    if(ImGui::BeginPopup("##bt4-roster-photo")) {
        filter.Draw(profile_label("Search","Buscar","Buscar"),-1);
        if(!count)ImGui::TextUnformatted(profile_label("Character names are unavailable.",
            "No se pudieron cargar los nombres de los personajes.","Não foi possível carregar os nomes dos personagens."));
        if(ImGui::BeginChild("##characters",ImVec2(0,224*u))) {
            for(int i=0;i<count;++i)if(filter.PassFilter(entries[i].name)) {
                ImGui::PushID(entries[i].id);
                if(ImGui::Selectable(entries[i].name)) {
                    sRosterCrop=true;
                    const bool ready=Port_ProfileDraftRoster(entries[i].id)!=0;
                    if(ready)++sProfileCropSequence;
                    sProfilePicker=ready?2:-1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::EndPopup();
    }
}

static void profile_media_control(const char *kind,const char *label,const char *id,bool animated,float u) {
    static const SDL_DialogFileFilter photo[]={{"PNG / JPEG","png;jpg;jpeg"}};
    static const SDL_DialogFileFilter gif[]={{"GIF","gif"}};
    static const SDL_DialogFileFilter anyAvatar[]={{"PNG / JPEG / GIF","png;jpg;jpeg;gif"}};
    const bool avatar=strcmp(kind,"avatar_auto")==0||strcmp(kind,"avatar")==0;
    ImGui::PushID(kind);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(172*u);
    const char *pick=!avatar&&*id?profile_label("Change","Cambiar","Alterar"):profile_label("Upload","Subir","Enviar");
    if (ImGui::Button(pick,ImVec2(88*u,0))) {
        sRosterCrop=false;
        sProfilePicker=1;
        SDL_ShowOpenFileDialog(profile_media_selected,const_cast<char *>(kind),SDL_GetKeyboardFocus(),
            avatar?anyAvatar:animated?gif:photo,1,nullptr,false);
    }
    if (*id) {
        ImGui::SameLine();
        if (ImGui::Button(profile_label("Remove","Quitar","Remover"))) Port_ProfileMediaSave(avatar?"avatar":kind,nullptr);
    }
    ImGui::PopID();
}

static bool sProfileReloadAppearance=true;

static void profile_card_editor(const char *name,float u,bool &open) {
    if(sProfilePicker==2){profile_crop_editor(u);return;}
    static Bt4ProfileCard draft={};
    Bt4ProfileCard current={};
    const int state=Port_ProfileCardView(&current);
    if(state==BT4_CARD_EMPTY)Port_ProfileCardRequest(nullptr);
    if(state==BT4_CARD_READY&&(sProfileReloadAppearance||draft.premium!=current.premium)){
        draft=current;
        sProfileReloadAppearance=false;
    }
    if(state==BT4_CARD_LOADING||state==BT4_CARD_EMPTY){
        ImGui::TextUnformatted(profile_label("Loading profile…", "Cargando perfil…", "Carregando perfil…"));
        return;
    }
    if(state==BT4_CARD_FAILED){
        ImGui::TextUnformatted(profile_label("Profile unavailable", "Perfil no disponible", "Perfil indisponível"));
        if (ImGui::Button(profile_label("Try again", "Reintentar", "Tentar novamente"))) Port_ProfileCardRequest(nullptr);
        return;
    }
    if(state==BT4_CARD_SAVING)ImGui::TextUnformatted(profile_label("Saving profile…","Guardando perfil…","Salvando perfil…"));
    if(state==BT4_CARD_SAVE_FAILED){
        char error[64]={};
        Port_ProfileCardError(error,sizeof(error));
        const char *message=!strcmp(error,"PROFILE_PASS_REQUIRED")?profile_donors_only():
            !strcmp(error,"RATE_LIMITED")?profile_label("Please wait a few seconds and retry.","Espera unos segundos y vuelve a intentar.","Aguarde alguns segundos e tente novamente."):
            !strcmp(error,"TIMEOUT")?profile_label("The server did not confirm the save. Try again.","El servidor no confirmó el guardado. Vuelve a intentar.","O servidor não confirmou que salvou. Tente novamente."):
            profile_label("The profile could not be saved. Try again.","No se pudo guardar el perfil. Vuelve a intentar.","Não foi possível salvar o perfil. Tente novamente.");
        ImGui::TextWrapped("%s",message);
    }
    const char *backgrounds[] = {
        profile_label("Red","Rojo","Vermelho"), profile_label("Blue","Azul","Azul"),
        profile_label("Purple","Morado","Roxo"), profile_label("Green","Verde","Verde"),
        profile_label("Gray","Gris","Cinza"), profile_label("Black","Negro","Preto"),
        profile_label("Cyan","Cian","Ciano"), profile_label("Yellow","Amarillo","Amarelo")
    };
    const char *decorations[] = {
        profile_label("None","Ninguna","Nenhuma"), profile_label("Diamond","Diamante","Diamante"),
        profile_label("Halo","Halo","Halo"), profile_label("Triangle","Triángulo","Triângulo"),
        profile_label("Capsule","Cápsula","Cápsula"), profile_label("Star","Estrella","Estrela"),
        profile_label("Medallion","Medallón","Medalhão")
    };
    SDL_strlcpy(draft.avatar,current.avatar,sizeof(draft.avatar));
    SDL_strlcpy(draft.motion,current.motion,sizeof(draft.motion));
    SDL_strlcpy(draft.banner,current.banner,sizeof(draft.banner));
    SDL_strlcpy(draft.bannerMotion,current.bannerMotion,sizeof(draft.bannerMotion));
    const bool columns=ImGui::GetContentRegionAvail().x>=680*u;
    const float bodyStart=ImGui::GetCursorPosY();
    if (ImGui::BeginTable("##profile-layout",columns?2:1,ImGuiTableFlags_SizingStretchProp)) {
        if (columns) {
            ImGui::TableSetupColumn("##style",ImGuiTableColumnFlags_WidthStretch,1.05f);
            ImGui::TableSetupColumn("##preview",ImGuiTableColumnFlags_WidthStretch,0.95f);
        }
        ImGui::TableNextColumn();
        ImGui::TextColored(ImVec4(0.70f,0.92f,0.92f,1),"%s",profile_label("Appearance","Apariencia","Aparência"));
        auto combo=[u](const char *id,const char *label,int *value,const char *const *items,int count) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(label);
            ImGui::SameLine(172*u);
            ImGui::SetNextItemWidth(-1);
            ImGui::Combo(id,value,items,count);
        };
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(profile_label("Country flag","Bandera","Bandeira"));
        ImGui::SameLine(172*u);
        ImGui::SetNextItemWidth(-1);
        const int country=profile_country_index(draft.country);
        if (ImGui::BeginCombo("##profile-country",profile_country_name(country))) {
            static ImGuiTextFilter filter;
            if (ImGui::IsWindowAppearing()) filter.Clear();
            filter.Draw(profile_label("Search country","Buscar","Buscar"),160*u);
            if (ImGui::Selectable(profile_country_name(-1),country<0)) {
                draft.country[0]=0;
                draft.countryChanged=1;
            }
            if (ImGui::BeginChild("##profile-country-list",ImVec2(0,175*u))) {
                for (int i=0;i<IM_ARRAYSIZE(profileCountries);++i) {
                    const char *label=profile_country_name(i),*code=profileCountries[i].code;
                    if (!filter.PassFilter(label) && !filter.PassFilter(code)) continue;
                    ImGui::PushID(code);
                    const ImVec2 start=ImGui::GetCursorScreenPos();
                    profile_country_flag(ImGui::GetWindowDrawList(),i,ImVec2(start.x,start.y+2*u),22*u);
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+29*u);
                    if (ImGui::Selectable(label,i==country)) {
                        SDL_strlcpy(draft.country,code,sizeof(draft.country));
                        draft.countryChanged=1;
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();
            ImGui::EndCombo();
        }
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(profile_label("Name color","Color del nombre","Cor do nome"));
        ImGui::SameLine(172*u);
        ImGui::SetNextItemWidth(-1);
        if(profile_color_edit("##name-rgb",profile_name_ink(draft),draft.nameRgb))draft.hasNameRgb=1;
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(profile_label("Banner color","Color del banner","Cor do banner"));
        ImGui::SameLine(172*u);
        ImGui::SetNextItemWidth(-1);
        if(profile_color_edit("##banner-rgb",profile_banner_ink(draft),draft.bannerRgb))draft.hasBannerRgb=1;
        for(int i=0;i<8;++i){
            if(i)ImGui::SameLine(0,5*u);
            ImGui::PushID(i);
            const ImVec4 color=ImGui::ColorConvertU32ToFloat4(profileBannerColors[i]);
            if(ImGui::ColorButton(backgrounds[i],color,ImGuiColorEditFlags_NoTooltip,ImVec2(23*u,23*u))){
                draft.background=i;draft.hasBannerRgb=0;
            }
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",backgrounds[i]);
            if(!draft.hasBannerRgb&&draft.background==i)ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),
                IM_COL32(255,218,111,255),3*u,0,2*u);
            ImGui::PopID();
        }
        if (current.premium)
            combo("##decoration",profile_label("Decoration","Decoración","Decoração"),&draft.decoration,decorations,7);
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.70f,0.92f,0.92f,1),"%s",profile_label("Images","Imágenes","Imagens"));
        ImGui::BeginDisabled(sProfilePicker==1||state==BT4_CARD_SAVING);
        profile_media_control(current.premium?"avatar_auto":"avatar",profile_label("Profile photo","Foto de perfil","Foto de perfil"),
                              current.motion[0]?current.motion:current.avatar,false,u);
        profile_roster_picker(u);
        if (current.premium) {
            profile_media_control("banner",profile_label("Custom banner","Banner personalizado","Banner personalizado"),current.banner,false,u);
            profile_media_control("banner_motion",profile_label("Animated banner","Banner animado","Banner animado"),current.bannerMotion,true,u);
        }
        ImGui::EndDisabled();
        const int picker=sProfilePicker.load();
        if(picker==BT4_PROFILE_IMPORT_DONORS)ImGui::TextWrapped("%s",profile_donors_only());
        else if(picker==BT4_PROFILE_IMPORT_SIZE)ImGui::TextWrapped("%s",profile_label(
            "The file exceeds the 10 MB limit.","El archivo supera el límite de 10 MB.","O arquivo ultrapassa o limite de 10 MB."));
        else if(picker==BT4_PROFILE_IMPORT_INVALID)ImGui::TextWrapped("%s",profile_label(
            "Could not import the image. Check its format and dimensions.",
            "No se pudo importar la imagen. Revisa el formato y las dimensiones.",
            "Não foi possível importar a imagem. Confira o formato e as dimensões."));
        ImGui::TableNextColumn();
        ImGui::TextColored(ImVec4(0.70f,0.92f,0.92f,1),"%s",profile_label("Preview","Vista previa","Prévia"));
        const ImVec2 size(ImGui::GetContentRegionAvail().x,72*u);
        profile_card_draw(ImGui::GetWindowDrawList(),ImGui::GetCursorScreenPos(),size.x,size.y,name,draft);
        ImGui::Dummy(size);
        ImGui::TextColored(ImVec4(0.99f,0.81f,0.39f,1),"%s",current.premium?
            profile_label("Official Donor","Donador oficial","Doador oficial"):
            profile_label("Free profile","Perfil gratuito","Perfil gratuito"));
        if (!current.premium) ImGui::TextWrapped("%s",profile_label("Become an Official Donor to unlock GIFs, custom banners and decorations for life.",
            "Conviértete en Donador oficial para desbloquear GIFs, banners personalizados y decoraciones de por vida.","Torne-se um Doador oficial para liberar GIFs, banners personalizados e decorações para sempre."));
        if (current.checkout&&!current.premium) {
            char url[2048]={};
            const int checkout=Port_ProfileCheckout(0,url,sizeof(url));
            ImGui::BeginDisabled(checkout==1);
            if (ImGui::Button(profile_label("Donate USD 3 once","Donar 3 USD una vez","Doar US$ 3 uma vez")))
                Port_ProfileCheckout(1,nullptr,0);
            ImGui::SameLine();
            if (ImGui::Button(profile_label("Refresh status","Actualizar estado","Atualizar status"))) {
                Port_ProfileCardRequest(nullptr);
            }
            ImGui::EndDisabled();
            if (checkout<0||(checkout==2&&!SDL_OpenURL(url)))
                ImGui::TextUnformatted(profile_label("Couldn't open checkout.","No se pudo abrir el pago.","Não foi possível abrir o pagamento."));
        }
        ImGui::EndTable();
    }
    if (columns) ImGui::SetCursorPosY(fmaxf(ImGui::GetCursorPosY(),bodyStart+345*u));
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    if (ImGui::Button(profile_label("Back","Volver","Voltar"),ImVec2(92*u,0))) open=false;
    ImGui::SameLine();
    const char *save=profile_label("Save changes","Guardar cambios","Salvar alterações");
    const float buttonWidth=ImGui::CalcTextSize(save).x+40*u;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+fmaxf(0.0f,ImGui::GetContentRegionAvail().x-buttonWidth));
    ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(0.17f,0.10f,0.05f,1));
    ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.95f,0.72f,0.26f,1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(1,0.86f,0.46f,1));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(0.90f,0.62f,0.18f,1));
    ImGui::BeginDisabled(sProfilePicker==1||state==BT4_CARD_SAVING);
    if (ImGui::Button(save,ImVec2(buttonWidth,0))) {
        Port_ProfileCardRequest(&draft);
    }
    ImGui::EndDisabled();
    ImGui::PopStyleColor(4);
}

static void profile_card_editor_window(const char *name,bool &open) {
    const ImVec2 display=ImGui::GetIO().DisplaySize;
    const float u=fmaxf(0.64f,fminf(1.37f,fminf(display.x/1050.0f,display.y/640.0f)));
    const ImVec2 size(fminf(display.x-20,790*u),fminf(display.y-22,493*u));
    ImGui::SetNextWindowPos(ImVec2(display.x*0.5f,display.y*0.46f),ImGuiCond_Always,ImVec2(0.5f,0.5f));
    ImGui::SetNextWindowSize(size,ImGuiCond_Always);
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0,0),display,IM_COL32(6,25,33,55));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(22*u,18*u));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(10*u,6*u));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,4*u);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(9*u,7*u));
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding,ImVec2(8*u,3*u));
    ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(0.94f,0.97f,0.95f,1));
    ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.16f,0.37f,0.46f,1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.23f,0.56f,0.57f,1));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(0.20f,0.46f,0.48f,1));
    ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(0.10f,0.24f,0.33f,1));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,ImVec4(0.18f,0.41f,0.49f,1));
    ImGui::PushStyleColor(ImGuiCol_PopupBg,ImVec4(0.06f,0.20f,0.27f,1));
    if (ImGui::Begin("##TBOProfileCard",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoSavedSettings)) {
        const ImVec2 p=ImGui::GetWindowPos();
        ImDrawList *dl=ImGui::GetWindowDrawList();
        ImGui::PushClipRect(p,ImVec2(p.x+size.x,p.y+size.y),false);
        profile_tbo_panel(dl,p,ImVec2(p.x+size.x,p.y+size.y),u);
        ImGui::PopClipRect();
        const ImVec2 titlePos=ImGui::GetCursorScreenPos();
        const float usable=ImGui::GetContentRegionAvail().x;
        profile_heading(dl,titlePos,usable-50*u,44*u,profile_label("Profile card","Tarjeta de perfil","Cartão de perfil"));
        ImGui::Dummy(ImVec2(usable-50*u,44*u));
        ImGui::SameLine();
        if(ImGui::Button("×##close-profile",ImVec2(41*u,44*u))) open=false;
        ImGui::Spacing();
        profile_card_editor(name,u,open);
    }
    ImGui::End();
    ImGui::PopStyleColor(7);
    ImGui::PopStyleVar(5);
}
