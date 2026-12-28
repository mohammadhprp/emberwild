// Emberwild local memory journal. Blood owns ecology and exploration.
// Fixed versioned little-endian schema; no native struct serialization, no
// network or external state. Corrupt/unknown saves are preserved byte-for-byte
// and never replaced by a fresh session. All writes use a same-directory temp,
// fsync, exclusive profile lock and atomic rename.
#define _DARWIN_C_SOURCE 1
#define _POSIX_C_SOURCE 200809L
#include "ew_progress.h"
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <unistd.h>
#include <limits.h>

#define REALMS 8
#define KINDS 4
#define SECTOR_MAX 5000
#define POS_MAX 1475000000
#define START_POS 26624
#define MAX_SECTORS 16384
#define TABLE_SIZE 32768
#define HEADER 24
#define PREFIX 80
#define RECORD 16
#define MAX_BYTES (HEADER+PREFIX+MAX_SECTORS*RECORD)
#define PROFILE "progress.v1"
#define LOCK_FILE "progress.lock"
static const unsigned char magic[8]={'E','W','P','R','O','G','1','\0'};
static const uint8_t limits[KINDS]={1,6,4,2};
typedef struct {int32_t realm,x,y; uint8_t marks[KINDS];} Sector;
static Sector sectors[MAX_SECTORS];
static uint32_t index_table[TABLE_SIZE]; // 0 empty, otherwise record index+1
static int count[KINDS],seed,current,xpos[REALMS],ypos[REALMS];
static size_t used;
static int dir_fd=-1,lock_fd=-1,storage=0,opened=0;
static bool dirty,saved_exists;
static struct stat saved_stat;

static bool realm_ok(int r){return r>=0&&r<REALMS;}
static bool sector_ok(int s){return s>=-SECTOR_MAX&&s<=SECTOR_MAX;}
static bool pos_ok(int p){return p>=-POS_MAX&&p<=POS_MAX;}
static bool kind_ok(int k){return k>=0&&k<KINDS;}
static int clean_seed(int s){return s>=0&&s<100000?s:0;}
static uint32_t mix(uint32_t x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;
}
static size_t hash(int r,int x,int y){
    return (size_t)mix(mix((uint32_t)r)^mix((uint32_t)x+0x9e3779b9u)^mix((uint32_t)y+0x85ebca6bu))&(TABLE_SIZE-1u);
}
static Sector *find(int r,int x,int y,bool insert){
    size_t slot=hash(r,x,y);
    for(size_t i=0;i<TABLE_SIZE;i++,slot=(slot+1u)&(TABLE_SIZE-1u)){
        uint32_t n=index_table[slot];
        if(!n){
            if(!insert||used>=MAX_SECTORS)return NULL;
            Sector *s=&sectors[used];*s=(Sector){.realm=r,.x=x,.y=y};
            index_table[slot]=(uint32_t)++used;return s;
        }
        Sector *s=&sectors[n-1];
        if(s->realm==r&&s->x==x&&s->y==y)return s;
    }
    return NULL;
}
static int popcount(uint8_t v){int n=0;while(v){n+=v&1;v>>=1;}return n;}
static void reset(int proposed_seed){
    memset(index_table,0,sizeof index_table);
    memset(count,0,sizeof count);
    used=0;seed=clean_seed(proposed_seed);current=0;
    for(int r=0;r<REALMS;r++)xpos[r]=ypos[r]=START_POS;
    dirty=false;saved_exists=false;memset(&saved_stat,0,sizeof saved_stat);
}
static void close_fds(void){
    if(lock_fd>=0){close(lock_fd);lock_fd=-1;}
    if(dir_fd>=0){close(dir_fd);dir_fd=-1;}
}
static void unavailable(void){
    storage=-1;close_fds();
    fprintf(stderr,"Emberwild: local progress unavailable; playing session-only. Existing save preserved.\n");
}
static bool private_regular(const struct stat *s){
    return S_ISREG(s->st_mode)&&s->st_uid==geteuid()&&s->st_nlink==1&&!(s->st_mode&077);
}
static bool stat_same(const struct stat *a,const struct stat *b){
    if(a->st_dev!=b->st_dev||a->st_ino!=b->st_ino||a->st_size!=b->st_size)return false;
#ifdef __APPLE__
    return a->st_mtimespec.tv_sec==b->st_mtimespec.tv_sec&&a->st_mtimespec.tv_nsec==b->st_mtimespec.tv_nsec
        &&a->st_ctimespec.tv_sec==b->st_ctimespec.tv_sec&&a->st_ctimespec.tv_nsec==b->st_ctimespec.tv_nsec;
#else
    return a->st_mtim.tv_sec==b->st_mtim.tv_sec&&a->st_mtim.tv_nsec==b->st_mtim.tv_nsec
        &&a->st_ctim.tv_sec==b->st_ctim.tv_sec&&a->st_ctim.tv_nsec==b->st_ctim.tv_nsec;
#endif
}
static void store32(unsigned char *p,uint32_t v){
    p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);
}
static uint32_t load32(const unsigned char *p){
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static int32_t load_signed(const unsigned char *p){
    uint32_t u=load32(p);
    // Explicit portable two's-complement decoding (avoid implementation-defined cast).
    int64_t i=(u&0x80000000u)?(int64_t)u-INT64_C(4294967296):(int64_t)u;
    return (int32_t)i;
}
static uint32_t checksum(const unsigned char *p,size_t n){
    // FNV-1a corruption detector, not a security/authentication signature.
    uint32_t h=2166136261u;
    for(size_t i=0;i<n;i++){h^=p[i];h*=16777619u;}return h;
}
static bool read_all(int fd,unsigned char *p,size_t n){
    while(n){ssize_t i=read(fd,p,n);if(i<0&&errno==EINTR)continue;if(i<=0)return false;p+=i;n-=(size_t)i;}
    return true;
}
static bool write_all(int fd,const unsigned char *p,size_t n){
    while(n){ssize_t i=write(fd,p,n);if(i<0&&errno==EINTR)continue;if(i<=0)return false;p+=i;n-=(size_t)i;}
    return true;
}
static bool decode(const unsigned char *b,size_t bytes){
    if(bytes<HEADER+PREFIX||memcmp(b,magic,8)!=0||load32(b+8)!=1||load32(b+20)!=0)return false;
    size_t n=load32(b+12);
    if(n!=bytes-HEADER||n>PREFIX+MAX_SECTORS*RECORD||checksum(b+HEADER,n)!=load32(b+16))return false;
    const unsigned char *p=b+HEADER;
    uint32_t s=load32(p),r=load32(p+4),records=load32(p+8);
    if(s>=100000||r>=REALMS||records>MAX_SECTORS||load32(p+12)!=0||n!=PREFIX+(size_t)records*RECORD)return false;
    for(int i=0;i<REALMS;i++){
        int x=load_signed(p+16+i*8),y=load_signed(p+20+i*8);
        if(!pos_ok(x)||!pos_ok(y))return false;
    }
    seed=(int)s;current=(int)r;
    for(int i=0;i<REALMS;i++){
        xpos[i]=load_signed(p+16+i*8);ypos[i]=load_signed(p+20+i*8);
    }
    for(uint32_t i=0;i<records;i++){
        const unsigned char *q=p+PREFIX+(size_t)i*RECORD;
        int realm=load_signed(q),x=load_signed(q+4),y=load_signed(q+8);
        if(!realm_ok(realm)||!sector_ok(x)||!sector_ok(y)||find(realm,x,y,false))return false;
        uint8_t nonzero=0;
        for(int k=0;k<KINDS;k++){
            uint8_t m=q[12+k],limit=(uint8_t)((1u<<limits[k])-1u);
            if(m&~limit)return false;
            nonzero|=m;
        }
        if(!nonzero)return false;
        Sector *entry=find(realm,x,y,true);
        if(!entry)return false;
        for(int k=0;k<KINDS;k++){entry->marks[k]=q[12+k];count[k]+=popcount(entry->marks[k]);}
    }
    return true;
}
static bool load_profile(void){
    int fd=openat(dir_fd,PROFILE,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0){
        if(errno==ENOENT){dirty=true;return true;} // persist the initial seed
        return false;
    }
    struct stat before,after;
    bool ok=false;
    if(fstat(fd,&before)==0&&private_regular(&before)&&before.st_size>=HEADER+PREFIX&&before.st_size<=MAX_BYTES){
        size_t bytes=(size_t)before.st_size;
        unsigned char *b=malloc(bytes);
        if(b&&read_all(fd,b,bytes)&&fstat(fd,&after)==0&&stat_same(&before,&after)&&decode(b,bytes)){
            saved_stat=after;saved_exists=true;ok=true;
        }
        free(b);
    }
    close(fd);return ok;
}
static int open_dir(const char *dir,int proposed_seed){
    if(mkdir(dir,0700)<0&&errno!=EEXIST){unavailable();return seed;}
    dir_fd=open(dir,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    struct stat d,l;
    if(dir_fd<0||fstat(dir_fd,&d)<0||!S_ISDIR(d.st_mode)||d.st_uid!=geteuid()||(d.st_mode&077)){unavailable();return seed;}
    lock_fd=openat(dir_fd,LOCK_FILE,O_RDWR|O_CREAT|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
    if(lock_fd<0||fstat(lock_fd,&l)<0||!private_regular(&l)||flock(lock_fd,LOCK_EX|LOCK_NB)<0){unavailable();return seed;}
    storage=1;
    if(!load_profile()){reset(proposed_seed);unavailable();}
    return seed;
}
static bool replay(void){
    // All screenshot/benchmark/native replay runs are intentionally ephemeral.
    const char *frames=getenv("EW_FRAMES"),*shot=getenv("EW_SCREENSHOT");
    return (frames&&*frames&&strcmp(frames,"0")!=0)||(shot&&*shot);
}
int ew_progress_open(int proposed_seed){
    if(opened)ew_progress_close();
    reset(proposed_seed);opened=1;storage=0;
    if(replay()){
        // Optional explicit test coordinates only for isolated replay files.
        const char *xx=getenv("EW_TEST_X"),*yy=getenv("EW_TEST_Y"),*rr=getenv("EW_TEST_REALM");
        if(xx&&yy&&rr){char *ex,*ey,*er;long x=strtol(xx,&ex,10),y=strtol(yy,&ey,10),r=strtol(rr,&er,10);
            if(!*ex&&!*ey&&!*er&&x>=-POS_MAX&&x<=POS_MAX&&y>=-POS_MAX&&y<=POS_MAX&&r>=0&&r<REALMS){current=(int)r;xpos[r]=(int)x;ypos[r]=(int)y;}}
        return seed;
    }
    const char *home=getenv("HOME");
    if(!home||home[0]!='/'){unavailable();return seed;}
    char dir[PATH_MAX];
    int n=snprintf(dir,sizeof dir,"%s/Library/Application Support/Emberwild 3D Preview",home);
    if(n<0||n>=(int)sizeof dir){unavailable();return seed;}
    return open_dir(dir,proposed_seed);
}
#ifdef EW_PROGRESS_TESTING
int ew_progress_open_at(const char *dir,int proposed_seed){
    if(opened)ew_progress_close();
    reset(proposed_seed);opened=1;storage=0;
    if(!dir||dir[0]!='/'){unavailable();return seed;}
    return open_dir(dir,proposed_seed);
}
#endif
int ew_progress_marks(int realm,int sx,int sy,int kind){
    if(!opened||!realm_ok(realm)||!sector_ok(sx)||!sector_ok(sy)||!kind_ok(kind))return 0;
    Sector *s=find(realm,sx,sy,false);return s?s->marks[kind]:0;
}
int ew_progress_mark(int realm,int sx,int sy,int kind,int id){
    if(!opened||!realm_ok(realm)||!sector_ok(sx)||!sector_ok(sy)||!kind_ok(kind)||id<0||id>=limits[kind])return -1;
    Sector *s=find(realm,sx,sy,true);if(!s)return -1;
    uint8_t bit=(uint8_t)(1u<<id);
    if(s->marks[kind]&bit)return 0;
    s->marks[kind]|=bit;count[kind]++;dirty=true;
    return 1;
}
int ew_progress_count(int kind){return opened&&kind_ok(kind)?count[kind]:0;}
int ew_progress_saved_realm(void){return opened?current:0;}
int ew_progress_saved_x(int realm){return opened&&realm_ok(realm)?xpos[realm]:START_POS;}
int ew_progress_saved_y(int realm){return opened&&realm_ok(realm)?ypos[realm]:START_POS;}
void ew_progress_position(int realm,int x,int y){
    if(!opened||!realm_ok(realm)||!pos_ok(x)||!pos_ok(y))return;
    if(current!=realm||xpos[realm]!=x||ypos[realm]!=y){
        current=realm;xpos[realm]=x;ypos[realm]=y;dirty=true;
    }
}
int ew_progress_storage_status(void){return storage;}
static bool target_unchanged(void){
    struct stat now;
    if(fstatat(dir_fd,PROFILE,&now,AT_SYMLINK_NOFOLLOW)<0)return !saved_exists&&errno==ENOENT;
    return saved_exists&&private_regular(&now)&&stat_same(&saved_stat,&now);
}
int ew_progress_flush(void){
    if(!opened||storage==0)return 1;
    if(storage<0)return 0;
    if(!dirty)return 1;
    size_t n=PREFIX+used*RECORD,bytes=HEADER+n;
    unsigned char *b=calloc(1,bytes);
    if(!b)return 0;
    memcpy(b,magic,8);store32(b+8,1);store32(b+12,(uint32_t)n);
    unsigned char *p=b+HEADER;
    store32(p,(uint32_t)seed);store32(p+4,(uint32_t)current);store32(p+8,(uint32_t)used);
    for(int i=0;i<REALMS;i++){store32(p+16+i*8,(uint32_t)xpos[i]);store32(p+20+i*8,(uint32_t)ypos[i]);}
    for(size_t i=0;i<used;i++){
        const Sector *s=&sectors[i];unsigned char *q=p+PREFIX+i*RECORD;
        store32(q,(uint32_t)s->realm);store32(q+4,(uint32_t)s->x);store32(q+8,(uint32_t)s->y);memcpy(q+12,s->marks,KINDS);
    }
    store32(b+16,checksum(p,n));
    char tmp[80];int fd=-1;
    // No overwrite even of leftover temp files. The private directory and
    // profile lock isolate concurrent game instances.
    static unsigned serial;
    for(unsigned tries=0;tries<128;tries++){
        snprintf(tmp,sizeof tmp,".progress.tmp.%ld.%u",(long)getpid(),++serial);
        fd=openat(dir_fd,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        if(fd>=0||errno!=EEXIST)break;
    }
    if(fd<0){free(b);return 0;}
    bool ok=write_all(fd,b,bytes)&&fsync(fd)==0;
    free(b);
    if(close(fd)<0)ok=false;
    if(!ok){(void)unlinkat(dir_fd,tmp,0);return 0;}
    if(!target_unchanged()){
        (void)unlinkat(dir_fd,tmp,0);unavailable();return 0;
    }
    if(!saved_exists){
        // First publication is explicitly no-overwrite. Link+unlink is atomic
        // for the visible target and works on the same local filesystem.
        ok=linkat(dir_fd,tmp,dir_fd,PROFILE,0)==0;
        (void)unlinkat(dir_fd,tmp,0);
    }else{
        ok=renameat(dir_fd,tmp,dir_fd,PROFILE)==0;
        if(!ok)(void)unlinkat(dir_fd,tmp,0);
    }
    if(!ok)return 0;
    (void)fsync(dir_fd); // some filesystems don't support directory fsync
    if(fstatat(dir_fd,PROFILE,&saved_stat,AT_SYMLINK_NOFOLLOW)<0||!private_regular(&saved_stat)){
        unavailable();return 0;
    }
    saved_exists=true;dirty=false;return 1;
}
void ew_progress_close(void){
    if(opened)(void)ew_progress_flush();
    close_fds();opened=0;storage=0;
}
