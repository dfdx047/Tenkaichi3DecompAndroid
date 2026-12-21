/* Account sanction page. The message is server data, never a format string or translation key.
   A TBO text slot has 128 bytes, including its terminator. */
enum { BAN_ROWS=4, BAN_BYTES=120, BAN_LINES=64 };
static s32 sBanPages=1;
static char sBanLines[BAN_LINES][BAN_BYTES];
static s32 sBanCount;
static void Tb_BanWrap(const char *message){
    static char last[1024];
    static s32 aspect;
    static f32 measure;
    char cleaned[1024];
    int len=0,space=0;
    const unsigned char *p=(const unsigned char*)message;
    while(*p && len<1023){
        if(*p<=32 || *p==127){space=len!=0;++p;continue;}
        if(space){cleaned[len++]=' ';space=0;if(len>=1023)break;}
        cleaned[len++]=*p++;
    }
    cleaned[len]=0;
    if(!len)Ps_Copy(cleaned,PortOnline_Text("No reason was provided by the server."),sizeof cleaned);
    s32 pageAspect=Port_PageAspectMilli();
    PortOnline_Raw(1);
    f32 unit=Ps_TextWidth("MWa",.64f);
    if(measure==unit && aspect==pageAspect && !strcmp(last,cleaned)){PortOnline_Raw(0);return;}
    measure=unit;aspect=pageAspect;
    memcpy(last,cleaned,strlen(cleaned)+1);
    const char *cur=last;
    sBanPage=sBanCount=0;
    while(*cur && sBanCount<BAN_LINES){
        char *line=sBanLines[sBanCount++];
        int end=0,word=-1;
        while(cur[end]){
            int next=end+1;
            while(((unsigned char)cur[next]&192)==128)++next;
            if(cur[end]==' ')word=end;
            if(next>=BAN_BYTES)break;
            memcpy(line+end,cur+end,next-end);
            line[next]=0;
            if(end && Ps_TextWidth(line,.64f)>(pageAspect>=2000?350.f:421.f))break;
            end=next;
        }
        if(cur[end] && word>0)end=word;
        if(!end){--sBanCount;break;}
        line[end]=0;cur+=end;while(*cur==' ')++cur;
    }
    PortOnline_Raw(0);
    sBanPages=sBanCount?(sBanCount+BAN_ROWS-1)/BAN_ROWS:1;
}
static void Tb_BanBand(int l,int r,int top,int bottom,int skew,u32 a,u32 b){
    Ps_Quad(l+skew,top,r,top,l,bottom,r-skew,bottom,a,a,b,b);
}
static void Tb_BanPanel(void){
    const u32 border=Ps_Rgba(127,97,79,128),amber=Ps_Rgba(255,162,60,128);
    const u32 dark=Ps_Rgba(22,20,25,128),edge=Ps_Rgba(41,31,39,128);
    Tb_BanBand(14,488,62,319,0,border,border);
    Tb_BanBand(15,487,63,318,0,dark,dark);
    Tb_BanBand(24,478,69,124,0,Ps_Rgba(35,18,28,128),Ps_Rgba(84,29,32,128));
    Tb_BanBand(24,478,123,124,0,amber,amber);
    Tb_BanBand(38,157,95,96,0,amber,amber);
    Tb_BanBand(345,464,95,96,0,amber,amber);
    Ps_Sprite(TBO_BAN_ART,172,70,330,122,0,0,1,1,PS_PLAIN,128);
    Tb_BanBand(28,474,218,219,0,border,border);
    for(s32 i=0;i<2;++i){
        int y=250+30*i;
        int hot=i==sBanAction;
        Tb_BanBand(24,478,y,y+26,7,hot?amber:border,hot?amber:border);
        Tb_BanBand(25,477,y+1,y+25,7,hot?Ps_Rgba(154,63,17,128):edge,hot?Ps_Rgba(77,25,9,128):dark);
        if(hot)Tb_BanBand(29,36,y+5,y+21,4,amber,amber);
    }
}
static void Tb_BanText(void){
    char reason[1024]={0};
    Port_OnlineBanReason(reason,sizeof reason);
    Tb_BanWrap(reason);
    int available=sBanCount-sBanPage*BAN_ROWS;
    int lift=available<BAN_ROWS?(BAN_ROWS-available)*8:0;
    Ps_Align(0);
    Ps_Text(34,Ps_TextTop(136+lift,.70f),"Reason for suspension",.70f,280,1);
    if(sBanPages>1){
        char pages[40];
        snprintf(pages,sizeof pages,"<   %d / %d   >",sBanPage+1,sBanPages);
        Ps_Align(2);Ps_TextRaw(465,Ps_TextTop(136+lift,.59f),pages,.59f,130,3);Ps_Align(0);
    }
    for(int i=0;i<BAN_ROWS;i++){
        int index=sBanPage*BAN_ROWS+i;
        if(index>=sBanCount)break;
        Ps_TextRaw(34,Ps_TextTop(154+lift+i*17,.64f),sBanLines[index],.64f,431,0);
    }
    Ps_Text(34,Ps_TextTop(234,.57f),"To appeal, open a ticket on our official Discord.",.57f,431,0);
    for(int j=0;j<2;j++)Ps_Text(43,Ps_TextTop(263+j*30,.68f),sBanActions[j],.68f,424,j==sBanAction?1:0);
}
