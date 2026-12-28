#include "../../src/native/native3d.c"
#include <assert.h>
static uint64_t frame_hash(void){
    uint64_t h=1469598103934665603ULL;
    for(size_t i=0;i<(size_t)raster_w*raster_h;i++)h=(h^pixels3[i])*1099511628211ULL;
    return h;
}
int main(void){
    SDL_setenv_unsafe("EW_FRAMES","100",1);
    SDL_setenv_unsafe("EW_AUDIO_TEST","0",1);
    assert(ew_init()==0);
    ew_region(-72,-72);
    for(int y=2;y<=10;y++)for(int x=2;x<=10;x++)ew_tile(x,y,GROUND);
    ew_tile(4,5,TREE);ew_tile(9,3,TREE);ew_tile(6,8,ROCK);
    routine_kind=8;routine_remaining=600;ground_moisture=0;
    const char *directory=SDL_getenv("EW_FIRE_FIXTURE_DIR");
    const int phases[]={250,500,750,750};const int ticks[]={110,110,110,149};
    uint64_t previous=0;
    for(int i=0;i<4;i++){
        day_phase=phases[i];
        ew_draw(6*4096,6*4096,0,0,1,0,0,ticks[i]);
        assert(fire_light.active);
        uint64_t h=frame_hash();assert(h!=0);if(i==3)assert(h!=previous);previous=h;
        if(directory){char name[1024];snprintf(name,sizeof name,"%s/fire-%d.bmp",directory,i);SDL_Surface *surface=SDL_RenderReadPixels(renderer,NULL);assert(surface);assert(SDL_SaveBMP(surface,name));SDL_DestroySurface(surface);}
    }
    // No campfire light in a suit realm or during wet ground/rest.
    realm=1;ew_draw(6*4096,6*4096,0,0,1,0,0,173);assert(!fire_light.active);
    realm=0;ground_moisture=80;ew_draw(6*4096,6*4096,0,0,1,0,0,174);assert(!fire_light.active);
    ground_moisture=0;routine_kind=10;ew_draw(6*4096,6*4096,0,0,1,0,0,175);assert(!fire_light.active);
    ew_shutdown();puts("Campfire: animated geometry, depth-aware light and contextual absence passed");
}
