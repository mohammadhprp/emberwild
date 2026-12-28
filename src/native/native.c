// Emberwild — immediate-mode, original pixel art using SDL3.
// No renderer-side simulation; the Blood core owns physics, map, navigation,
// and animal positions. Coordinates at the ABI are world pixels * 256.
#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef EMBERWILD_AUDIO
#include "ew_audio.h"
#endif

#define MAP 72
#define REGION (3*MAP)
#define TILE 16
#define BASE_W 480
#define BASE_H 270
static int viewport_w=BASE_W,viewport_h=BASE_H,viewport_scale=0;
#define W viewport_w
#define H viewport_h
#define ACTORS 108
#define NPCS 18
#define RGB(r,g,b) (((uint32_t)(r)<<16)|((uint32_t)(g)<<8)|(uint32_t)(b))
typedef uint32_t Color;
enum {GROUND, ROAD, WATER, BRIDGE, TREE, ROCK, LANDMARK, FIELD};
typedef struct { int px,py,kind,heading,state; bool valid; } Actor;
static SDL_Window *window;
static SDL_Renderer *renderer;
static uint8_t tiles[REGION][REGION];
static uint8_t landmark_meta[REGION][REGION];
static bool region_valid=false,stream_pending=false;
static double whole_ms=0,max_whole_ms=0,max_stream_ms=0;
static int whole_frames=0,stream_frames=0;
static int origin_x=0,origin_y=0,sector_x=0,sector_y=0;
static int current_activity=0,regions_seen=1;static bool save_unavailable=false;
static bool explore_seen=false,sector_atlas=false;
static int weather_kind=0,weather_power=0,plant_growth=50;
static int activity_hint_code=0,activity_hint_until=0;
static int routine_kind=0,routine_remaining=0,ground_moisture=0,routine_visits=0;
static int routine_counts[13],first_routine=0,conversation_count=0,last_routine_episode=-1,weather_transitions=0,weather_mask=0,day_mask=0;
static bool capture_fast=false,capture_exit=false,maximize_test=false;
static int capture_ritual=0;static bool captured_ritual=false;
static int toy_world_x=INT32_MIN,toy_world_y=INT32_MIN,toy_active=0,toy_phase=0;
static int toy_uses=0,encounters=0;
static Actor animals[ACTORS];
static Actor residents[NPCS];
static int dialogue_npc=-1,dialogue_line=0,near_npc=-1;
static int realm=0, seed=1, camx=0, camy=0, face=0, frame_tick=0;
static double camera_x, camera_y;
static bool camera_ready=false, vsync=false;
static int day_phase=250, discovered_mask=0, wildlife_mask=0, observation=-1, nearest=-1, player_action=0;
static bool context_seen=false, journal_open=false, sound_ready=false, sound_muted=false, dummy_audio_replay=false;
static bool discovery_pulse=false, transition_pulse=false;
static bool menu_open=false, movement_latched=false;
static int menu_tab=0, last_mode=0, last_goal=0, last_player_x=0,last_player_y=0;
enum {MENU_INFO,MENU_HELP,MENU_SETTINGS};
#define PW 348
#define PH 250
#define PX ((W-PW)/2)
#define PY ((H-PH)/2)
#define QX (W-27)
#define QY 7
#define QS 20
static uint64_t previous_counter=0, previous_frame=0;
static double accumulator=0.0;
static Color last_color=0xffffffffu;
static uint8_t last_alpha=0;

typedef struct {
    Color grass[4],grass_dark,grass_light,grass_bright;
    Color road,road_edge,road_light,road_dark;
    Color water,water_mid,water_hi,bank,bridge_dark,bridge,bridge_hi;
    Color ink,shadow,plant_dark,plant,plant_light,plant_hi;
    Color rock_dark,rock,rock_hi,accent,accent2;
    Color ui,ui_ink,ui_muted;
} Palette;
static const Palette palettes[8]={
    {
        {0x4e7048,0x52784d,0x567b4f,0x50734b},0x365639,0x6d9259,0x91aa65,
        0xc4ab79,0x9b895e,0xe0c796,0xa79269,
        0x246474,0x317d87,0x65a8a5,0x8eaa70,0x70503c,0xb18658,0xd5ae76,
        0x243b31,0x233e35,0x2c543d,0x3c774a,0x609b58,0x9cb869,
        0x45524b,0x798479,0xb4b5a0,0xf6cd74,0xd77b4a,
        0xe9e5c8,0x2b4032,0xb1bb98
    },
    {
        {0x2b616c,0x316773,0x376e75,0x2e6270},0x224b5b,0x4b8890,0x77aeb0,
        0x71928d,0x477d7f,0x9bb4a7,0x608c89,
        0x143b55,0x21536b,0x46798c,0x579594,0x3a556b,0x7299a1,0xa9c6bb,
        0x173948,0x123747,0x23535e,0x327d76,0x60b098,0x99d0ad,
        0x3e566a,0x78869b,0xaeb5bd,0xf6a48d,0xe9cc84,
        0xd0e9dc,0x163a49,0x93b9b2
    },
    {
        {0x35374b,0x393b50,0x3e4055,0x37394e},0x292c40,0x50536c,0x767b96,
        0x474b60,0x3b4056,0x67728a,0x3f4457,
        0x181c33,0x222940,0x45516f,0x646888,0x383f56,0x707d9b,0xa7c3d2,
        0x181d2d,0x202334,0x343d65,0x505a8d,0x83a3bd,0xb8d6e1,
        0x303547,0x646982,0xa5afc0,0xb0dbe3,0xd1b2e9,
        0xe1e6ef,0x20273d,0xa9b5cf
    },
    {
        {0xd5a56b,0xd9ae78,0xc99a62,0xe0b982},0xb47b47,0xe9c18e,0xf8dba2,
        0xc39256,0xcfa169,0xe5be88,0xbf8e58,
        0x4f918f,0x6aa5a0,0xa9d1b9,0xcdab75,0x6a513d,0xb68d5f,0xe0b886,
        0x593d30,0x805f42,0x5b754b,0x799a58,0x9bb46c,0xc1ca83,
        0x8d694c,0xb88b5f,0xe0b78b,0x5caaa6,0xd88156,0xfff0d4,0x523d35,0xd5c2a6
    },
    {
        {0xb5cad4,0xbfd3dd,0xc5d9e3,0xc0d1de},0x8ba9c0,0xdbe8ee,0xf4f4ed,
        0x91b0c7,0xaac4d4,0xd9e5ea,0x7493af,
        0x5383a1,0x759eb7,0xc1dce1,0xabc5d5,0x536779,0x91a3b0,0xd5dfe4,
        0x344b64,0x617e94,0x355b68,0x548278,0x9ab6b6,0xe4f1ee,
        0x617f97,0x8babbd,0xd9e7ea,0xf19b7d,0x8bc7cb,0xf0f4eb,0x31485e,0xc3d8df
    },
    {
        {0x303348,0x343a4d,0x383b51,0x2e3349},0x252a40,0x4b4f68,0x7e8397,
        0x47475e,0x37394f,0x777c93,0x414459,
        0x22495b,0x326978,0x72b4ab,0x55647a,0x313b53,0x61748b,0xa0c2c9,
        0x1d2235,0x1d2339,0x43537c,0x6b75a1,0x8db6c8,0xd3e5d4,
        0x30374d,0x646981,0xa7aabe,0x89ddc5,0xc9a8e9,0xe4e6e4,0x24283d,0xb4becf
    },
    {
        {0x9dbfa8,0xa6c6b0,0xafd0be,0xa2c3b3},0x739c91,0xc3dcc4,0xeaf0d2,
        0xc8c6a6,0xb8bda0,0xe8dec0,0xb4b38c,
        0x82a9c4,0xa9c6d7,0xe0edf0,0x7f9e9f,0x718b95,0xc8c1a0,0xeee2c4,
        0x3d6576,0x5d899c,0x568f8b,0x75a69b,0xa8ceac,0xd7e6bf,
        0x6a939b,0x9cb8ae,0xe0dfc5,0xf7d18b,0xb4d9e1,0xf8f4df,0x426879,0xd2e7dc
    },
    {
        {0x545e55,0x59645a,0x606b5e,0x58645d},0x424c48,0x7a826d,0xa5a180,
        0x77766b,0x5b625b,0x99968a,0x66675e,
        0x244d57,0x356e6b,0x6baca1,0x88846b,0x424e51,0x8b8975,0xb9ae91,
        0x333d3c,0x303c3b,0x4a5e45,0x796b4e,0xa38560,0xd5bd86,
        0x444b4c,0x747d79,0xb0b9a7,0xe0a35d,0x79b8a4,0xf2ead8,0x384742,0xb8c3ab
    }
};
static const Palette *p=&palettes[0];
static inline int imin(int a,int b){return a<b?a:b;}
static inline int imax(int a,int b){return a>b?a:b;}
static inline int clamp(int v,int lo,int hi){return v<lo?lo:(v>hi?hi:v);}
static inline uint32_t mix(uint32_t h){h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;return h^(h>>16);}
static inline uint32_t hash(int x,int y,int tag){return mix((uint32_t)seed ^ (uint32_t)(x*92837111u) ^ (uint32_t)(y*689287499u) ^ (uint32_t)(tag*283923481u) ^ (uint32_t)(realm*19156737u));}
static inline void drawcolor(Color c,uint8_t alpha){
    if(c==last_color&&alpha==last_alpha)return;
    SDL_SetRenderDrawColor(renderer,(uint8_t)(c>>16),(uint8_t)(c>>8),(uint8_t)c,alpha);
    last_color=c;last_alpha=alpha;
}
static inline void recta(int x,int y,int w,int h,Color c,uint8_t alpha){
    if(w<=0||h<=0||x>=W||y>=H||x+w<=0||y+h<=0)return;
    SDL_FRect r={(float)x,(float)y,(float)w,(float)h};
    drawcolor(c,alpha);SDL_RenderFillRect(renderer,&r);
}
static inline void rect(int x,int y,int w,int h,Color c){recta(x,y,w,h,c,255);}
static inline void pixel(int x,int y,Color c){rect(x,y,1,1,c);}
static void oval_a(int x,int y,int rx,int ry,Color c,uint8_t a){
    if(rx<=0||ry<=0)return;
    for(int j=-ry;j<=ry;j++){
        int v=rx*rx*(ry*ry-j*j);
        int k=rx;
        while(k>0&&k*k*ry*ry>v)k--;
        recta(x-k,y+j,2*k+1,1,c,a);
    }
}
static inline void oval(int x,int y,int rx,int ry,Color c){oval_a(x,y,rx,ry,c,255);}
static void line(int x0,int y0,int x1,int y1,Color color){
    int dx=abs(x1-x0),sx=x0<x1?1:-1,dy=-abs(y1-y0),sy=y0<y1?1:-1,e=dx+dy;
    while(1){pixel(x0,y0,color); if(x0==x1&&y0==y1)break;int z=2*e;if(z>=dy){e+=dy;x0+=sx;}if(z<=dx){e+=dx;y0+=sy;}}
}
static void triangle(int x,int top,int w,int h,Color c){
    for(int r=0;r<h;r++){int hw=(r*w)/(2*imax(1,h-1));rect(x-hw,top+r,2*hw+1,1,c);}
}
static void poly(const int *v,int count,Color c){
    int miny=v[1],maxy=v[1];
    for(int i=0;i<count;i++){miny=imin(miny,v[i*2+1]);maxy=imax(maxy,v[i*2+1]);}
    for(int y=miny;y<=maxy;y++){
        int xs[16],n=0;
        for(int i=0;i<count;i++){
            int j=(i+1)%count,x1=v[i*2],y1=v[i*2+1],x2=v[j*2],y2=v[j*2+1];
            if((y1<=y&&y<y2)||(y2<=y&&y<y1))xs[n++]=x1+((y-y1)*(x2-x1))/(y2-y1);
        }
        for(int i=1;i<n;i++){int x=xs[i],j=i;while(j&&xs[j-1]>x){xs[j]=xs[j-1];j--;}xs[j]=x;}
        for(int i=0;i+1<n;i+=2)rect(xs[i],y,xs[i+1]-xs[i]+1,1,c);
    }
}
// Euclidean division keeps sector and pixel-space indexing consistent west/south of origin.
static inline int floor_div(int n,int d){int q=n/d,r=n%d;return q-(r<0);}
static inline int posmod(int n,int d){int r=n%d;return r<0?r+d:r;}
static inline int tile_at(int x,int y){
    int dx=x-origin_x,dy=y-origin_y;
    return dx<0||dx>=REGION||dy<0||dy>=REGION?TREE:tiles[dy][dx];
}
static inline int landmark_metadata(int x,int y){int dx=x-origin_x,dy=y-origin_y;return dx<0||dx>=REGION||dy<0||dy>=REGION?0:landmark_meta[dy][dx];}
static inline bool is_water(int k){return k==WATER||k==BRIDGE;}
static inline bool is_path(int k){return k==ROAD||k==BRIDGE;}
static void grass(int tx,int ty,int x,int y){
    uint32_t h=hash(tx,ty,1);
    int variant=(int)(hash(floor_div(tx,3),floor_div(ty,3),11)%4);
    rect(x,y,16,16,p->grass[variant]);
    if(realm==3){
        // Fine wind-carved ripple ridges in open amber sand.
        if(h%3!=0){int z=3+(h%7);line(x+2,y+z,x+11,y+z+(int)((h>>9)%2),p->grass_light);rect(x+5,y+z+1,4,1,p->grass_dark);}
        if(h%8==0){pixel(x+12,y+11,p->rock_dark);pixel(x+13,y+11,p->rock_hi);}
        return;
    }
    if(realm==4){
        if(h%3==0){rect(x+3,y+5,8,2,p->grass_light);rect(x+5,y+7,6,1,p->grass_bright);}
        if(h%7==1){pixel(x+5,y+11,p->grass_dark);pixel(x+6,y+10,p->grass_light);}
        return;
    }
    if(realm==5){
        if(h%4==0){line(x+3,y+6,x+7,y+5,p->grass_dark);line(x+7,y+5,x+11,y+9,p->grass_dark);}
        if(h%19==0){pixel(x+10,y+7,p->accent);pixel(x+11,y+8,p->plant_light);}
        else if(h%3==0)pixel(x+5,y+12,p->grass_light);
        return;
    }
    if(realm==6){
        if(h%4==0){rect(x+3,y+8,2,1,p->grass_light);pixel(x+4,y+7,p->grass_bright);}
        if(h%11==0){pixel(x+10,y+5,p->accent);pixel(x+9,y+5,p->grass_bright);pixel(x+10,y+6,p->plant);}
        return;
    }
    if(realm==7){
        if(h%4==0){line(x+1,y+3,x+5,y+5,p->grass_dark);line(x+5,y+5,x+9,y+4,p->grass_dark);}
        if(h%6==0){rect(x+5,y+11,4,1,p->plant_light);pixel(x+7,y+10,p->plant_hi);}
        if(h%17==0){rect(x+11,y+3,2,2,p->rock_dark);pixel(x+11,y+3,p->rock_hi);}
        return;
    }
    if((h&7)==0){rect(x+3,y+5,7,2,p->grass_dark);rect(x+5,y+6,5,1,p->grass[variant]);}
    for(int i=0;i<3;i++){
        int u=(h>>(i*7))%14+1,v=(h>>(i*7+4))%13+1;
        Color c=(i==0)?p->grass_dark:p->grass_light;
        if(realm==2){pixel(x+u,y+v,c);if(i==0&&((h>>23)&1))pixel(x+u+1,y+v,p->grass_bright);}
        else{pixel(x+u,y+v,c);if(i==0){pixel(x+u-1,y+v-1,c);}}
    }
    if(realm==0 && h%17==2){pixel(x+6,y+4,p->accent);pixel(x+7,y+4,p->grass_bright);pixel(x+12,y+12,0xd2b9a1);}
    if(realm==1 && h%11==2){
        int k=posmod(frame_tick/22+tx+ty,4);
        recta(x+3+k,y+4,5,1,0xb9ded8,50);
        recta(x+8,y+10-k,4,1,0xb9ded8,45);
    }
}
static void water(int tx,int ty,int x,int y){
    rect(x,y,16,16,p->water);
    if(!is_water(tile_at(tx-1,ty))){rect(x,y,2,16,p->bank);rect(x+2,y,2,16,p->water_mid);}
    if(!is_water(tile_at(tx+1,ty))){rect(x+14,y,2,16,p->bank);rect(x+12,y,2,16,p->water_mid);}
    if(!is_water(tile_at(tx,ty-1))){rect(x,y,16,2,p->bank);rect(x,y+2,16,1,p->water_mid);}
    if(!is_water(tile_at(tx,ty+1))){rect(x,y+14,16,2,p->bank);rect(x,y+13,16,1,p->water_mid);}
    uint32_t h=hash(tx,ty,17);int t=(frame_tick/18+(int)(h&7))%12;
    if(realm==4){
        // Cracked ice / deep glacial water, visibly non-walkable.
        line(x+4,y+3,x+7,y+8,p->water_hi);line(x+7,y+8,x+10,y+9,p->water_hi);
        if(h%3==0)line(x+10,y+9,x+12,y+13,p->water_mid);
        rect(x+4,y+11,3,1,p->water_mid);return;
    }
    if(realm==6){
        // Air beneath the floating islands; drifting cloud wisps inside void.
        if(h%3==0){int xx=5+(t/4);oval(x+xx,y+7,4,2,p->water_mid);oval(x+xx-1,y+6,2,1,p->water_hi);}
        if(h%5==0)recta(x+4,y+13,7,1,p->water_hi,125);
        return;
    }
    if(realm==7){
        rect(x+4,y+4+(t/4),7,1,p->water_mid);pixel(x+11,y+8,p->water_hi);
        if(!is_water(tile_at(tx-1,ty)))pixel(x+1,y+8,p->rock_hi);
        if(!is_water(tile_at(tx+1,ty)))pixel(x+14,y+8,p->rock_hi);
        return;
    }
    if(realm!=2){
        rect(x+3+(t/4),y+5+(int)(h%3),5,1,p->water_mid);
        rect(x+6,y+12-(t/3),4,1,p->water_hi);
        if((h%5)==0)pixel(x+9,y+4,p->water_hi);
    }else{
        if(h%5==0){int u=3+(h>>8)%10,v=3+(h>>15)%10;pixel(x+u,y+v,p->water_hi);if((t&3)==0)pixel(x+u+1,y+v,p->rock_hi);}
        if(h%11==0)rect(x+3,y+10,6,1,p->water_mid);
    }
}
static void sand_channel(int tx,int ty,int x,int y,bool l,bool r,bool u,bool d){
    // Seabed sediment and lunar dust paths use soft connected edges,
    // scalloped bands and restrained mottling instead of pavement.
    for(int yy=0;yy<16;yy++){
        Color previous=0;int start=0;
        for(int xx=0;xx<=16;xx++){
            Color c=0;
            if(xx<16){
                int dx=abs(xx-7),dy=abs(yy-7),dist=99;
                if((l&&xx<=8)||(r&&xx>=7))dist=dy;
                if((u&&yy<=8)||(d&&yy>=7))dist=imin(dist,dx);
                if(dx+dy<10)dist=imin(dist,(dx+dy+1)/2);
                uint32_t n=hash(tx*8+xx/2,ty*8+yy/2,67);
                int edge=4+(int)(n%3)-1;
                if(dist<=edge){
                    if(dist>=edge)c=p->road_edge;
                    else if(n%19==0)c=p->road_light;
                    else if(n%5==0)c=p->road_dark;
                    else c=p->road;
                }
            }
            if(xx==0){previous=c;start=0;}
            else if(c!=previous||xx==16){
                if(previous)rect(x+start,y+yy,xx-start,1,previous);
                start=xx;previous=c;
            }
        }
    }
}
static void road(int tx,int ty,int x,int y){
    grass(tx,ty,x,y);
    bool l=is_path(tile_at(tx-1,ty)),r=is_path(tile_at(tx+1,ty)),u=is_path(tile_at(tx,ty-1)),d=is_path(tile_at(tx,ty+1));
    if(realm==1||realm==3||realm==4||realm==5||realm==6){sand_channel(tx,ty,x,y,l,r,u,d);return;}
    if(realm==2){
        sand_channel(tx,ty,x,y,l,r,u,d);
        uint32_t h=hash(tx,ty,221);
        // Widely spaced luminous guide pins; the underlying trail is dust.
        if(h%4==0){
            rect(x+7,y+7,2,2,0x687b92);pixel(x+7,y+7,0xa1c2d0);
            if((frame_tick/32+tx+ty)%4==0)pixel(x+8,y+8,p->accent);
        }
        return;
    }
    rect(x+2,y+2,12,12,p->road_edge);
    if(l)rect(x,y+2,8,12,p->road_edge); if(r)rect(x+8,y+2,8,12,p->road_edge);
    if(u)rect(x+2,y,12,8,p->road_edge); if(d)rect(x+2,y+8,12,8,p->road_edge);
    rect(x+3,y+3,10,10,p->road);
    if(l)rect(x,y+3,8,10,p->road);if(r)rect(x+8,y+3,8,10,p->road);
    if(u)rect(x+3,y,10,8,p->road);if(d)rect(x+3,y+8,10,8,p->road);
    uint32_t k=hash(tx,ty,31);
    if(realm==7){
        if(l||r){rect(x,y+4,1,8,p->road_dark);pixel(x+1,y+5,p->road_light);pixel(x+1,y+11,p->road_light);}
        if(u||d){rect(x+4,y,8,1,p->road_dark);pixel(x+5,y+1,p->road_light);pixel(x+11,y+1,p->road_light);}
        if(k%3==0){rect(x+5,y+7,5,1,0xb09c70);pixel(x+7,y+8,p->road_dark);}
        return;
    }

        pixel(x+4+(k%7),y+5,p->road_dark);pixel(x+8,y+10,p->road_light);
        if((k>>7)%4==0)rect(x+4,y+11,3,1,p->road_light);
        // Tiny grass shoulders break uninterrupted straight borders.
        Color grass_edge=p->grass[hash(floor_div(tx,3),floor_div(ty,3),11)%4];
        if((l||r)&&!u)rect(x+2+(k%10),y+2,3,1,grass_edge);
        if((l||r)&&!d)rect(x+1+((k>>4)%10),y+13,3,1,grass_edge);
        if((u||d)&&!l)rect(x+2,y+2+((k>>8)%10),1,3,grass_edge);
        if((u||d)&&!r)rect(x+13,y+2+((k>>12)%10),1,3,grass_edge);
}
static void bridge(int tx,int ty,int x,int y){
    water(tx,ty,x,y);
    rect(x,y+2,16,12,p->bridge_dark);
    rect(x,y+3,16,10,p->bridge);
    for(int j=1;j<16;j+=4){rect(x+j,y+3,1,10,p->bridge_dark);rect(x+j+1,y+4,2,1,p->bridge_hi);}
    if(realm==4){rect(x,y+2,16,2,p->bridge_hi);rect(x,y+12,16,2,p->bridge_hi);pixel(x+6,y+6,p->grass_bright);}
    else if(realm==5){rect(x,y+3,16,1,p->bridge_hi);rect(x,y+12,16,1,p->bridge_dark);pixel(x+6,y+7,p->accent);}
    else if(realm==6){rect(x,y+1,16,1,p->bridge_dark);rect(x,y+14,16,1,p->bridge_dark);rect(x+3,y+1,1,4,p->bridge_hi);rect(x+12,y+11,1,4,p->bridge_hi);}
    else if(realm==7){for(int j=2;j<15;j+=3)rect(x+j,y+4,1,8,p->bridge_dark);rect(x,y+2,16,1,p->bridge_hi);rect(x,y+13,16,1,p->bridge_hi);}
    else if(realm==2){rect(x,y+2,16,1,p->bridge_hi);rect(x,y+13,16,1,p->bridge_hi);pixel(x+6,y+5,p->accent);}
    else if(realm==1){rect(x,y+2,16,1,p->bridge_hi);rect(x,y+13,16,1,p->bridge_hi);}
    else{rect(x,y+1,16,2,p->bridge_dark);rect(x,y+13,16,2,p->bridge_dark);rect(x+2,y+1,2,4,p->bridge_hi);rect(x+11,y+12,2,3,p->bridge_hi);}
}
static void field(int tx,int ty,int x,int y){
    grass(tx,ty,x,y);
    uint32_t h=hash(tx,ty,61);
    if(realm>=3){
        for(int i=0;i<3;i++){
            int xx=x+3+(int)((h>>(i*6))%10),yy=y+6+(int)((h>>(i*4+3))%8);
            if(realm==3){rect(xx,yy-4,1,5,p->plant);pixel(xx-1,yy-3,p->plant_light);pixel(xx+1,yy-2,p->plant_hi);}
            else if(realm==4){pixel(xx,yy,p->grass_dark);pixel(xx,yy-1,p->accent2);pixel(xx-1,yy-1,p->grass_bright);pixel(xx+1,yy-1,p->grass_bright);}
            else if(realm==5){rect(xx,yy-2,1,3,p->plant_light);rect(xx-2,yy-3,5,2,p->accent2);pixel(xx-1,yy-3,p->accent);}
            else if(realm==6){line(xx,yy,xx+1,yy-3,p->plant);pixel(xx+1,yy-4,p->grass_bright);pixel(xx,yy-4,p->accent);}
            else {rect(xx-2,yy,5,1,p->rock_dark);rect(xx,yy-3,1,4,p->plant_light);pixel(xx-1,yy-3,p->accent2);pixel(xx+1,yy-2,p->plant_hi);}
        }
    }else if(realm==0){
        rect(x,y,16,16,0x9b793f);
        for(int j=2;j<15;j+=4){
            rect(x+1,y+j,14,2,0x80633e);
            for(int i=2;i<15;i+=4){int d=((h>>((i+j)%16))&1);int q=(frame_tick/32+tx+ty+i)%6==0?1:0;rect(x+i,y+j-d-2,1,3,0xc0ac56);rect(x+i-1+q,y+j-d-2,3,1,0xd3b85d);}
        }
    }else if(realm==1){
        // Loose meadow clumps rather than identical agricultural rows.
        rect(x,y,16,16,0x427c73);
        for(int i=0;i<5;i++){
            int u=2+((h>>(i*5))%12),v=5+((h>>(i*3+2))%9);
            int z=posmod(frame_tick/20+tx+i,3),hh=3+((h>>(i*4))%4);
            line(x+u,y+v,x+u+z-1,y+v-hh,p->plant_light);
            pixel(x+u+z-1,y+v-hh-1,p->plant_hi);pixel(x+u-1,y+v-2,p->plant);
        }
        if(h%7==0)pixel(x+12,y+4,p->accent);
    }else{
        static const int lx[]={9,21,45,57,9,45},ly[]={8,20,20,44,44,56};
        bool near_station=false;
        for(int i=0;i<6;i++)if(abs(posmod(tx,MAP)-lx[i])+abs(posmod(ty,MAP)-ly[i])<=5)near_station=true;
        if(near_station&&h%3!=0){
            // Sparse solar modules close to actual equipment/landmarks.
            int xx=x+2+(h%3),yy=y+4+((h>>8)%4);
            recta(xx+1,yy+4,11,3,p->shadow,90);rect(xx,yy,10,5,0x262f43);
            rect(xx+1,yy+1,8,3,0x536a88);rect(xx+1,yy+1,8,1,0x7c9eb4);
            rect(xx+4,yy+1,1,3,0x343f5a);rect(xx+7,yy+1,1,3,0x343f5a);
            pixel(xx+1,yy+5,0x7c8194);pixel(xx+8,yy+5,0x7c8194);
        }else if(h%2==0){
            int xx=x+3+(h%10),yy=y+5+((h>>7)%8);
            oval_a(xx,yy,3,1,p->shadow,90);triangle(xx,yy-6,5,5,0x637d99);
            pixel(xx,yy-6,p->accent);pixel(xx+2,yy-2,0x9989b0);
        }

    }
}
static void floor_tile(int tx,int ty,int x,int y,int kind){
    switch(kind){case ROAD:road(tx,ty,x,y);break;case WATER:water(tx,ty,x,y);break;case BRIDGE:bridge(tx,ty,x,y);break;case FIELD:field(tx,ty,x,y);break;default:grass(tx,ty,x,y);break;}
}

static int sway(int x,int y,int period){
    int q=(frame_tick/period+(int)(hash(x,y,177)%7))%8;
    return q<2?-1:q>5?1:0;
}
static void broadleaf(int x,int y,int v){
    oval_a(x+3,y+1,12,4,p->shadow,115);
    rect(x-2,y-12,5,13,0x493d2d);rect(x-1,y-10,2,10,0x89664b);
    line(x-2,y-8,x-6,y-13,0x624a35);line(x+2,y-8,x+7,y-16,0x624a35);
    rect(x-4,y,8,1,0x493d2d);
    int w=sway(x+camx,y+camy,34);
    Color dark=v==2?0x5a5a32:p->plant_dark,mid=v==2?0x878a43:p->plant;
    Color light=v==2?0xb3aa57:p->plant_light,hi=v==2?0xd6c972:p->plant_hi;
    oval(x-6+w,y-15,7,7,dark);oval(x+6+w,y-14,7,8,dark);oval(x+w,y-21,9,9,dark);
    oval(x-7+w,y-16,6,6,mid);oval(x+5+w,y-16,6,7,mid);oval(x+w,y-22,8,8,mid);
    oval(x-3+w,y-24,5,5,light);oval(x-8+w,y-18,3,4,light);oval(x+5+w,y-20,4,4,light);
    rect(x-5+w,y-26,5,1,hi);rect(x-10+w,y-18,3,1,hi);pixel(x+4+w,y-22,hi);pixel(x+8+w,y-16,light);
    rect(x-4,y-12,6,2,dark);pixel(x+1,y-11,mid);
    if(v==2){pixel(x-4+w,y-19,0xd4844f);pixel(x+7+w,y-17,0xd4844f);pixel(x+1+w,y-26,0xe9ac63);}
    if(v!=2){rect(x-9+w,y-19,2,1,light);pixel(x+7+w,y-19,hi);pixel(x+8+w,y-18,light);}
}
static void pine(int x,int y){
    oval_a(x+2,y+1,9,3,p->shadow,115);
    rect(x-2,y-13,4,14,0x544535);rect(x,y-11,1,12,0x8c6a4a);
    int w=sway(x+camx,y+camy,42);
    triangle(x+w,y-31,15,17,0x2b4f3b);
    triangle(x,y-25,20,17,p->plant_dark);
    triangle(x,y-18,23,16,p->plant_dark);
    triangle(x-1+w,y-30,12,14,p->plant);triangle(x-1,y-24,16,13,p->plant);
    triangle(x-1,y-17,18,12,p->plant);
    for(int k=0;k<3;k++){int yy=y-28+k*7;line(x-1,yy,x-5-k,yy+7,p->plant_light);pixel(x-1,yy,p->plant_hi);}
    rect(x-5,y-6,7,1,0x244837);
}
static void kelp(int x,int y,int v){
    oval_a(x,y,9,3,p->shadow,100);
    if(v==0){
        int phase=(frame_tick/14+x/8)%4;
        for(int k=-2;k<=2;k++){
            int xx=x+k*3,hh=17+((k*11+23)%8);
            Color leaf=k%2?p->plant:p->plant_light;
            for(int j=0;j<hh;j++){
                int shift=((j/5+phase+k+8)%4)-1;
                if(j%5==0)rect(xx+shift-1,y-j,3,1,leaf);
                else rect(xx+shift,y-j,2,1,p->plant);
                if(j%7==0)pixel(xx+shift,y-j,p->plant_hi);
            }
        }
        rect(x-5,y-2,11,3,0x35605e);pixel(x-2,y-3,p->plant_hi);
    }else if(v==1){
        Color coral=0xd18486,shade=0x8b526b,light=0xf4b6a0;
        rect(x-3,y-12,6,13,shade);rect(x-2,y-13,3,13,coral);
        line(x-1,y-10,x-8,y-17,shade);line(x-2,y-10,x-8,y-18,coral);
        line(x+1,y-12,x+8,y-22,shade);line(x+2,y-12,x+8,y-23,coral);
        rect(x-9,y-23,3,6,coral);rect(x+7,y-27,3,7,coral);
        line(x,y-17,x-4,y-26,coral);oval(x-4,y-26,2,2,light);oval(x+8,y-27,2,2,light);oval(x-8,y-24,2,2,light);
        oval(x-5,y-2,5,3,shade);pixel(x+3,y-6,light);
    }else{
        Color dark=0x535d83,mid=0x8e83b4,hi=0xc2acdb;
        for(int k=-1;k<=1;k++){int xx=x+k*6,hh=16-abs(k)*5;
            rect(xx-3,y-hh,6,hh,dark);rect(xx-2,y-hh+2,4,hh-3,mid);
            oval(xx,y-hh,4,2,hi);rect(xx-2,y-hh,4,1,dark);pixel(xx-2,y-hh+4,hi);
        }
        oval(x,y-1,10,3,dark);pixel(x-6,y-2,mid);
    }
}
static void crystal(int x,int y,int v){
    oval_a(x+3,y+1,12,4,p->shadow,130);
    Color dark=v==1?0x555077:0x3b5470,mid=v==1?0x9276ac:0x5d92a7,hi=v==1?0xc4a7dc:0xabe0df;
    int a[]={x-8,y,x-9,y-9,x-4,y-18,x+1,y-10,x+1,y};
    poly(a,5,dark);int b[]={x-6,y-1,x-7,y-9,x-4,y-17,x-3,y-8,x-3,y-1};poly(b,5,mid);
    int c[]={x-3,y,x-4,y-19,x+2,y-31,x+8,y-20,x+7,y};poly(c,5,dark);
    int d[]={x-2,y-1,x-2,y-19,x+2,y-30,x+3,y-19,x+3,y-1};poly(d,5,mid);
    line(x+2,y-28,x-1,y-18,hi);rect(x,y-20,2,17,mid);
    int e[]={x+5,y,x+4,y-10,x+11,y-18,x+13,y-8,x+11,y};poly(e,5,dark);
    int f[]={x+6,y-2,x+6,y-10,x+11,y-17,x+9,y-8,x+9,y-2};poly(f,5,mid);
    pixel(x+11,y-17,hi);pixel(x-4,y-17,hi);pixel(x+2,y-30,hi);
    if((frame_tick/30+x)%5==0){recta(x+2,y-33,1,5,hi,170);recta(x,y-31,5,1,hi,170);}
    oval(x+1,y,8,2,p->rock_dark);
}
static void desert_tree(int x,int y,int v){
    oval_a(x+3,y+1,10,3,p->shadow,100);
    if(v==0){ // wind-bent date palm
        for(int j=0;j<22;j++)rect(x-j/8-1,y-j,3,1,0x956d46);
        for(int j=3;j<22;j+=5)rect(x-j/8-1,y-j,3,1,0xd1a673);
        int cx=x-3+sway(x+camx,y+camy,35),cy=y-24;
        for(int h=-1;h<=1;h+=2){
            line(cx,cy,cx+h*12,cy+3,p->plant_dark);line(cx,cy-1,cx+h*10,cy-4,p->plant);
            line(cx+h*4,cy,cx+h*8,cy+7,p->plant_light);rect(cx+h*8-1,cy+2,3,2,p->plant_light);
        }
        line(cx,cy,cx,cy-6,p->plant_hi);rect(cx-3,cy+1,6,3,0xb5814b);
    }else if(v==1){ // saguaro
        rect(x-3,y-22,7,23,p->plant_dark);rect(x-2,y-21,5,21,p->plant);rect(x-1,y-20,1,19,p->plant_hi);
        rect(x-9,y-14,5,9,p->plant_dark);rect(x-8,y-13,3,7,p->plant);rect(x-8,y-7,7,4,p->plant);
        rect(x+5,y-18,5,10,p->plant_dark);rect(x+6,y-17,3,8,p->plant);rect(x+2,y-10,7,3,p->plant);
        pixel(x-1,y-22,p->accent2);pixel(x+6,y-17,p->plant_hi);
    }else{
        rect(x-2,y-11,4,11,0x956d46);
        for(int i=-1;i<=1;i++){line(x,y-5,x+i*7,y-13,p->plant_dark);line(x,y-6,x+i*8,y-16,p->plant);}
        oval(x-6,y-14,5,3,p->plant);oval(x+5,y-13,5,4,p->plant_light);oval(x,y-18,6,4,p->plant_light);
        pixel(x-3,y-18,p->plant_hi);
    }
}
static void frost_tree(int x,int y,int v){
    oval_a(x+2,y+1,11,3,p->shadow,100);
    if(v==2){
        rect(x-2,y-24,4,25,0x7894a5);rect(x-1,y-24,2,24,0xe4e9e1);
        for(int j=0;j<3;j++){int h=j%2?1:-1;line(x,y-7-j*7,x+h*8,y-13-j*7,0x89a4b6);line(x,y-8-j*7,x+h*7,y-14-j*7,p->grass_bright);}
    }else{
        rect(x-2,y-12,4,12,0x6d7e83);
        for(int j=0;j<3;j++){int top=y-31+j*8,ww=13+j*4;triangle(x,top,ww,15,p->plant_dark);triangle(x-1,top+1,ww-3,13,p->plant);triangle(x-1,top+1,ww-5,7,p->plant_hi);rect(x-ww/4,top+7,ww/2,2,p->plant_light);}
        pixel(x,y-32,p->grass_bright);
    }
}
static void cave_tree(int x,int y,int v){
    oval_a(x,y,11,3,p->shadow,130);
    if(v==1){
        int a[]={x-10,y,x-7,y-11,x-4,y-25,x,y-10,x+3,y};poly(a,5,p->rock_dark);
        int b[]={x-4,y,x-3,y-13,x+4,y-30,x+8,y-12,x+10,y};poly(b,5,p->plant_dark);
        line(x+4,y-29,x+1,y-11,p->plant_light);pixel(x+4,y-30,p->accent);pixel(x-4,y-25,p->accent2);
    }else{
        Color cap=v==0?0x7198b4:0x937bb9,light=v==0?p->accent:p->accent2;
        rect(x-3,y-19,6,19,0x56617e);rect(x-2,y-18,3,17,0xa7b6bd);
        oval_a(x,y-22,12,5,light,40);
        oval(x,y-22,10,5,p->plant_dark);oval(x-1,y-24,9,4,cap);
        rect(x-9,y-21,19,3,light);rect(x-7,y-20,15,1,cap);
        pixel(x-4,y-26,p->plant_hi);pixel(x+4,y-24,p->plant_hi);
        rect(x+7,y-8,2,8,p->rock_hi);oval(x+8,y-9,4,2,light);
    }
}
static void cloud_tree(int x,int y,int v){
    oval_a(x+3,y+1,10,3,p->shadow,85);
    if(v==1){ // wind-shaped feather grasses
        for(int j=-2;j<=2;j++){int xx=x+j*3;line(xx,y,xx+4,y-14-abs(j),p->plant_dark);line(xx+1,y-4,xx+6,y-18+abs(j),p->plant_light);pixel(xx+6,y-18+abs(j),p->grass_bright);}
        rect(x-5,y-1,12,2,p->plant);
    }else{
        for(int j=0;j<18;j++)rect(x+j/6-1,y-j,3,1,0x748d79);
        int w=sway(x+camx,y+camy,24);int cx=x+3+w,cy=y-20;
        oval(cx-7,cy+2,8,6,p->plant_dark);oval(cx+6,cy+1,8,7,p->plant_dark);oval(cx,cy-5,8,7,p->plant);
        oval(cx-5,cy-3,7,5,p->plant_light);oval(cx+5,cy-4,7,6,p->plant_light);
        oval(cx,cy-8,5,4,p->plant_hi);rect(cx-5,cy-9,5,1,p->grass_bright);
        if(v==2){pixel(cx-7,cy-2,p->accent);pixel(cx+6,cy-1,p->accent);}
    }
}
static void gear(int x,int y,int r,Color dark,Color c,Color hi){
    oval(x,y,r,r,dark);
    for(int i=0;i<8;i++){int a=(i*3)%8;int dx=(a==0||a==4)?0:(a<4?r:-r);int dy=(a==2||a==6)?0:(a<2||a>6?-r:r);rect(x+dx-1,y+dy-1,3,3,c);}
    oval(x,y,r-2,r-2,c);oval(x,y,imax(1,r-5),imax(1,r-5),dark);pixel(x-2,y-r+3,hi);
}
static void rust_tree(int x,int y,int v){
    oval_a(x+3,y+1,11,3,p->shadow,125);
    if(v==0){ // abandoned gear tree
        rect(x-3,y-23,6,24,0x545b56);rect(x-2,y-22,2,22,0xb39b72);
        rect(x-5,y-23,10,3,0x777c72);
        gear(x-6,y-19,6,0x3f4a48,0xa18a65,0xd5ba83);
        gear(x+6,y-25,7,0x3f4a48,0xa18a65,0xd5ba83);
        gear(x+5,y-12,5,0x3f4a48,0x837e63,0xd5ba83);
        rect(x-5,y-3,11,3,p->plant_dark);pixel(x-4,y-4,p->accent2);
    }else if(v==1){ // moss-grown pipes
        rect(x-7,y-18,5,19,0x495753);rect(x-6,y-17,3,18,0x919789);
        rect(x-7,y-20,14,5,0x495753);rect(x-6,y-19,12,3,0x919789);
        rect(x+2,y-20,5,12,0x495753);rect(x+3,y-19,3,10,0x919789);
        gear(x+5,y-10,4,0x655b47,0xb1966a,0xe0b57b);
        for(int i=0;i<4;i++){rect(x-7+i*2,y-4+i%2,3,2,p->plant_dark);pixel(x-6+i*2,y-5+i%2,p->accent2);}
    }else{
        rect(x-3,y-20,6,21,0x525e58);rect(x-2,y-19,2,19,0x9fa495);
        oval(x,y-20,11,6,p->plant_dark);oval(x-2,y-23,8,5,0x78846a);
        rect(x-7,y-21,4,2,p->accent2);rect(x+2,y-24,5,2,p->plant_light);
        gear(x+5,y-15,5,0x3e4c45,0xa4936b,0xd8bc8a);
    }
}
static void tree(int x,int y,int tx,int ty){
    uint32_t h=hash(tx,ty,92);x+=(int)(h%5)-2;y+=(int)((h>>5)%3)-1;
    int v=(h>>9)%3;
    if(realm==0){if(v==1)pine(x,y);else broadleaf(x,y,v);}
    else if(realm==1)kelp(x,y,v);
    else if(realm==2)crystal(x,y,v);
    else if(realm==3)desert_tree(x,y,v);
    else if(realm==4)frost_tree(x,y,v);
    else if(realm==5)cave_tree(x,y,v);
    else if(realm==6)cloud_tree(x,y,v);
    else rust_tree(x,y,v);
}
static void rock(int x,int y,int tx,int ty){
    uint32_t h=hash(tx,ty,117);int w=6+(h%4),ht=5+((h>>8)%5);
    oval_a(x+2,y+1,w+2,3,p->shadow,110);
    int a[]={x-w,y-2,x-w+1,y-ht+3,x-4,y-ht,x+3,y-ht-1,x+w,y-ht+3,x+w+1,y-1,x+1,y+1};poly(a,7,p->rock_dark);
    int b[]={x-w+1,y-3,x-w+2,y-ht+3,x-3,y-ht,x+3,y-ht,x+w-1,y-ht+4,x+w-1,y-3,x,y};poly(b,7,p->rock);
    line(x-w+2,y-ht+4,x-3,y-ht,p->rock_hi);rect(x-3,y-ht,6,1,p->rock_hi);
    line(x+2,y-ht+1,x-1,y-4,p->rock_dark);pixel(x-3,y-5,p->rock_hi);
    if(realm==0){rect(x-4,y-2,7,2,p->plant_dark);pixel(x-4,y-3,p->plant_light);}
    else if(realm==1){rect(x-5,y-ht-1,2,3,p->accent);pixel(x-4,y-ht-2,0xf3c9a3);pixel(x+3,y-2,p->plant_hi);}
    else if(realm==2&&(h%3)==0){pixel(x+3,y-ht+2,p->accent);pixel(x+2,y-ht+3,p->accent);}
    else if(realm==3){rect(x-w+2,y-ht+4,w+4,1,p->rock_dark);rect(x-w+3,y-3,w+3,1,p->rock_hi);}
    else if(realm==4){triangle(x-2,y-ht-4,9,7,p->rock_hi);pixel(x-2,y-ht-4,p->grass_bright);}
    else if(realm==5){pixel(x-3,y-ht-1,p->accent);rect(x-3,y-ht,2,4,p->plant_light);}
    else if(realm==6){rect(x-w+2,y-ht+1,w+4,2,p->plant);pixel(x-3,y-ht,p->plant_hi);line(x+4,y,x+3,y+3,p->plant_dark);}
    else if(realm==7){gear(x+3,y-ht+2,4,p->rock_dark,p->rock,p->rock_hi);}
}
static int landmark_index(int tx,int ty){
    int m=landmark_metadata(tx,ty);if(m&15)return (m&15)-1;
    static const int lx[]={9,21,45,57,9,45},ly[]={8,20,20,44,44,56};
    for(int i=0;i<6;i++)if(posmod(tx,MAP)==lx[i]&&posmod(ty,MAP)==ly[i])return i;
    return (int)(hash(tx,ty,99)%6);
}
static const char *landmark_names[8][6]={
    {"WARM COTTAGE","OLD WELL","STONE SHRINE","WINDMILL","FIREFLY CAMP","HILLSIDE BEACON"},
    {"SUNKEN WRECK","PEARL GROTTO","CORAL ARCH","LOST ANCHOR","REEF LAB","ANCIENT RELIC"},
    {"LANDING POD","RELAY DISH","BIO DOME","LUNAR MARKER","ROVER DEPOT","STAR BEACON"},
    {"SANDSTONE GATE","OASIS WELL","CARAVAN TENT","GOLDEN OBELISK","TRADING CART","DUNE WATCHTOWER"},
    {"WINTER LODGE","ICE SHRINE","SNOW IGLOO","POLAR SLED","FROST BEACON","GLACIAL CAIRN"},
    {"RUNE DOOR","LANTERN POST","CRYSTAL ALTAR","MUSHROOM HUT","HIDDEN SPRING","GLOW PILLAR"},
    {"SKY COTTAGE","WIND TURBINE","CLOUD DOCK","KITE TOWER","WEATHER POST","BIRD SANCTUARY"},
    {"WATER PUMP","GEAR TOWER","GREENHOUSE","RAIL CART","WORKSHOP","CLOCK BEACON"}
};
static void base(int x,int y,int w,Color c){oval_a(x+3,y+1,w/2+3,4,p->shadow,115);rect(x-w/2,y-2,w,3,c);}
static void earth_landmark(int x,int y,int k){
    base(x,y,24,p->road_dark);
    switch(k){
        case 0:{
            rect(x-11,y-18,22,17,0x503c34);rect(x-10,y-17,20,15,0xcbb48c);
            rect(x-9,y-15,7,11,0xe5cc99);rect(x+6,y-15,3,13,0xb18c69);
            triangle(x,y-30,27,15,0x513b32);triangle(x,y-29,24,13,0xb66b49);
            line(x-2,y-28,x-12,y-17,0xe2a66e);rect(x-14,y-17,28,2,0x5d4033);
            rect(x+4,y-30,4,8,0x75675c);rect(x+3,y-30,6,2,0x9d9180);
            rect(x-3,y-11,7,10,0x5b4c3e);rect(x-2,y-10,5,8,0x895c3c);pixel(x+1,y-6,0xe4bb62);
            rect(x-9,y-14,6,6,0x594b3d);rect(x-8,y-13,4,4,0xffdf83);
            rect(x+5,y-13,4,5,0x5e5445);rect(x+6,y-12,2,3,0xffd58a);
            // Flower box and stacked firewood make this a small lived-in home.
            rect(x-10,y-8,8,2,0x73533a);pixel(x-9,y-9,0xdfae62);pixel(x-6,y-9,0xd18b74);pixel(x-4,y-9,p->plant_hi);
            rect(x+7,y-4,4,2,0x885f43);pixel(x+8,y-4,0xd1a471);pixel(x+10,y-3,0xab8662);
            if((frame_tick/27)%4!=3){int lift=(frame_tick/17)%7;recta(x+5+lift/3,y-34-lift,3,2,0xc5c5a8,75-(uint8_t)(lift*4));}
            break;
        }
        case 1:{
            oval(x,y-7,11,5,0x53564b);rect(x-10,y-7,21,6,0x8f8b74);
            oval(x,y-9,11,5,0xc0b8a0);oval(x,y-9,7,3,0x396b76);
            rect(x-10,y-8,2,7,0x706c5d);rect(x+8,y-8,2,7,0x706c5d);
            rect(x-10,y-22,2,13,0x71553c);rect(x+9,y-22,2,13,0x71553c);
            rect(x-10,y-23,21,3,0x987046);triangle(x,y-29,23,8,0x65503d);
            triangle(x,y-28,20,6,0xc19156);line(x,y-22,x,y-8,0x735d48);pixel(x-1,y-9,0xd1b889);
            break;
        }
        case 2:{
            rect(x-11,y-4,23,4,0x656b61);rect(x-9,y-7,19,3,0x989c8a);
            rect(x-10,y-22,4,16,0x53594f);rect(x-9,y-21,2,15,0xb6b7a2);
            rect(x+6,y-22,4,16,0x53594f);rect(x+7,y-21,2,15,0xb6b7a2);
            rect(x-11,y-26,23,5,0x777f71);rect(x-9,y-27,19,2,0xc1bba5);
            triangle(x,y-33,17,7,0x9a9f8e);rect(x-3,y-13,7,7,0x686f60);
            oval(x,y-14,4,3,0xc9ceaf);pixel(x-1,y-15,0xf4dc78);
            rect(x-11,y-6,3,2,p->plant_light);rect(x+7,y-7,4,2,p->plant);
            rect(x-7,y-10,1,3,0xd8c58b);rect(x+7,y-10,1,3,0xd8c58b);pixel(x-7,y-11,0xf1d28a);pixel(x+7,y-11,0xf1d28a);
            break;
        }
        case 3:{
            int w[]={x-8,y-1,x-6,y-23,x+7,y-23,x+9,y-1};poly(w,4,0x736b5b);
            int q[]={x-6,y-2,x-4,y-22,x+5,y-22,x+7,y-2};poly(q,4,0xd1c5a8);
            triangle(x,y-32,17,10,0x704e3b);rect(x-3,y-10,6,9,0x614a39);
            int t=(frame_tick/20)%4;
            int dx=t&1?10:0,dy=t&1?0:10;
            line(x-dx,y-22-dy,x+dx,y-22+dy,0x714f36);
            line(x-dy,y-22+dx,x+dy,y-22-dx,0x714f36);
            rect(x-1,y-23,3,3,0xe5ba78);
            for(int a=0;a<4;a++){int sx=a==0?dx:a==1?-dx:a==2?dy:-dy,sy=a==0?dy:a==1?-dy:a==2?-dx:dx;rect(x+sx-2,y-22+sy-2,5,5,0xe1d0a3);pixel(x+sx,y-22+sy,0x8d724f);}
            break;
        }
        case 4:{
            triangle(x-7,y-20,18,18,0x5b513b);triangle(x-7,y-18,15,16,0xd2a15f);
            triangle(x-7,y-15,8,13,0x71513a);line(x-7,y-19,x-7,y-3,0xe8c68e);
            oval(x+7,y-3,6,3,0x6c6655);line(x+3,y-3,x+11,y-3,0x996447);
            oval(x+7,y-7,3,5,0xd45e35);oval(x+7,y-8,2,4,0xf0ad51);
            pixel(x+6,y-9,0xffde83);pixel(x+7,y-14+(frame_tick/12)%4,0xe6c278);
            if(frame_tick%90<45)pixel(x+12,y-16,0xe9bc61);
            for(int j=0;j<3;j++){int rise=(frame_tick/14+j*5)%17;recta(x+7+rise/4,y-14-rise,2+j%2,2,0xc9bfab,(uint8_t)(70-rise*3));}
            rect(x-13,y-2,5,2,0x8a6b4e);rect(x+12,y-1,5,1,0x785d43);
            break;
        }
        default:{
            rect(x-5,y-23,11,22,0x54646a);rect(x-4,y-22,9,21,0xa9b8b0);
            rect(x-6,y-25,13,5,0x6d817b);rect(x-4,y-25,9,3,0xc8c9b0);
            rect(x-3,y-12,7,5,0x5d7e7a);rect(x-1,y-11,3,3,0xcce8bd);
            triangle(x,y-33,13,9,0x6d6959);rect(x-1,y-34,3,2,0xe9cc73);
            rect(x-9,y-4,19,4,0x788779);pixel(x-5,y-5,p->plant_hi);
            break;
        }
    }
}
static void sea_landmark(int x,int y,int k){
    base(x,y,27,0x45777a);
    switch(k){
        case 0:{
            int a[]={x-16,y-11,x+15,y-13,x+12,y-4,x-10,y,x-15,y-4};poly(a,5,0x564d53);
            rect(x-14,y-12,28,3,0x9b7865);rect(x-10,y-9,20,2,0x9e7867);rect(x-6,y-5,15,2,0x806460);
            line(x,y-12,x-2,y-32,0xa08770);rect(x-3,y-28,2,15,0x6a6466);
            int sail[]={x-1,y-28,x+10,y-15,x-1,y-15};poly(sail,3,0xa0b7ad);line(x+4,y-22,x+1,y-18,0x477e83);
            rect(x-13,y-3,4,4,p->plant);pixel(x-12,y-4,p->plant_hi);break;
        }
        case 1:{
            oval(x,y-5,13,5,0x636783);oval(x,y-8,12,5,0x9a88a8);
            oval(x,y-13,11,6,0x605b82);oval(x,y-16,10,5,0xbea9c9);
            rect(x-8,y-13,16,2,0xe5b9c3);oval(x,y-9,4,4,0xf6ead5);
            pixel(x-1,y-11,0xffffff);rect(x-9,y-3,19,2,0x647888);break;
        }
        case 2:{
            Color c=0xcc918b,d=0x835f79,h=0xf1bba3;
            for(int s=-1;s<=1;s+=2){rect(x+s*10-3,y-19,6,19,d);rect(x+s*10-2,y-19,4,19,c);oval(x+s*10,y-20,4,4,h);}
            rect(x-11,y-25,22,5,d);oval(x,y-26,11,4,c);rect(x-8,y-29,16,2,h);
            pixel(x-10,y-13,h);pixel(x+12,y-15,h);pixel(x+2,y-25,h);break;
        }
        case 3:{
            Color d=0x435768,c=0x8b9d9c,h=0xbfcbbe;
            oval(x,y-26,5,5,d);oval(x,y-26,3,3,p->grass[0]);
            rect(x-2,y-23,4,21,d);rect(x-1,y-22,2,18,c);rect(x-10,y-18,20,4,d);rect(x-9,y-17,18,2,c);
            line(x-1,y-4,x-10,y-9,c);line(x+1,y-4,x+10,y-9,c);
            triangle(x-10,y-14,7,7,c);triangle(x+10,y-14,7,7,c);
            pixel(x-1,y-24,h);pixel(x-8,y-16,h);break;
        }
        case 4:{
            oval(x,y-10,14,11,0x3e536b);oval(x,y-12,12,9,0xa6c4c4);
            oval(x,y-12,9,7,0x407d9c);oval(x-2,y-14,6,4,0x6badb6);
            rect(x-5,y-15,5,1,0xbce0d9);rect(x-9,y-3,18,4,0x627b89);
            rect(x-14,y-5,4,4,0x455c6c);rect(x+10,y-5,4,4,0x455c6c);
            rect(x-1,y-24,2,5,0xcae0d7);pixel(x,y-25,0xf6c88a);break;
        }
        default:{
            rect(x-8,y-23,16,23,0x606f80);rect(x-6,y-22,12,21,0x92a0a6);
            triangle(x,y-30,16,8,0x7f91a0);rect(x-5,y-28,9,2,0xb6c5c3);
            rect(x-4,y-19,8,9,0x526e80);oval(x,y-15,3,3,0x9bd7c9);
            pixel(x,y-16,0xe5f6db);rect(x-10,y-4,21,4,0x617787);
            pixel(x-7,y-8,p->plant_hi);pixel(x+7,y-5,p->accent);break;
        }
    }
}
static void space_landmark(int x,int y,int k){
    base(x,y,27,0x646a83);
    switch(k){
        case 0:{
            int a[]={x-9,y-5,x-10,y-17,x-5,y-29,x+5,y-29,x+10,y-17,x+9,y-5};poly(a,6,0x2a3145);
            int b[]={x-7,y-6,x-8,y-17,x-4,y-27,x+4,y-27,x+8,y-17,x+7,y-6};poly(b,6,0xcbc6cb);
            rect(x-7,y-19,14,4,0xd26c48);oval(x,y-18,4,5,0x4a708e);pixel(x-2,y-20,0xc4e8f0);
            line(x-7,y-6,x-12,y,0x8a90a4);line(x+7,y-6,x+12,y,0x8a90a4);
            rect(x-4,y-5,8,4,0x4c5168);pixel(x,y-28,p->accent);break;
        }
        case 1:{
            rect(x-3,y-17,6,17,0x454d66);rect(x-2,y-15,3,14,0x9ca6b5);
            line(x,y-18,x+6,y-25,0x97b2c4);
            int a[]={x-14,y-28,x+10,y-32,x+13,y-25,x+8,y-19,x-6,y-19};poly(a,5,0x4b607a);
            int b[]={x-12,y-28,x+9,y-31,x+11,y-25,x+7,y-21,x-5,y-21};poly(b,5,0x9eafc5);
            line(x-8,y-28,x+7,y-28,0xd0e0e9);rect(x+6,y-25,3,3,0x587c96);
            rect(x-9,y-3,18,3,0x788299);pixel(x+9,y-31,p->accent);break;
        }
        case 2:{
            oval(x,y-9,15,13,0x3b556b);oval(x,y-10,13,11,0x7da9b8);
            oval(x,y-11,11,9,0x3e6f85);rect(x-8,y-9,16,8,0x37586d);
            for(int t=-6;t<=6;t+=4){line(x+t,y-3,x+t,y-9,0x7eb3a1);pixel(x+t-1,y-9,0xb2d1b2);}
            line(x-9,y-15,x-4,y-19,0xbde3e5);rect(x-15,y-3,31,4,0x5f7089);rect(x-3,y-5,6,4,0x9fb8c0);break;
        }
        case 3:{
            rect(x-1,y-30,2,29,0xb8c5d0);rect(x+1,y-29,14,10,0xd7a6b4);
            rect(x+2,y-28,12,2,0xf4d0bf);rect(x+3,y-25,7,2,0xa56589);rect(x+10,y-28,2,8,0xb57b9c);
            rect(x-7,y-5,15,5,0x69758c);pixel(x+5,y-4,0xc2d6dc);break;
        }
        case 4:{
            rect(x-14,y-15,28,12,0x3d4a60);rect(x-12,y-14,24,10,0xa7aab9);
            rect(x-10,y-20,20,6,0x737e9b);rect(x-8,y-19,16,4,0xadc9d3);
            rect(x-5,y-17,11,4,0x547f98);rect(x-3,y-17,4,1,0xd5e9ec);
            oval(x-9,y-2,4,4,0x262e42);oval(x+9,y-2,4,4,0x262e42);
            oval(x-9,y-2,2,2,0x67758b);oval(x+9,y-2,2,2,0x67758b);
            rect(x-1,y-25,2,6,0xadbfd0);pixel(x,y-26,p->accent2);break;
        }
        default:{
            rect(x-5,y-23,11,23,0x48536e);rect(x-3,y-23,7,23,0x8c9cb5);
            rect(x-6,y-27,13,5,0x6b86a1);rect(x-4,y-28,9,3,0xb4dce0);
            oval(x,y-31,4,4,0x79b8ca);oval(x,y-32,2,2,0xdffff2);
            rect(x-9,y-4,19,4,0x707b97);pixel(x-5,y-3,p->accent);
            if((frame_tick/20)%3==0){recta(x-9,y-32,19,1,p->accent,95);recta(x,y-40,1,17,p->accent,95);}
            break;
        }
    }
}
static void dune_landmark(int x,int y,int k){
    base(x,y,27,p->road_dark);
    Color stone=0xc09264,hi=0xf0c88e,dark=0x886548;
    switch(k){
        case 0: // carved arch
            rect(x-13,y-25,7,25,dark);rect(x-12,y-24,5,24,stone);rect(x+6,y-25,7,25,dark);rect(x+7,y-24,5,24,stone);
            rect(x-13,y-31,27,8,dark);rect(x-12,y-30,25,6,stone);rect(x-11,y-30,23,2,hi);rect(x-8,y-22,4,2,hi);rect(x+7,y-15,5,2,hi);break;
        case 1: // oasis basin, reeds and well
            oval(x,y-6,13,6,dark);oval(x,y-8,12,5,hi);oval(x,y-8,8,3,p->water);rect(x-4,y-9,7,1,p->water_hi);
            rect(x-12,y-22,2,17,stone);rect(x+11,y-22,2,17,stone);rect(x-12,y-23,25,3,dark);line(x,y-20,x,y-8,dark);pixel(x,y-9,hi);
            rect(x-13,y-4,3,5,p->plant);pixel(x-13,y-5,p->plant_hi);break;
        case 2: // striped caravan tent
            triangle(x,y-29,30,27,dark);triangle(x,y-27,27,24,0xe8c389);triangle(x,y-24,18,20,0xb97758);
            triangle(x,y-21,11,17,0x765847);line(x,y-28,x,y-2,hi);line(x-13,y-3,x-18,y,dark);line(x+13,y-3,x+18,y,dark);break;
        case 3: // obelisk
            {int a[]={x-6,y,x-5,y-26,x,y-35,x+5,y-26,x+6,y};poly(a,5,dark);int b[]={x-4,y-1,x-3,y-25,x,y-33,x+2,y-25,x+2,y-1};poly(b,5,stone);
            rect(x-1,y-22,3,17,hi);pixel(x,y-25,p->accent);rect(x-10,y-4,21,4,dark);break;}
        case 4: // trading cart
            rect(x-12,y-15,24,12,dark);rect(x-11,y-14,22,9,stone);rect(x-10,y-13,5,6,hi);rect(x-3,y-13,5,6,0xb97e55);rect(x+4,y-13,5,6,hi);
            oval(x-8,y-2,4,4,dark);oval(x+8,y-2,4,4,dark);oval(x-8,y-2,2,2,hi);oval(x+8,y-2,2,2,hi);line(x+11,y-8,x+18,y-4,dark);break;
        default:
            rect(x-7,y-28,15,28,dark);rect(x-6,y-27,13,26,stone);
            rect(x-10,y-31,21,6,dark);rect(x-9,y-30,19,3,hi);rect(x-8,y-34,3,4,stone);rect(x+6,y-34,3,4,stone);
            rect(x-2,y-19,5,7,dark);rect(x-2,y-8,5,8,dark);pixel(x-1,y-18,hi);break;
    }
}
static void frost_landmark(int x,int y,int k){
    base(x,y,27,p->road_dark);Color snow=0xe4edea,stone=0x829eaf,dark=0x536a80;
    switch(k){
        case 0: // snow-roof lodge
            rect(x-11,y-18,22,18,0x705e56);rect(x-10,y-17,20,16,0xb9a18a);
            triangle(x,y-31,29,16,dark);triangle(x,y-30,26,13,snow);rect(x-14,y-18,28,3,snow);
            rect(x-3,y-11,6,11,0x67564f);rect(x-9,y-14,6,6,0x564f50);rect(x-8,y-13,4,4,0xf9c979);rect(x+5,y-13,3,4,0xf9c979);
            rect(x+4,y-32,4,9,stone);rect(x+3,y-32,6,2,snow);break;
        case 1: // ice shrine
            rect(x-11,y-4,22,4,stone);rect(x-8,y-8,16,5,snow);
            triangle(x,y-34,19,27,dark);triangle(x-1,y-31,14,23,0x92bbc6);line(x-1,y-29,x-4,y-12,snow);pixel(x,y-22,p->accent2);break;
        case 2: // igloo
            oval(x,y-10,14,11,dark);oval(x,y-11,13,10,snow);
            line(x-12,y-10,x+12,y-10,stone);line(x-10,y-15,x+10,y-15,stone);rect(x-7,y-6,15,1,stone);
            rect(x-4,y-8,9,8,dark);oval(x,y-8,4,4,dark);rect(x-3,y-6,7,6,0x6c8c9e);break;
        case 3: // rescue sled
            rect(x-11,y-11,22,8,0xa36b62);rect(x-10,y-12,20,3,0xe1b48a);rect(x-7,y-3,2,4,dark);rect(x+6,y-3,2,4,dark);
            line(x-13,y+1,x+13,y+1,stone);line(x+13,y+1,x+16,y-3,stone);rect(x-5,y-17,10,6,0x6d99ae);rect(x-3,y-17,6,2,snow);break;
        case 4:
            rect(x-5,y-25,11,25,dark);rect(x-4,y-24,9,23,stone);rect(x-6,y-27,13,5,snow);
            oval(x,y-30,5,4,0x689da8);oval(x,y-31,2,2,0xd4f2e4);rect(x-9,y-4,19,4,snow);break;
        default:
            oval(x,y-3,12,4,stone);oval(x,y-8,10,4,dark);oval(x-1,y-9,9,3,snow);
            oval(x-1,y-14,7,4,stone);oval(x-2,y-15,6,3,snow);oval(x,y-21,4,4,0x8fb3c3);pixel(x-1,y-24,snow);break;
    }
}
static void cavern_landmark(int x,int y,int k){
    base(x,y,27,p->rock_dark);Color dark=0x393f61,stone=0x727e9b,glow=p->accent,lav=p->accent2;
    switch(k){
        case 0:
            rect(x-13,y-27,7,27,dark);rect(x+6,y-27,7,27,dark);rect(x-12,y-26,5,26,stone);rect(x+7,y-26,5,26,stone);
            rect(x-13,y-32,27,7,stone);rect(x-11,y-31,23,2,lav);rect(x-6,y-25,12,25,0x22273a);
            line(x-9,y-20,x-9,y-7,glow);line(x+9,y-20,x+9,y-7,glow);pixel(x,y-29,glow);break;
        case 1:
            rect(x-2,y-26,4,26,stone);rect(x-1,y-25,2,25,lav);rect(x-8,y-28,16,3,dark);rect(x-6,y-25,12,9,stone);
            oval_a(x,y-21,10,8,glow,45);rect(x-4,y-24,8,7,glow);rect(x-2,y-23,4,4,0xcfe7cf);break;
        case 2:
            rect(x-11,y-6,22,6,dark);rect(x-9,y-8,18,3,stone);
            {int a[]={x-5,y-8,x-7,y-20,x,y-34,x+7,y-20,x+5,y-8};poly(a,5,0x568b99);line(x,y-33,x-3,y-18,glow);pixel(x,y-33,0xe6efd9);oval_a(x,y-21,9,10,glow,35);}break;
        case 3:
            rect(x-9,y-17,18,17,stone);rect(x-8,y-16,16,15,0x9195a5);rect(x-3,y-9,6,9,dark);
            oval(x,y-21,15,8,dark);oval(x-1,y-24,13,6,0x8b83b4);rect(x-14,y-20,28,3,lav);pixel(x-5,y-25,0xe0d4e6);pixel(x+5,y-23,glow);break;
        case 4:
            oval(x,y-6,14,6,dark);oval(x,y-8,12,5,stone);oval(x,y-8,9,3,0x347987);
            rect(x-5,y-9,10,1,glow);line(x-7,y-22,x-5,y-13,stone);line(x+6,y-26,x+5,y-14,stone);pixel(x+5,y-12,glow);break;
        default:
            rect(x-6,y-24,12,24,dark);rect(x-4,y-23,8,23,stone);triangle(x,y-33,14,10,0x8c91b2);
            for(int j=0;j<3;j++){rect(x-3,y-20+j*6,6,2,glow);pixel(x,y-21+j*6,lav);}
            rect(x-10,y-3,20,3,dark);break;
    }
}
static void cloud_landmark(int x,int y,int k){
    base(x,y,27,p->road_dark);Color dark=0x5b8796,wood=0xc5c1a3,white=0xe8e9d6;
    switch(k){
        case 0:
            rect(x-11,y-18,22,18,dark);rect(x-10,y-17,20,16,white);triangle(x,y-31,29,16,0x789eac);triangle(x,y-29,26,12,0xc2d8d0);
            rect(x-3,y-10,6,10,0x778f90);rect(x-8,y-14,5,5,0x6b9bac);rect(x+5,y-14,3,4,p->accent);rect(x-12,y-3,25,3,wood);break;
        case 1: // wind turbine
            rect(x-2,y-30,5,30,dark);rect(x-1,y-29,3,28,white);int q=(frame_tick/11)%4,dx=q&1?9:0,dy=q&1?0:9;
            line(x-dx,y-25-dy,x+dx,y-25+dy,white);line(x-dy,y-25+dx,x+dy,y-25-dx,white);
            rect(x+dx-2,y-27+dy,5,5,white);rect(x-dx-2,y-27-dy,5,5,white);rect(x+dy-2,y-27-dx,5,5,white);rect(x-dy-2,y-27+dx,5,5,white);oval(x,y-25,2,2,dark);break;
        case 2:
            rect(x-15,y-7,30,7,dark);rect(x-14,y-6,28,4,wood);for(int j=-12;j<=12;j+=5)rect(x+j,y-6,1,5,dark);
            rect(x-12,y-14,2,9,white);rect(x+12,y-14,2,9,white);line(x-12,y-13,x+12,y-13,wood);rect(x-4,y-19,8,7,white);pixel(x-1,y-17,p->accent);break;
        case 3:
            rect(x-1,y-29,3,29,dark);rect(x,y-29,1,29,white);line(x,y-29,x+14,y-38,dark);
            {int a[]={x+14,y-44,x+20,y-38,x+14,y-32,x+8,y-38};poly(a,4,p->accent);line(x+14,y-44,x+14,y-32,white);line(x+8,y-38,x+20,y-38,0xd69a72);}break;
        case 4:
            rect(x-4,y-22,9,22,dark);rect(x-3,y-21,7,21,white);rect(x-8,y-24,17,4,wood);
            rect(x-1,y-31,2,7,dark);line(x-9,y-29,x+9,y-29,white);oval(x-10,y-29,2,2,p->accent);oval(x+10,y-29,2,2,p->accent);rect(x-6,y-13,13,5,0x9bc5cd);break;
        default:
            rect(x-3,y-18,6,18,wood);rect(x-12,y-20,24,3,dark);rect(x-10,y-27,20,7,white);triangle(x,y-34,25,9,0x789eac);
            oval(x-6,y-23,3,2,dark);oval(x+5,y-23,3,2,dark);pixel(x-7,y-24,p->accent);pixel(x+4,y-24,p->accent);break;
    }
}
static void rust_landmark(int x,int y,int k){
    base(x,y,27,p->road_dark);Color dark=0x414c48,steel=0x8a9284,rust=0xbd915e,light=0xe0c18c;
    switch(k){
        case 0:
            rect(x-6,y-21,12,21,dark);rect(x-5,y-20,10,20,steel);rect(x-2,y-21,5,2,rust);
            rect(x-13,y-21,7,8,dark);rect(x-12,y-20,6,6,steel);rect(x-13,y-14,3,10,steel);oval(x-12,y-3,3,2,p->accent2);
            gear(x+3,y-15,5,dark,rust,light);pixel(x+2,y-18,light);break;
        case 1:
            rect(x-4,y-31,9,31,dark);rect(x-3,y-30,6,30,steel);
            gear(x-6,y-22,8,dark,rust,light);gear(x+7,y-12,6,dark,rust,light);rect(x-9,y-4,19,4,steel);break;
        case 2:
            rect(x-14,y-19,28,19,dark);rect(x-13,y-18,26,17,0x799b87);
            triangle(x,y-28,31,10,steel);triangle(x,y-26,27,7,0xa0beb0);
            for(int j=-12;j<=12;j+=6)rect(x+j,y-18,1,16,steel);
            for(int j=-9;j<=9;j+=6){rect(x+j,y-7,2,6,p->plant_dark);pixel(x+j,y-8,p->accent2);}
            rect(x-3,y-11,6,11,dark);break;
        case 3:
            rect(x-14,y-13,28,10,dark);rect(x-13,y-12,26,8,rust);
            rect(x-9,y-17,8,5,steel);rect(x+3,y-18,8,6,steel);
            oval(x-9,y-2,4,4,dark);oval(x+9,y-2,4,4,dark);oval(x-9,y-2,2,2,steel);oval(x+9,y-2,2,2,steel);
            line(x-17,y+2,x+17,y+2,steel);break;
        case 4:
            rect(x-13,y-19,26,19,dark);rect(x-12,y-18,24,17,steel);rect(x-15,y-22,30,4,rust);
            rect(x-9,y-14,7,6,dark);rect(x-8,y-13,5,4,p->accent2);rect(x+1,y-12,9,12,dark);
            rect(x+5,y-28,4,7,rust);rect(x+4,y-28,6,2,light);break;
        default:
            rect(x-6,y-24,13,24,dark);rect(x-5,y-23,11,23,steel);gear(x,y-21,7,dark,rust,light);
            oval(x,y-21,3,3,light);line(x,y-21,x+2,y-23,dark);line(x,y-21,x,y-18,dark);
            rect(x-8,y-4,17,4,rust);pixel(x,y-31,p->accent2);break;
    }
}
static void landmark(int x,int y,int tx,int ty){
    int k=landmark_index(tx,ty);
    if(landmark_metadata(tx,ty)&16){
        // A weathered landmark available to every explorer.
        oval_a(x+3,y+1,12,4,p->shadow,115);
        int outline[]={x-8,y,x-10,y-20,x-4,y-30,x+4,y-29,x+9,y-21,x+8,y};poly(outline,6,p->ink);
        int body[]={x-6,y-1,x-8,y-19,x-3,y-27,x+3,y-27,x+7,y-20,x+6,y-1};poly(body,6,p->rock);
        line(x-6,y-18,x-3,y-25,p->rock_hi);rect(x-9,y-2,19,3,p->rock_dark);
        Color rune=p->accent;
        line(x-4,y-16,x,y-20,rune);line(x,y-20,x+4,y-16,rune);line(x+4,y-16,x,y-12,rune);line(x,y-12,x-4,y-16,rune);
        rect(x,y-20,1,9,rune);pixel(x,y-9,rune);oval_a(x,y-16,7,7,p->accent,20);return;
    }
    if(realm==0)earth_landmark(x,y,k);else if(realm==1)sea_landmark(x,y,k);else if(realm==2)space_landmark(x,y,k);
    else if(realm==3)dune_landmark(x,y,k);else if(realm==4)frost_landmark(x,y,k);else if(realm==5)cavern_landmark(x,y,k);
    else if(realm==6)cloud_landmark(x,y,k);else rust_landmark(x,y,k);
}

static void wanderer(int x,int y,int vx,int vy){
    bool helmet=realm==1||realm==2;
    bool move=abs(vx)+abs(vy)>10&&player_action==0;
    if(move){if(abs(vx)>abs(vy))face=vx<0?1:2;else face=vy<0?3:0;}
    int step=move?(frame_tick/11)%4:0;
    int bob=move?(step==1||step==3):((frame_tick/46)%2);
    int yy=y-bob+(player_action==1?2:0);
    Color outline=0x46332f,deep=0x9b4431,jacket=0xef853f,hi=0xffb65f,cream=0xffdfb3;
    oval_a(x+1,y,7,3,p->shadow,150);
    // Feet, outlined suit, alternating steps and sleeve swing.
    int fl=(step==1)?1:((step==3)?-1:0),fr=-fl;
    rect(x-5,yy-5+fl,4,5,outline);rect(x+1,yy-5+fr,4,5,outline);
    rect(x-4,yy-5+fl,3,3,deep);rect(x+1,yy-5+fr,3,3,deep);
    rect(x-4,yy-1+fl,3,1,0x805343);rect(x+2,yy-1+fr,3,1,0x805343);
    rect(x-5,yy-13,11,9,outline);rect(x-4,yy-12,9,7,jacket);
    rect(x-4,yy-11,3,5,hi);rect(x+3,yy-12,2,7,deep);
    if(face==3){
        rect(x-3,yy-13,7,8,0x9b4d36);rect(x-2,yy-12,5,6,0xc76d44);
        rect(x-2,yy-12,4,1,hi);rect(x-2,yy-7,5,1,0x694338);
    }else{
        rect(x-2,yy-12,1,6,deep);pixel(x-1,yy-8,cream);
        rect(x-3,yy-6,7,1,0x7c4939);
        if(helmet){rect(x-2,yy-10,4,3,0xc9e1ce);rect(x-1,yy-9,2,1,0x416e78);pixel(x,yy-9,p->accent);}
    }
    rect(x-7,yy-12+fr,2,6,outline);rect(x+6,yy-12+fl,2,6,outline);
    rect(x-6,yy-11+fr,2,4,jacket);rect(x+5,yy-11+fl,2,4,deep);
    pixel(x-6,yy-7+fr,cream);pixel(x+6,yy-7+fl,cream);
    if(!helmet){
        // Orange hood, cream face, asymmetric highlight, readable direction.
        rect(x-5,yy-21,11,2,outline);rect(x-7,yy-19,15,7,outline);
        rect(x-5,yy-12,11,2,outline);
        rect(x-5,yy-20,11,2,jacket);rect(x-6,yy-18,13,5,jacket);
        rect(x-4,yy-20,5,1,hi);rect(x-6,yy-17,2,4,hi);rect(x+5,yy-18,2,5,deep);
        if(face==3){
            rect(x-4,yy-17,8,1,hi);rect(x-4,yy-15,9,2,jacket);rect(x-2,yy-13,5,1,deep);
        }else{
            int left=face==1?-6:(face==2?-2:-4),width=face==0?9:7;
            rect(x+left,yy-17,width,5,0x9f5a3d);
            rect(x+left+1,yy-16,width-2,4,cream);
            bool blink=(frame_tick%239)>231;
            if(blink){rect(x+left+2,yy-14,width-4,1,0x493a35);}
            else if(face==0){pixel(x-2,yy-15,outline);pixel(x+2,yy-15,outline);}
            else pixel(x+(face==1?-3:3),yy-15,outline);
            pixel(x+(face==1?-5:face==2?4:0),yy-13,0xe8a17a);
        }
        rect(x-3,yy-11,7,1,0xe2a36b);
        if(realm==3){rect(x-6,yy-13,13,2,0xf3d4a0);rect(x+4,yy-11,2,4,0xd4a56f);}
        else if(realm==4){rect(x-6,yy-19,2,7,0xe3e0c9);rect(x+5,yy-19,2,7,0xe3e0c9);rect(x-4,yy-21,9,2,0xe3e0c9);}
        else if(realm==5){rect(x-5,yy-19,11,2,0x614c3f);rect(x-2,yy-21,5,3,0xf5dc91);pixel(x,yy-21,0xfff3b6);}
        else if(realm==6||realm==7){rect(x-4,yy-19,9,2,0x6c6058);rect(x-3,yy-18,3,2,0xa8d5cf);rect(x+1,yy-18,3,2,0xa8d5cf);}

    }else{
        // Pressure / EVA helmet. Dimensional metal rim and tinted glass.
        Color shell=realm==1?0xe4d3a7:0xe4ecdf, rim=realm==1?0xaa986e:0x899fae;
        oval(x,yy-17,8,8,outline);oval(x,yy-17,7,7,rim);oval(x-1,yy-18,6,6,shell);
        if(face==3){
            rect(x-4,yy-20,9,5,0xc0d5cb);rect(x-2,yy-19,5,4,0x668e97);
            rect(x-1,yy-19,3,1,0xd3f1ec);
        }else{
            int vx0=face==1?-6:(face==2?-3:-5),vw=face==0?11:9;
            rect(x+vx0,yy-20,vw,8,0x365365);rect(x+vx0+1,yy-19,vw-2,6,0x5c94a3);
            rect(x+vx0+1,yy-19,vw-3,2,0x9ed1cd);
            rect(x+vx0+2,yy-18,3,1,0xe5f8e8);
            pixel(x+vx0+1,yy-16,0xc1e2da);rect(x+vx0+2,yy-14,vw-4,1,0x47727f);
            if(face==0){pixel(x-2,yy-16,0x345565);pixel(x+2,yy-16,0x345565);}
            else pixel(x+(face==1?-3:3),yy-16,0x345565);
        }
        rect(x-5,yy-10,11,2,rim);rect(x-4,yy-10,9,1,shell);
        if(realm==1){
            rect(x+7,yy-17,2,4,outline);rect(x+8,yy-16,1,3,0xc7c5a0);
            if((frame_tick/12)%4==0)oval_a(x+10,yy-25,2,2,0xc2f1e2,110);
        }else{
            rect(x+6,yy-22,2,3,rim);pixel(x+7,yy-23,p->accent);
        }
    }
    if(player_action==2){
        // The inspection pose actually consults a tiny field journal.
        rect(x-4,yy-8,9,5,outline);rect(x-3,yy-7,7,3,0xe2d4ab);
        rect(x,yy-7,1,3,0xa78d69);pixel(x-2,yy-6,0x8e7859);pixel(x+2,yy-6,0x8e7859);
        pixel(x-5,yy-5,cream);pixel(x+5,yy-5,cream);
    }else if(player_action==1){
        rect(x-6,yy-2,5,2,deep);rect(x+2,yy-2,5,2,deep);pixel(x-5,yy-2,hi);
    }

}
static void new_fauna(int id,int x,int y,int kind,int heading,int state){
    int h=heading<0?-1:1,phase=state==1?0:(frame_tick/(state==3?6:11)+id)%4;
    if(state==2)y+=phase&1;
    oval_a(x,y+1,kind==0?7:5,2,p->shadow,90);
    if(realm==3){
        if(kind==0){ // camel
            oval(x,y-6,7,4,0x987344);oval(x-2,y-10,4,4,0xb99058);oval(x+3*h,y-10,4,4,0xb99058);
            rect(x+5*h-1,y-16,3,10,0x9c7548);rect(x+6*h-2,y-17,5,4,0xd2aa68);pixel(x+7*h,y-16,0x5d4532);
            rect(x-5,y-3,2,5+(phase&1),0x7c6041);rect(x+4,y-3,2,6-(phase&1),0x7c6041);line(x-7*h,y-6,x-9*h,y-3,0x7c6041);
        }else if(kind==1){ // jerboa
            oval(x,y-3,4,4,0xb48d61);oval(x+3*h,y-5,3,3,0xe3c18d);rect(x+2*h-1,y-12,2,6,0xd3ad78);rect(x+4*h-1,y-11,2,5,0xe3c18d);pixel(x+4*h,y-6,0x62483a);
            line(x-4*h,y-1,x-9*h,y-4,0x8f6548);pixel(x,y,0x6d5140);
        }else if(kind==2){ // scorpion
            oval(x,y-2,4,2,0x8f6147);line(x-4*h,y-2,x-7*h,y-6,0x8f6147);pixel(x-7*h,y-7,0xc6815b);
            for(int i=-2;i<=2;i+=2){line(x+i,y-1,x+i+1,y+1,0x79563e);}
            pixel(x+5*h,y-4,0xc38d5b);pixel(x+5*h,y,0xc38d5b);
        }else{oval(x,y-2,3,2,0x4c817b);rect(x,y-4,1,4,0x3f615e);pixel(x-1,y-3,0x93c4a8);pixel(x+3*h,y-2,p->ink);}
    }else if(realm==4){
        if(kind==0){ // arctic fox
            oval(x,y-4,7,4,0x7893a5);oval(x-1,y-5,6,3,0xe5e9dd);oval(x+5*h,y-6,3,3,0xe5e9dd);
            triangle(x+4*h,y-12,5,5,p->grass_bright);pixel(x+7*h,y-6,0x344b64);oval(x-7*h,y-3,4,2,0xf2f4e9);
            rect(x-4,y-1,2,3,0x92a8b6);rect(x+3,y-1,2,3,0x92a8b6);
        }else if(kind==1){ // snowy bear cub
            oval(x,y-6,7,6,0xa1bac8);oval(x-1,y-7,6,5,0xe9eee5);oval(x+5*h,y-8,4,4,0xe9eee5);
            oval(x+3*h,y-12,2,2,p->grass_bright);oval(x+7*h,y-12,2,2,p->grass_bright);pixel(x+7*h,y-8,p->ink);rect(x-4,y-1,3,2,0xb6ccd3);rect(x+3,y-1,3,2,0xb6ccd3);
        }else if(kind==2){ // snowy owl
            oval(x,y-5,5,5,0x7e99ac);oval(x-1,y-6,4,4,0xe3e8dd);oval(x,y-8,4,3,0xf3f3e5);
            pixel(x-2,y-8,p->ink);pixel(x+2,y-8,p->ink);pixel(x,y-6,0xd9ae7c);rect(x-5,y-5-(phase&1),2,3,0xaac2cb);
        }else{oval(x,y-3,4,3,0xe5ece3);rect(x+2*h-1,y-10,2,6,p->grass_bright);rect(x+4*h-1,y-11,2,6,p->grass_bright);pixel(x+3*h,y-4,p->ink);}
    }else if(realm==5){
        if(kind==0){ // glow beetle
            oval(x,y-3,5,3,0x3b4b68);oval(x-1,y-4,4,2,0x79b8a8);oval_a(x-3*h,y-3,3,3,p->accent,70);
            line(x,y-6,x,y,0x445c70);pixel(x+4*h,y-3,p->accent2);for(int j=-3;j<=3;j+=3)pixel(x+j,y+1,p->plant_light);
        }else if(kind==1){ // roosting / flying bat
            int yy=y-7-(phase&1);oval(x,yy,3,3,0x776b99);
            int a[]={x-2,yy,x-9,yy-(phase&1?0:4),x-7,yy+3,x-3,yy+2};poly(a,4,0x8079aa);
            int b[]={x+2,yy,x+9,yy-(phase&1?0:4),x+7,yy+3,x+3,yy+2};poly(b,4,0x8079aa);
            pixel(x-1,yy-1,p->accent2);pixel(x+1,yy-1,p->accent2);
        }else if(kind==2){ // salamander
            oval(x,y-3,5,3,0x8ba6b1);oval(x+4*h,y-4,3,2,p->accent2);line(x-4*h,y-2,x-8*h,y-4,0x7886a3);pixel(x+5*h,y-5,p->ink);
            for(int j=-3;j<=3;j+=3){line(x+j,y-2,x+j+1,y+1,p->plant_light);}
        }else{int yy=y-5-(phase&1);oval_a(x,yy,4,3,p->accent,55);pixel(x,yy,0xd7f0d9);pixel(x+2,yy-1,p->accent2);}
    }else if(realm==6){
        if(kind==0){ // sky bird
            int yy=y-7-(phase&1);oval(x,yy,5,3,0xe1e5cc);oval(x+4*h,yy-1,3,2,0xc0d4c4);pixel(x+7*h,yy-1,0xd4a764);pixel(x+4*h,yy-2,p->ink);
            int wings[]={x-1,yy,x-7,yy-5+(phase&1)*4,x+1,yy-2};poly(wings,3,0x7ea4a8);
        }else if(kind==1){ // cloud sheep
            oval(x-3,y-4,5,4,0xdce5d6);oval(x+3,y-4,5,4,0xe9ecd7);oval(x,y-7,5,4,p->grass_bright);
            oval(x+5*h,y-5,3,3,0x809c92);pixel(x+7*h,y-5,p->ink);rect(x-4,y-1,2,2,p->rock_dark);rect(x+4,y-1,2,2,p->rock_dark);
        }else if(kind==2){ // sky ray
            int yy=y-6-(phase&1);int a[]={x-10,yy,x,yy-4,x+10,yy,x,yy+3};poly(a,4,0x92bfc7);
            rect(x-4,yy-1,9,2,0xd5e5da);line(x-10*h,yy,x-14*h,yy+3,0x789fb1);pixel(x+4*h,yy-1,p->ink);
        }else{int yy=y-5-(phase&1);rect(x-4,yy-2,4,3,p->accent);rect(x+1,yy-2,4,3,p->accent2);rect(x,yy-3,1,4,p->ink);}
    }else{
        if(kind==0){ // service bot
            rect(x-6,y-9,13,9,p->ink);rect(x-5,y-8,11,7,p->rock);rect(x-3,y-12,7,4,p->rock_hi);rect(x-2,y-11,5,2,p->accent2);
            oval(x-4,y,2,2,p->ink);oval(x+4,y,2,2,p->ink);pixel(x-4+(phase&1),y,p->accent);
        }else if(kind==1){ // gear snail
            oval(x-2*h,y-4,5,5,p->rock_dark);gear(x-2*h,y-5,4,p->rock_dark,p->plant_light,p->accent);rect(x,y-3,7,3,p->accent2);
            line(x+5*h,y-3,x+6*h,y-7,p->rock_hi);pixel(x+6*h,y-7,p->accent);
        }else if(kind==2){ // hovering repair drone
            int yy=y-8-(phase&1);rect(x-5,yy-3,11,6,p->ink);rect(x-4,yy-2,9,4,p->rock);rect(x-2,yy-1,5,2,p->accent2);
            rect(x-10,yy-4,6,1,p->rock_hi);rect(x+5,yy-4,6,1,p->rock_hi);pixel(x,yy+3,p->accent);
        }else{oval(x,y-3,4,3,p->plant_light);rect(x,y-6,1,6,p->rock_dark);pixel(x-2,y-4,p->accent2);line(x-4,y-2,x-6,y,p->rock_dark);line(x+4,y-2,x+6,y,p->rock_dark);}
    }
    if(state==2&&phase==2)pixel(x+6*h,y-1,p->accent);
}
static void fauna(int id,int x,int y,int kind,int heading,int state){
    if(realm>=3){new_fauna(id,x,y,kind,heading,state);return;}
    int h=heading<0?-1:1,phase=state==1?0:(frame_tick/(state==3?6:state==2?16:10)+id*2)%4;
    int base_y=y;
    if(state==2 && (kind==0||kind==1))y+=1+(phase&1);
    if(state==3)y-=phase&1;
    if(realm==0){
        if(kind==0){ // rabbit
            oval_a(x,y+1,5,2,p->shadow,95);
            oval(x,y-3,5,4,0x594b40);oval(x-h,y-4,4,3,0xe7dcc2);
            oval(x+3*h,y-5,3,3,0xe7dcc2);
            rect(x+2*h-1,y-11,2,5,0xb2a28c);rect(x+4*h-1,y-12,2,6,0xe7dcc2);
            pixel(x+4*h,y-6,0x443f36);pixel(x-5*h,y-4,0xfbf2d9);
            rect(x-2,y+phase%2,3,1,0xcbbca3);rect(x+2,y,3,1,0xcbbca3);
        }else if(kind==1){ // tiny fawn
            oval_a(x+1,y+1,7,2,p->shadow,105);
            rect(x-6,y-9,11,6,0x664d39);rect(x-5,y-8,9,5,0xb78654);
            rect(x-4,y-8,3,1,0xdbbb86);pixel(x,y-7,0xe4bd87);pixel(x+2,y-8,0xe4bd87);
            rect(x+3*h-1,y-15,4,9,0x9b643f);rect(x+4*h-2,y-15,5,5,0xc49361);
            pixel(x+5*h,y-13,0x372d27);rect(x+3*h-1,y-18,1,4,0xa38462);rect(x+5*h,y-17,1,3,0xa38462);
            for(int i=-1;i<=1;i+=2){int xx=x+i*4;rect(xx,y-3,1,4+(phase%2==0?i: -i),0x5e4536);}
        }else if(kind==2){ // bird
            oval_a(x,y+1,4,1,p->shadow,85);
            oval(x,y-4,4,3,0x355866);oval(x-h,y-4,3,2,0x82b3b6);
            oval(x+3*h,y-5,2,2,0x729aa5);pixel(x+5*h,y-5,0xe5ae5e);
            pixel(x+3*h,y-6,0x23343c);rect(x-h,y-5-(phase&1),2,2,0x49778a);
            line(x-3*h,y-4,x-5*h,y-2,0x3c6578);pixel(x,y-1,0x927349);
        }else{ // butterfly
            int yy=y-6-(phase&1);
            oval_a(x,y,3,1,p->shadow,75);
            rect(x,yy-2,1,4,0x714c36);
            if(phase&1){rect(x-3,yy-2,3,2,0xf1bd68);rect(x+1,yy-2,3,2,0xf3d499);pixel(x-3,yy,0xd68e52);pixel(x+3,yy,0xd68e52);}
            else{rect(x-2,yy-3,2,3,0xf3cc78);rect(x+1,yy-3,2,3,0xf3d499);}
        }
    }else if(realm==1){
        if(kind==0){ // tropical fish
            int yy=y-3-(phase&1);oval_a(x,y+3,5,1,p->shadow,65);
            oval(x,yy,6,3,0x31596b);oval(x,yy-1,5,2,0xe6bd75);
            rect(x-h,yy-2,2,5,0xc67a6c);pixel(x+3*h,yy-1,0x244f61);
            int v[]={x-5*h,yy,x-9*h,yy-3,x-9*h,yy+3};poly(v,3,0xd48b77);
            pixel(x+4*h,yy-2,0xffe6a1);
        }else if(kind==1){ // turtle
            oval_a(x,y+4,6,2,p->shadow,70);
            oval(x,y-3,6,4,0x2d6267);oval(x-1,y-4,5,3,0x83b39a);
            rect(x-3,y-6,5,1,0xc2d9ae);rect(x-1,y-5,1,5,0x51927f);
            oval(x+6*h,y-3,3,2,0x82bda3);pixel(x+7*h,y-4,0x214b56);
            rect(x-4,y+1,3,2+(phase&1),0x477f73);rect(x+3,y-1,3,2,0x73a990);
        }else if(kind==2){ // jelly
            int yy=y-7-(phase&1);oval_a(x,y+2,5,1,p->shadow,60);
            oval(x,yy,6,4,0x9a8cb5);oval(x-1,yy-1,4,3,0xd2c0d5);
            rect(x-6,yy+1,13,2,0xa99bc8);
            for(int i=-4;i<=4;i+=4){line(x+i,yy+3,x+i+(phase&1),yy+8,0xceb6d4);pixel(x+i+(phase&1),yy+8,0xa6c2d3);}
            pixel(x-2,yy-3,0xe5d7e4);
        }else{ // shrimp
            int yy=y-3;oval(x,yy,3,2,0xd9a08d);pixel(x+2*h,yy-1,0xf4c6b0);
            line(x-2*h,yy,x-5*h,yy-2,0xb87880);line(x+3*h,yy-1,x+5*h,yy-4,0xeec6b0);
            pixel(x+2*h,yy,0x416575);
        }
    }else{
        if(kind==0){ // curious little alien
            oval_a(x,y+1,5,2,p->shadow,100);
            oval(x,y-5,5,5,0x364168);oval(x-1,y-6,4,4,0x9cb9c4);
            rect(x-3,y-7,7,3,0x7f9dab);pixel(x+2*h,y-7,0x303b5c);
            line(x,y-10,x+1,y-13,0x8c9db9);pixel(x+1,y-14,0xe4b3d0);
            rect(x-3,y-1,2,2+(phase&1),0x778fa9);rect(x+2,y-1,2,3-(phase&1),0x778fa9);
        }else if(kind==1){ // rover robot
            oval_a(x,y+1,6,2,p->shadow,105);
            rect(x-6,y-8,13,8,0x262f46);rect(x-5,y-7,11,6,0x97a6ba);
            rect(x-3,y-9,7,3,0x626d8d);rect(x-2,y-9,5,1,0xc3dfea);
            rect(x+3*h-1,y-5,2,2,0xc0f1d4);oval(x-4,y,2,2,0x273148);oval(x+4,y,2,2,0x273148);
            pixel(x-4+(phase&1),y,0x8794a9);pixel(x+4+(phase&1),y,0x8794a9);
        }else if(kind==2){ // lunar crawler
            oval_a(x,y+1,5,2,p->shadow,85);oval(x,y-3,5,4,0x615f8c);oval(x-1,y-4,3,3,0xa99cc4);
            pixel(x+3*h,y-4,0xdcead5);for(int i=-4;i<=4;i+=4){line(x+i,y-1,x+i+(phase&1),y+2,0x9a86b1);}
        }else{ // motes
            int yy=y-6-(phase&1);recta(x-1,yy-1,3,3,0xbad9df,100);
            pixel(x,yy,0xe0f5e9);if(phase==0){pixel(x-2,yy,0x7d9eb9);pixel(x+2,yy,0x7d9eb9);}
        }
    }
    // Restrained behavior cues grounded in the simulation, not decorative
    // labels: grazing crumbs, rest breathing and occasional escape flecks.
    if(state==2 && (phase==1||phase==2)){
        if(realm==0){pixel(x+5*h,base_y-2,p->grass_bright);pixel(x+6*h,base_y-1,p->plant_light);}
        else if(realm==1){pixel(x+6*h,base_y-4,p->plant_hi);}
        else pixel(x+5*h,base_y-3,p->accent2);
    }
    if(state==3&&phase==2){
        recta(x-7*h,base_y+1,2,1,p->grass_light,110);pixel(x-9*h,base_y+1,p->grass_dark);
    }

}

static const char *npc_names[8][2]={{"MOSS","TANSY"},{"NACRE","PIP"},{"NOVA","ORBIT"},{"SAFFRON","CLAY"},{"RIME","JUNIPER"},{"LUMA","ECHO"},{"WREN","GALE"},{"BOLT","FERN"}};
static const char *npc_roles[8][2]={{"QUIET FORESTER","BEE FRIEND"},{"WRECK ARCHIVIST","CURIOUS DIVER"},{"LONE MECHANIC","FRIENDLY BOT"},{"WIND CARTOGRAPHER","OASIS GARDENER"},{"SNOW WATCHER","PLAYFUL SLEDDER"},{"FUNGAL NATURALIST","CAVE LISTENER"},{"BIRD WATCHER","KITE MAKER"},{"GEAR REPAIRER","MACHINE GARDENER"}};
static const char *npc_lines[8][2][3]={
 {{ "I count the leaves.","Camp where the ground is clear.","Listen. The pines breathe."},{"Every bee has a name!","Meet the queen, Daisy.","Fish where the river meets the woods."}},
 {{"I archive the wrecks.","The sea keeps stories.","Leave shells with their homes."},{"I hunt for pearls, not shells.","Did that fish wink?","The reef is our treasure."}},
 {{"Relay fixed. Mostly.","The silence is company.","Rocks never talk back."},{"HELLO, NEW FRIEND.","Rock report: excellent.","I saved you a star."}},
 {{"The wind edits my maps.","No dune stays the same.","Follow the shade."},{"I grow a little green.","Water is worth waiting for.","The oasis welcomes all."}},
 {{"Snow tells quiet stories.","The sky changes tonight.","Watch your footing."},{"My sled needs one bolt!","Fresh tracks! A hare?","Slide first, worry later."}},
 {{"These mushrooms glow.","Never pick the bright ones.","The cavern is alive."},{"Three echoes means luck.","Hear that distant drip?","Follow the warm glow."}},
 {{"I count birds, not clouds.","The wind brings visitors.","That one is my favorite."},{"I make kites for stars.","Patience finds the breeze.","Look beyond the bridges."}},
 {{"Every gear has a purpose.","I repair, never discard.","A squeak is a clue."},{"Moss likes old machines.","Even gears need gardens.","Something green is growing."}}
};
static const char *species_names[8][4]={
 {"RABBIT","FAWN","BLUE BIRD","BUTTERFLY"},{"REEF FISH","SEA TURTLE","JELLYFISH","SHRIMP"},
 {"MOON ALIEN","ROVER BOT","LUNAR CRAWLER","LUMEN MOTE"},{"CAMEL","JERBOA","SCORPION","SCARAB"},
 {"ARCTIC FOX","BEAR CUB","SNOWY OWL","SNOW HARE"},{"GLOW BEETLE","CAVE BAT","SALAMANDER","SPORE"},
 {"SKY BIRD","CLOUD SHEEP","SKY RAY","WIND MOTH"},{"SERVICE BOT","GEAR SNAIL","REPAIR DRONE","BRASS BEETLE"}
};
static const char *realm_names[8]={"THE GREENWOOD","THE DEEP REEF","THE FAR SIDE","AMBER DUNES","FROSTLINE","HOLLOW GLOW","CLOUD ARCHIPELAGO","RUSTWORKS"};
static const Color npc_colors[8][2]={
 {0x749261,0x7877a7},{0x59a6a1,0xb196c0},{0x7299be,0x89abad},{0x4f908e,0x775e8c},
 {0x678dbd,0xa96e8b},{0x8d80b6,0x5da9a2},{0x709b9c,0xa18db8},{0x9d9875,0x79a37e}
};
static void resident(int id,int x,int y,int state){
    id=posmod(id,2);
    Color coat=npc_colors[realm][id],dark=0x3d4650,skin=0xe7c6a1,light=p->ui;
    int phase=state==0?(frame_tick/13+id)%4:0,yy=y-(phase==1||phase==3);
    oval_a(x,y+1,7,3,p->shadow,115);
    // Orbit and Bolt are recognizable full mechanical residents.
    if((realm==2&&id==1)||(realm==7&&id==0)){
        rect(x-7,yy-16,15,14,p->ink);rect(x-6,yy-15,13,12,coat);
        rect(x-5,yy-14,11,4,light);rect(x-4,yy-13,9,2,0x426779);
        pixel(x-2,yy-12,p->accent2);pixel(x+2,yy-12,p->accent2);
        rect(x-4,yy-7,9,3,p->rock_dark);pixel(x,yy-6,p->accent);
        rect(x-6,yy-3,4,4,p->ink);rect(x+3,yy-3,4,4,p->ink);pixel(x-5+(phase&1),yy,p->rock_hi);pixel(x+4,yy,p->rock_hi);
        rect(x-1,yy-22,2,6,p->rock_hi);pixel(x,yy-23,p->accent2);return;
    }
    int tall=id==0?2:0;
    rect(x-5,yy-4+(phase&1),4,5,dark);rect(x+2,yy-4-(phase&1),4,5,dark);
    rect(x-5,yy-12-tall,11,9+tall,dark);rect(x-4,yy-11-tall,9,8+tall,coat);
    rect(x-3,yy-10-tall,2,6,light);rect(x+2,yy-5,3,1,p->ink);
    rect(x-7,yy-11,2,6,dark);rect(x+6,yy-11,2,6,dark);rect(x-6,yy-10,2,4,coat);rect(x+5,yy-10,2,4,coat);
    // Each role gets a prop silhouette: tall staff/satchel for keeper,
    // small field pack/flower or gadget for the second resident.
    if(id==0){line(x+7,yy-16,x+7,yy,0x695b51);pixel(x+7,yy-17,light);}
    else{rect(x-7,yy-10,3,6,p->rock_dark);rect(x-7,yy-10,3,2,p->accent2);}
    bool helmet=realm==1||realm==2;
    if(helmet){
        oval(x,yy-18-tall,7,7,p->ink);oval(x,yy-18-tall,6,6,coat);
        rect(x-4,yy-21-tall,9,7,0x436779);rect(x-3,yy-20-tall,7,2,0xa6d8d3);
        pixel(x-2,yy-18-tall,0x304953);pixel(x+2,yy-18-tall,0x304953);
        if(id==0){rect(x-2,yy-26-tall,4,2,light);}else pixel(x+6,yy-23,p->accent);
    }else{
        oval(x,yy-18-tall,6,6,p->ink);oval(x,yy-18-tall,5,5,skin);
        rect(x-4,yy-19-tall,9,4,skin);pixel(x-2,yy-18-tall,p->ink);pixel(x+2,yy-18-tall,p->ink);
        if(id==0){
            rect(x-7,yy-23-tall,15,3,p->ink);rect(x-6,yy-24-tall,13,2,coat);rect(x-4,yy-27-tall,9,4,coat);rect(x-3,yy-26-tall,6,1,light);
        }else{
            rect(x-5,yy-23,11,3,coat);rect(x-6,yy-20,2,5,coat);rect(x+4,yy-20,2,6,coat);pixel(x+4,yy-23,p->accent2);
        }
        if(realm==4||realm==3)rect(x-4,yy-12-tall,9,2,light);
        if(realm==5){rect(x-2,yy-24-tall,5,2,p->accent);pixel(x,yy-25-tall,light);}
    }
    if(state==2){rect(x-3,yy-8,6,3,p->rock_dark);pixel(x,yy-7,p->accent);pixel(x-2,yy-8,light);}
}
static void tiny_detail(int tx,int ty,int x,int y){
    uint32_t h=hash(tx,ty,159);
    if(realm==0&&h%43==0){
        int xx=x+5,yy=y+11;oval_a(xx,yy,3,1,p->shadow,90);
        rect(xx,yy-3,1,4,0xe0d2b0);rect(xx-2,yy-4,5,2,0xb96c55);pixel(xx-1,yy-4,0xefc18d);
        pixel(xx+4,yy-1,p->grass_bright);
    }else if(realm==0&&h%61==0){
        rect(x+4,y+9,7,3,0x79664a);rect(x+4,y+9,2,3,0xb29b70);pixel(x+5,y+10,0x6f5b42);
        pixel(x+9,y+8,p->plant_light);
    }else if(realm==1&&h%53==0){
        int yy=y+11-posmod(frame_tick/14+tx,5);
        oval_a(x+5,yy,2,2,0x9ad6d0,85);pixel(x+4,yy-1,0xc1e4de);
    }else if(realm==2&&h%23==0){
        int xx=x+5,yy=y+9,rx=4+(h>>6)%3,ry=2+(h>>9)%2;
        oval(xx,yy,rx,ry,p->grass_dark);oval(xx,yy-1,rx-1,ry-1,p->grass[0]);
        rect(xx-rx+1,yy-ry,rx,1,p->grass_light);pixel(xx-rx+1,yy-ry+1,p->rock_hi);
        pixel(xx+rx-1,yy+ry-1,p->rock_dark);
    }
}

static void line_a(int x0,int y0,int x1,int y1,Color color,uint8_t alpha){
    int dx=abs(x1-x0),sx=x0<x1?1:-1,dy=-abs(y1-y0),sy=y0<y1?1:-1,e=dx+dy;
    for(;;){recta(x0,y0,1,1,color,alpha);if(x0==x1&&y0==y1)break;int z=2*e;if(z>=dy){e+=dy;x0+=sx;}if(z<=dx){e+=dx;y0+=sy;}}
}
static int night_amount(void){
    // Dawn 0, midday 250, dusk 500, night 750. A continuous circular grade.
    int d=abs(day_phase-750);if(d>500)d=1000-d;
    return clamp(84-d*84/260,0,84);
}
static const char *phase_name(void){
    if(day_phase<125||day_phase>=875)return "DAWN";
    if(day_phase<375)return "DAY";
    if(day_phase<625)return "DUSK";
    return "NIGHT";
}
static void habitat_floor_atmosphere(void){
    // Soft world-space caustics and gusts. These animate with the actual
    // fixed simulation clock and remain below characters and tall objects.
    if(realm==1||realm==3||realm==6){
        for(int gy=floor_div(camy,56)-1;gy<=floor_div(camy+H,56)+1;gy++)
        for(int gx=floor_div(camx,70)-1;gx<=floor_div(camx+W,70)+1;gx++){
            uint32_t h=hash(gx,gy,320);if(h%3!=0)continue;
            int xx=gx*70+(int)((frame_tick/15+h%38)%38)-camx;
            int yy=gy*56+(int)((h>>8)%31)-camy;
            Color c=realm==1?0xc0dfd6:realm==3?0xffe1a4:0xf5f7e8;
            int len=realm==1?12:19;uint8_t alpha=realm==1?42:realm==3?39:50;
            line_a(xx,yy,xx+len/2,yy-2,c,alpha);line_a(xx+len/2,yy-2,xx+len,yy-1,c,alpha);
        }
    }
}
static void world_grade(void){
    int n=night_amount();
    if(realm==0||realm==3||realm==4||realm==6||realm==7){
        int dusk=imax(0,35-abs(day_phase-500)/3),dawn=imax(0,28-imin(day_phase,1000-day_phase)/3);
        // Soft gradient in the actual scene, not a HUD. A warm horizon at
        // sunrise and violet evening fade across the seeded daylight cycle.
        if(dawn||dusk){for(int band=0;band<12;band++){int yy=band*H/12,end=(band+1)*H/12;int glow=(12-band)*3;
            if(dawn)recta(0,yy,W,end-yy,realm==4?0xf3c2a3:0xffc586,(uint8_t)clamp(dawn+glow*dawn/45,0,75));
            if(dusk)recta(0,yy,W,end-yy,realm==4?0xba80aa:0xc26f93,(uint8_t)clamp(dusk+glow*dusk/50,0,75));}}

        if(n)recta(0,0,W,H,realm==4?0x3f5c89:0x202c52,(uint8_t)n);
    }else if(realm==1){
        for(int y=H/4;y<H;y+=H/4)recta(0,y,W,H/4,0x142e4b,(uint8_t)(8+y*21/H));
    }else if(realm==5){
        recta(0,0,W,H,0x1e1e35,22);
    }else if(realm==2)recta(0,0,W,H,0x232641,13);
}
static void ambient_life(void){
    int night=night_amount();
    // Capped, world-space ambient effects; one sparse event per 48px cell.
    // No expensive full-screen shader or visual snow.
    int size=realm==4?38:54;
    for(int gy=floor_div(camy,size)-1;gy<=floor_div(camy+H,size)+1;gy++)
    for(int gx=floor_div(camx,size)-1;gx<=floor_div(camx+W,size)+1;gx++){
        uint32_t h=hash(gx,gy,399);
        int x=gx*size+(int)((h+frame_tick/11)%size)-camx;
        int y=gy*size+(int)(((h>>12)+frame_tick/18)%size)-camy;
        int k=tile_at(floor_div(x+camx,TILE),floor_div(y+camy,TILE));
        if(realm==0){
            if(h%5!=0||k==WATER)continue;
            if(night>22){
                int blink=(frame_tick/11+(int)(h%11))%10;
                if(blink<6){oval_a(x,y,3,2,0xf8d779,30);recta(x,y,1,1,0xffedab,(uint8_t)(120+blink*20));}
            }else if(h%11==0){recta(x,y,2,1,0xdac281,145);}
        }else if(realm==1){
            if(h%4!=0)continue;
            int rise=(frame_tick/7+(h>>10)%size)%size;y=gy*size+size-rise-camy;
            oval_a(x,y,2,2,0xafdbe2,85);recta(x-1,y-1,1,1,0xd9f0e7,170);
            if(h%7==0)recta(x+2,y+6,1,1,0xbddedc,85);
        }else if(realm==2){
            if(h%7!=0||k!=WATER)continue;
            recta(x-1,y,3,1,p->accent,65);recta(x,y-1,1,3,p->accent,65);pixel(x,y,0xe1f0e5);
        }else if(realm==3){
            if(h%6!=0)continue;recta(x,y,4,1,0xf1ca89,70);recta(x+5,y-1,2,1,0xf2d39c,45);
        }else if(realm==4){
            if(h%2!=0)continue;
            recta(x,y,1,1,0xf6eee6,165);if(h%5==0)recta(x+1,y,1,1,0xf6eee6,95);
        }else if(realm==5){
            if(h%4!=0)continue;Color c=h%2==0?p->accent:p->accent2;
            oval_a(x,y,3,3,c,28);recta(x,y,1,1,c,175);
        }else if(realm==6){
            if(h%4!=0)continue;recta(x,y,4,1,0xf7f5dc,100);pixel(x+3,y,p->grass_bright);
        }else if(realm==7){
            if(h%9!=0||k!=TREE)continue;recta(x,y,1,1,p->accent,130);recta(x,y+1,1,1,p->accent,55);
        }
    }
}
// Compact original 5×7 bitmap type. Screen-space only, no external font assets.
static const uint8_t alphabet[36][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
 {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14}
};
static void text(int x,int y,const char *s,int scale,Color c){
    if(ui_text_paint(x,y,s,scale,c))return;
    for(;*s;s++,x+=6*scale){
        unsigned char ch=(unsigned char)*s;if(ch>='a'&&ch<='z')ch=(unsigned char)(ch-'a'+'A');int idx=ch>='A'&&ch<='Z'?ch-'A':ch>='0'&&ch<='9'?26+ch-'0':-1;
        if(idx>=0){
            for(int j=0;j<7;j++)for(int i=0;i<5;i++)if(alphabet[idx][j]&(1<<(4-i)))rect(x+i*scale,y+j*scale,scale,scale,c);
        }else if(ch=='-')rect(x,y+3*scale,5*scale,scale,c);
        else if(ch==':'){rect(x+2*scale,y+2*scale,scale,scale,c);rect(x+2*scale,y+5*scale,scale,scale,c);}
        else if(ch=='/')line(x+4*scale,y,x,y+6*scale,c);
        else if(ch=='.')rect(x+2*scale,y+6*scale,scale,scale,c);
        else if(ch==','){rect(x+2*scale,y+5*scale,scale,scale,c);rect(x+scale,y+6*scale,scale,scale,c);}
        else if(ch=='!'){rect(x+2*scale,y,scale,5*scale,c);rect(x+2*scale,y+6*scale,scale,scale,c);}
        else if(ch=='?'){rect(x+scale,y,3*scale,scale,c);rect(x+4*scale,y+scale,scale,2*scale,c);rect(x+2*scale,y+3*scale,2*scale,scale,c);rect(x+2*scale,y+6*scale,scale,scale,c);}
        else if(ch=='\'')rect(x+2*scale,y,scale,2*scale,c);
    }
}
static const char *observations[8][6]={
 {"A warm lantern welcomes travelers.","The well holds a quiet reflection.","Old stones remember the grove.","The wind turns the patient sails.","The little fire warms the clearing.","A beacon guides the evening walk."},
 {"A wreck rests among living coral.","The pearl glows in its grotto.","Coral shelters a little shoal.","An old anchor remembers storms.","The reef lab watches the tide.","The relic sleeps in blue light."},
 {"The landing pod waits among crystals.","The relay listens to distant stars.","Tiny leaves grow within the dome.","The lunar marker points home.","A rover rests after its journey.","The beacon reaches into silence."},
 {"The gate casts a welcome shadow.","Cool water waits beneath the sand.","A caravan tent shelters the wind.","The obelisk catches the warm sun.","The trading cart has stories.","The watchtower sees the dunes."},
 {"A warm lodge glows in the frost.","The ice shrine catches pale light.","The igloo holds quiet warmth.","The sled waits for fresh snow.","The beacon guides through flurries.","The cairn marks a safe path."},
 {"Old runes shimmer in the dark.","A lantern answers the cavern.","The crystal altar pulses softly.","The mushroom hut glows warmly.","A spring sings in the hollow.","The pillar lights the deep."},
 {"The sky cottage floats in daylight.","The turbine follows the breeze.","The dock meets the open sky.","A kite waves above the islands.","The weather post reads the wind.","Birds rest at their sanctuary."},
 {"The old pump still carries water.","The gear tower turns patiently.","Green leaves reclaim the glass.","A cart waits on the old track.","The workshop repairs small things.","The clock beacon keeps time."}
};
static void wrap_text(int x,int y,const char *s,int limit,Color c){
    char linebuf[64];int n=0,rows=0;
    while(*s&&rows<2){
        const char *word=s;while(*s&&*s!=' ')s++;int len=(int)(s-word);
        if(n&&n+1+len>limit){linebuf[n]=0;text(x,y+rows*10,linebuf,1,c);rows++;n=0;if(rows>=2)break;}
        if(n)linebuf[n++]=' ';
        for(int j=0;j<len&&n<limit;j++)linebuf[n++]=word[j];
        while(*s==' ')s++;
    }
    if(n&&rows<2){linebuf[n]=0;text(x,y+rows*10,linebuf,1,c);}
}
static bool atlas_present(void){return sector_atlas;}
static const char* site_name(int index){return index==5&&atlas_present()?"ATLAS STONE":landmark_names[realm][clamp(index,0,5)];}
static void journal(void){
    if(ui_journal())return;
    int w=304,h=180,x=(W-w)/2,y=(H-h)/2;
    recta(0,0,W,H,p->ui_ink,100);recta(x,y,w,h,p->ui_ink,245);
    rect(x,y,w,2,p->accent);rect(x,y,2,h,p->accent);rect(x+w-2,y,2,h,p->accent);rect(x,y+h-2,w,2,p->accent);
    text(x+12,y+10,"FIELD JOURNAL",2,p->ui);
    char sector[48];snprintf(sector,sizeof sector,"%s / %d,%d",realm_names[realm],sector_x,sector_y);text(x+12,y+29,sector,1,p->ui_muted);text(x+w-48,y+29,"J CLOSE",1,p->ui_muted);
    recta(x+12,y+42,w-24,1,p->ui_muted,125);
    text(x+12,y+49,"PLACES REMEMBERED",1,p->accent);text(x+166,y+49,"LIFE REMEMBERED",1,p->accent2);
    int rows=0;for(int i=0;i<6;i++)if(discovered_mask&(1<<i)){int yy=y+63+rows++*14;text(x+12,yy,site_name(i),1,p->ui);}
    if(!rows)text(x+12,y+63,"NO NOTES YET",1,p->ui_muted);
    rows=0;for(int i=0;i<4;i++)if(wildlife_mask&(1<<i)){text(x+166,y+63+rows++*14,species_names[realm][i],1,p->ui);}
    if(!rows)text(x+166,y+63,"NO NOTES YET",1,p->ui_muted);
    recta(x+12,y+h-21,w-24,1,p->ui_muted,100);text(x+12,y+h-14,"MEMORIES OF THIS PLACE",1,p->ui_muted);
}
static bool fullscreen(void){return window&&(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)!=0;}
static bool update_viewport(void){
    int w,h;if(!renderer||!SDL_GetRenderOutputSize(renderer,&w,&h)||w<=0||h<=0)return false;
    int scale=imax(1,imin(w/BASE_W,h/BASE_H));
    viewport_w=(w+scale-1)/scale;viewport_h=(h+scale-1)/scale;
    if(viewport_scale==scale)return true;
    if(!SDL_SetRenderScale(renderer,(float)scale,(float)scale))return false;
    viewport_scale=scale;return true;
}
static void toggle_fullscreen(void){if(window)SDL_SetWindowFullscreen(window,!fullscreen());}
static bool hit(float x,float y,int a,int b,int w,int h){return x>=a&&x<a+w&&y>=b&&y<b+h;}
static void ui_button(int x,int y,int w,int h,const char *label,bool selected,bool enabled){ui_button3(x,y,w,h,label,selected,enabled);}
static void help_button(void){ui_help_button();}
static void panel_frame(void){ui_panel_frame();}
static const char *time_label(void){return realm==1?"TIDE":realm==2?"ORBITAL NIGHT":realm==5?"SUBTERRANEAN":phase_name();}
static const char *toy_names[8]={"DRIFT LEAF","TURTLE RIDE","THRUSTER","SAND SAIL","ICE SLED","ECHO STONE","CLOUD KITE","GARDEN CART"};
static const char *toy_lines[8]={"A broad leaf catches a gentle breeze.","Follow the current on a turtle ride.","Tiny thrust carries you over the dust.","The sail leans into the desert wind.","Glide over the snow, then brake.","Soft waves travel through the cave.","The kite tugs in the sky breeze.","The cart rolls on its old bearings."};
static const char *weather_names[8][4]={
 {"CLEAR","RAIN","WIND","MIST"},{"CALM TIDE","NUTRIENT CURRENT","SWELL","STILL WATER"},{"STILL ORBIT","DUST DRIFT","SOLAR WIND","STARLIGHT"},
 {"CLEAR","COOL BREEZE","SAND WIND","GOLD LIGHT"},{"CLEAR","SOFT SNOW","FLURRIES","PALE SKY"},{"STILL","DRIPS","ECHO CURRENT","GLOW"},
 {"CLEAR","CLOUD DRIFT","GUSTS","SOFT LIGHT"},{"CLEAR","DRIZZLE","VENT DRAFT","WARM LIGHT"}};
static void info_panel(void){ui_info_panel();}
static void help_panel(void){
    static const char *keys[]={"WASD / ARROWS","SPACE","E / TAB","F","J","M","N / B","PLUS / MINUS","BRACKETS","Q / R","Z / X","C","H / ?","F11","ESC"};
    static const char *desc[]={"MOVE","TOGGLE AUTO","Next realm","INTERACT / FISH / CAMP","FIELD JOURNAL","MUTE ALL SOUND","RADIO / NEXT TRACK","MASTER VOLUME","RADIO VOLUME","ROTATE CAMERA","ZOOM / SCROLL","TOGGLE ACCESSORY","OPEN FIELD GUIDE","TOGGLE FULLSCREEN","CLOSE GUIDE"};
    int x=PX+14,y=PY+78;
    for(int i=0;i<15;i++){int yy=y+i*10;text(x,yy,keys[i],1,p->accent);text(x+144,yy,desc[i],1,p->ui);if(i<14)recta(x,yy+9,320,1,p->ui_muted,35);}
}
static void settings_panel(void){
    int x=PX+14,y=PY+78;char s[40];
    text(x,y+5,"Exploration",1,p->ui);ui_button(x+176,y,70,17,"Manual",!last_mode,true);ui_button(x+250,y,70,17,"Auto",last_mode,true);
    text(x,y+26,"World & display",1,p->ui);ui_button(x+176,y+21,74,17,"Next realm",false,true);ui_button(x+254,y+21,66,17,fullscreen()?"Windowed":"Fullscreen",false,true);
    bool active=sound_ready;
#ifdef EMBERWILD_AUDIO
    if(active){
        text(x,y+47,"All sound",1,p->ui);ui_button(x+176,y+42,144,17,ew_audio_muted()?"Muted":"On",!ew_audio_muted(),true);
        text(x,y+68,"Environment",1,p->ui);ui_button(x+176,y+63,144,17,ew_audio_ambient_muted()?"Off":"On",!ew_audio_ambient_muted(),true);
        text(x,y+89,"Radio",1,p->ui);ui_button(x+176,y+84,144,17,ew_audio_music_muted()?"Off":"On",!ew_audio_music_muted(),true);
        text(x,y+110,"Station",1,p->ui);ui_button(x+176,y+105,144,17,ew_audio_music_title(),false,true);
        snprintf(s,sizeof s,"Mix %d%%",(int)(ew_audio_volume()*100+.5f));text(x,y+131,s,1,p->ui);
        ui_button(x+176,y+126,36,17,"-",false,true);recta(x+216,y+132,64,5,p->rock_dark,240);rect(x+216,y+132,(int)(64*ew_audio_volume()),5,p->accent);
        ui_button(x+284,y+126,36,17,"+",false,true);
        snprintf(s,sizeof s,"Radio %d%%",(int)(ew_audio_music_volume()*100+.5f));text(x,y+152,s,1,p->ui);
        ui_button(x+176,y+147,36,17,"-",false,true);recta(x+216,y+153,64,5,p->rock_dark,240);rect(x+216,y+153,(int)(64*ew_audio_music_volume()),5,p->accent);
        ui_button(x+284,y+147,36,17,"+",false,true);
    }else
#endif
    {text(x,y+48,"AUDIO DEVICE UNAVAILABLE",1,p->ui_muted);text(x,y+62,"EXPLORATION CONTINUES SILENTLY",1,p->ui);}
    (void)s;
}
static void close_overlay(void){menu_open=false;journal_open=false;movement_latched=true;}
static int click_ui(float x,float y){
    if(hit(x,y,QX,QY,QS,QS)){if(menu_open||journal_open)close_overlay();else{menu_open=true;menu_tab=MENU_INFO;movement_latched=true;}return 0;}
    if(journal_open){if(hit(x,y,(W-304)/2+246,(H-180)/2+21,50,24))close_overlay();return 0;}
    if(!menu_open)return 0;
    if(hit(x,y,PX+PW-34,PY+10,20,20)){close_overlay();return 0;}
    for(int i=0;i<3;i++)if(hit(x,y,PX+14+i*108,PY+42,104,19)){menu_tab=i;return 0;}
    int bx=PX+14,by=PY+78;
    if(menu_tab==MENU_INFO&&hit(x,y,bx,by+136,320,17)){menu_open=false;journal_open=true;return 0;}
    if(menu_tab!=MENU_SETTINGS)return 0;
    if(hit(x,y,bx+176,by,70,17))return last_mode?16:0;
    if(hit(x,y,bx+250,by,70,17))return last_mode?0:16;
    if(hit(x,y,bx+176,by+21,74,17))return 32;
    if(hit(x,y,bx+254,by+21,66,17)){toggle_fullscreen();return 0;}
#ifdef EMBERWILD_AUDIO
    if(!sound_ready)return 0;
    if(hit(x,y,bx+176,by+42,144,17)){sound_muted=!ew_audio_muted();ew_audio_set_muted(sound_muted);}
    else if(hit(x,y,bx+176,by+63,144,17))ew_audio_set_ambient_muted(!ew_audio_ambient_muted());
    else if(hit(x,y,bx+176,by+84,144,17))ew_audio_set_music_muted(!ew_audio_music_muted());
    else if(hit(x,y,bx+176,by+105,144,17))ew_audio_cycle_station();
    else if(hit(x,y,bx+176,by+126,36,17))ew_audio_set_volume(fmaxf(0,ew_audio_volume()-0.05f));
    else if(hit(x,y,bx+284,by+126,36,17))ew_audio_set_volume(fminf(1,ew_audio_volume()+0.05f));
    else if(hit(x,y,bx+216,by+126,64,17))ew_audio_set_volume((x-bx-216)/64.f);
    else if(hit(x,y,bx+176,by+147,36,17))ew_audio_set_music_volume(fmaxf(0,ew_audio_music_volume()-0.05f));
    else if(hit(x,y,bx+284,by+147,36,17))ew_audio_set_music_volume(fminf(1,ew_audio_music_volume()+0.05f));
    else if(hit(x,y,bx+216,by+147,64,17))ew_audio_set_music_volume((x-bx-216)/64.f);
#endif
    return 0;
}
static void hud(int mode,int goal,int visits){
    last_mode=mode;last_goal=goal;(void)visits;
    if(menu_open){panel_frame();if(menu_tab==MENU_INFO)info_panel();else if(menu_tab==MENU_HELP)help_panel();else settings_panel();}
    else if(journal_open)journal();
    else {
    if(dialogue_npc>=0){
        // Actual NPC dialogue, fixed authored lines from the Blood core.
        int boxw=254,bx=(W-boxw)/2,by=H-75;
        recta(bx,by,boxw,42,p->ui_ink,237);rect(bx,by,2,42,npc_colors[realm][dialogue_npc]);
        char name[48];snprintf(name,sizeof name,"%s / %s",npc_names[realm][dialogue_npc],npc_roles[realm][dialogue_npc]);
        text(bx+9,by+6,name,1,p->accent);wrap_text(bx+9,by+20,npc_lines[realm][dialogue_npc][dialogue_line],38,p->ui);
    }else if(toy_active>840){
        int boxw=254,bx=(W-boxw)/2,by=H-62;
        recta(bx,by,boxw,34,p->ui_ink,226);rect(bx,by,2,34,p->accent2);
        text(bx+9,by+5,toy_names[realm],1,p->accent2);wrap_text(bx+9,by+16,toy_lines[realm],38,p->ui);
    }else if(observation>=0){
        int boxw=254,bx=(W-boxw)/2,by=H-75;
        recta(bx,by,boxw,42,p->ui_ink,230);rect(bx,by,2,42,p->accent2);
        text(bx+9,by+6,site_name(observation),1,p->accent2);
        wrap_text(bx+9,by+20,observation==5&&atlas_present()?"The old atlas marks distant trails.":observations[realm][observation],38,p->ui);
    }else if(activity_hint_code>0&&frame_tick<activity_hint_until){
        static const char *messages[]={"","Find a riverbank or wooded clearing.","Find a real water bank.","Find a dry woodland clearing.","Approach a resident, toy or landmark.","Camping - F to stop.","Fishing - F to stop.","Back to exploring.","Wait for calmer weather."};
        const char *message=messages[clamp(activity_hint_code,0,8)];
        int boxw=(int)ceilf(ui_text_measure(message,1))+24,bx=(W-boxw)/2,by=H-35;
        recta(bx,by,boxw,22,p->ui_ink,210);text(bx+12,by+6,message,1,p->ui);
    }
    }
    help_button();
}
typedef struct {int kind,x,y,tx,ty,id,heading,sort;} DrawItem;
static int compare(const void *a,const void *b){
    const DrawItem *x=a,*y=b;
    if(x->sort!=y->sort)return x->sort<y->sort?-1:1;
    if(x->kind!=y->kind)return x->kind-y->kind;
    return x->x-y->x;
}
static int frame_count=0,replay_frames=0,replay_realm=-1;
static bool metrics_only=false;
static int metrics_goal_x=0,metrics_goal_y=0,metrics_arrivals=0,metrics_failures=0,metrics_replans=0;
void ew_director_stats(int arrivals,int failures,int replans){metrics_arrivals=arrivals;metrics_failures=failures;metrics_replans=replans;}
static bool replay_auto=false,auto_sent=false,bench=false,replay_interact=false,interact_sent=false,replay_toy=false;
static int replay_toggle_every=0;
static const char *capture_path=NULL;
static double draw_ms=0,max_draw_ms=0;
static int env_int(const char *name,int fallback,int least,int most){
    const char *v=SDL_getenv(name);if(!v||!*v)return fallback;
    char *end;long i=strtol(v,&end,10);if(*end||i<least||i>most)return fallback;
    return (int)i;
}
int ew_init(void){
    replay_frames=env_int("EW_FRAMES",0,1,100000);metrics_only=replay_frames&&env_int("EW_METRICS",0,0,1)==1;outfits_enabled=replay_frames?env_int("EW_OUTFIT",1,0,1)!=0:true;view_turn=replay_frames?env_int("EW_VIEW",0,0,3):0;requested_zoom=replay_frames?env_int("EW_ZOOM",185,115,245)/100.f:1.85f;
    replay_realm=env_int("EW_REALM",-1,0,7);
    replay_auto=env_int("EW_AUTO",0,0,1)==1;auto_sent=false;replay_toggle_every=replay_frames?env_int("EW_TOGGLE_EVERY",0,600,60000):0;
    replay_interact=env_int("EW_INTERACT",0,0,1)==1;replay_toy=env_int("EW_TOY",0,0,1)==1;interact_sent=false;
    journal_open=false;menu_open=false;menu_tab=0;movement_latched=false;
    bench=env_int("EW_BENCH",0,0,1)==1;
    capture_path=SDL_getenv("EW_SCREENSHOT");capture_fast=replay_frames&&env_int("EW_CAPTURE_FAST",0,0,1)==1;capture_exit=replay_frames&&env_int("EW_CAPTURE_EXIT",0,0,1)==1;capture_ritual=replay_frames?env_int("EW_CAPTURE_ROUTINE",0,4,12):0;captured_ritual=false;
    if(capture_path&&*capture_path&&!replay_frames)replay_frames=180;
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)){SDL_Log("Emberwild SDL init failed: %s",SDL_GetError());return 1;}
    SDL_WindowFlags flags=SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY;
    maximize_test=replay_frames&&env_int("EW_MAXIMIZE_TEST",0,0,1)==1;
    if(replay_frames&&!maximize_test)flags|=SDL_WINDOW_HIDDEN;
    window=SDL_CreateWindow("Emberwild 3D",BASE_W*2,BASE_H*2,flags);
    if(!window){SDL_Log("Emberwild window failed: %s",SDL_GetError());SDL_Quit();return 1;}
    SDL_SetWindowMinimumSize(window,BASE_W,BASE_H);
    if(!replay_frames||maximize_test){
        // Cocoa's zoom/maximize can leave the original aspect ratio. Fit the
        // ordinary resizable window explicitly to the usable display bounds,
        // retaining the real title bar, menu bar and Dock, not a fullscreen space.
        SDL_Rect usable={0};int top=0,left=0,bottom=0,right=0;
        SDL_SyncWindow(window);SDL_GetWindowBordersSize(window,&top,&left,&bottom,&right);
        if(SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window),&usable)){
            SDL_SetWindowPosition(window,usable.x+left,usable.y+top);
            SDL_SetWindowSize(window,imax(BASE_W,usable.w-left-right),imax(BASE_H,usable.h-top-bottom));
            SDL_SyncWindow(window);
        }
        if(maximize_test){SDL_Delay(150);SDL_PumpEvents();SDL_SyncWindow(window);int ww=0,wh=0,wx=0,wy=0;SDL_GetWindowSize(window,&ww,&wh);SDL_GetWindowPosition(window,&wx,&wy);fprintf(stderr,"MAXIMIZED_TEST size=%dx%d usable=%dx%d borders=%d,%d,%d,%d position=%d,%d fullscreen=%d\n",ww,wh,usable.w,usable.h,top,left,bottom,right,wx,wy,!!(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN));}
    }
    if(replay_frames){int rw=env_int("EW_WIDTH",0,480,4000),rh=env_int("EW_HEIGHT",0,270,2400);if(rw&&rh)SDL_SetWindowSize(window,rw,rh);}
    renderer=SDL_CreateRenderer(window,NULL);
    if(!renderer){SDL_Log("Emberwild renderer failed: %s",SDL_GetError());SDL_DestroyWindow(window);window=NULL;SDL_Quit();return 1;}
    if(!SDL_SetRenderLogicalPresentation(renderer,0,0,SDL_LOGICAL_PRESENTATION_DISABLED)||!update_viewport()){
        SDL_Log("Emberwild viewport initialization failed: %s",SDL_GetError());
        SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);renderer=NULL;window=NULL;SDL_Quit();return 1;
    }
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    vsync=!replay_frames&&SDL_SetRenderVSync(renderer,1);
    if(replay_frames)SDL_SetRenderVSync(renderer,0);
    uint64_t c=SDL_GetPerformanceCounter();
    seed=env_int("EW_SEED",-1,0,2147483647);
    if(seed<0)seed=(int)(mix((uint32_t)c^(uint32_t)time(NULL))&0x7fffffffu);
    previous_counter=c;previous_frame=c;accumulator=0;camera_ready=false;frame_count=0;
    memset(animals,0,sizeof animals);memset(residents,0,sizeof residents);memset(tiles,GROUND,sizeof tiles);memset(landmark_meta,0,sizeof landmark_meta);
    p=&palettes[0];realm=0;face=0;draw_ms=0;max_draw_ms=0;
    day_phase=250;context_seen=false;discovery_pulse=false;transition_pulse=false;sound_muted=false;
    origin_x=origin_y=sector_x=sector_y=0;explore_seen=false;toy_active=0;toy_uses=encounters=0;routine_kind=routine_remaining=ground_moisture=routine_visits=first_routine=conversation_count=0;memset(routine_counts,0,sizeof routine_counts);last_routine_episode=-1;weather_transitions=weather_mask=day_mask=0;
#ifdef EMBERWILD_AUDIO
    dummy_audio_replay=replay_frames&&env_int("EW_AUDIO_TEST",0,0,1)==1;
    if(dummy_audio_replay){
        // Explicitly select and verify the dummy backend before opening any device.
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"dummy");
        const bool ready=SDL_InitSubSystem(SDL_INIT_AUDIO);
        const char *driver=SDL_GetCurrentAudioDriver();
        sound_ready=ready&&driver&&strcmp(driver,"dummy")==0&&ew_audio_init()!=0;
        if(!sound_ready)SDL_Log("Dummy audio replay unavailable; no speakers used");
    }else sound_ready=!replay_frames&&ew_audio_init()!=0;
    if(sound_ready)ew_audio_set_volume(0.25f);
#else
    sound_ready=false;
#endif
    return 0;
}
int ew_seed(void){return seed;}
void ew_realm(int value){
    activity_hint_code=activity_hint_until=0;
    if(realm!=clamp(value,0,7))transition_pulse=true;
    realm=clamp(value,0,7);p=&palettes[realm];
    context_seen=false;discovered_mask=0;wildlife_mask=0;observation=-1;nearest=-1;player_action=0;
    dialogue_npc=-1;dialogue_line=0;near_npc=-1;
    memset(animals,0,sizeof animals);memset(residents,0,sizeof residents);memset(tiles,GROUND,sizeof tiles);memset(landmark_meta,0,sizeof landmark_meta);
    camera_ready=false;face=0;origin_x=origin_y=0;region_valid=false;stream_pending=false;
}
void ew_region(int ox,int oy){
    if(region_valid&&abs(ox-origin_x)<REGION&&abs(oy-origin_y)<REGION){
        uint8_t next[REGION][REGION]={0},meta[REGION][REGION]={0};
        int left=imax(ox,origin_x),right=imin(ox+REGION,origin_x+REGION);
        int top=imax(oy,origin_y),bottom=imin(oy+REGION,origin_y+REGION);
        if(left<right&&top<bottom){
            for(int y=top;y<bottom;y++){
                size_t width=(size_t)(right-left);
                memcpy(&next[y-oy][left-ox],&tiles[y-origin_y][left-origin_x],width);
                memcpy(&meta[y-oy][left-ox],&landmark_meta[y-origin_y][left-origin_x],width);
            }
        }
        memcpy(tiles,next,sizeof tiles);memcpy(landmark_meta,meta,sizeof landmark_meta);
        stream_pending=ox!=origin_x||oy!=origin_y;
    }else{
        memset(tiles,GROUND,sizeof tiles);memset(landmark_meta,0,sizeof landmark_meta);
    }
    origin_x=ox;origin_y=oy;region_valid=true;context_seen=false;sector_atlas=false;
}
void ew_explore(int sx,int sy,int activity,int storage,int regions,int goal_x,int goal_y){
    metrics_goal_x=goal_x;metrics_goal_y=goal_y;
    if(sx!=sector_x||sy!=sector_y||!context_seen||!explore_seen){sector_atlas=false;int bx=sx*MAP,by=sy*MAP;for(int y=by;y<by+MAP&&!sector_atlas;y++)for(int x=bx;x<bx+MAP;x++)if(landmark_metadata(x,y)&16){sector_atlas=true;break;}}
    sector_x=sx;sector_y=sy;current_activity=clamp(activity,0,12);save_unavailable=storage!=0;regions_seen=imax(1,regions);explore_seen=true;
}
void ew_activity_hint(int code){
    activity_hint_code=clamp(code,0,8);activity_hint_until=frame_tick+360;
    if(replay_frames&&env_int("EW_CONTEXT_TEST",0,0,1)==1)fprintf(stderr,"CONTEXT_HINT code=%d\n",activity_hint_code);
}
int ew_start_tick(void){return replay_frames?env_int("EW_START_TICK",0,0,432000):0;}
void ew_routine(int kind,int remaining,int wetness,int episode){
    if(kind>=4&&kind<=12&&last_routine_episode!=episode){if(replay_frames&&env_int("EW_CONTEXT_TEST",0,0,1)==1)fprintf(stderr,"CONTEXT_START kind=%d realm=%d\n",kind,realm);last_routine_episode=episode;routine_visits++;routine_counts[kind]++;if(!first_routine)first_routine=kind;}
    routine_kind=kind>=4&&kind<=12?kind:0;routine_remaining=imax(0,remaining);ground_moisture=clamp(wetness,0,100);
}
void ew_life(int weather,int strength,int growth,int x,int y,int active,int phase){
    if(weather_mask&&weather_kind!=clamp(weather,0,3))weather_transitions++;weather_kind=clamp(weather,0,3);weather_mask|=1<<weather_kind;weather_power=clamp(strength,0,100);plant_growth=clamp(growth,0,100);
    if(active>0&&toy_active<=0){toy_uses++;discovery_pulse=true;}
    toy_world_x=x;toy_world_y=y;toy_active=imax(0,active);toy_phase=imax(0,phase);
}
void ew_tile(int x,int y,int kind){
    int dx=x-origin_x,dy=y-origin_y;if(dx>=0&&dx<REGION&&dy>=0&&dy<REGION)tiles[dy][dx]=(uint8_t)clamp(kind,0,7);
}
void ew_landmark(int x,int y,int index,int variant){
    int dx=x-origin_x,dy=y-origin_y;if(dx>=0&&dx<REGION&&dy>=0&&dy<REGION&&index>=0&&index<6){landmark_meta[dy][dx]=(uint8_t)((index+1)|(variant==1?16:0));if(variant==1&&floor_div(x,MAP)==sector_x&&floor_div(y,MAP)==sector_y)sector_atlas=true;}
}
void ew_animal(int id,int x,int y,int kind,int heading){
    if(id<0||id>=ACTORS)return;
    if(x==INT32_MIN||y==INT32_MIN){animals[id].valid=false;return;}
    int state=animals[id].state;
    animals[id]=(Actor){x,y,clamp(kind,0,3),heading<0?-1:1,state,true};
}
void ew_animal_state(int id,int state){
    if(id>=0&&id<ACTORS)animals[id].state=clamp(state,0,3);
}
void ew_context(int phase,int discovered,int wildlife,int observed,int close,int action){
    day_phase=clamp(phase,0,999);day_mask|=1<<(day_phase/250);
    discovered&=63;wildlife&=15;
    if(context_seen && observed>=0 && observation<0)encounters++;
    discovered_mask=discovered;wildlife_mask=wildlife;
    observation=clamp(observed,-1,5);nearest=clamp(close,-1,5);player_action=clamp(action,0,2);
    context_seen=true;
}
void ew_npc(int id,int x,int y,int state){
    if(id<0||id>=NPCS)return;
    if(x==INT32_MIN||y==INT32_MIN){residents[id].valid=false;return;}
    residents[id]=(Actor){x,y,0,1,clamp(state,0,2),true};
}
void ew_dialogue(int npc,int line,int closest){
    if(npc>=0&&dialogue_npc<0){encounters++;conversation_count++;}
    dialogue_npc=clamp(npc,-1,1);dialogue_line=clamp(line,0,2);near_npc=clamp(closest,-1,1);
}
static int camera_controls(int bits,int turn){
    int sx=((bits&2)?1:0)-((bits&1)?1:0),sy=((bits&8)?1:0)-((bits&4)?1:0);
    int wx=sx+sy,wy=sy-sx;
    for(int q=0;q<turn;q++){int z=wx;wx=wy;wy=-z;}
    return (bits&~15)|(wx<0?1:wx>0?2:0)|(wy<0?4:wy>0?8:0);
}
int ew_poll(void){
    int bits=0;
    if(replay_frames&&(frame_count>=replay_frames||(capture_exit&&captured_ritual)))return -1;
    update_viewport();
    if(replay_frames&&env_int("EW_CONTEXT_TEST",0,0,1)==1&&(frame_count==(replay_auto?1:12)||frame_count==36)){
        SDL_Event f={0};f.type=SDL_EVENT_KEY_DOWN;f.key.scancode=SDL_SCANCODE_F;f.key.windowID=SDL_GetWindowID(window);SDL_PushEvent(&f);
    }
    SDL_Event ev;
    bool captured=menu_open||journal_open;
    while(SDL_PollEvent(&ev)){
        if(ev.type==SDL_EVENT_QUIT||ev.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)return -1;
        if(ev.type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED||ev.type==SDL_EVENT_WINDOW_RESIZED){update_viewport();continue;}
        if(ev.type==SDL_EVENT_MOUSE_WHEEL&&!menu_open&&!journal_open&&!captured){requested_zoom=fminf(2.45f,fmaxf(1.15f,requested_zoom+ev.wheel.y*.14f));continue;}
        if(ev.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&ev.button.button==SDL_BUTTON_LEFT){
            if(SDL_ConvertEventToRenderCoordinates(renderer,&ev)){
                if(menu_open||journal_open||hit(ev.button.x,ev.button.y,QX,QY,QS,QS)){captured=true;if(hit(ev.button.x,ev.button.y,QX,QY,QS,QS))bits=0;bits|=click_ui(ev.button.x,ev.button.y);}
            }
            continue;
        }
        if(ev.type!=SDL_EVENT_KEY_DOWN||ev.key.repeat)continue;
        if(ev.key.scancode==SDL_SCANCODE_F11||(ev.key.scancode==SDL_SCANCODE_F&&(ev.key.mod&SDL_KMOD_GUI)&&(ev.key.mod&SDL_KMOD_CTRL))){toggle_fullscreen();captured=true;continue;}
        if(ev.key.scancode==SDL_SCANCODE_H||(ev.key.scancode==SDL_SCANCODE_SLASH&&(ev.key.mod&SDL_KMOD_SHIFT))){
            if(menu_open||journal_open)close_overlay();else{menu_open=true;menu_tab=MENU_INFO;movement_latched=true;}
            bits=0;captured=true;continue;
        }
        if(ev.key.scancode==SDL_SCANCODE_ESCAPE){
            if(menu_open||journal_open){close_overlay();bits=0;captured=true;}
            else if(!captured)return -1;
            continue;
        }
        if(menu_open||journal_open||captured){
            if(ev.key.scancode==SDL_SCANCODE_J&&journal_open)close_overlay();
            captured=true;continue;
        }
        if(ev.key.scancode==SDL_SCANCODE_C){outfits_enabled=!outfits_enabled;continue;}
        if(ev.key.scancode==SDL_SCANCODE_Z){requested_zoom=fmaxf(1.15f,requested_zoom-.17f);continue;}
        if(ev.key.scancode==SDL_SCANCODE_X){requested_zoom=fminf(2.45f,requested_zoom+.17f);continue;}
        if(ev.key.scancode==SDL_SCANCODE_Q){view_turn=(view_turn+3)%4;continue;}
        if(ev.key.scancode==SDL_SCANCODE_R){view_turn=(view_turn+1)%4;continue;}
        if(ev.key.scancode==SDL_SCANCODE_J){journal_open=true;movement_latched=true;captured=true;continue;}
        if(ev.key.scancode==SDL_SCANCODE_F)bits|=64;
#ifdef EMBERWILD_AUDIO
        if(sound_ready){
            if(ev.key.scancode==SDL_SCANCODE_M){sound_muted=!ew_audio_muted();ew_audio_set_muted(sound_muted);}
            if(ev.key.scancode==SDL_SCANCODE_N)ew_audio_set_music_muted(!ew_audio_music_muted());
            if(ev.key.scancode==SDL_SCANCODE_B)ew_audio_cycle_station();
            if(ev.key.scancode==SDL_SCANCODE_EQUALS)ew_audio_set_volume(fminf(1.f,ew_audio_volume()+0.05f));
            if(ev.key.scancode==SDL_SCANCODE_MINUS)ew_audio_set_volume(fmaxf(0.f,ew_audio_volume()-0.05f));
            if(ev.key.scancode==SDL_SCANCODE_RIGHTBRACKET)ew_audio_set_music_volume(fminf(1.f,ew_audio_music_volume()+0.05f));
            if(ev.key.scancode==SDL_SCANCODE_LEFTBRACKET)ew_audio_set_music_volume(fmaxf(0.f,ew_audio_music_volume()-0.05f));
        }
#endif
        if(ev.key.scancode==SDL_SCANCODE_SPACE)bits|=16;
        if(ev.key.scancode==SDL_SCANCODE_E||ev.key.scancode==SDL_SCANCODE_TAB)bits|=32;
    }
    if(replay_frames){
        if(frame_count==replay_frames-2){int tab=env_int("EW_MENU",0,0,3);if(tab){menu_open=true;journal_open=false;menu_tab=tab-1;}else if(env_int("EW_JOURNAL",0,0,1)==1){journal_open=true;}}
#ifdef EMBERWILD_AUDIO
        if(dummy_audio_replay&&sound_ready){
            if(frame_count==20)ew_audio_cycle_station();
            if(frame_count==30)ew_audio_set_music_muted(1);
            if(frame_count==45)ew_audio_set_music_muted(0);
            if(frame_count==60)ew_audio_set_muted(1);
            if(frame_count==75)ew_audio_set_muted(0);
            if(frame_count==90)ew_audio_set_music_volume(0.35f);
        }
#endif
        if(replay_realm>=0&&realm!=replay_realm)bits|=32;
        else if(replay_auto&&!auto_sent){bits|=16;auto_sent=true;}
        else if(replay_auto&&replay_toggle_every&&frame_count>=replay_toggle_every&&(frame_count%replay_toggle_every==0||frame_count%replay_toggle_every==120))bits|=16;
        if(replay_toy&&!replay_auto&&(replay_realm<0||realm==replay_realm)&&toy_world_x!=INT32_MIN&&toy_world_y!=INT32_MIN){
            long long dx=(long long)toy_world_x-last_player_x,dy=(long long)toy_world_y-last_player_y;
            if(!interact_sent&&llabs(dx)+llabs(dy)<6000){bits|=64;interact_sent=true;}
            else if(!interact_sent){if(llabs(dx)>300)bits|=dx>0?2:1;if(llabs(dy)>300)bits|=dy>0?8:4;}
            else if(toy_active>0&&toy_active<920)bits|=2;
        }
        if(replay_interact&&!interact_sent&&frame_count>12&&(nearest>=0||near_npc>=0||(toy_world_x!=INT32_MIN&&llabs((long long)toy_world_x-last_player_x)+llabs((long long)toy_world_y-last_player_y)<6144))){bits|=64;interact_sent=true;}
        return bits;
    }
    const bool *keys=SDL_GetKeyboardState(NULL);
    if(menu_open||journal_open||captured)return bits;
    if(movement_latched){
        if(keys[SDL_SCANCODE_LEFT]||keys[SDL_SCANCODE_A]||keys[SDL_SCANCODE_RIGHT]||keys[SDL_SCANCODE_D]||keys[SDL_SCANCODE_UP]||keys[SDL_SCANCODE_W]||keys[SDL_SCANCODE_DOWN]||keys[SDL_SCANCODE_S])return bits;
        movement_latched=false;
    }
    if(keys[SDL_SCANCODE_LEFT]||keys[SDL_SCANCODE_A])bits|=1;
    if(keys[SDL_SCANCODE_RIGHT]||keys[SDL_SCANCODE_D])bits|=2;
    if(keys[SDL_SCANCODE_UP]||keys[SDL_SCANCODE_W])bits|=4;
    if(keys[SDL_SCANCODE_DOWN]||keys[SDL_SCANCODE_S])bits|=8;
    return camera_controls(bits,view_turn);
}
int ew_steps(void){
    if(menu_open||journal_open){previous_counter=SDL_GetPerformanceCounter();accumulator=0;return 0;}
    if(replay_frames)return 2; // deterministic 60-fps visual replay
    uint64_t now=SDL_GetPerformanceCounter();double hz=(double)SDL_GetPerformanceFrequency();
    double dt=(double)(now-previous_counter)/hz;previous_counter=now;
    if(dt>0.0666667)dt=0.0666667;accumulator+=dt;
    int n=(int)(accumulator*120.0);if(n>8)n=8;
    accumulator-=(double)n/120.0;if(accumulator<0)accumulator=0;
    return n;
}
void ew_draw(int x,int y,int vx,int vy,int mode,int goal,int visits,int tick){
    if(!renderer)return;
    update_viewport();
    uint64_t start=SDL_GetPerformanceCounter();
    frame_tick=tick;last_player_x=x;last_player_y=y;
    double wx=(double)x/256.0,wy=(double)y/256.0;
    double target_x=wx-W*0.5,target_y=wy-H*0.5;
    if(!camera_ready){camera_x=target_x;camera_y=target_y;camera_ready=true;}
    else{camera_x+=(target_x-camera_x)*0.19f;camera_y+=(target_y-camera_y)*0.19f;}
    camx=(int)lround(camera_x);camy=(int)lround(camera_y);
    last_color=0xffffffffu;last_alpha=0;drawcolor(p->grass[0],255);SDL_RenderClear(renderer);
    int tx0=floor_div(camx,TILE)-1,ty0=floor_div(camy,TILE)-1,tx1=floor_div(camx+W,TILE)+1,ty1=floor_div(camy+H,TILE)+3;
    DrawItem list[8192];int count=0;
    // The ground pass is strictly underneath all characters/objects.
    for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++){
        int sx=tx*TILE-camx,sy=ty*TILE-camy,k=tile_at(tx,ty);
        floor_tile(tx,ty,sx,sy,k);
        if(k==GROUND)tiny_detail(tx,ty,sx,sy);
        if(k==FIELD && plant_growth>45 && hash(tx,ty,498)%100<(uint32_t)plant_growth){
            int px=sx+4+(int)(hash(tx,ty,499)%9);int py=sy+6;
            if(realm!=2&&realm!=7){pixel(px,py,p->plant_hi);if(plant_growth>70)pixel(px+1,py-1,p->accent2);}
        }
        if((k==TREE||k==ROCK||k==LANDMARK)&&count<8000)
            list[count++]=(DrawItem){k,sx+8,sy+14,tx,ty,0,0,sy+14};
    }
    habitat_floor_atmosphere();

    if(toy_world_x!=INT32_MIN && toy_world_y!=INT32_MIN){
        int xx=(int)lround(toy_world_x/256.0)-camx,yy=(int)lround(toy_world_y/256.0)-camy;
        if(xx>=-20&&xx<W+20&&yy>=-20&&yy<H+20){
            oval_a(xx,yy+4,10,3,p->shadow,105);
            switch(realm){
            case 0: oval(xx,yy,11,5,0x758e43);line(xx-8,yy+1,xx+7,yy-2,0xc0bd6d);break;
            case 1: oval(xx,yy,9,5,0x869b5b);oval(xx+8,yy-1,4,3,0xb7bd79);rect(xx-6,yy-5,3,2,p->plant_light);rect(xx-6,yy+4,3,2,p->plant_light);break;
            case 2: rect(xx-9,yy-3,18,6,p->rock_hi);rect(xx-7,yy+2,4,3,p->accent);rect(xx+3,yy+2,4,3,p->accent);if(toy_active)line(xx-6,yy+5,xx-6,yy+9,p->accent2);break;
            case 3: rect(xx-9,yy,18,3,p->bridge);line(xx,yy,xx,yy-14,p->ink);triangle(xx+4,yy-15,9,12,p->accent2);break;
            case 4: rect(xx-9,yy-1,18,4,p->bridge_hi);rect(xx-7,yy+4,16,2,p->bridge_dark);break;
            case 5: oval(xx,yy,8,4,p->rock_hi);pixel(xx,yy-1,p->accent);if(toy_active){int r=5+toy_phase%72/5;oval_a(xx,yy,r,r/2,p->accent2,48);}break;
            case 6: line(xx,yy,xx+9,yy-21,p->ui_muted);triangle(xx+9,yy-28,10,12,p->accent);break;
            default: rect(xx-10,yy-4,20,7,p->bridge_dark);rect(xx-8,yy-3,16,4,p->bridge_hi);oval(xx-6,yy+4,3,2,p->ink);oval(xx+6,yy+4,3,2,p->ink);break;
            }
        }
    }
    for(int i=0;i<ACTORS;i++)if(animals[i].valid){
        int sx=(int)lround(animals[i].px/256.0)-camx,sy=(int)lround(animals[i].py/256.0)-camy;
        if(sx>=-25&&sx<W+25&&sy>=-35&&sy<H+25&&count<8191)
            list[count++]=(DrawItem){10,sx,sy,animals[i].kind,0,i,animals[i].heading,sy};
    }
    for(int i=0;i<NPCS;i++)if(residents[i].valid){
        int rx=(int)lround(residents[i].px/256.0)-camx,ry=(int)lround(residents[i].py/256.0)-camy;
        if(rx>=-25&&rx<W+25&&ry>=-35&&ry<H+25&&count<8191)
            list[count++]=(DrawItem){12,rx,ry,0,0,i,0,ry};
    }
    int sx=(int)lround(wx)-camx,sy=(int)lround(wy)-camy;
    list[count++]=(DrawItem){11,sx,sy,0,0,0,0,sy};
    qsort(list,(size_t)count,sizeof list[0],compare);
    for(int i=0;i<count;i++){
        DrawItem d=list[i];
        if(d.kind==TREE)tree(d.x,d.y,d.tx,d.ty);
        else if(d.kind==ROCK)rock(d.x,d.y,d.tx,d.ty);
        else if(d.kind==LANDMARK)landmark(d.x,d.y,d.tx,d.ty);
        else if(d.kind==10)fauna(d.id,d.x,d.y,d.tx,d.heading,animals[d.id].state);
        else if(d.kind==11)wanderer(d.x,d.y,vx,vy);
        else if(d.kind==12)resident(d.id,d.x,d.y,residents[d.id].state);
    }
    world_grade();ambient_life();
    if(weather_power>15&&(weather_kind==1||weather_kind==2)){
        int stride=weather_kind==2?72:64;
        for(int i=0;i<W/stride+1;i++){
            int xx=posmod(i*stride+frame_tick/6,W),yy=posmod(i*83+frame_tick/9,H);
            Color color=realm==3?0xffd39b:realm==4?0xf0f6ff:p->accent2;
            if(realm==4)recta(xx,yy,2,2,color,(uint8_t)(weather_power/2));
            else line_a(xx,yy,xx+3,yy+6,color,(uint8_t)(weather_power/2));
        }
    }
    // Keep a tiny location cue only when a taller foreground object hides
    // the player, preserving actual depth sorting during exploration.
    bool occluded=false;
    for(int i=0;i<count;i++)if(list[i].kind>=TREE&&list[i].kind<=LANDMARK&&list[i].sort>sy&&
        abs(list[i].x-sx)<11&&list[i].y-30<sy-10){occluded=true;break;}
    if(occluded){line(sx-2,sy-27,sx,sy-24,p->accent);line(sx,sy-24,sx+2,sy-27,p->accent);}
    hud(mode,goal,visits);
#ifdef EMBERWILD_AUDIO
    if(sound_ready){float movement=fminf(1.f,sqrtf((float)vx*vx+(float)vy*vy)/224.f);ew_audio_update(realm,(menu_open||journal_open)?0:movement,discovery_pulse,transition_pulse);}
#endif
    discovery_pulse=false;transition_pulse=false;
    frame_count++;
    if(capture_path&&*capture_path&&frame_count==replay_frames){
        SDL_PathInfo info;
        if(SDL_GetPathInfo(capture_path,&info)){SDL_Log("Capture already exists; not overwritten");}
        else{
            SDL_Surface *surf=SDL_RenderReadPixels(renderer,NULL);
            if(surf){if(!SDL_SaveBMP(surf,capture_path))SDL_Log("Capture failed: %s",SDL_GetError());SDL_DestroySurface(surf);}
            else SDL_Log("Capture read failed: %s",SDL_GetError());
        }
    }
    SDL_RenderPresent(renderer);
    uint64_t end=SDL_GetPerformanceCounter();double ms=(double)(end-start)*1000.0/(double)SDL_GetPerformanceFrequency();
    draw_ms+=ms;if(ms>max_draw_ms)max_draw_ms=ms;
    if(frame_count>1){
        double frame_ms=(double)(end-previous_frame)*1000.0/(double)SDL_GetPerformanceFrequency();
        whole_ms+=frame_ms;whole_frames++;if(frame_ms>max_whole_ms)max_whole_ms=frame_ms;
        if(stream_pending){stream_frames++;if(frame_ms>max_stream_ms)max_stream_ms=frame_ms;stream_pending=false;}
    }
    if(!vsync&&!replay_frames){
        uint64_t freq=SDL_GetPerformanceFrequency();double elapsed=(double)(end-previous_frame)/(double)freq;
        if(elapsed<1.0/60.0)SDL_Delay((uint32_t)((1.0/60.0-elapsed)*1000.0));
    }
    previous_frame=SDL_GetPerformanceCounter();
}
void ew_shutdown(void){
    if(bench&&frame_count){
        fprintf(stderr,"Emberwild SDL frames=%d mean=%.3fms max=%.3fms renderer=%s\n",frame_count,draw_ms/frame_count,max_draw_ms,renderer?SDL_GetRendererName(renderer):"none");
        if(whole_frames)fprintf(stderr,"Emberwild full frame mean=%.3fms max=%.3fms stream_updates=%d stream_max=%.3fms sector=%d,%d toy_uses=%d encounters=%d regions=%d routines=%d wetness=%d active_routine=%d remaining=%d\n",whole_ms/whole_frames,max_whole_ms,stream_frames,max_stream_ms,sector_x,sector_y,toy_uses,encounters,regions_seen,routine_visits,ground_moisture,routine_kind,routine_remaining);
    }
    if(renderer){SDL_DestroyRenderer(renderer);renderer=NULL;}
    if(window){SDL_DestroyWindow(window);window=NULL;}
#ifdef EMBERWILD_AUDIO
    if(sound_ready){
        if(dummy_audio_replay)fprintf(stderr,"Emberwild dummy audio controls: station=%d music_mute=%d mute=%d radio_gain=%.2f mix_gain=%.2f\n",ew_audio_music_station(),ew_audio_music_muted(),ew_audio_muted(),ew_audio_music_volume(),ew_audio_volume());
        ew_audio_release();
    }
#endif
    sound_ready=false;
    SDL_Quit();
}

void ew_world_seed(int s){seed=s;}
