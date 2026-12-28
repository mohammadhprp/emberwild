#define _DARWIN_C_SOURCE 1
#define _POSIX_C_SOURCE 200809L
#include "ew_progress.h"
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <dirent.h>
#include <limits.h>

static char root[]="/tmp/ew-progress-test.XXXXXX";
static void make(char *dir,const char *name){
    assert(snprintf(dir,PATH_MAX,"%s/%s",root,name)>0);
}
static void profile(char *out,const char *dir){
    assert(snprintf(out,PATH_MAX,"%s/progress.v1",dir)>0);
}
static unsigned char *read_fixture(const char *dir,size_t *n){
    char p[PATH_MAX];profile(p,dir);
    FILE *f=fopen(p,"rb");assert(f);assert(fseek(f,0,SEEK_END)==0);long size=ftell(f);assert(size>0);rewind(f);
    *n=(size_t)size;unsigned char *bytes=malloc(*n);assert(bytes);assert(fread(bytes,1,*n,f)==*n);assert(fclose(f)==0);
    return bytes;
}
static void write_fixture(const char *dir,const unsigned char *bytes,size_t n){
    char p[PATH_MAX];profile(p,dir);
    FILE *f=fopen(p,"wb");assert(f);assert(fwrite(bytes,1,n,f)==n);assert(fclose(f)==0);
    assert(chmod(p,0600)==0);
}
static void assert_preserved(const char *dir,const unsigned char *bytes,size_t n){
    size_t actual_len;unsigned char *actual=read_fixture(dir,&actual_len);
    assert(actual_len==n&&memcmp(actual,bytes,n)==0);free(actual);
}
static void store32(unsigned char *p,uint32_t v){for(int i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static uint32_t checksum(const unsigned char *p,size_t n){uint32_t h=2166136261u;for(size_t i=0;i<n;i++){h^=p[i];h*=16777619u;}return h;}
static void clear_fixture(const char *dir){
    // Only test-owned directories under our mkdtemp root; no recursion/symlinks.
    DIR *d=opendir(dir);assert(d);struct dirent *e;
    while((e=readdir(d))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;
        char p[PATH_MAX];assert(snprintf(p,sizeof p,"%s/%s",dir,e->d_name)>0);assert(unlink(p)==0);
    }
    closedir(d);assert(rmdir(dir)==0);
}

static void roundtrip(void){
    char dir[PATH_MAX];make(dir,"roundtrip");
    assert(ew_progress_open_at(dir,23456)==23456&&ew_progress_storage_status()==1);
    assert(ew_progress_saved_x(0)==26624&&ew_progress_saved_y(7)==26624);
    assert(ew_progress_mark(0,-5000,5000,0,0)==1);
    assert(ew_progress_mark(0,-5000,5000,0,0)==0);
    assert(ew_progress_mark(0,-5000,5000,1,5)==1);
    assert(ew_progress_mark(0,-5000,5000,1,5)==0);
    assert(ew_progress_mark(0,-5000,5000,2,3)==1);
    assert(ew_progress_mark(7,-5000,5000,1,5)==1); // another realm
    assert(ew_progress_mark(0,-4999,5000,1,5)==1); // another sector
    assert(ew_progress_mark(6,19,-23,3,1)==1);
    assert(ew_progress_mark(0,-5001,0,0,0)==-1);
    assert(ew_progress_mark(8,0,0,0,0)==-1);
    assert(ew_progress_mark(0,0,0,4,0)==-1);
    assert(ew_progress_mark(0,0,0,1,6)==-1);
    assert(ew_progress_count(0)==1&&ew_progress_count(1)==3&&ew_progress_count(2)==1&&ew_progress_count(3)==1);
    ew_progress_position(1,-1475000000,123456);
    ew_progress_position(7,1000,-1000);
    ew_progress_position(0,INT_MAX,0);
    assert(ew_progress_saved_realm()==7);
    assert(ew_progress_flush()==1); // initial atomic publication
    char p[PATH_MAX];profile(p,dir);struct stat st;assert(stat(p,&st)==0&&(st.st_mode&077)==0&&st.st_nlink==1);
    ew_progress_close();
    assert(ew_progress_open_at(dir,99999)==23456);
    assert(ew_progress_saved_realm()==7&&ew_progress_saved_x(1)==-1475000000&&ew_progress_saved_y(7)==-1000);
    assert(ew_progress_marks(0,-5000,5000,1)==32&&ew_progress_marks(0,-5000,5000,2)==8);
    assert(ew_progress_mark(0,-5000,5000,1,5)==0&&ew_progress_count(1)==3);
    assert(ew_progress_mark(3,-7,11,0,0)==1&&ew_progress_flush()==1); // replacement path
    ew_progress_close();
    assert(ew_progress_open_at(dir,1)==23456&&ew_progress_count(0)==2);
    // Concurrent independent instance cannot overwrite the locked profile.
    pid_t child=fork();assert(child>=0);
    if(!child){
        ew_progress_close(); // drop this process's inherited fd only
        assert(ew_progress_open_at(dir,4)==4&&ew_progress_storage_status()==-1);
        assert(ew_progress_mark(5,0,0,0,0)==1&&ew_progress_flush()==0);
        ew_progress_close();_exit(0);
    }
    int statloc;assert(waitpid(child,&statloc,0)==child&&WIFEXITED(statloc)&&WEXITSTATUS(statloc)==0);
    ew_progress_close();
    assert(ew_progress_open_at(dir,1)==23456&&ew_progress_count(0)==2&&ew_progress_marks(5,0,0,0)==0);
    ew_progress_close();
    clear_fixture(dir);
    puts("PASS roundtrip/negative coordinates/unique marks/atomic update/lock");
}

static void corrupt(void){
    char dir[PATH_MAX];make(dir,"corrupt");
    assert(ew_progress_open_at(dir,56)==56);
    assert(ew_progress_mark(0,-1,2,0,0)==1);
    assert(ew_progress_mark(1,3,-4,1,0)==1);
    assert(ew_progress_flush()==1);ew_progress_close();
    size_t n;unsigned char *valid=read_fixture(dir,&n),*b=malloc(n+1);assert(b);
    const char *cases[]={"checksum","truncated","unknown version","duplicate sector","invalid mask","invalid coordinate","trailing bytes"};
    for(int i=0;i<7;i++){
        memcpy(b,valid,n);size_t len=n;
        if(i==0)b[n-1]^=0x80;
        if(i==1)len=n-2;
        if(i==2)store32(b+8,2);
        if(i==3){memcpy(b+24+80+16,b+24+80,16);store32(b+16,checksum(b+24,n-24));}
        if(i==4){b[24+80+12]=0x80;store32(b+16,checksum(b+24,n-24));}
        if(i==5){store32(b+24+80+4,5001);store32(b+16,checksum(b+24,n-24));}
        if(i==6){b[n]=1;len=n+1;}
        write_fixture(dir,b,len);
        assert(ew_progress_open_at(dir,99)==99&&ew_progress_storage_status()==-1);
        assert(ew_progress_count(0)==0&&ew_progress_count(1)==0);
        assert(ew_progress_mark(3,4,5,1,0)==1);
        assert(ew_progress_flush()==0);ew_progress_close();
        assert_preserved(dir,b,len);
        printf("PASS rejected and preserved %s\n",cases[i]);
    }
    write_fixture(dir,valid,n);
    assert(ew_progress_open_at(dir,1)==56);
    // External replacement after load also causes safe fallback, preserving new bytes.
    const unsigned char external[]={7,1,9,2};
    write_fixture(dir,external,sizeof external);
    assert(ew_progress_mark(2,0,0,0,0)==1&&ew_progress_flush()==0&&ew_progress_storage_status()==-1);
    ew_progress_close();assert_preserved(dir,external,sizeof external);
    free(b);free(valid);clear_fixture(dir);puts("PASS external modification preserved");
}

static void capacity(void){
    char dir[PATH_MAX];make(dir,"capacity");
    assert(ew_progress_open_at(dir,1)==1);
    int n=0;
    for(int y=0;y<2;y++)for(int x=-5000;x<=5000&&n<16384;x++,n++)assert(ew_progress_mark(0,x,y,0,0)==1);
    assert(n==16384&&ew_progress_count(0)==16384);
    assert(ew_progress_mark(0,-5000,0,0,0)==0);
    assert(ew_progress_mark(0,-5000,0,1,0)==1); // full table still permits existing sector
    assert(ew_progress_mark(1,0,0,0,0)==-1&&ew_progress_count(0)==16384);
    assert(ew_progress_flush()==1);ew_progress_close();
    assert(ew_progress_open_at(dir,99)==1&&ew_progress_count(0)==16384&&ew_progress_count(1)==1);
    ew_progress_close();clear_fixture(dir);puts("PASS bounded ledger capacity");
}
static void replay(void){
    assert(setenv("EW_FRAMES","12",1)==0);
    assert(ew_progress_open(54)==54&&ew_progress_storage_status()==0);
    assert(ew_progress_mark(0,0,0,0,0)==1&&ew_progress_flush()==1);
    ew_progress_close();unsetenv("EW_FRAMES");
    assert(setenv("EW_SCREENSHOT","synthetic",1)==0);
    assert(ew_progress_open(55)==55&&ew_progress_storage_status()==0&&ew_progress_count(0)==0);
    ew_progress_close();unsetenv("EW_SCREENSHOT");puts("PASS replay profiles never access live saves");
}

int main(void){
    assert(mkdtemp(root));
    roundtrip();corrupt();capacity();replay();
    assert(rmdir(root)==0);
    puts("Emberwild progression persistence: all tests passed.");
    return 0;
}
