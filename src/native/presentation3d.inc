// macOS-native typography. Each cached label is rendered by CoreText at 3x
// into a bounded straight-alpha SDL texture. No external font file or runtime.
#define LABEL_CACHE 128
#define LABEL_SCALE 3.f
typedef struct {char text[120];Color color;int scale;float width,height;uint64_t used;SDL_Texture *tex;} Label;
static Label labels[LABEL_CACHE];static uint64_t label_age=0;
static Label *label_for(const char *s,int scale,Color c){
    if(!renderer||!s||strlen(s)>=sizeof labels[0].text||!*s)return NULL;
    Label *slot=&labels[0];for(int i=0;i<LABEL_CACHE;i++){Label *l=&labels[i];if(l->tex&&l->color==c&&l->scale==scale&&!strcmp(l->text,s)){l->used=++label_age;return l;}if(!l->tex||l->used<slot->used)slot=l;}
    CFStringRef str=CFStringCreateWithCString(kCFAllocatorDefault,s,kCFStringEncodingUTF8);
    CTFontRef font=CTFontCreateWithName(scale>1?CFSTR("AvenirNext-DemiBold"):CFSTR("AvenirNext-Medium"),8.65*scale*LABEL_SCALE,NULL);
    CGColorSpaceRef space=CGColorSpaceCreateDeviceRGB();CGFloat white[4]={1,1,1,1};CGColorRef ink=space?CGColorCreate(space,white):NULL;
    if(!str||!font||!space||!ink){if(str)CFRelease(str);if(font)CFRelease(font);if(space)CGColorSpaceRelease(space);if(ink)CGColorRelease(ink);return NULL;}
    const void *keys[]={kCTFontAttributeName,kCTForegroundColorAttributeName};const void *vals[]={font,ink};
    CFDictionaryRef attrs=CFDictionaryCreate(kCFAllocatorDefault,keys,vals,2,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attr=attrs?CFAttributedStringCreate(kCFAllocatorDefault,str,attrs):NULL;CTLineRef line=attr?CTLineCreateWithAttributedString(attr):NULL;
    CGFloat ascent=0,descent=0,leading=0;double width=line?CTLineGetTypographicBounds(line,&ascent,&descent,&leading):0;
    const int w=(int)ceil(width)+4,h=(int)ceil(ascent+descent)+4;
    SDL_Texture *tex=NULL;
    if(line&&w>0&&w<2400&&h>0&&h<220){
        uint8_t *buffer=calloc((size_t)w*h,4);CGContextRef ctx=buffer?CGBitmapContextCreate(buffer,w,h,8,w*4,space,kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big):NULL;
        if(ctx){CGContextSetTextMatrix(ctx,CGAffineTransformIdentity);CGContextSetTextPosition(ctx,2,descent+2);CGContextSetShouldAntialias(ctx,true);CTLineDraw(line,ctx);CGContextRelease(ctx);
            for(size_t i=0;i<(size_t)w*h*4;i+=4){buffer[i]=(uint8_t)(c>>16);buffer[i+1]=(uint8_t)(c>>8);buffer[i+2]=(uint8_t)c;}
            tex=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,w,h);
            if(tex){if(!SDL_UpdateTexture(tex,NULL,buffer,w*4)){SDL_DestroyTexture(tex);tex=NULL;}else{SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND);SDL_SetTextureScaleMode(tex,SDL_SCALEMODE_LINEAR);}}
        }free(buffer);
    }
    if(line)CFRelease(line);if(attr)CFRelease(attr);if(attrs)CFRelease(attrs);CFRelease(str);CFRelease(font);CGColorRelease(ink);CGColorSpaceRelease(space);
    if(!tex)return NULL;if(slot->tex)SDL_DestroyTexture(slot->tex);slot->tex=tex;slot->scale=scale;slot->color=c;slot->width=w/LABEL_SCALE;slot->height=h/LABEL_SCALE;slot->used=++label_age;SDL_strlcpy(slot->text,s,sizeof slot->text);return slot;
}
static float ui_text_measure(const char *s,int scale){Label *l=label_for(s,scale,p->ui);return l?l->width:(float)(strlen(s)*6*scale);}
static bool ui_text_paint(int x,int y,const char *s,int scale,unsigned c){Label *l=label_for(s,scale,c);if(!l)return false;SDL_FRect out={(float)x,(float)y-.8f,l->width,l->height};return SDL_RenderTexture(renderer,l->tex,NULL,&out);}
static void clear_labels(void){for(int i=0;i<LABEL_CACHE;i++)if(labels[i].tex){SDL_DestroyTexture(labels[i].tex);labels[i].tex=NULL;}}
static void rounded_ui(int x,int y,int w,int h,int radius,Color c,uint8_t alpha){
    radius=imin(radius,imin(w,h)/2);if(radius<1){recta(x,y,w,h,c,alpha);return;}
    SDL_Vertex v[29]={0};int idx[84];SDL_FColor color={(float)((c>>16)&255)/255.f,(float)((c>>8)&255)/255.f,(float)(c&255)/255.f,alpha/255.f};
    v[0].position=(SDL_FPoint){x+w*.5f,y+h*.5f};v[0].color=color;
    for(int q=0;q<4;q++){float cx=q==0||q==3?x+radius:x+w-radius,cy=q<2?y+radius:y+h-radius;
        for(int i=0;i<7;i++){int k=1+q*7+i;float angle=3.141592654f+q*1.570796327f+i*1.570796327f/6.f;v[k].position=(SDL_FPoint){cx+cosf(angle)*radius,cy+sinf(angle)*radius};v[k].color=color;}}
    for(int i=0;i<28;i++){idx[i*3]=0;idx[i*3+1]=1+i;idx[i*3+2]=1+(i+1)%28;}
    if(!SDL_RenderGeometry(renderer,NULL,v,29,idx,84))recta(x,y,w,h,c,alpha);
}
static void ui_button3(int x,int y,int w,int h,const char *label,bool selected,bool enabled){
    Color fg=enabled?(selected?0x252b29:p->ui):p->ui_muted;
    rounded_ui(x,y,w,h,4,selected?p->accent:0x53615c,selected?255:105);
    int tw=(int)ceilf(ui_text_measure(label,1));ui_text_paint(x+imax(4,(w-tw)/2),y+(h-8)/2,label,1,fg);
}
static void ui_help_button(void){
    rounded_ui(QX+1,QY+2,QS,QS,6,0x151918,90);rounded_ui(QX,QY,QS,QS,6,0x25312e,213);
    const char *label=(menu_open||journal_open)?"×":"?";int tw=(int)ceilf(ui_text_measure(label,1));ui_text_paint(QX+(QS-tw)/2,QY+5,label,1,0xf5eddb);
}
static void ui_panel_frame(void){
    recta(0,0,W,H,0x121819,72);rounded_ui(PX+3,PY+5,PW,PH,10,0x0e1515,160);rounded_ui(PX,PY,PW,PH,10,0x222c2a,252);
    rounded_ui(PX+14,PY+11,16,16,5,0xf49b45,255);ui_text_paint(PX+18,PY+13,"e",1,0x32271f);
    ui_text_paint(PX+38,PY+8,"Emberwild",2,0xf5ecdc);ui_text_paint(PX+39,PY+27,"FIELD GUIDE",1,0xb7c3b9);
    ui_button3(PX+PW-34,PY+10,20,20,"×",false,true);
    const char *names[]={"Info","Help","Settings"};for(int i=0;i<3;i++)ui_button3(PX+14+i*108,PY+42,104,19,names[i],menu_tab==i,true);
    recta(PX+14,PY+68,PW-28,1,0x76867f,85);
}
static bool ui_journal(void){
    int w=304,h=180,x=(W-w)/2,y=(H-h)/2;recta(0,0,W,H,0x121819,72);rounded_ui(x+3,y+5,w,h,9,0x131918,160);rounded_ui(x,y,w,h,9,0x222c2a,252);
    ui_text_paint(x+12,y+10,"Field journal",2,p->ui);char sector[48];snprintf(sector,sizeof sector,"%s / %d,%d",realm_names[realm],sector_x,sector_y);ui_text_paint(x+12,y+29,sector,1,p->ui_muted);ui_button3(x+w-56,y+21,44,21,"Close",false,true);
    recta(x+12,y+43,w-24,1,0x76867f,85);ui_text_paint(x+12,y+52,"PLACES REMEMBERED",1,p->accent);ui_text_paint(x+166,y+52,"LIFE REMEMBERED",1,p->accent2);
    int rows=0;for(int i=0;i<6;i++)if(discovered_mask&(1<<i))ui_text_paint(x+12,y+67+rows++*14,site_name(i),1,p->ui);if(!rows)ui_text_paint(x+12,y+67,"No notes yet",1,p->ui_muted);
    rows=0;for(int i=0;i<4;i++)if(wildlife_mask&(1<<i))ui_text_paint(x+166,y+67+rows++*14,species_names[realm][i],1,p->ui);if(!rows)ui_text_paint(x+166,y+67,"No notes yet",1,p->ui_muted);
    return true;
}

static void title_case(char *out,size_t cap,const char *in){size_t i=0;bool start=true;for(;in[i]&&i+1<cap;i++){char c=in[i];out[i]=(!start&&c>='A'&&c<='Z')?(char)(c-'A'+'a'):c;start=c==' '||c=='/';}out[i]=0;}
static void detail_card(int x,int y,int w,const char *label,const char *value,Color accent){
    rounded_ui(x,y,w,34,5,0x5c7067,62);ui_text_paint(x+8,y+5,label,1,0xaec1b9);ui_text_paint(x+8,y+17,value,1,accent);
}
static void ui_info_panel(void){
    int x=PX+14,y=PY+78;char s[100],realm_title[64],weather_title[64],toy_title[64];
    title_case(realm_title,sizeof realm_title,realm_names[realm]);title_case(weather_title,sizeof weather_title,weather_names[realm][weather_kind]);title_case(toy_title,sizeof toy_title,toy_names[realm]);
    ui_text_paint(x,y,realm_title,2,0xf5ebda);char when[32];title_case(when,sizeof when,time_label());snprintf(s,sizeof s,"%s   ·   Sector %d, %d",when,sector_x,sector_y);ui_text_paint(x,y+21,s,1,p->ui_muted);
    const char *mode=last_mode?"Autonomous":"Manual";int mw=(int)ui_text_measure(mode,1)+14;rounded_ui(x+320-mw,y+5,mw,14,7,0x556b5e,170);ui_text_paint(x+327-mw,y+8,mode,1,0xe6eacb);
    detail_card(x,y+40,155,"WEATHER",weather_title,p->accent);detail_card(x+165,y+40,155,"HABITAT",plant_growth>70?"Flourishing":plant_growth>45?"Growing":"Resting",p->ui);
    static const char *activities[]={"Playful detour","Visiting a neighbor","Watching the habitat","Traveling onward","Taking a refreshment","Tending the habitat","Resting quietly","Seeking shelter","By the fire","Chopping firewood","Fishing","Playing with a neighbor","Watching the world"};
    ui_text_paint(x,y+85,"WANDERING",1,p->ui_muted);ui_text_paint(x+82,y+85,last_mode?activities[clamp(current_activity,0,12)]:"At your own pace",1,p->ui);
    ui_text_paint(x,y+101,"NEARBY PLAY",1,p->ui_muted);snprintf(s,sizeof s,"%s  ·  %s",toy_title,toy_active?"Active":"First clearing");ui_text_paint(x+82,y+101,s,1,p->ui);
    if(save_unavailable)ui_text_paint(x,y+120,"Session only — save unavailable",1,p->accent2);
    ui_button3(x,y+136,320,17,"Open field journal",false,true);
}
