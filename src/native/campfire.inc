// A small, grounded, emissive campfire. All opaque geometry is in world XYZ;
// the final bounded depth-aware light pass affects actual nearby surfaces.
typedef struct {float x,y,z,intensity;bool active;} CampLight;
static CampLight fire_light;
static Vec3 log_point(float x,float y,float z,float cs,float sn,float along,float r,float angle){
    float across=r*cosf(angle);
    return (Vec3){x+along*cs-across*sn,y+along*sn+across*cs,z+r*sinf(angle)};
}
static void fire_log(float x,float y,float z,float yaw,float len,float radius){
    enum{SEG=12};float cs=cosf(yaw),sn=sinf(yaw);
    // Splintered bark facets and darkened centre; expose warm cut wood at ends.
    static const Color bark[]={0x73462d,0x93603a,0x583526,0x865532,0x663d27,0x9c6940};
    const float edges[]={-.5f,-.21f,.21f,.5f};
    for(int j=0;j<3;j++)for(int i=0;i<SEG;i++){
        float a=6.2831853f*i/SEG,b=6.2831853f*(i+1)/SEG;
        Color c=bark[i%6];if(j==1)c=blend_color(c,0x271c1a,.72f);
        c=scale_color(c,.80f+.25f*fmaxf(0,sinf((a+b)*.5f)));
        quad3(log_point(x,y,z,cs,sn,len*edges[j],radius,a),log_point(x,y,z,cs,sn,len*edges[j+1],radius,a),
              log_point(x,y,z,cs,sn,len*edges[j+1],radius,b),log_point(x,y,z,cs,sn,len*edges[j],radius,b),c,false);
    }
    for(int e=-1;e<=1;e+=2){
        // Alternating concentric annuli on a real circular end face. Grain
        // follows cylinder orientation at every camera rotation.
        float end=e*(len*.5f+.016f);
        static const float rings[]={0,.21f,.30f,.54f,.63f,.83f,1};
        static const Color wood[]={0x9a6840,0x71472e,0xc39960,0x956638,0xd3a86e,0x553522};
        for(int j=0;j<6;j++)for(int i=0;i<SEG;i++){
            float a=6.2831853f*i/SEG,b=6.2831853f*(i+1)/SEG;
            Vec3 p0=log_point(x,y,z,cs,sn,end,radius*rings[j],a),p1=log_point(x,y,z,cs,sn,end,radius*rings[j+1],a);
            Vec3 p2=log_point(x,y,z,cs,sn,end,radius*rings[j+1],b),p3=log_point(x,y,z,cs,sn,end,radius*rings[j],b);
            if(j==0)tri3(p0,p1,p2,wood[j]);else quad3(p0,p1,p2,p3,wood[j],false);
        }
    }
}
static void flame_tongue(float x,float y,float z,float width,float height,float bend,float t,Color root,Color tip){
    enum{N=8,R=5};Vec3 v[R+1][N];
    // Unequal ring profiles, continuous changes in height/lean and evolving
    // asymmetry. Tip closes to a point; not a rigid block or screen billboard.
    static const float profile[]={.72f,1,.79f,.50f,.21f,0};
    for(int j=0;j<=R;j++){
        float q=j/(float)R,shift=bend*q*q+.24f*sinf(t+q*5)*q,swirl=.28f*sinf(t*.72f+q*8)*q;
        for(int i=0;i<N;i++){float a=6.2831853f*i/N;float r=width*profile[j]*(1+.17f*sinf(a*3+t+q*4));
            v[j][i]=(Vec3){x+shift+cosf(a)*r,y+swirl+sinf(a)*r*.77f,z+height*q};}
    }
    for(int j=0;j<R;j++)for(int i=0;i<N;i++){
        int k=(i+1)%N;float q=(j+.35f)/R;Color c=blend_color(root,tip,q);
        c=scale_color(c,.91f+.09f*sinf(i*1.4f+t*.32f)+.04f);
        if(j==R-1)tri3(v[j][i],v[j][k],v[j+1][i],c);else quad3(v[j][i],v[j][k],v[j+1][k],v[j+1][i],c,false);
    }
}
static void campfire3(float x,float y){
    float t=frame_tick*.065f;
    // An irregular, low ring of blackened hearth stones; charcoal and ember
    // pockets stay beneath the crossed logs, not a large solid brazier box.
    for(int i=0;i<9;i++){float a=6.2831853f*i/9,rad=4.25f+.18f*sinf(i*2.2f);
        orb(x+cosf(a)*rad,y+sinf(a)*rad,.48f,1.30f,1.12f,.66f,i%3==0?0x514745:0x62564d);}
    orb(x,y,.33f,3.6f,3.1f,.40f,0x342522);
    for(int i=0;i<12;i++){float a=i*2.39996f,rad=1.0f+(i%4)*.58f,q=.5f+.5f*sinf(t*.8f+i*2.1f);
        orb(x+cosf(a)*rad,y+sinf(a)*rad,.60f,.58f,.47f,.30f,blend_color(0x9b301e,0xffba4e,q));}
    fire_log(x-.10f,y-.20f,1.15f,.18f,8.0f,1.05f);
    fire_log(x+.22f,y+.16f,2.30f,1.75f,7.9f,1.0f);
    fire_log(x-.1f,y+.1f,3.1f,-.78f,6.4f,.78f);
    // Luminous core, taller red/orange flame tongues and a soft bending tip.
    // Offset centres keep all layers visible, without expensive transparency.
    flame_tongue(x-.74f,y-.22f,2.65f,1.45f,6.8f+.80f*sinf(t*.92f),-.72f,t,0xffa12c,0xe74b25);
    flame_tongue(x+.80f,y+.38f,2.9f,1.35f,7.7f+1.0f*sinf(t*1.14f+1.7f),.92f,t+2.1f,0xffba39,0xe96024);
    flame_tongue(x+.08f,y-.46f,3.4f,1.27f,8.4f+.9f*sinf(t*.81f+3),.47f,t+4.7f,0xffde71,0xff942a);
    flame_tongue(x+.12f,y+.57f,3.45f,.86f,4.1f+.55f*sinf(t*1.18f),-.28f,t+1.1f,0xffefb0,0xffc346);
    // Sparse rising motes shrink and dim, deterministically. No noise cloud.
    for(int i=0;i<4;i++){
        float q=(frame_tick+i*37)%155/155.f;if(q>.83f)continue;
        float xx=x+sinf(i*3.7f+q*4)*(.45f+q*1.8f)+q*.85f,yy=y+cosf(i*2.3f+q*3)*(.45f+q);
        float size=.29f*(1-q)+.08f;box3(xx,yy,7+q*9,size,size,size*1.25f,blend_color(0xffd478,0xb36a38,q));
    }
    fire_light=(CampLight){x,y,2.5f,.94f+.06f*sinf(t*.81f)+.04f*sinf(t*1.73f),true};
}
static void campfire_illuminate(void){
    if(!fire_light.active)return;
    const float radius=23.f,scale=GEOM_SCALE*raster_scale;
    Projected center=project((Vec3){fire_light.x,fire_light.y,fire_light.z});
    float bound=radius*scale,inv=1.f/scale;
    int x0=imax(0,(int)floorf(center.x-bound)),x1=imin(raster_w-1,(int)ceilf(center.x+bound));
    int y0=imax(0,(int)floorf(center.y-bound)),y1=imin(raster_h-1,(int)ceilf(center.y+bound));
    // Projection is orthonormal before scale: screen-right, vertical and
    // stored depth deltas form exact 3D distance, so foreground/background
    // scenery is not mistaken for a near surface. Only this small rectangle.
    float power=(.22f+.0071f*night_amount())*fire_light.intensity;
    for(int yy=y0;yy<=y1;yy++){float v=(yy+.5f-center.y)*inv;size_t off=(size_t)yy*raster_w+x0;
        for(int xx=x0;xx<=x1;xx++,off++){
            if(depth3[off]==-FLT_MAX)continue;
            float u=(xx+.5f-center.x)*inv,d=depth3[off]-center.d;
            if(fabsf(d)>=radius)continue;
            float dist=(u*u+v*v+d*d)/(radius*radius);if(dist>=1)continue;
            float glow=(1-dist)*(1-dist)*power;
            Color c=pixels3[off]&0xffffffu;
            // Add warm light, preserving surface texture and existing blue
            // ambient shadows; no opaque orange circle on the ground.
            int r=(c>>16)&255,g=(c>>8)&255,b=c&255;
            pixels3[off]=0xff000000u|RGB(clamp(r+(int)((255-r)*glow),0,255),clamp(g+(int)((166-g*.35f)*glow*.57f),0,255),clamp(b+(int)(35*glow),0,255));
        }
    }
}
