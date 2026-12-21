#ifndef BT4_DAMAGE_H
#define BT4_DAMAGE_H
/* B14 Rev2. Only expose models different from every normal color in the
   same family. Avoid granted costumes, variable wardrobes and Z codes. */
static inline int Bt4_DamageSlot(int id){
    static const signed char slot[250]={
    6,-1,-1,6,6,6,6,-1,-1,-1,-1,-1,5,5,-1,-1,-1,-2,-2,-2,
    -2,-2,4,4,2,6,7,6,3,4,4,5,5,5,7,5,5,3,4,2,
    2,4,4,4,2,2,4,4,-1,-1,-1,5,5,3,2,3,4,3,3,6,
    2,3,2,4,-1,2,4,4,5,4,4,2,2,-1,-1,2,3,-1,2,2,
    4,-1,2,2,2,3,4,-1,2,2,2,3,3,3,4,4,3,2,5,5,
    2,4,4,2,2,2,3,4,2,2,5,2,2,5,3,3,3,3,2,2,
    2,2,6,3,3,2,3,3,4,2,2,3,3,3,3,2,2,2,2,3,
    2,2,2,2,2,2,2,2,4,2,-1,-1,2,2,2,2,2,2,5,-1,
    -1,-1,-1,-1,-1,-2,2,2,2,-1,4,2,2,-1,2,2,2,2,2,2,
    2,3,4,4,-2,2,2,2,2,2,2,3,2,2,2,2,2,2,2,2,
    2,2,4,4,4,-2,2,2,2,3,3,3,2,2,2,2,2,3,3,3,
    -1,6,-2,-2,2,2,2,2,2,-1,2,-1,-1,-1,-1,-1,-1,1,1,-1,
    -2,2,2,2,2,-1,-1,-1,-1,1
    };
    return (unsigned)id<250?slot[id]:-1;
}
static inline int Bt4_DamageBase(int id,int color){
    if(color==-1 || color!=Bt4_DamageSlot(id))return -1;
    switch(id){
        case 77:return 1;
        case 151:return 1;
        case 240:return 3;
        case 241:return 1;
        default:return 0;
    }
}
/* -2 is a selector-only entry for saturated wardrobes. It is resolved
   into normal costume + damage before constructing any battle member. */
static inline int Bt4_IsDamage(int id,int color){
    if(Bt4_DamageBase(id,color)>=0)return 1;
    switch(id){
    case 1: return color==2 || color==6;
    case 2: return color==2 || color==6;
    case 7: return color==3;
    case 8: return color==3;
    case 9: return color==3;
    case 10: return color==3;
    case 11: return color==4;
    case 14: return color==4;
    case 15: return color==4;
    case 16: return color==4;
    case 48: return color==2;
    case 49: return color==2;
    case 50: return color==2;
    case 64: return color==0 || color==3;
    case 73: return color==1;
    case 74: return color==1;
    case 77: return color==2;
    case 81: return color==1;
    case 87: return color==1;
    case 150: return color==1;
    case 151: return color==1;
    case 159: return color==4;
    case 160: return color==4;
    case 169: return color==2;
    case 173: return color==1;
    case 220: return color==0 || color==3;
    case 229: return color==1;
    default:return 0;
    }
}
static inline int Bt4_Cycle(int id,int color,int count,int dir){
    if(count<1)return 0;
    if(color<0 || color>=count)return 0;
    (void)id;
    return (color+dir+count)%count;
}
#endif
