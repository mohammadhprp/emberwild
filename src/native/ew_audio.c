/*
 * Emberwild local audio player. All sound originates from vetted public-domain
 * / CC0 local PCM files; the program does not synthesize or download audio.
 * Independent fading music/environment voices and one discovery sound.
 */
#include "ew_audio.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RATE 32000
#define BLOCK 512
#define WORLDS 8
#define STATIONS 7
#define RADIO_CACHE_FRAMES 4096
#define MAX_WAV_BYTES (24*1024*1024)
#define MAX_TOTAL_BYTES (96*1024*1024)

typedef struct {
    Uint8 *pcm;
    Uint32 frames;
    Uint32 position;
    float gain;
    SDL_IOStream *io;
    Uint32 cache_start,cache_frames;
    Uint8 cache[RADIO_CACHE_FRAMES*4];
} Clip;

static const char *realm_names[WORLDS]={
    "greenwood.wav","deep-reef.wav","far-side.wav","amber-dunes.wav",
    "frostline.wav","hollow-glow.wav","cloud-archipelago.wav","rustworks.wav"
};
static const char *radio_names[STATIONS]={"radio-1.wav","radio-2.wav","radio-3.wav","radio-4.wav","radio-5.wav","radio-6.wav","radio-7.wav"};
static const char *radio_titles[STATIONS]={"SOFTLY","UNTITLED","SAX AND PIANO","GUITAR JAZZ I","POOR, BUT HAPPY","GUITAR JAZZ II","GUITAR JAZZ III"};
static Clip realms[WORLDS], radios[STATIONS], event;
static SDL_AudioStream *stream;
static int initialized,realm,station,muted,music_muted,ambient_muted,event_playing;
static float master_volume=0.30f,music_volume=0.45f,master_gain,music_gain,movement;
static size_t total_bytes;

static float clampv(float v,float lo,float hi){
    return !isfinite(v)||v<lo?lo:v>hi?hi:v;
}
static float toward(float value,float target,float a){
    return value+(target-value)*a;
}
static void free_clip(Clip *c){
    SDL_free(c->pcm);
    if(c->io)SDL_CloseIO(c->io);
    memset(c,0,sizeof(*c));
}

/* Only bounded, prepared stereo PCM at the mix rate is accepted. Missing,
 * malformed or oversized assets simply leave a silent voice. */
static int load_clip(Clip *clip,const char *dir,const char *name){
    char path[4096];
    const int n=snprintf(path,sizeof(path),"%s/%s",dir,name);
    if(n<0 || (size_t)n>=sizeof(path)) return 0;
    SDL_IOStream *io=SDL_IOFromFile(path,"rb");
    if(!io)return 0;
    const Sint64 size=SDL_GetIOSize(io);
    if(size<=44||size>MAX_WAV_BYTES||total_bytes+(size_t)size>MAX_TOTAL_BYTES){
        SDL_CloseIO(io);return 0;
    }
    SDL_AudioSpec spec={0};
    Uint8 *data=NULL; Uint32 bytes=0;
    if(!SDL_LoadWAV_IO(io,true,&spec,&data,&bytes))return 0;
    if(spec.format!=SDL_AUDIO_S16LE || spec.freq!=RATE || spec.channels!=2 ||
       bytes<4 || (bytes%4)!=0 || bytes>MAX_WAV_BYTES ||
       total_bytes+bytes>MAX_TOTAL_BYTES){
        SDL_free(data);return 0;
    }
    clip->pcm=data; clip->frames=bytes/4;
    total_bytes+=bytes;
    return 1;
}
/* Music files are exact canonical 44-byte WAVs reconstructed from the
 * verified packed assets. Stream their PCM in 16 KiB blocks instead of
 * loading every song into RAM. Any malformed header/short read is silence. */
static Uint32 le32(const Uint8 *p){return (Uint32)p[0]|(Uint32)p[1]<<8|(Uint32)p[2]<<16|(Uint32)p[3]<<24;}
static int load_radio(Clip *clip,const char *dir,const char *name){
    char path[4096];int n=snprintf(path,sizeof(path),"%s/%s",dir,name);
    if(n<0||(size_t)n>=sizeof(path))return 0;
    SDL_IOStream *io=SDL_IOFromFile(path,"rb");if(!io)return 0;
    Sint64 size=SDL_GetIOSize(io);Uint8 h[44];
    if(size<=44||size>MAX_WAV_BYTES||SDL_ReadIO(io,h,sizeof h)!=sizeof h||memcmp(h,"RIFF",4)||memcmp(h+8,"WAVEfmt ",8)||le32(h+16)!=16||h[20]!=1||h[21]!=0||h[22]!=2||h[23]!=0||le32(h+24)!=RATE||le32(h+28)!=RATE*4||h[32]!=4||h[33]!=0||h[34]!=16||h[35]!=0||memcmp(h+36,"data",4)||le32(h+40)%4||(Sint64)le32(h+40)+44!=size||(Sint64)le32(h+4)+8!=size){SDL_CloseIO(io);return 0;}
    clip->io=io;clip->frames=le32(h+40)/4;return 1;
}
static int radio_available(int i){return radios[i].io!=NULL&&radios[i].frames>0;}
static void next_station(void){for(int j=1;j<=STATIONS;j++){int k=(station+j)%STATIONS;if(radio_available(k)){station=k;return;}}}
static const Uint8 *sample_bytes(Clip *c){
    if(c->pcm)return c->pcm+(size_t)c->position*4;
    if(!c->io)return NULL;
    if(c->position<c->cache_start||c->position>=c->cache_start+c->cache_frames){
        Uint32 n=c->frames-c->position;if(n>RADIO_CACHE_FRAMES)n=RADIO_CACHE_FRAMES;
        Sint64 offset=44+(Sint64)c->position*4;
        if(SDL_SeekIO(c->io,offset,SDL_IO_SEEK_SET)!=offset||SDL_ReadIO(c->io,c->cache,(size_t)n*4)!=(size_t)n*4){c->cache_frames=0;c->position=c->frames;return NULL;}
        c->cache_start=c->position;c->cache_frames=n;
    }
    return c->cache+(size_t)(c->position-c->cache_start)*4;
}
static int load_assets(const char *dir){
    int count=0;
    for(int i=0;i<WORLDS;i++)if(!realms[i].pcm)count+=load_clip(&realms[i],dir,realm_names[i]);
    for(int i=0;i<STATIONS;i++)if(!radios[i].io)count+=load_radio(&radios[i],dir,radio_names[i]);
    if(!event.pcm)count+=load_clip(&event,dir,"discovery.wav");
    return count;
}
static void sample(Clip *c,float *l,float *r,int loop){
    if(c->frames==0 || c->position>=c->frames)return;
    const Uint8 *p=sample_bytes(c);if(!p)return;
    int16_t a=(int16_t)((uint16_t)p[0]|(uint16_t)p[1]<<8);
    int16_t b=(int16_t)((uint16_t)p[2]|(uint16_t)p[3]<<8);
    *l+=(float)a*(1.0f/32768.0f)*c->gain;
    *r+=(float)b*(1.0f/32768.0f)*c->gain;
    if(++c->position>=c->frames && loop)c->position=0;
}
static void mix(float *out,int frames){
    for(int f=0;f<frames;f++){
        float l=0,r=0,ml=0,mr=0;
        /* A ~0.7s exponential realm crossfade. Ambient bed deliberately
         * stays low; movement gently lifts it rather than injecting noise. */
        for(int i=0;i<WORLDS;i++){
            Clip *c=&realms[i];
            float target=i==realm&&!ambient_muted?0.30f+0.06f*movement:0;
            c->gain=toward(c->gain,target,0.00016f);
            if(c->gain>0.00003f)sample(c,&l,&r,1);
        }
        /* Radio uses only the offline CC0 music recordings. No added static. */
        int rotate=0;
        for(int i=0;i<STATIONS;i++){
            Clip *c=&radios[i];
            c->gain=toward(c->gain,i==station?1.0f:0.0f,0.00015f);
            if(c->gain>0.00003f){Uint32 before=c->position;sample(c,&ml,&mr,1);if(i==station&&radio_available(i)&&(c->position>=c->frames||(before+1>=c->frames&&c->position==0)))rotate=1;}
        }
        if(rotate)next_station();
        if(event_playing){
            event.gain=0.18f;
            sample(&event,&l,&r,0);
            if(!event.pcm || event.position>=event.frames)event_playing=0;
        }
        music_gain=toward(music_gain,music_muted?0:music_volume,0.0020f);
        master_gain=toward(master_gain,muted?0:master_volume,0.0023f);
        out[f*2]=clampv((l+ml*music_gain)*master_gain,-0.96f,0.96f);
        out[f*2+1]=clampv((r+mr*music_gain)*master_gain,-0.96f,0.96f);
    }
}
static void fill(void){
    if(!stream)return;
    float pcm[BLOCK*2];
    /* ~=96ms queue at 32 kHz; bounded generation and no game audio callback. */
    for(int i=0;i<8;i++){
        int queued=SDL_GetAudioStreamQueued(stream);
        if(queued<0 || queued>=6*BLOCK*(int)(sizeof(float)*2))break;
        mix(pcm,BLOCK);
        if(!SDL_PutAudioStreamData(stream,pcm,(int)sizeof(pcm)))break;
    }
}
static int init_at(const char *test_dir){
    if(stream)return 1;
    if(!SDL_InitSubSystem(SDL_INIT_AUDIO))return 0;
    initialized=1;
    realm=0;station=0;muted=0;music_muted=0;ambient_muted=0;event_playing=0;
    master_volume=0.30f;music_volume=0.45f;master_gain=music_gain=movement=0;
    if(test_dir)load_assets(test_dir);
    else {
        const char *base=SDL_GetBasePath();
        if(base){
            char dir[4096];
            int n=snprintf(dir,sizeof(dir),"%s../Resources/audio",base);
            if(n>0&&(size_t)n<sizeof(dir))load_assets(dir);
            n=snprintf(dir,sizeof(dir),"%s../assets/audio",base);
            if(n>0&&(size_t)n<sizeof(dir))load_assets(dir);
        }
    }
    station=radio_available(2)?2:0;if(!radio_available(station))next_station();
    SDL_AudioSpec spec={.format=SDL_AUDIO_F32,.channels=2,.freq=RATE};
    stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,NULL,NULL);
    if(!stream){ew_audio_release();return 0;}
    fill();
    if(!SDL_ResumeAudioStreamDevice(stream)){ew_audio_release();return 0;}
    return 1;
}
int ew_audio_init(void){
    int success=init_at(NULL);
    if(success&&total_bytes==0&&!radio_available(station)){ew_audio_release();return 0;}
    if(success&&SDL_getenv("EW_AUDIO_TEST")){
        int envs=0,songs=0;
        for(int i=0;i<WORLDS;i++)envs+=realms[i].pcm!=NULL;
        for(int i=0;i<STATIONS;i++)songs+=radio_available(i);
        fprintf(stderr,"Emberwild local audio: %d realm beds, %d music tracks, discovery %d, %.2f MiB PCM\n",envs,songs,event.pcm!=NULL,total_bytes/1048576.0);
    }
    return success;
}
void ew_audio_update(int new_realm,float speed,int discovered,int transition){
    if(new_realm>=0&&new_realm<WORLDS)realm=new_realm;
    movement=clampv(speed,0,1);
    if(discovered && event.pcm){event_playing=1;event.position=0;}
    (void)transition; /* Realm crossfade supplies the transition. */
    fill();
}
void ew_audio_set_volume(float v){master_volume=clampv(v,0,1);}
void ew_audio_set_muted(int v){muted=!!v;}
int ew_audio_muted(void){return muted;}
float ew_audio_volume(void){return master_volume;}
void ew_audio_set_ambient_muted(int v){ambient_muted=!!v;}
int ew_audio_ambient_muted(void){return ambient_muted;}
void ew_audio_set_music_muted(int v){music_muted=!!v;}
int ew_audio_music_muted(void){return music_muted;}
void ew_audio_set_music_volume(float v){music_volume=clampv(v,0,1);}
float ew_audio_music_volume(void){return music_volume;}
void ew_audio_cycle_station(void){next_station();}
const char* ew_audio_music_title(void){return radio_available(station)?radio_titles[station]:"NO LOCAL RADIO";}
int ew_audio_music_station(void){return station;}
void ew_audio_release(void){
    if(stream){SDL_DestroyAudioStream(stream);stream=NULL;}
    for(int i=0;i<WORLDS;i++)free_clip(&realms[i]);
    for(int i=0;i<STATIONS;i++)free_clip(&radios[i]);
    free_clip(&event);total_bytes=0;
    if(initialized){SDL_QuitSubSystem(SDL_INIT_AUDIO);initialized=0;}
}
