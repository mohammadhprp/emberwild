// Original Emberwild geometry preview. The Blood engine is unchanged. This
// renderer uses explicit xyz mesh faces and a real per-pixel depth buffer.
// Orthographic projection and flat directional lighting yield a tiny diorama.
// SDL3 Metal presents the bounded CPU raster; no external assets or runtime.
#include <stdbool.h>
static int view_turn=0;
static bool outfits_enabled=true;
static float requested_zoom=1.85f;
static float ui_text_measure(const char *s,int scale);
static bool ui_text_paint(int x,int y,const char *s,int scale,unsigned c);
static void ui_help_button(void);
static void ui_panel_frame(void);
static void ui_button3(int x,int y,int w,int h,const char *label,bool selected,bool enabled);
static bool ui_journal(void);
static void ui_info_panel(void);
#define ew_draw ew_draw_legacy
#define ew_shutdown ew_shutdown_legacy
#include "native.c"
#undef ew_draw
#undef ew_shutdown
#include <float.h>
#include <CoreText/CoreText.h>
#include <CoreGraphics/CoreGraphics.h>

#define GEOM_SCALE scene_zoom
static float scene_zoom=1.85f;
static float raster_scale=2.f;
#define SIN_TILT 0.61f
#define COS_TILT 0.7924f
#define COS45 0.70710678f
#define MAX_PIXELS (4096u*2048u)
typedef struct {float x,y,z;} Vec3;
typedef struct {float x,y,d;} Projected;
static uint32_t *pixels3=NULL;
static float *depth3=NULL;
static SDL_Texture *scene_texture=NULL;
static int raster_w=0,raster_h=0;
static double focus_x,focus_y;
static bool raster_failed=false;
static float shadow_factor=.86f;
static int triangles3=0,peak_triangles3=0;
static double raster_ms=0,max_raster_ms=0;static int raster_frames=0;
static float camera_angle=0,view_cos=1,view_sin=0;
static bool prepare_raster(void){
    raster_scale=(W<=800&&H<=600)?2.f:1.f;
    int rw=(int)(W*raster_scale),rh=(int)(H*raster_scale);
    if(rw==raster_w&&rh==raster_h&&scene_texture)return true;
    if(rw<=0||rh<=0||(size_t)rw*(size_t)rh>MAX_PIXELS)return false;
    const size_t count=(size_t)rw*rh;
    uint32_t *color=malloc(count*sizeof(*color));float *zbuf=malloc(count*sizeof(*zbuf));
    SDL_Texture *tex=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,rw,rh);
    if(!color||!zbuf||!tex){free(color);free(zbuf);if(tex)SDL_DestroyTexture(tex);return false;}
    if(scene_texture)SDL_DestroyTexture(scene_texture);
    free(pixels3);free(depth3);pixels3=color;depth3=zbuf;scene_texture=tex;
    raster_w=rw;raster_h=rh;
    SDL_SetTextureScaleMode(tex,SDL_SCALEMODE_LINEAR);SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_NONE);
    return true;
}
static Projected project(Vec3 a){
    float x=(float)((double)a.x-focus_x),y=(float)((double)a.y-focus_y);
    float rx=x*view_cos-y*view_sin,ry=x*view_sin+y*view_cos;x=rx;y=ry;
    float right=(x-y)*COS45,forward=(x+y)*COS45;
    return (Projected){raster_w*.5f+right*GEOM_SCALE*raster_scale,raster_h*.52f+(forward*SIN_TILT-a.z*COS_TILT)*GEOM_SCALE*raster_scale,forward*COS_TILT+a.z*SIN_TILT};
}
static Color scale_color(Color c,float factor){
    unsigned r=(c>>16)&255,g=(c>>8)&255,b=c&255;
    return RGB(clamp((int)(r*factor+.5f),0,255),clamp((int)(g*factor+.5f),0,255),clamp((int)(b*factor+.5f),0,255));
}
static Color blend_color(Color a,Color b,float t){
    int r=(int)(((a>>16)&255)*(1-t)+((b>>16)&255)*t),g=(int)(((a>>8)&255)*(1-t)+((b>>8)&255)*t),bl=(int)((a&255)*(1-t)+(b&255)*t);
    return RGB(r,g,bl);
}
static float edge3(Projected a,Projected b,float x,float y){return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);}
// All faces participate in the depth buffer. Shadows are a separate pass
// against the terrain and never modify depth; no painter-order artifacts.
static void raster_tri(Projected a,Projected b,Projected c,Color color,bool shadow){
    float area=edge3(a,b,c.x,c.y);if(fabsf(area)<.00001f)return;
    if(area<0){Projected swap=b;b=c;c=swap;area=-area;}
    int x0=imax(0,(int)floorf(fminf(a.x,fminf(b.x,c.x)))),x1=imin(raster_w-1,(int)ceilf(fmaxf(a.x,fmaxf(b.x,c.x))));
    int y0=imax(0,(int)floorf(fminf(a.y,fminf(b.y,c.y)))),y1=imin(raster_h-1,(int)ceilf(fmaxf(a.y,fmaxf(b.y,c.y))));
    if(x1<x0||y1<y0)return;
    triangles3++;
    float inv=1.0f/area,eps=-.002f;
    float p0=edge3(b,c,x0+.5f,y0+.5f),p1=edge3(c,a,x0+.5f,y0+.5f),p2=edge3(a,b,x0+.5f,y0+.5f);
    float dx0=b.y-c.y,dx1=c.y-a.y,dx2=a.y-b.y,dy0=c.x-b.x,dy1=a.x-c.x,dy2=b.x-a.x;
    const uint32_t rgb=0xff000000u|color;
    for(int y=y0;y<=y1;y++){
        float e0=p0,e1=p1,e2=p2;size_t off=(size_t)y*raster_w+x0;
        for(int x=x0;x<=x1;x++,off++){
            if(e0>=eps&&e1>=eps&&e2>=eps){float d=(a.d*e0+b.d*e1+c.d*e2)*inv;
                if(d>=depth3[off]-.0001f){if(shadow){pixels3[off]=0xff000000u|scale_color(pixels3[off]&0xffffffu,shadow_factor);}else{pixels3[off]=rgb;depth3[off]=d;}}
            }e0+=dx0;e1+=dx1;e2+=dx2;
        }p0+=dy0;p1+=dy1;p2+=dy2;
    }
}
// Smooth shading is reserved for the traveler and close animals. Terrain
// remains faceted to retain the calm handcrafted miniature style.
static void raster_lit(Projected a,Projected b,Projected c,Color color,float la,float lb,float lc){
    float area=edge3(a,b,c.x,c.y);if(fabsf(area)<.00001f)return;
    if(area<0){Projected swap=b;b=c;c=swap;float ls=lb;lb=lc;lc=ls;area=-area;}
    int x0=imax(0,(int)floorf(fminf(a.x,fminf(b.x,c.x)))),x1=imin(raster_w-1,(int)ceilf(fmaxf(a.x,fmaxf(b.x,c.x))));
    int y0=imax(0,(int)floorf(fminf(a.y,fminf(b.y,c.y)))),y1=imin(raster_h-1,(int)ceilf(fmaxf(a.y,fmaxf(b.y,c.y))));
    if(x1<x0||y1<y0)return;triangles3++;
    float inv=1.f/area,p0=edge3(b,c,x0+.5f,y0+.5f),p1=edge3(c,a,x0+.5f,y0+.5f),p2=edge3(a,b,x0+.5f,y0+.5f);
    float dx0=b.y-c.y,dx1=c.y-a.y,dx2=a.y-b.y,dy0=c.x-b.x,dy1=a.x-c.x,dy2=b.x-a.x;
    for(int y=y0;y<=y1;y++){
        float e0=p0,e1=p1,e2=p2;size_t off=(size_t)y*raster_w+x0;
        for(int x=x0;x<=x1;x++,off++){
            if(e0>=-.002f&&e1>=-.002f&&e2>=-.002f){float d=(a.d*e0+b.d*e1+c.d*e2)*inv;
                if(d>=depth3[off]-.0001f){float l=(la*e0+lb*e1+lc*e2)*inv;pixels3[off]=0xff000000u|scale_color(color,l);depth3[off]=d;}}
            e0+=dx0;e1+=dx1;e2+=dx2;
        }p0+=dy0;p1+=dy1;p2+=dy2;
    }
}
static void lit_surface(Projected a,Projected b,Projected c,Color col,float la,float lb,float lc,bool smooth){
    if(smooth)raster_lit(a,b,c,col,la,lb,lc);else raster_tri(a,b,c,scale_color(col,(la+lb+lc)/3.f),false);
}
static float illumination(float nx,float ny,float nz){
    float l=fmaxf(0,nx*(-.44f)+ny*(-.31f)+nz*.842f);
    // Ambient fill prevents black backfaces; top light warms the miniature.
    return .66f+.48f*l+.035f*fmaxf(0,nz);
}
// Rotated ellipsoid with normal-derived shading. The mesh contains explicit
// xyz rings and true depth; faceted vegetation and smooth traveler use the
// same kernel. seg/rings are bounded and precomputed per process.
static void ellipse_mesh(float x,float y,float z,float rx,float ry,float rz,float yaw,Color c,int seg,int rings,bool smooth){
    Projected v[13][17];float lighting[13][17];if(seg>16||rings>12||seg<3||rings<3)return;
    float cs=cosf(yaw),sn=sinf(yaw);
    for(int j=0;j<=rings;j++){
        float lat=-1.570796327f+3.141592654f*j/rings,cl=cosf(lat),sl=sinf(lat);
        for(int i=0;i<seg;i++){
            float ang=6.283185307f*i/seg,ax=cosf(ang)*cl,ay=sinf(ang)*cl;
            float ox=ax*rx,oy=ay*ry;
            v[j][i]=project((Vec3){x+ox*cs-oy*sn,y+ox*sn+oy*cs,z+sl*rz});
            // Correct ellipsoid normal: inverse scale before normalization.
            float nx=ax/fmaxf(rx,.01f),ny=ay/fmaxf(ry,.01f),nz=sl/fmaxf(rz,.01f),l=sqrtf(nx*nx+ny*ny+nz*nz);
            if(l>0){nx/=l;ny/=l;nz/=l;}
            lighting[j][i]=illumination(nx*cs-ny*sn,nx*sn+ny*cs,nz);
        }
        v[j][seg]=v[j][0];lighting[j][seg]=lighting[j][0];
    }
    for(int j=0;j<rings;j++)for(int i=0;i<seg;i++){
        lit_surface(v[j][i],v[j][i+1],v[j+1][i+1],c,lighting[j][i],lighting[j][i+1],lighting[j+1][i+1],smooth);
        lit_surface(v[j][i],v[j+1][i+1],v[j+1][i],c,lighting[j][i],lighting[j+1][i+1],lighting[j+1][i],smooth);
    }
}
static void orb(float x,float y,float z,float rx,float ry,float rz,Color color){ellipse_mesh(x,y,z,rx,ry,rz,0,color,8,5,false);}
static void tri3(Vec3 a,Vec3 b,Vec3 c,Color col){raster_tri(project(a),project(b),project(c),col,false);}
static void quad3(Vec3 a,Vec3 b,Vec3 c,Vec3 d,Color col,bool shadow){Projected pa=project(a),pb=project(b),pc=project(c),pd=project(d);raster_tri(pa,pb,pc,col,shadow);raster_tri(pa,pc,pd,col,shadow);}
static void plane3(float x,float y,float z,float w,float h,Color c){quad3((Vec3){x,y,z},(Vec3){x+w,y,z},(Vec3){x+w,y+h,z},(Vec3){x,y+h,z},c,false);}
static void shade_plane(float x,float y,float w,float h){
    // Two soft elliptical contact/cast lobes projected along the fixed sun.
    float cx=x+w*.53f+1.6f,cy=y+h*.52f+1.0f;
    for(int ring=0;ring<2;ring++){
        float rx=w*(ring==0?.66f:.43f),ry=h*(ring==0?.59f:.39f);shadow_factor=ring==0?.94f:.87f;
        Projected center=project((Vec3){cx,cy,.045f+ring*.001f});
        for(int i=0;i<10;i++){float a=6.283185307f*i/10,b=6.283185307f*(i+1)/10;
            raster_tri(center,project((Vec3){cx+cosf(a)*rx,cy+sinf(a)*ry,.045f+ring*.001f}),project((Vec3){cx+cosf(b)*rx,cy+sinf(b)*ry,.045f+ring*.001f}),0,true);}
    }
}
// A frustum is an actual closed six-face mesh, with separate surface normals.
// Bottom/top footprints may differ; pyramidal foliage and roofs use this.
static void frustum(float x,float y,float z,float w,float h,float topw,float toph,float height,Color c){
    float x0=x-w*.5f,x1=x+w*.5f,y0=y-h*.5f,y1=y+h*.5f;
    float X0=x-topw*.5f,X1=x+topw*.5f,Y0=y-toph*.5f,Y1=y+toph*.5f,Z=z+height;
    Vec3 a={x0,y0,z},b={x1,y0,z},d={x0,y1,z},e={x1,y1,z};
    Vec3 A={X0,Y0,Z},B={X1,Y0,Z},D={X0,Y1,Z},E={X1,Y1,Z};
    // Fixed world-space sunlight from northwest; rotate camera independently.
    quad3(a,b,B,A,scale_color(c,.83f),false);quad3(d,D,E,e,scale_color(c,.66f),false);
    quad3(a,A,D,d,scale_color(c,.94f),false);quad3(b,e,E,B,scale_color(c,.73f),false);
    if(topw>.01f&&toph>.01f)quad3(A,B,E,D,scale_color(c,1.10f),false);
}
static void box3(float x,float y,float z,float w,float h,float height,Color c){frustum(x,y,z,w,h,w,h,height,c);}
static void roof3(float x,float y,float z,float w,float h,float height,Color c){
    // Gabled roof with a genuine ridge, not a billboard triangle.
    Vec3 a={x-w/2,y-h/2,z},b={x+w/2,y-h/2,z},d={x-w/2,y+h/2,z},e={x+w/2,y+h/2,z};
    Vec3 l={x-w/2,y,z+height},r={x+w/2,y,z+height};
    quad3(a,b,r,l,scale_color(c,1.08f),false);quad3(d,l,r,e,scale_color(c,.74f),false);
    tri3(a,l,d,scale_color(c,.91f));tri3(b,e,r,scale_color(c,.72f));
    // Narrow roof standing seams follow each true sloped polygon.
    for(int i=1;i<5;i++){float u=x-w/2+w*i/5;
        quad3((Vec3){u,y-h/2,z+.035f},(Vec3){u+.32f,y-h/2,z+.035f},(Vec3){u+.32f,y,z+height+.035f},(Vec3){u,y,z+height+.035f},scale_color(c,1.18f),false);
        quad3((Vec3){u,y,z+height+.035f},(Vec3){u+.32f,y,z+height+.035f},(Vec3){u+.32f,y+h/2,z+.035f},(Vec3){u,y+h/2,z+.035f},scale_color(c,.85f),false);}
    box3(x,y,z+height,w+.4f,.55f,.5f,scale_color(c,.88f));
}
#include "voxel_art.inc"
// Render a subtle transparent pane without depth writes; only front visor
// surfaces are composited, and nearer scene geometry still occludes glass.
static void glass_triangle(Projected a,Projected b,Projected c,Color color,float alpha){
    float area=edge3(a,b,c.x,c.y);if(fabsf(area)<.00001f)return;if(area<0){Projected swap=b;b=c;c=swap;area=-area;}
    int x0=imax(0,(int)floorf(fminf(a.x,fminf(b.x,c.x)))),x1=imin(raster_w-1,(int)ceilf(fmaxf(a.x,fmaxf(b.x,c.x))));int y0=imax(0,(int)floorf(fminf(a.y,fminf(b.y,c.y)))),y1=imin(raster_h-1,(int)ceilf(fmaxf(a.y,fmaxf(b.y,c.y))));if(x1<x0||y1<y0)return;
    float inv=1.f/area,p0=edge3(b,c,x0+.5f,y0+.5f),p1=edge3(c,a,x0+.5f,y0+.5f),p2=edge3(a,b,x0+.5f,y0+.5f);float dx0=b.y-c.y,dx1=c.y-a.y,dx2=a.y-b.y,dy0=c.x-b.x,dy1=a.x-c.x,dy2=b.x-a.x;
    for(int y=y0;y<=y1;y++){float e0=p0,e1=p1,e2=p2;size_t off=(size_t)y*raster_w+x0;for(int x=x0;x<=x1;x++,off++){
        if(e0>=0&&e1>=0&&e2>=0){float d=(a.d*e0+b.d*e1+c.d*e2)*inv;if(d>=depth3[off]-.01f)pixels3[off]=0xff000000u|blend_color(pixels3[off]&0xffffffu,color,alpha);}e0+=dx0;e1+=dx1;e2+=dx2;
    }p0+=dy0;p1+=dy1;p2+=dy2;}
}
static void visor_glass(float x,float y,float z,float cell,float fx,float fy){
    float lx=fy,ly=-fx;int rows=(int)(sizeof helmet_rows/sizeof helmet_rows[0]);
    for(int r=0;r<rows;r++){const char *line=helmet_rows[r];int n=(int)strlen(line),left=0,right=n-1;while(left<n&&line[left]=='.')left++;while(right>left&&line[right]=='.')right--;if(right-left<2)continue;
        float a=(left+1-29*.5f)*cell,b=(right-29*.5f)*cell,lo=(rows-1-r)*cell,hi=lo+cell;
        Projected p0=project((Vec3){x+lx*a,y+ly*a,z+lo}),p1=project((Vec3){x+lx*b,y+ly*b,z+lo}),p2=project((Vec3){x+lx*b,y+ly*b,z+hi}),p3=project((Vec3){x+lx*a,y+ly*a,z+hi});glass_triangle(p0,p1,p2,0xa0e0e5,.085f);glass_triangle(p0,p2,p3,0xa0e0e5,.085f);
    }
}
static bool visible3(float x,float y,float margin){Projected a=project((Vec3){x,y,0});margin*=raster_scale;return a.x>=-margin&&a.x<=raster_w+margin&&a.y>=-margin&&a.y<=raster_h+margin;}
static Color ground_color(int tx,int ty,int kind){
    unsigned h=hash(floor_div(tx,3),floor_div(ty,3),913);Color c=blend_color(p->grass[0],p->grass[h%4],.34f);
    c=blend_color(c,p->grass_light,(hash(tx,ty,33)%7)*.006f);
    if(kind==ROAD)c=blend_color(p->road,p->road_light,(hash(tx,ty,54)%6)*.025f);
    if(kind==FIELD)c=blend_color(p->grass_dark,p->plant,.24f+plant_growth*.003f);
    if(kind==WATER||kind==BRIDGE)c=p->water;
    if(kind==GROUND||kind==FIELD){int near=0;near+=tile_at(tx-1,ty)==TREE;near+=tile_at(tx,ty-1)==TREE;near+=tile_at(tx+1,ty)==TREE;near+=tile_at(tx,ty+1)==TREE;c=scale_color(c,1.f-near*.025f);}
    if(ground_moisture>0 && kind!=WATER && kind!=BRIDGE){
        float m=ground_moisture*.0017f;
        c=realm==4?blend_color(c,0xdbe7ed,m):scale_color(c,1.f-m);
    }
    return c;
}
static void terrain3(int tx,int ty,int kind){
    float x=tx*(float)TILE,y=ty*(float)TILE;Color c=ground_color(tx,ty,kind);
    if(kind==WATER||kind==BRIDGE){
        plane3(x,y,-2.7f,TILE,TILE,c);
        // Banks are extruded down into the water with locally matched color.
        if(tile_at(tx-1,ty)!=WATER&&tile_at(tx-1,ty)!=BRIDGE)quad3((Vec3){x,y,-2.7f},(Vec3){x,y+TILE,-2.7f},(Vec3){x,y+TILE,0},(Vec3){x,y,0},p->bank,false);
        if(tile_at(tx+1,ty)!=WATER&&tile_at(tx+1,ty)!=BRIDGE)quad3((Vec3){x+TILE,y,-2.7f},(Vec3){x+TILE,y+TILE,-2.7f},(Vec3){x+TILE,y+TILE,0},(Vec3){x+TILE,y,0},scale_color(p->bank,.75f),false);
        if(tile_at(tx,ty-1)!=WATER&&tile_at(tx,ty-1)!=BRIDGE)quad3((Vec3){x,y,-2.7f},(Vec3){x+TILE,y,-2.7f},(Vec3){x+TILE,y,0},(Vec3){x,y,0},p->bank,false);
        if(tile_at(tx,ty+1)!=WATER&&tile_at(tx,ty+1)!=BRIDGE)quad3((Vec3){x,y+TILE,-2.7f},(Vec3){x+TILE,y+TILE,-2.7f},(Vec3){x+TILE,y+TILE,0},(Vec3){x,y+TILE,0},scale_color(p->bank,.75f),false);
        unsigned h=hash(tx,ty,430);
        if(realm!=2&&realm!=6){
            // Low-contrast moving light caustics; banks retain a dark edge.
            float u=2+(float)((frame_tick/18+h%7)%7),v=3+h%8;
            if(h%3==0){plane3(x+u,y+v,-2.62f,5,.65f,blend_color(c,p->water_hi,.45f));plane3(x+u+1,y+v+1.5f,-2.61f,3,.4f,blend_color(c,p->water_hi,.24f));}
            if(h%7==0)plane3(x+4,y+11,-2.60f,8,.35f,blend_color(c,p->water_hi,.19f));
        }else if(realm==6&&h%7==0){orb(x+8,y+7,-2.5f,6,4,.9f,blend_color(c,0xe3e9ed,.26f));}
    }else{
        plane3(x,y,0,TILE,TILE,c);
        // Wet ground shines within low-lying seeded patches. Snow accumulates
        // as a flat edge deposit; neither effect adds collidable obstacles.
        unsigned wet_hash=hash(tx,ty,829);
        if(ground_moisture>24&&(kind==GROUND||kind==ROAD)&&wet_hash%13==0){
            float extent=2.5f+ground_moisture*.047f;
            Color wet=realm==4?blend_color(c,0xe7f0f3,.65f):blend_color(c,p->water,.62f);
            plane3(x+4,y+6,.031f,extent,extent*.62f,wet);
            plane3(x+5,y+5,.031f,extent*.58f,extent*.82f,wet);
            if(realm!=4){float ripple=(frame_tick%90)/90.f;plane3(x+5+ripple*extent*.4f,y+7,.036f,extent*.38f,.34f,blend_color(wet,p->water_hi,.65f));}
        }
        if((kind==GROUND||kind==TREE)&&hash(tx,ty,913)%3==0){
            float dx=2+(float)(hash(tx,ty,415)%11),dy=2+(float)(hash(tx,ty,416)%11);
            Color detail=blend_color(c,p->grass_light,.28f);plane3(x+dx,y+dy,.012f,2.4f,1.1f,detail);plane3(x+dx+.7f,y+dy-1,.012f,1.1f,1.4f,detail);
            if(hash(tx,ty,213)%4==0){Color dark=blend_color(c,p->grass_dark,.31f);plane3(x+9,y+3,.011f,2.2f,1.1f,dark);plane3(x+10.2f,y+4.1f,.011f,1.2f,1.2f,dark);}
        }
        if(kind==ROAD){
            // Stepped earthen edge softens the grid while collision remains
            // on the true road tile. Repeated stones are clustered sparingly.
            Color shoulder=blend_color(p->grass[0],p->road,.38f),light=blend_color(p->road,p->road_light,.29f);
            unsigned h=hash(tx,ty,29);float v=1.2f+(h%3)*.38f;
            if(tile_at(tx-1,ty)!=ROAD&&tile_at(tx-1,ty)!=BRIDGE){plane3(x,y,.021f,v,16,shoulder);plane3(x+v,y+4,.021f,.7f,5,shoulder);}
            if(tile_at(tx+1,ty)!=ROAD&&tile_at(tx+1,ty)!=BRIDGE){plane3(x+16-v,y,.021f,v,16,shoulder);plane3(x+15.2f-v,y+8,.021f,.8f,5,shoulder);}
            if(tile_at(tx,ty-1)!=ROAD&&tile_at(tx,ty-1)!=BRIDGE){plane3(x,y,.021f,16,v,shoulder);plane3(x+7,y+v,.021f,6,.7f,shoulder);}
            if(tile_at(tx,ty+1)!=ROAD&&tile_at(tx,ty+1)!=BRIDGE){plane3(x,y+16-v,.021f,16,v,shoulder);plane3(x+2,y+15.2f-v,.021f,6,.8f,shoulder);}
            if(h%3==0){plane3(x+3,y+4,.025f,2.2f,.9f,p->road_dark);plane3(x+11,y+10,.025f,1.7f,.8f,light);plane3(x+7,y+7,.026f,.8f,.55f,light);}
        }
    }
    if(kind==BRIDGE){
        box3(x+8,y+8,-2.1f,16,16,2.4f,p->bridge_dark);
        for(int i=0;i<4;i++)box3(x+2+i*4,y+8,.28f,3.8f,15.8f,.55f,i%2?p->bridge:p->bridge_hi);
    }
}
static int winter_tree_count=0,winter_tree_peak=0;
static bool winter_festivity(void){return realm==4&&(weather_kind==1||weather_kind==2)&&weather_power>24;}
static void plant3(float x,float y,int tx,int ty){
    unsigned h=hash(tx,ty,552);float f=.82f+(h%5)*.095f;
    float fx=(h%2)?1.f:0.f,fy=(h%2)?0.f:1.f;
    ArtKind kind=ART_CANOPY;ArtPaint paint={p->plant,scale_color(p->plant,.80f),0x795b3b,p->plant_hi};float c=.95f*f,depth=.88f*f;
    if(realm==0){kind=h%3==0?ART_PINE:ART_CANOPY;paint=(ArtPaint){blend_color(p->plant,p->plant_light,.23f+(h%3)*.07f),0x426746,0x806044,blend_color(p->plant_light,p->plant_hi,.55f)};c=(kind==ART_PINE?.97f:.93f)*f;depth=.88f*f;}
    else if(realm==1){kind=ART_CORAL;Color coral=h%3==0?0xc579a2:h%3==1?0xaea5d7:0x79bfb9;paint=(ArtPaint){coral,scale_color(coral,.76f),p->rock_dark,blend_color(coral,0xffddb4,.36f)};c=1.05f*f;depth=.9f*f;}
    else if(realm==2){kind=ART_CRYSTAL;Color cry=h%2?p->plant_light:0x9b86ba;paint=(ArtPaint){cry,scale_color(cry,.72f),p->rock_dark,p->plant_hi};c=.77f*f;depth=.74f*f;}
    else if(realm==3){kind=ART_CACTUS;paint=(ArtPaint){0x80a462,0x62844f,0x646847,0xbed083};c=1.12f*f;depth=.92f*f;}
    else if(realm==4){kind=ART_PINE;paint=(ArtPaint){0x698c87,0x496b66,0x877b69,0xe1e9e9};c=.98f*f;depth=.88f*f;}
    else if(realm==5){kind=ART_MUSHROOM;Color cap=h%2?0xa293c9:0x649bb2;paint=(ArtPaint){cap,scale_color(cap,.72f),0xb9c2c1,p->plant_hi};c=.83f*f;depth=.79f*f;}
    else if(realm==6){kind=ART_CANOPY;paint=(ArtPaint){0xb1cc91,0x7d9e7e,0x8c9576,0xe4e9b0};c=.88f*f;depth=.83f*f;}
    else {kind=ART_GEAR;paint=(ArtPaint){0xc4a36a,0xe4bf7c,0x796f54,0xead6a1};c=1.12f*f;depth=.9f*f;}
    art_draw(kind,x,y,0,c,depth,fx,fy,paint,false,0);
    // Frostline's festivities are an in-world weather detail only: sparse
    // ornamented evergreens under active snow, not a year-round theme.
    if(winter_festivity()&&h%13==0){
        winter_tree_count++;
        float z=25*c;
        art_draw(ART_STAR,x,y,z,.63f,.45f,0,1,(ArtPaint){0xf0c165,0xe5a74e,0xa97d42,0xffedb4},false,0);
        for(int level=0;level<3;level++){
            float r=(5.0f-level*.85f)*f,zz=(9.0f+level*4.0f)*f;
            for(int j=0;j<4;j++){
                float angle=(j+.2f*level)*1.5707963f;Color ornament=((j+level)%3==0)?0xb75e55:((j+level)%3==1)?0xf0c66b:0x83b3a2;
                box3(x+cosf(angle)*r,y+sinf(angle)*r,zz,1.15f,1.15f,1.15f,ornament);
            }
        }
    }
    // Tiny grounded habitat accents next to a selected mature plant. These
    // visually belong to the same tree/coral patch, not arbitrary junk.
    if((h%5==1||(ground_moisture>50&&h%7==0))&&realm==0)art_draw(ART_MUSHROOM,x+5,y+4,0,.29f,.30f,0,1,(ArtPaint){0xcb7650,0x9b5140,0xe3cf9b,0xf0b77b},false,0);
    if(h%4==0&&realm==5)art_draw(ART_MUSHROOM,x-5,y+3,0,.47f,.46f,0,1,(ArtPaint){0x7a9ac1,0x565c9b,0xb6b8cf,0xc5cfff},false,0);
}
static void rock3(float x,float y,int tx,int ty){
    unsigned h=hash(tx,ty,112);float sz=.55f+(h%5)*.045f;Color c=blend_color(p->rock,p->rock_hi,.12f+(h%3)*.10f);
    art_draw(ART_ROCK,x,y,0,sz,sz*.84f,h%2?1.f:0.f,h%2?0.f:1.f,(ArtPaint){c,blend_color(c,p->rock_hi,.42f),p->rock_dark,p->rock_hi},false,0);
    if(h%3==0)art_draw(ART_ROCK,x+4,y+3,0,.25f,.31f,0,1,(ArtPaint){p->rock,p->rock_hi,p->rock_dark,p->rock_hi},false,0);
}
static void structure3(float x,float y,int tx,int ty){
    int k=landmark_index(tx,ty);Color wall=blend_color(p->rock_hi,p->bridge_hi,.5f),trim=p->rock_dark;
    if(landmark_metadata(tx,ty)&16){frustum(x,y,0,10,7,5,5,21,p->rock);box3(x,y,9,10.5f,7.5f,1,p->accent);return;}
    if(k==0||k==2||k==3){
        Color building=realm==0?0xb78d63:realm==1?0x709a9d:realm==2?0x909aaf:realm==3?0xcaac75:realm==4?0xb9c7cd:realm==5?0x8176a2:realm==6?0xd1c9a7:0x998876;
        float width=k==2?19:15;
        box3(x,y,0,width+2,13,1.6f,trim);box3(x,y,1.6f,width,11,10,building);
        if(realm==2||realm==1||realm==7){frustum(x,y,11.6f,width+1,12,width-3,8,4,wall);box3(x,y,15,4,4,2,p->rock_dark);}
        else roof3(x,y,11.6f,width+3,15,k==3?7:5,realm==0?0x9a583b:realm==4?0xeff4f1:blend_color(p->accent2,building,.35f));
        box3(x,y+5.6f,1.8f,4,.9f,6,trim);box3(x-5,y+5.9f,6,2.8f,.8f,2.6f,p->accent);box3(x+5,y+5.9f,6,2.8f,.8f,2.6f,p->accent);
        box3(x+width/2+.1f,y-2,6,.8f,3,3,p->accent);
        box3(x,y+5.9f,1.6f,6,.9f,.65f,p->rock_hi);box3(x,y+6.05f,7.8f,5,.65f,.7f,wall);
        if(realm==0||realm==3||realm==4||realm==6){
            // Window boxes and shutters attached to the cottage, all within
            // its collidable landmark footprint.
            for(int i=-1;i<=1;i+=2){box3(x+i*5,y+5.85f,4.8f,3.8f,1.4f,1.1f,0x805a41);box3(x+i*5-1,y+6,5.75f,.8f,.9f,1.3f,p->plant);box3(x+i*5+1,y+6,5.75f,.8f,.9f,1.2f,p->plant);box3(x+i*5-1,y+6,7.0f,.9f,.9f,.7f,p->accent2);}
        }
        for(int i=-1;i<=1;i+=2){box3(x+i*5,y+5.93f,5.6f,3.8f,.55f,.55f,trim);box3(x+i*5,y+6.05f,6.6f,.37f,.55f,2.4f,trim);}
        if(realm==0||realm==4||realm==6){box3(x+width*.24f,y-2.2f,14.7f,2.7f,2.6f,4.7f,0x8b7361);box3(x+width*.24f,y-2.2f,19.4f,3.5f,3.4f,.9f,0xa38a72);box3(x+width*.24f,y-2.2f,20.3f,1.8f,1.8f,.2f,0x423e3b);}

    }else if(k==1){
        // Wells, reef pearls and power beacons share a recognisable low base.
        box3(x,y,0,13,13,2.5f,trim);frustum(x,y,2.5f,10,10,8,8,3,wall);
        if(realm==0||realm==3||realm==4){box3(x,y,5.6f,6,6,.7f,p->water);box3(x-5,y,5,1.8f,1.8f,9,wall);box3(x+5,y,5,1.8f,1.8f,9,wall);roof3(x,y,14,13,11,4,p->bridge);}
        else{frustum(x,y,5.5f,7,7,4,4,9,p->accent2);box3(x,y,14.4f,3.4f,3.4f,2.3f,p->accent);}
    }else{
        box3(x,y,0,11,11,2,trim);frustum(x,y,2,8,8,5.5f,5.5f,19,wall);box3(x,y,17,7,7,4,p->accent2);frustum(x,y,21,8,8,2,2,5,p->rock_dark);
        box3(x,y+3,9,2,1,4,trim);box3(x+3,y,9,1,2,4,trim);
    }
}
static void field3(float x,float y,int tx,int ty){
    unsigned h=hash(tx,ty,418);if(realm==2){box3(x,y,0,10,7,1.3f,0x38456a);box3(x,y,1.3f,9,6,.3f,0x8292bb);box3(x,y,1.65f,0.6f,6,.2f,0x35405f);return;}
    int count=plant_growth>68?3:2;
    for(int i=0;i<count;i++){float xx=x-4+i*4,yy=y-2+(float)((h>>(i*3))%5);float cell=.35f+plant_growth*.0025f;Color bloom=realm==0?0xf0bc5e:p->plant_hi;art_draw(ART_FLOWER,xx,yy,0,cell,cell*.74f,0,1,(ArtPaint){bloom,p->accent,p->plant,bloom},false,0);}
}
static void facing_art(float *fx,float *fy){
    float cx=(view_cos+view_sin)*COS45,cy=(view_cos-view_sin)*COS45;
    // A restrained three-quarter angle preserves the original icon's face
    // and lets the actual extruded side surface read as 3D.
    const float sn=.18f,cs=.98367f;*fx=cx*cs-cy*sn;*fy=cx*sn+cy*cs;
}
// Deliberately small tokens of personality. The front-side offset follows
// the ghost's facing direction, preserving the original face and hem.
static void player_outfit(float x,float y,float z,float cell,float depth,float fx,float fy){
    if(!outfits_enabled)return;
    static const ArtPaint palette[8]={
        {0x427b63,0x71a384,0x294c40,0xf2d88c}, // explorer kerchief
        {0x31677c,0x60b7b1,0x244653,0xd5e4d1}, // diver's tiny enamel badge
        {0x435f94,0x72b9d1,0x29354f,0xe3e5cf}, // orbital mission patch
        {0xb64d3c,0xd78551,0x793f35,0xf2da9c}, // sand-red bandana
        {0xa84344,0xe5d4bd,0x682f3e,0xf4e4d4}, // short knitted scarf
        {0x7365a1,0xa18fc7,0x4d446f,0xe3c68a}, // glow charm
        {0x4b8fa7,0x99cad0,0x2d687e,0xfff0cc}, // sailor neckerchief
        {0x9c7848,0xbca16c,0x554536,0xffdb81}  // brass badge
    };
    const float front=12*depth*.5f+.19f;
    const float lx=mirror_art?-fy:fy,ly=mirror_art?fx:-fx;
    art_draw((ArtKind)(ART_CLOTH_GREEN+realm),x+fx*front-lx*8*cell,y+fy*front-ly*8*cell,z+4*cell,cell,cell*.22f,fx,fy,palette[realm],false,0);
}
// Select a clear staging side for the actual forest camp; camera angle
// does not change its physical position.
static Vec3 camp_position(float x,float y){
    int tx=floor_div((int)floorf(x),TILE),ty=floor_div((int)floorf(y),TILE);
    static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
    for(int i=0;i<4;i++)if(tile_at(tx+dx[i],ty+dy[i])==GROUND)
        return (Vec3){tx*TILE+8+dx[i]*14,ty*TILE+8+dy[i]*14,0};
    return (Vec3){x+9,y+7,0};
}
static void role_hat(float x,float y,float z,float cell,int kind){
    // Small distinct headwear, not a fitted suit. The original ghost eyes,
    // face, feet and orange silhouette remain readable.
    if(kind==10){
        // Ochre fisherman's brim and patinated sage crown.
        box3(x,y,z+27.5f*cell,12.1f*cell,8.0f*cell,.75f,0x8c7347);
        box3(x,y,z+28.3f*cell,8.0f*cell,5.8f*cell,2.6f,0x7f9b68);
        box3(x,y,z+28.3f*cell,8.2f*cell,6.0f*cell,.65f,0xc9aa62);
    }else if(kind==8){
        // Ranger's compact crimson neckerchief; drawn on the headwear as a
        // tiny ember badge, never across the face.
        box3(x,y,z+27.5f*cell,8.8f*cell,6.0f*cell,.65f,0x7c5339);
        box3(x,y,z+28.1f*cell,6.0f*cell,5.0f*cell,2.2f,0x946346);
        box3(x,y,z+28.1f*cell,6.1f*cell,5.1f*cell,.5f,0xba6941);
    }
}
static int ghost_look=1;
static void family_ghost(float x,float y,float z,int id,bool player,int vx,int vy){
    float fx,fy;facing_art(&fx,&fy);float cell=player?.80f:.64f,depth=cell*.72f;
    int role=player&&routine_remaining>0&&(routine_kind==8||routine_kind==10)?routine_kind:0;
    float bob=(sinf(frame_tick*.072f+id*1.1f)+1)*.52f;
    if(role)bob=-.65f+(sinf(frame_tick*.035f)+1)*.13f;
    if(abs(vx)+abs(vy)>15)bob+=.65f*fabsf(sinf(frame_tick*.13f));
    static const Color family[8][2]={{0x66ae60,0xe8c159},{0x48b4b1,0xc09bd8},{0x80a9d8,0xe0cfa0},{0xd99756,0x81ae77},{0x78b5d8,0xc091ad},{0xa88bd2,0x53b8aa},{0x80b6c5,0xd1a6d9},{0xc3a267,0x83ba76}};
    Color body=player?0xff6505:family[realm][id&1];ArtPaint paint={body,scale_color(body,.89f),scale_color(body,.67f),blend_color(body,0xffdd9b,.32f)};
    if(player&&abs(vx)+abs(vy)>15){float sx=(vx*(view_cos-view_sin)-vy*(view_sin+view_cos));if(fabsf(sx)>10)ghost_look=sx>0?1:-1;}
    mirror_art=player&&ghost_look<0;art_draw(ART_GHOST,x,y,z+bob,cell,depth,fx,fy,paint,true,frame_tick+id*19);if(player)player_outfit(x,y,z+bob,cell,depth,fx,fy);mirror_art=false;if(role)role_hat(x,y,z+bob,cell,role);
    if(realm==1||realm==2){
        // Thin angular oxygen visor frame surrounds the original ghost face;
        // the orange silhouette and white offset eyes remain unobstructed.
        float offset=12*depth*.5f+.45f;
        float helmet_z=z+bob+4.8f*cell;
        visor_glass(x+fx*(offset+.95f),y+fy*(offset+.95f),helmet_z,cell*1.04f,fx,fy);
        art_draw(ART_HELMET,x+fx*offset,y+fy*offset,helmet_z,cell*1.04f,cell*.32f,fx,fy,(ArtPaint){0x8fcbdc,0x8bc4ce,0x4c879e,0xd7f0ed},false,0);
        // Compact oxygen cells sit behind the silhouette, colored for realm.
        float lx=fy,ly=-fx;box3(x-fx*offset+lx*3,y-fy*offset+ly*3,z+bob+2,2.1f,2.1f,6,0x73a3ba);box3(x-fx*offset-lx*3,y-fy*offset-ly*3,z+bob+2,2.1f,2.1f,6,0x9ac4d2);
    }else if(!player){
        ArtKind accessory=id%2?ART_FLOWER:ART_LEAF;Color color=id%2?0xf8cc6f:0x7fbb61;
        if(realm==4){accessory=ART_STAR;color=0xd6e8ed;}else if(realm==5){accessory=ART_STAR;color=0xd6b3ef;}else if(realm==6){accessory=ART_STAR;color=0xf2dab1;}else if(realm==7){accessory=ART_GEAR;color=0xd6b47a;}
        art_draw(accessory,x-fx*1.4f+fy*1.7f,y-fy*1.4f-fx*1.7f,z+bob+25*cell,.36f,.25f,fx,fy,(ArtPaint){color,0xe4a454,0x4b784f,0xffe6b2},false,0);
    }
}
static void animal3(float x,float y,int kind,int heading,int state){
    static const ArtKind kinds[8][4]={{ART_RABBIT,ART_DEER,ART_BIRD,ART_WING},{ART_FISH,ART_TURTLE,ART_JELLY,ART_CRAWLER},{ART_GHOST,ART_ROBOT,ART_CRAWLER,ART_STAR},{ART_CAMEL,ART_RABBIT,ART_CRAWLER,ART_WING},{ART_FOX,ART_BEAR,ART_BIRD,ART_RABBIT},{ART_CRAWLER,ART_WING,ART_FOX,ART_JELLY},{ART_BIRD,ART_BEAR,ART_FISH,ART_WING},{ART_ROBOT,ART_SNAIL,ART_ROBOT,ART_CRAWLER}};
    static const Color colors[8][4]={{0xf1d6b3,0xc99465,0x77b7de,0xe4b85e},{0xf3a06f,0x84b56a,0xc19edc,0xf3bc99},{0x9fc3ec,0xbcc4d4,0xa7a0e2,0xe8ca87},{0xe8bc83,0xd4a16d,0xbc8a58,0xdfb66f},{0xf4eee2,0xdbe6ed,0xd7dae4,0xf2f0e2},{0xb8a9e3,0x8dbee0,0x8fc6b2,0xe1b4e6},{0xeed494,0xe9ece2,0x8ec9e4,0xbad6bc},{0xabbcbb,0xbda361,0xc2c9c8,0xd8af70}};
    const int k=kind&3;ArtKind art=kinds[realm][k];Color base=colors[realm][k];float fx,fy;facing_art(&fx,&fy);
    // Species authored masks share the same bold pixel eyes. Their bob is
    // purely visual; actual animal behavior and position remain in Blood.
    float cell=art==ART_GHOST?.40f:art==ART_CAMEL?.63f:art==ART_DEER?.58f:art==ART_BEAR?.53f:.48f;
    float bob=(realm==1||realm==2||realm==6||art==ART_BIRD||art==ART_WING)?1.5f+(sinf(frame_tick*.10f+heading)+1)*.7f:state==1?0:.18f+fabsf(sinf(frame_tick*.14f+heading))*.40f;
    mirror_art=heading<0;art_draw(art,x,y,bob,cell,cell*.88f,fx,fy,(ArtPaint){base,scale_color(base,.80f),scale_color(base,.53f),blend_color(base,0xffe3c2,.24f)},true,frame_tick+k*71);mirror_art=false;
}
static void toy3(float x,float y){
    Color c=p->accent2;switch(realm){
    case 0:
        // A little stepped leaf board with a branching pixel vein.
        for(int i=-3;i<=3;i++){float half=(4-abs(i))*.95f;box3(x+i*1.7f,y,.15f,1.75f,half*2,1.0f,i<0?0x87ad50:0x9abb5d);}
        box3(x,y,1.15f,12,.48f,.25f,0xe0d184);for(int i=-2;i<=2;i++){plane3(x+i*1.8f,y-1.6f,1.43f,.36f,3.2f,0xb4c96e);}break;
    case 1:art_draw(ART_TURTLE,x,y,0,.83f,.65f,0,1,(ArtPaint){0x80b16b,0x65945e,0x546c49,0xc0d495},false,0);break;
    case 2:box3(x,y,.3f,14,10,1.8f,p->rock_hi);box3(x-4,y,1.9f,2.8f,7,1.8f,c);box3(x+4,y,1.9f,2.8f,7,1.8f,c);break;
    case 3:box3(x,y,0,13,7,1.7f,p->bridge);box3(x,y,1.7f,1,1,12,p->rock);tri3((Vec3){x,y,13.7f},(Vec3){x+8,y,3},(Vec3){x,y,3},p->accent);break;
    case 4:box3(x,y,.6f,14,8,1.7f,p->bridge_hi);for(int i=-1;i<=1;i+=2)box3(x,y+i*3,0,15,1.5f,.9f,p->rock_dark);break;
    case 5:frustum(x,y,0,9,8,6,6,3.5f,p->rock);box3(x,y,3.5f,3,3,.6f,p->accent2);if(toy_active){float r=4+(toy_phase%72)*.11f;plane3(x-r,y-r,.05f,2*r,.45f,p->accent2);plane3(x-r,y+r,.05f,2*r,.45f,p->accent2);plane3(x-r,y-r,.05f,.45f,2*r,p->accent2);plane3(x+r,y-r,.05f,.45f,2*r,p->accent2);}break;
    case 6:box3(x,y,0,10,5,1.3f,p->bridge);box3(x+1,y,1.3f,.6f,.6f,16,p->rock_hi);tri3((Vec3){x+1,y,23},(Vec3){x+8,y+4,16},(Vec3){x-5,y-3,16},p->accent);break;
    default:box3(x,y,1.2f,13,9,3,p->bridge);for(int i=-1;i<=1;i+=2){box3(x+i*4,y-4,0,2.5f,2,2.2f,p->rock_dark);box3(x+i*4,y+4,0,2.5f,2,2.2f,p->rock_dark);}break;
    }
}
// A real ritual is emitted only while the Blood explorer has arrived and is
// dwelling. One little prop set, not a HUD or collectible. Suit environments
// receive sealed equipment; no liquid cup or fire in vacuum or undersea.
#include "campfire.inc"
// Match Blood's semantic water: rendered WATER in the dunes may be a
// canyon, while other realms use it for ice, void, or submerged passages.
static bool fish_water3(int tx,int ty){
    if(tile_at(tx,ty)!=WATER)return false;
    if(realm==0||realm==5||realm==7)return true;
    if(realm!=3)return false;
    int x=posmod(tx,MAP),y=posmod(ty,MAP);
    return (x-15)*(x-15)*9+(y-30)*(y-30)*16<=144||(x-53)*(x-53)*9+(y-60)*(y-60)*16<=144;
}
static void routine3(float x,float y){
    if(!routine_kind||routine_remaining<=0)return;
    float fx,fy;facing_art(&fx,&fy);float lx=fy,ly=-fx;
    float px=x-lx*12,py=y-ly*12;bool sealed=realm==1||realm==2;
    int phase=frame_tick%180;
    if(routine_kind==4){
        // A miniature bistro stool and flask; rhythmic lift to the flank.
        box3(px,py,0,5,4,1.25f,p->bridge_dark);box3(px,py,1.25f,5.4f,4.4f,.55f,p->bridge_hi);
        float sip=phase<60?sinf(phase*3.14159265f/60)*4:0;
        float cx=x-lx*(10-sip*.30f)+fx*4,cy=y-ly*(10-sip*.30f)+fy*4,z=2.1f+sip;
        box3(cx,cy,z,2.7f,2.7f,3.0f,sealed?0x8db3c2:0xe9d8b8);
        box3(cx,cy,z+3.0f,2.4f,2.4f,.55f,sealed?0x405e75:0x62412d);
        if(!sealed){box3(cx+lx*1.7f,cy+ly*1.7f,z+.75f,.85f,.85f,1.7f,0xe9d8b8);for(int i=0;i<2;i++){float q=(frame_tick+i*35)%75/75.f;box3(cx+lx*q,cy+ly*q,z+3.7f+q*4,.42f,.42f,.42f,0xf5dfc2);}}
        else box3(cx,cy,z+1.6f,2.9f,2.9f,.55f,0x426781);
    }else if(routine_kind==5){
        // Pot + tending action; the Blood routine replenishes nearby real forage.
        box3(px,py,0,4.8f,4.4f,2.3f,realm==2?0x697b87:0x996145);
        box3(px,py,2.3f,4.4f,4.0f,.45f,0x665444);
        float growth=.36f+(840-routine_remaining)*.00025f;
        art_draw(realm==1?ART_CORAL:ART_FLOWER,px,py,2.8f,growth,.37f,fx,fy,(ArtPaint){p->plant_hi,p->accent2,p->plant,p->grass_light},false,0);
        float drip=(frame_tick%40)/40.f;
        for(int i=0;i<3;i++){float q=fmodf(drip+i*.23f,1.f);box3(px+lx*(1-q)*3,py+ly*(1-q)*3,3.0f+q*4,.45f,.45f,.45f,sealed?0xd4f2dc:0x8dcce1);}
    }else if(routine_kind==9){
        // Chop a fallen log next to an actual tree. The tree stays part of
        // the living terrain; only the local firewood prop is being split.
        float dx=0,dy=0;int tx=floor_div((int)floorf(x),TILE),ty=floor_div((int)floorf(y),TILE);
        if(tile_at(tx-1,ty)==TREE)dx=-1;else if(tile_at(tx+1,ty)==TREE)dx=1;else if(tile_at(tx,ty-1)==TREE)dy=-1;else if(tile_at(tx,ty+1)==TREE)dy=1;
        if(dx==0&&dy==0){dx=lx;dy=ly;}
        float ax=x+dx*7+fx*7,ay=y+dy*7+fy*7;
        box3(ax,ay,0,6.3f,5.6f,2.4f,0x81583c);box3(ax,ay,2.4f,5.5f,5.0f,.9f,0xc7a46f);
        for(int i=0;i<3;i++)box3(ax+ly*(i-1)*2,ay-lx*(i-1)*2,.2f,1.6f,2.6f,1.6f,0x9f7950);
        float swing=(sinf(frame_tick*.095f)+1)*.5f;
        float hx=ax-dx*2,hy=ay-dy*2,hz=5+swing*10;
        for(int i=0;i<5;i++)box3(hx-dx*i*.65f,hy-dy*i*.65f,hz+i*swing*.34f,.65f,.65f,.8f,0xb48a5d);
        box3(hx,hy,hz-.2f,2.6f,2.0f,1.2f,0xb5c1c1);
        if(swing<.08f)for(int i=0;i<3;i++)box3(ax+lx*(i-1)*2,ay+ly*(i-1)*2,2.9f+i*.45f,.45f,.45f,.5f,0xe6c08a);
    }else if(routine_kind==10&&(realm==0||realm==3||realm==5||realm==7)){
        // The rod reaches a real neighboring water tile, never a fake pond.
        float dx=0,dy=0;int tx=floor_div((int)floorf(x),TILE),ty=floor_div((int)floorf(y),TILE);
        if(fish_water3(tx-1,ty))dx=-1;else if(fish_water3(tx+1,ty))dx=1;else if(fish_water3(tx,ty-1))dy=-1;else if(fish_water3(tx,ty+1))dy=1;
        if(dx!=0||dy!=0){
            float wx=x+dx*15,wy=y+dy*15,bob=sinf(frame_tick*.055f)*.40f;
            box3(x-dx*2,y-dy*2,0,4.8f,4.8f,1.2f,p->bridge_hi);
            float rx=x+lx*5+fx*2,ry=y+ly*5+fy*2;
            float tipx=wx-dx*2,tipy=wy-dy*2;
            for(int i=0;i<18;i++){float q=i/17.f;box3(rx+(tipx-rx)*q,ry+(tipy-ry)*q,7+q*15,.53f,.53f,.85f,0xd9bb8f);}
            for(int i=0;i<25;i++){float q=i/24.f;box3(tipx+(wx-tipx)*q,tipy+(wy-tipy)*q,22-q*24,.21f,.21f,1.05f,0xd9d8ca);}
            float waterz=-2.35f;box3(wx,wy,waterz+bob,1.9f,1.9f,1.15f,0xe9814c);
            float rr=1+(frame_tick%100)/100.f*3;plane3(wx-rr/2,wy-rr/2,waterz-.02f,rr,.26f,p->water_hi);
            plane3(wx-rr/2,wy+rr/2,waterz-.02f,rr,.26f,p->water_hi);
        }
    }else if(routine_kind==11){
        // A miniature board game during actual nearby resident contact. The
        // partner is a real simulated NPC; turns animate without a score.
        float bx=x+fx*12+lx*3,by=y+fy*12+ly*3;
        box3(bx,by,0,8,8,3.0f,p->bridge_dark);
        for(int a=0;a<4;a++)for(int b=0;b<4;b++)plane3(bx-4+a*2.0f,by-4+b*2.0f,3.02f,2.0f,2.0f,(a+b)%2?0xe3cba2:0x8d775e);
        for(int i=0;i<4;i++){int turn=(frame_tick/120+i)%3;box3(bx-3.0f+i*1.9f,by-2.4f+turn*.85f,3.05f,1.25f,1.25f,.9f,i%2?0x7ca9a7:0xdf8744);}
    }else if(routine_kind==12){
        // A quiet seat and lantern: unhurried observation of the actual scene.
        box3(px,py,0,6.7f,4.5f,.8f,p->bridge_dark);box3(px,py,.8f,6.7f,4.5f,.65f,p->bridge_hi);
        box3(x+lx*11,y+ly*11,0,2.3f,2.3f,2.2f,p->rock_dark);box3(x+lx*11,y+ly*11,2.2f,1.6f,1.6f,1.4f,0xefcb83);
    }else{
        // Rest spot beside the selected shelter/landmark. Warm lantern instead
        // of campfire in reef/space/clouds; contained brazier on safe land.
        box3(px,py,0,7,4.5f,.7f,p->bridge_dark);
        box3(px,py,.7f,7,4.5f,.65f,p->bridge_hi);
        if(routine_kind==7 && realm!=1 && realm!=2){
            // A compact canopy right beside the rest spot; keep the ghost's
            // face readable and avoid collision with landmark geometry.
            float sx=px-lx*3,sy=py-ly*3;
            box3(sx,sy,0,.8f,.8f,8.0f,p->bridge_dark);
            box3(sx+fx*4,sy+fy*4,0,.8f,.8f,8.0f,p->bridge_dark);
            box3(sx+fx*2,sy+fy*2,8,7.5f,6.5f,.8f,realm==4?0xe1e9e9:p->bridge_hi);
        }
        float bx=x+lx*11+fx*5,by=y+ly*11+fy*5;
        bool fire=routine_kind==8&&(realm==0||realm==4||realm==6)&&ground_moisture<50;
        if(fire){Vec3 at=camp_position(x,y);campfire3(at.x,at.y);}
        else {box3(bx,by,0,5.8f,5.8f,1.5f,p->rock_dark);box3(bx,by,1.5f,2.6f,2.6f,2.5f,0xe9ce87);box3(bx,by,4,2.9f,2.9f,.45f,p->rock_hi);}
    }
}
static void render_scene3d(double wx,double wy,int vx,int vy){
    const size_t n=(size_t)raster_w*raster_h;Color clear=p->grass_dark;
    for(size_t i=0;i<n;i++){pixels3[i]=0xff000000u|clear;depth3[i]=-FLT_MAX;}
    triangles3=0;winter_tree_count=0;fire_light.active=false;
    scene_zoom+=(requested_zoom-scene_zoom)*.18f;
    const float halfpi=1.570796327f,twopi=6.283185307f;
    if(!camera_ready){focus_x=wx;focus_y=wy;camera_angle=view_turn*halfpi;camera_ready=true;}
    float delta=view_turn*halfpi-camera_angle;while(delta>3.141592654f)delta-=twopi;while(delta<-3.141592654f)delta+=twopi;
    camera_angle+=delta*.16f;if(fabsf(delta)<.003f)camera_angle=view_turn*halfpi;
    if(camera_angle>twopi)camera_angle-=twopi;if(camera_angle<0)camera_angle+=twopi;
    view_cos=cosf(camera_angle);view_sin=sinf(camera_angle);
    focus_x+=(wx-focus_x)*.16;focus_y+=(wy-focus_y)*.16;
    const int cx=floor_div((int)floor(focus_x),TILE),cy=floor_div((int)floor(focus_y),TILE);
    const int radius=imin(65,(int)((W*.5f+H*.5f/SIN_TILT)/GEOM_SCALE/TILE)+6);
    for(int ty=cy-radius;ty<=cy+radius;ty++)for(int tx=cx-radius;tx<=cx+radius;tx++){
        float xx=tx*(float)TILE+8,yy=ty*(float)TILE+8;if(!visible3(xx,yy,36))continue;
        terrain3(tx,ty,tile_at(tx,ty));
    }
    for(int ty=cy-radius;ty<=cy+radius;ty++)for(int tx=cx-radius;tx<=cx+radius;tx++){
        float xx=tx*(float)TILE+8,yy=ty*(float)TILE+8;if(!visible3(xx,yy,65))continue;
        int k=tile_at(tx,ty);if(k==TREE)shade_plane(xx-3,yy-3,14,12);else if(k==LANDMARK)shade_plane(xx-6,yy-5,19,17);else if(k==ROCK)shade_plane(xx-3,yy-3,8,7);
    }
    shade_plane((float)wx-3,(float)wy-2,9,7);
    for(int i=0;i<ACTORS;i++)if(animals[i].valid){float xx=animals[i].px/256.f,yy=animals[i].py/256.f;if(visible3(xx,yy,25))shade_plane(xx-3,yy-2,7,5);}
    for(int i=0;i<NPCS;i++)if(residents[i].valid){float xx=residents[i].px/256.f,yy=residents[i].py/256.f;if(visible3(xx,yy,25))shade_plane(xx-3,yy-2,8,6);}
    for(int ty=cy-radius;ty<=cy+radius;ty++)for(int tx=cx-radius;tx<=cx+radius;tx++){
        float xx=tx*(float)TILE+8,yy=ty*(float)TILE+8;if(!visible3(xx,yy,65))continue;
        int k=tile_at(tx,ty);
        if(k==TREE)plant3(xx,yy,tx,ty);else if(k==ROCK)rock3(xx,yy,tx,ty);else if(k==LANDMARK)structure3(xx,yy,tx,ty);else if(k==FIELD)field3(xx,yy,tx,ty);
        else if(k==GROUND){unsigned h=hash(tx,ty,577);
            if(h%34==0){float shift=(float)(hash(tx,ty,33)%4);art_draw(ART_FLOWER,xx+shift,yy,0,.37f,.32f,0,1,(ArtPaint){p->accent2,p->accent,p->plant,0xf8d19b},false,0);}
            else if(h%11==0 && realm!=2){Color g=blend_color(p->plant,p->grass_light,.35f);float sway=(weather_kind==2||realm==1)?sinf(frame_tick*.035f+tx*.3f+ty*.2f)*weather_power*.009f:0;
                box3(xx-1,yy+1,0,.8f,.8f,1.2f,g);box3(xx-1+sway,yy+1,1.2f,.8f,.8f,.6f,g);
                box3(xx+1,yy,0,.8f,.8f,1.6f,g);box3(xx+1+sway,yy,1.6f,.8f,.8f,.9f,g);box3(xx+2,yy-1,0,.7f,.7f,1.25f,g);}
        }
    }
    if(toy_world_x!=INT32_MIN&&toy_world_y!=INT32_MIN&&visible3(toy_world_x/256.f,toy_world_y/256.f,30))toy3(toy_world_x/256.f,toy_world_y/256.f);
    for(int i=0;i<ACTORS;i++)if(animals[i].valid){float xx=animals[i].px/256.f,yy=animals[i].py/256.f;if(visible3(xx,yy,25))animal3(xx,yy,animals[i].kind,animals[i].heading,animals[i].state);}
    for(int i=0;i<NPCS;i++)if(residents[i].valid){float xx=residents[i].px/256.f,yy=residents[i].py/256.f;if(visible3(xx,yy,35))family_ghost(xx,yy,0,i%2,false,residents[i].state==0?60:0,0);}
    routine3((float)wx,(float)wy);
    family_ghost((float)wx,(float)wy,toy_active&&realm!=5?2.3f:0,0,true,vx,vy);
    campfire_illuminate();
    if(triangles3>peak_triangles3)peak_triangles3=triangles3;if(winter_tree_count>winter_tree_peak)winter_tree_peak=winter_tree_count;
}
#include "presentation3d.inc"
// Replay-only aggregate trajectory counters; no live profile, no logging of
// user sessions, and no renderer work in fast metrics mode.
typedef struct {int x,y; bool used;} VisitCell;
static VisitCell visited_cells[65536];
static int m_samples,m_unique,m_revisits,m_tile_changes,m_reversals,m_stationary,m_longest,m_still,m_goal_switches,m_lastx,m_lasty,m_lasttx,m_lastty,m_dx,m_dy,m_gx,m_gy,m_first_frontier=-1,m_first_sector_x,m_first_sector_y;
static long long m_distance;
static void record_trajectory(int x,int y,int mode,int tick){
    if(!mode)return;
    int tx=floor_div(x,4096),ty=floor_div(y,4096);
    if(!m_samples){m_lastx=x;m_lasty=y;m_lasttx=tx;m_lastty=ty;m_gx=metrics_goal_x;m_gy=metrics_goal_y;m_first_sector_x=sector_x;m_first_sector_y=sector_y;}
    else{
        int dx=x-m_lastx,dy=y-m_lasty;m_distance+=llabs((long long)dx)+llabs((long long)dy);
        if(abs(dx)+abs(dy)>36){if((long long)m_dx*dx+(long long)m_dy*dy<0)m_reversals++;m_dx=dx;m_dy=dy;}
        if(abs(dx)+abs(dy)<8&&player_action==0){m_stationary++;m_still++;if(m_still>m_longest)m_longest=m_still;}else m_still=0;
        if(m_gx!=metrics_goal_x||m_gy!=metrics_goal_y){m_goal_switches++;m_gx=metrics_goal_x;m_gy=metrics_goal_y;}
    }
    if(!m_samples||tx!=m_lasttx||ty!=m_lastty){
        unsigned slot=((unsigned)tx*2654435761u^(unsigned)ty*2246822519u)&65535u;
        for(unsigned n=0;n<65536;n++,slot=(slot+1)&65535u){VisitCell *c=&visited_cells[slot];if(!c->used){c->used=true;c->x=tx;c->y=ty;m_unique++;break;}if(c->x==tx&&c->y==ty){m_revisits++;break;}}
        m_tile_changes++;m_lasttx=tx;m_lastty=ty;
    }
    if(m_first_frontier<0&&(sector_x!=m_first_sector_x||sector_y!=m_first_sector_y))m_first_frontier=tick;
    m_lastx=x;m_lasty=y;m_samples++;
}
void ew_draw(int x,int y,int vx,int vy,int mode,int goal,int visits,int tick){
    if(!renderer)return;
    if(capture_fast&&capture_ritual&&routine_kind!=capture_ritual){frame_tick=tick;last_player_x=x;last_player_y=y;frame_count++;return;}
    if(metrics_only){frame_tick=tick;last_player_x=x;last_player_y=y;record_trajectory(x,y,mode,tick);frame_count++;return;}
    update_viewport();uint64_t start=SDL_GetPerformanceCounter();frame_tick=tick;last_player_x=x;last_player_y=y;
    last_color=0xffffffffu;last_alpha=0;drawcolor(p->grass_dark,255);SDL_RenderClear(renderer);
    if(prepare_raster()){
        uint64_t cpu_start=SDL_GetPerformanceCounter();render_scene3d(x/256.0,y/256.0,vx,vy);
        double elapsed_cpu=(double)(SDL_GetPerformanceCounter()-cpu_start)*1000.0/SDL_GetPerformanceFrequency();raster_ms+=elapsed_cpu;raster_frames++;if(elapsed_cpu>max_raster_ms)max_raster_ms=elapsed_cpu;
        SDL_UpdateTexture(scene_texture,NULL,pixels3,raster_w*(int)sizeof(uint32_t));
        SDL_FRect bounds={0,0,(float)W,(float)H};SDL_RenderTexture(renderer,scene_texture,NULL,&bounds);
        world_grade();
        // If a tall near occluder hides the explorer, a discreet cue remains.
        Projected head=project((Vec3){x/256.f,y/256.f,20});int rx=(int)head.x,ry=(int)head.y;int hx=(int)(head.x/raster_scale),hy=(int)(head.y/raster_scale);
        if(rx>=0&&rx<raster_w&&ry>=0&&ry<raster_h&&depth3[(size_t)ry*raster_w+rx]>head.d+5){
            line(hx-3,hy-8,hx,hy-5,p->accent);line(hx,hy-5,hx+3,hy-8,p->accent);
        }
        if(weather_power>20&&(weather_kind==1||weather_kind==2)){
            // Sparse atmosphere, physically distinct from precipitation.
            for(int i=0;i<W/42+1;i++){
                bool liquid=(realm==0||realm==5||realm==7)&&weather_kind==1;
                int drift=(int)(18*sinf(frame_tick*.004f+i*.23f));int xx=posmod(i*89+frame_tick/(liquid?8:4)+drift,W),yy=posmod(i*131+frame_tick/(liquid?3:12),H);
                uint8_t alpha=(uint8_t)(weather_power*.62f);
                if(realm==4){int snow=(i%3==0)?2:1;recta(xx,yy,snow,snow,0xf0f6ff,alpha);if(i%4==0)recta(posmod(xx+37,W),posmod(yy+51,H),1,1,0xdeebf6,(uint8_t)(alpha*.5f));}
                else if(liquid)line_a(xx,yy,xx+2,yy+7,0xb4dae7,alpha);
                else if(realm==1)line_a(xx,yy,xx+10,yy-1,0xb0e4e9,alpha);
                else if(realm==2||realm==3)recta(xx,yy,2,1,p->accent2,alpha);
                else line_a(xx,yy,xx+14,yy-2,p->accent2,alpha);
            }
        }
    }else{if(!raster_failed){SDL_Log("3D viewport allocation failed; resize the window");raster_failed=true;}text(12,H/2,"RESIZE WINDOW TO CONTINUE",1,p->ui);}
    hud(mode,goal,visits);
#ifdef EMBERWILD_AUDIO
    if(sound_ready){float movement=fminf(1.f,sqrtf((float)vx*vx+(float)vy*vy)/224.f);ew_audio_update(realm,(menu_open||journal_open)?0:movement,discovery_pulse,transition_pulse);}
#endif
    discovery_pulse=false;transition_pulse=false;frame_count++;
    if(capture_path&&*capture_path&&!captured_ritual&&((!capture_ritual&&frame_count==replay_frames)||(capture_ritual==routine_kind&&routine_remaining%180>=147&&routine_remaining%180<=150))){captured_ritual=true;SDL_PathInfo info;if(SDL_GetPathInfo(capture_path,&info))SDL_Log("Capture already exists; not overwritten");else{SDL_Surface *surf=SDL_RenderReadPixels(renderer,NULL);if(surf){if(!SDL_SaveBMP(surf,capture_path))SDL_Log("Capture failed: %s",SDL_GetError());SDL_DestroySurface(surf);}}}
    SDL_RenderPresent(renderer);
    uint64_t end=SDL_GetPerformanceCounter();double ms=(double)(end-start)*1000.0/(double)SDL_GetPerformanceFrequency();draw_ms+=ms;if(ms>max_draw_ms)max_draw_ms=ms;
    if(frame_count>1){double fm=(double)(end-previous_frame)*1000.0/(double)SDL_GetPerformanceFrequency();whole_ms+=fm;whole_frames++;if(fm>max_whole_ms)max_whole_ms=fm;if(stream_pending){stream_frames++;if(fm>max_stream_ms)max_stream_ms=fm;stream_pending=false;}}
    if(!vsync&&!replay_frames){double elapsed=(double)(end-previous_frame)/(double)SDL_GetPerformanceFrequency();if(elapsed<1.0/60.0)SDL_Delay((uint32_t)((1.0/60.0-elapsed)*1000.0));}
    previous_frame=SDL_GetPerformanceCounter();
}
void ew_shutdown(void){
    if(replay_frames&&env_int("EW_CONTEXT_TEST",0,0,1)==1)fprintf(stderr,"CONTEXT_FINAL mode=%d routine=%d\n",last_mode,routine_kind);
    if(metrics_only)fprintf(stderr,"TRAJECTORY first_routine=%d coffee=%d tending=%d rest=%d shelter=%d fire=%d chop=%d fish=%d play=%d watch=%d conversations=%d weather_transitions=%d weather_mask=%d day_mask=%d samples=%d unique=%d revisits=%d transitions=%d reversals=%d stalled=%d longest=%d goal_switches=%d distance=%lld first_frontier_tick=%d regions=%d routines=%d encounters=%d toys=%d arrivals=%d failures=%d replans=%d\n",first_routine,routine_counts[4],routine_counts[5],routine_counts[6],routine_counts[7],routine_counts[8],routine_counts[9],routine_counts[10],routine_counts[11],routine_counts[12],conversation_count,weather_transitions,weather_mask,day_mask,m_samples,m_unique,m_revisits,m_tile_changes,m_reversals,m_stationary,m_longest,m_goal_switches,m_distance,m_first_frontier,regions_seen,routine_visits,encounters,toy_uses,metrics_arrivals,metrics_failures,metrics_replans);
    if(bench)fprintf(stderr,"Emberwild 3D: depth-buffer CPU raster %dx%d, peak triangles %d, CPU raster mean %.3f ms max %.3f ms, winter_trees_peak=%d, SDL presents texture\n",raster_w,raster_h,peak_triangles3,raster_frames?raster_ms/raster_frames:0,max_raster_ms,winter_tree_peak);
    clear_labels();
    if(scene_texture){SDL_DestroyTexture(scene_texture);scene_texture=NULL;}free(pixels3);free(depth3);pixels3=NULL;depth3=NULL;raster_w=raster_h=0;
    ew_shutdown_legacy();
}
