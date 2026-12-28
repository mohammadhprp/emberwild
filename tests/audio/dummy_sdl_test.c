#include "ew_audio.c"
#include <assert.h>
#include <stdio.h>
int main(int argc,char **argv){
    assert(argc==2);
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"dummy");
    assert(SDL_InitSubSystem(SDL_INIT_AUDIO));
    const char* driver=SDL_GetCurrentAudioDriver();
    assert(driver&&strcmp(driver,"dummy")==0);
    assert(init_at(argv[1]));
    int env_count=0,radio_count=0;
    for(int i=0;i<WORLDS;i++)env_count+=realms[i].pcm!=NULL;
    for(int i=0;i<STATIONS;i++)radio_count+=radio_available(i);
    printf("Loaded %d realm beds, %d radio tracks, discovery %d, %.2f MiB PCM\n",env_count,radio_count,event.pcm!=NULL,total_bytes/1048576.0);
    assert(env_count==WORLDS && radio_count==STATIONS && event.pcm!=NULL);
    assert(total_bytes<32*1024*1024);
    for(int i=0;i<STATIONS;i++)assert(radios[i].pcm==NULL&&radios[i].io);
    for(int i=0;i<STATIONS;i++){int before=ew_audio_music_station();ew_audio_cycle_station();assert(before!=ew_audio_music_station());assert(ew_audio_music_title()[0]);}
    int before=station;radios[station].position=radios[station].frames-1;radios[station].gain=1.f;float end[2];mix(end,1);assert(station!=before);
    float p[BLOCK*2]; double energy=0;
    for(int i=0;i<60;i++){
        ew_audio_update(i/8%8,0.5f,i==15,i%8==0);
        if(i==20)ew_audio_cycle_station();
        if(i==30)ew_audio_set_music_muted(1);
        if(i==40)ew_audio_set_music_muted(0);
        int q=SDL_GetAudioStreamQueued(stream);
        assert(q>=0&&q<=7*BLOCK*8);
        mix(p,BLOCK);
        for(int j=0;j<BLOCK*2;j++){assert(isfinite(p[j])&&fabsf(p[j])<1);energy+=p[j]*p[j];}
        SDL_Delay(16);
    }
    assert(energy>0);
    ew_audio_set_muted(1);
    for(int i=0;i<40;i++)mix(p,BLOCK);
    double quiet=0;for(int j=0;j<BLOCK*2;j++)quiet+=p[j]*p[j];
    assert(quiet<1e-12);
    ew_audio_release();assert(total_bytes==0);
    assert(init_at("/tmp/emberwild-nonexistent-asset-test"));
    mix(p,BLOCK);for(int j=0;j<BLOCK*2;j++)assert(p[j]==0);
    ew_audio_release();SDL_QuitSubSystem(SDL_INIT_AUDIO);
    puts("Local-file playback, controls, bounded queue, missing-assets silence, and cleanup passed");
}
