#include "../../src/native/native3d.c"
#include <assert.h>
static int click(int x,int y){
    float wx=0,wy=0;
    assert(SDL_RenderCoordinatesToWindow(renderer,(float)x,(float)y,&wx,&wy));
    SDL_Event e={0};e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.button=SDL_BUTTON_LEFT;e.button.windowID=SDL_GetWindowID(window);e.button.x=wx;e.button.y=wy;
    assert(SDL_PushEvent(&e));return ew_poll();
}
static int key(SDL_Scancode code){
    SDL_Event e={0};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=code;e.key.windowID=SDL_GetWindowID(window);
    assert(SDL_PushEvent(&e));return ew_poll();
}
int main(void){
    SDL_setenv_unsafe("EW_FRAMES","100",1);
    SDL_setenv_unsafe("EW_AUDIO_TEST","1",1);
    SDL_setenv_unsafe("SDL_AUDIODRIVER","dummy",1);
    assert(ew_init()==0);assert(sound_ready);
    assert(ew_steps()==2);assert(!menu_open);
    int saved_realm=realm;realm=4;weather_power=80;weather_kind=1;assert(winter_festivity());weather_kind=2;assert(winter_festivity());weather_kind=0;assert(!winter_festivity());weather_kind=3;assert(!winter_festivity());weather_kind=1;weather_power=20;assert(!winter_festivity());realm=0;weather_power=80;assert(!winter_festivity());realm=saved_realm;weather_kind=weather_power=0;
    assert(camera_controls(2,0)==(2|4));assert(camera_controls(2,1)==(1|4));
    assert(camera_controls(2,2)==(1|8));assert(camera_controls(2,3)==(2|8));
    assert(camera_controls(16|8,0)==(16|2|8));
    assert(key(SDL_SCANCODE_Q)==0&&view_turn==3);assert(key(SDL_SCANCODE_R)==0&&view_turn==0);
    float previous_zoom=requested_zoom;assert(key(SDL_SCANCODE_X)==0&&requested_zoom>previous_zoom);assert(key(SDL_SCANCODE_Z)==0&&fabsf(requested_zoom-previous_zoom)<.01f);
    for(int k=0;k<ART_COUNT;k++){ArtMesh *art=build_art((ArtKind)k);assert(art&&art->ready&&art->n>0&&art->n<ART_QUADS);}
    // The chosen icon is preserved as the actual front voxel mask: verify
    // exact white/pupil face area and a nontrivial extruded side surface.
    ArtMesh *ghost=build_art(ART_GHOST);int white=0,pupil=0,side=0,expected_white=0,expected_pupil=0;
    for(int z=0;z<ghost->h;z++)for(int x=0;x<ghost->w;x++){uint8_t p=art_pixel(&art_specs[ART_GHOST],x,z);expected_white+=p==MAT_WHITE;expected_pupil+=p==MAT_PUPIL;}
    for(int i=0;i<ghost->n;i++){ArtQuad *q=&ghost->quads[i];if(q->axis==0)side++;if(q->axis==1&&q->sign==1){int plane_area=abs((int)q->pt[2][0]-q->pt[0][0])*abs((int)q->pt[2][2]-q->pt[0][2]);if(q->mat==MAT_WHITE)white+=plane_area;if(q->mat==MAT_PUPIL)pupil+=plane_area;}}
    assert(expected_white>0&&expected_pupil>0&&white==expected_white&&pupil==expected_pupil&&side>0&&ghost->d>=8);
    int eye_min=ghost->h;for(int z=0;z<ghost->h;z++)for(int x=0;x<ghost->w;x++){uint8_t pixel=art_pixel(&art_specs[ART_GHOST],x,z);if(pixel==MAT_WHITE||pixel==MAT_PUPIL)eye_min=imin(eye_min,z);}
    for(int k=ART_CLOTH_GREEN;k<=ART_CLOTH_RUST;k++){ArtMesh *outfit=build_art((ArtKind)k);assert(outfit&&outfit->w==11&&4+outfit->h<=eye_min&&outfit->n>0);int pixels=0;for(int z=0;z<outfit->h;z++)for(int x=0;x<outfit->w;x++)if(art_pixel(&art_specs[k],x,z)){pixels++;assert(art_pixel(&art_specs[ART_GHOST],x,z+4)==MAT_BODY);}assert(pixels<=40);}
    assert(outfits_enabled);assert(key(SDL_SCANCODE_C)==0&&!outfits_enabled);assert(key(SDL_SCANCODE_C)==0&&outfits_enabled);
    assert(prepare_raster());size_t mid=(size_t)(raster_h/2)*raster_w+raster_w/2;
    for(size_t i=0;i<(size_t)raster_w*raster_h;i++){depth3[i]=-FLT_MAX;pixels3[i]=0;}
    Projected a={raster_w/2.f-8,raster_h/2.f-8,20},b={raster_w/2.f+8,raster_h/2.f-8,20},c={raster_w/2.f,raster_h/2.f+8,20};
    raster_tri(a,b,c,0xff8844,false);assert(pixels3[mid]==0xffff8844u);
    a.d=b.d=c.d=10;raster_tri(a,b,c,0x44aaff,false);assert(pixels3[mid]==0xffff8844u);
    a.d=b.d=c.d=30;raster_tri(a,b,c,0x66cc77,false);assert(pixels3[mid]==0xff66cc77u);
    focus_x=10;focus_y=20;view_cos=1;view_sin=0;
    Projected ground=project((Vec3){10,20,0}),upper=project((Vec3){10,20,20});assert(upper.y<ground.y&&upper.d>ground.d);
    view_cos=0;view_sin=1;Projected rotated=project((Vec3){20,20,0});assert(rotated.x<ground.x);
    // Real mesh frame under hidden SDL; no user save or audio output.
    ew_region(-72,-72);for(int i=0;i<20;i++)ew_tile(i,7,ROAD);ew_tile(7,8,TREE);ew_animal(0,6*4096,6*4096,0,1);
    ew_draw(6*4096,6*4096,0,0,0,0,0,1);assert(triangles3>100&&raster_frames==1);
    assert(ew_steps()==2);
    assert(click(QX+QS/2,QY+QS/2)==0);assert(menu_open&&menu_tab==MENU_INFO&&ew_steps()==0);
    assert(click(PX+14+108+52,PY+50)==0);assert(menu_tab==MENU_HELP);
    assert(key(SDL_SCANCODE_C)==0&&outfits_enabled);assert(key(SDL_SCANCODE_Q)==0&&view_turn==0);assert(key(SDL_SCANCODE_X)==0&&fabsf(requested_zoom-previous_zoom)<.01f);assert(key(SDL_SCANCODE_SPACE)==0);assert(key(SDL_SCANCODE_E)==0);assert(key(SDL_SCANCODE_F)==0);
    assert(click(PX+14+216+52,PY+50)==0);assert(menu_tab==MENU_SETTINGS);
    int bx=PX+14,by=PY+78;
    assert(click(bx+275,by+8)==16);last_mode=1;assert(click(bx+210,by+8)==16);
    assert(click(bx+210,by+29)==32);
    int ambient=ew_audio_ambient_muted();click(bx+200,by+71);assert(ew_audio_ambient_muted()!=ambient);
    int music=ew_audio_music_muted();click(bx+200,by+92);assert(ew_audio_music_muted()!=music);
    int all=ew_audio_muted();click(bx+200,by+50);assert(ew_audio_muted()!=all);
    int station=ew_audio_music_station();click(bx+200,by+113);assert(ew_audio_music_station()!=station);
    float v=ew_audio_volume();click(bx+302,by+134);assert(ew_audio_volume()>v);
    v=ew_audio_music_volume();click(bx+193,by+155);assert(ew_audio_music_volume()<v);
    assert(key(SDL_SCANCODE_ESCAPE)==0);assert(!menu_open&&ew_steps()==2);
    assert(key(SDL_SCANCODE_H)==0);assert(menu_open&&menu_tab==MENU_INFO);
    assert(click(PX+174,PY+78+143)==0);assert(journal_open&&!menu_open&&ew_steps()==0);
    assert(key(SDL_SCANCODE_ESCAPE)==0);assert(!journal_open);
    SDL_SetWindowSize(window,1000,700);SDL_SyncWindow(window);update_viewport();
    int dw,dh;assert(SDL_GetRenderOutputSize(renderer,&dw,&dh));assert(W*viewport_scale>=dw&&H*viewport_scale>=dh);
    assert(click(QX+QS/2,QY+QS/2)==0);assert(menu_open);
    assert(click(PX+14+216+52,PY+50)==0);assert(menu_tab==MENU_SETTINGS);
    assert(SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN);
    SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES,"0");
    assert(click(PX+14+285,PY+107)==0);SDL_SyncWindow(window);update_viewport();
    assert(fullscreen());assert(SDL_GetRenderOutputSize(renderer,&dw,&dh));assert(W*viewport_scale>=dw&&H*viewport_scale>=dh);
    assert(key(SDL_SCANCODE_F11)==0);SDL_SyncWindow(window);update_viewport();assert(!fullscreen());
    assert(click(PX+PW-24,PY+20)==0);assert(!menu_open);
    ew_shutdown();puts("Native 3D depth/projection, rotation and camera controls, SDL menu, mouse scaling, fullscreen and audio controls passed");
}
