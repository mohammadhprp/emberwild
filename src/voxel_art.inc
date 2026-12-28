// Authored pixel silhouettes, extruded into actual voxel meshes. The traveler
// mask is sampled from the user's selected Emberwild icon (not a humanoid).
// Greedy meshing removes interior faces and merges adjacent exposed faces.
#define ART_MAX 32
#define ART_QUADS 2048
#define ART_ROWS(name) (int)(sizeof(name)/sizeof(name[0])),name
static const char *ghost_rows[]={
"..........OOOOOOOO.........","..........OOOOOOOO.........","......OOOOOOOOOOOOOOO......","......OOOOOOOOOOOOOOO......","....OOOOOOOOOOOOOOOOOOO....","....OOOOOOOOOOOOOOOOOOO....","..OOOOOOOOOOOOOOOOOOOOOOO..","..OOOOOOWWWWOOOOOWWWWWOOO..","..OOOOOOWWWWOOOOOWWWWWOOO..","..OOOOWWWWWWOOOOWWWWWWOOO..","..OOOOWWWWPPPOOOWWWWPPPOO..","OOOOOOWWWWPPPOOOWWWWPPPOOOO","OOOOOOWWWWPPPOOOWWWWPPPOOOO","OOOOOOWWWWPPPOOOWWWWPPPOOOO","OOOOOOWWWWWWOOOOWWWWWWOOOOO","OOOOOOWWWWWWOOOOWWWWWWOOOOO","OOOOOOOOOOOOOOOOOOOOOOOOOOO","OOOOOOOOOOOOOOOOOOOOOOOOOOO","OOOOOOOOOOOOOOOOOOOOOOOOOOO","OOOOOOOOOOOOOOOOOOOOOOOOOOO","OOOOOOOOOOOOOOOOOOOOOOOOOOO","OOOOOOOOOOOOOOOOOOOOOOOOOOO","OOOO...OOOOO...OOOOO...OOOO","OOOO...OOOOO...OOOOO...OOOO","OOOO....OOOO...OOOO....OOOO","OOOO....OOOO...OOOO....OOOO"};
static const char *rabbit_rows[]={"....OO....OO....","....AO....AO....","....AO....AO....","....OO....OO....","...OOOOOOOOOO...","..OOOOOOOOOOOO..",".OOOOOOOWWWOOOO.",".OOOOWWWWPPPOOO.",".OOOOWWWWPPPOOO.","OOOOOOOOOOOOOOOO","OOOOOOOOOOOOOOOO","OOOOOOOOOOOOOOAO",".OOOOOOOOOOOOOOO","..OOOOOOOOOOOO..","..DD.........DD."};
static const char *deer_rows[]={".DD..DD..DD..DD.","..DDDD....DDDD..","....DD....DD....","....OOOOOOOO....","...OOOOOOOOOO...","..OOOOOWWWOOOO..","..OOOWWWWPPPOO..","..OOOWWWWPPPOO..",".OOOOOOOOOOOOOO.","OOOOOOOOOOOOOOOO","OOOOOAAOOAAOOOOO","OOOOOOOOOOOOOOOO",".OOOOOOOOOOOOOO.","..DD..DD..DD..DD","..DD..DD..DD..DD"};
static const char *bird_rows[]={".......OO.......",".....OOOOOO.....","...OOOOOOOOOO...","..OOOOOWWWOOOO..",".OOOOWWWWPPPOOO.",".OOOOWWWWPPPOOOA","OOOOOOOOOOOOOOAA","AAOOOOOOOOOOOOO.",".AAOOOOOOOOOOOO.","..AAOOOOOOOOOO..","....OOOOOOOO....","......D..D......"};
static const char *wing_rows[]={".OOO.......OOO.","OOOOO.....OOOOO","OOOOOO...OOOOOO","OAAOOO...OOOAAO","OAAOOOOOOOOOAAO","OOOOOWWWOOOOOOO",".OOOOWPPOOOOOO.","..OOOOOOOOOOO..","..OOOODOOOOOO..","...DD...DD....."};
static const char *fish_rows[]={"........OOOOO....","......OOOOOOOOO..",".O..OOOOOOOOOOOO.",".OOOOOOOOWWWOOOO.","OOOOOOOWWWWPPPOOO","OOOOOOOWWWWPPPOOO",".OOOOOOOOOOOOOOOO",".O..OOOOOOOAAOOO.","......OOOOAAAAO..","........OOOOO....",".........D......."};
static const char *turtle_rows[]={"....OOOOOOOO.....","..OOOOOOOOOOOO...",".OOAOOAAOOAOOOO..",".OOOOOOOOOOOOOOO.","OOOOOOOOOOOOOWWW.","OOOOOOOOOOOOWWPPP","OOOOOOOOOOOOWWPPP",".OOOOOOOOOOOOOOOO","..DDOOOOOOOOOODO.","..DD..DD..DD....."};
static const char *jelly_rows[]={".....OOOOOO.....","...OOOOOOOOOO...","..OOOOOOOOOOOO..",".OOOOOOOWWWOOOO.",".OOOOWWWWPPPOOO.",".OOOOWWWWPPPOOO.","OOOOOOOOOOOOOOOO","OOOOOOOOOOOOOOOO","OOO.OOO.OOO.OOO.","OO..OO..OO..OO..","OO..OO...O..OO..",".O...O...O...O.."};
static const char *crawler_rows[]={"....OO.....OO....",".....OO...OO.....","......OOOOO......","....OOOOOOOOO....","...OOOOOWWWOOO...","..OOOOWWWWPPPOO..","..OOOOWWWWPPPOO..",".OOOOOOOOOOOOOOO.","OOOOOAAAAAOOOOOOO","OOOOOOOOOOOOOOOOO",".DDD.DDD.DDD.DDD.",".DD....D..D....DD"};
static const char *fox_rows[]={"..OO.......OO..",".OOOO.....OOOO.",".OAOO.....OOAO.",".OOOOOOOOOOOOO.","..OOOOOWWWOOOO.",".OOOOWWWWPPPOOO",".OOOOWWWWPPPOOO","OOOOOOOOOOOOOOO","OOOOOOOOOOOOOOO","DDAAAAAAAAAOODD",".DDOOOOOOOODDD.","..DD.....DD...."};
static const char *bear_rows[]={".OOOO.....OOOO.","OOOOOO...OOOOOO","OOOOOOOOOOOOOOO",".OOOOOOOOOOOOO.",".OOOOOWWWOOOOO.","OOOOOWWWWPPPOOO","OOOOOWWWWPPPOOO","OOOOOOOOOOOOOOO","OOOOOAAAAOOOOOO","OOOOOOOOOOOOOOO",".OOOOOOOOOOOOO.","..DD......DD..."};
static const char *snail_rows[]={"...OOOOO........","..OOOOOOO....O..",".OOAAAAOOO...O..","OOAAOOAAOOOOOOO.","OOAAOOAAOOOWWWO.","OOAAAAAAOOWWPPP.","OOOOOOOOOOWWPPP.","OOOOOOOOOOOOOOOO",".OOOOOOOOOOOOOOO","..AAAAAAAAAAAA.."};
static const char *robot_rows[]={"......O.........",".....OOO........","......O.........","..OOOOOOOOOOOO..",".OOOOOOOOOOOOOO.",".OOOOOWWWWOOOOO.",".OOOWWWWPPPOOOO.",".OOOWWWWPPPOOOO.",".OOOOOOOOOOOOOO.",".OOOAAAAAAAOOOO.",".OOOOOOOOOOOOOO.","..OOO..OO..OOO.."};
static const char *camel_rows[]={"...........OOOO..","...........OOOOO.","...........OWWWO.","...OOOO...OOWPPP.","..OOOOOO..OOWPPP.",".OOOOOOOOOOOOOOO.","OOOOOOOOOOOOOOOOO","OOOOOOOOOOOOOOOOO",".OOOOOOOOOOOOOOO.","..OO...OO....OO..","..OO...OO....OO..","..DD...DD....DD.."};
// Handcrafted voxel botanicals: lights, shaded lower boughs and trunk motifs
// appear as exposed pixel faces rather than spherical placeholder shapes.
static const char *canopy_rows[]={".......LLL.......","....LLLOOLLL.....","...LOOOOOOOOLL...","..LOOALOOOOOOOL..",".LOOOOOOLLOOOOOL.","LOOOOOOOOOOOAOOOL","LOOOLLOOOOOOOOOOL","OOOAOOOOOOOOOOOOO","OOOOOOOOOAOOOOOOO",".OOOOOOOOOOOOOOO.","..AAOOOOOOOAAAA..","...AAAAOOAAAAA...",".....ADDDDAA.....","......DDDD.......","......DDDD.......","......DDLDD......","......DDDD.......",".....DDDDDD......"};
static const char *pine_rows[]={"........L........",".......LOL.......",".......LOO.......","......LOOOL......","......LOOOO......",".....LOOOOOO.....","....LOOOOOOOL....",".....AAAAAAA.....","....LOOOOOOOL....","...LOOOLOOOOOL...","..LOOOOOOOOOOOL..","...AAAAAAAAAAA...","..LOOOOOOOOOOOL..",".LOOOOOLOOOOOOOL.","LOOOOOOOOOOOOOOOL","OAAAAAAAAAAAAAAAO","......DDDDD......","......DDDDD......",".....DDDDDDD....."};
static const char *coral_rows[]={"...L....L....L...","...O....O....O...",".L.O..L.O....O.L.",".OOO..O.O....OOO.","...O..OOO..L.O...","...OO.O.O..O.O...","....OOOOO..OOO...","......OOOOOO.....",".......OOO.......","......AOOOA......",".....AAAAAAA....."};
static const char *cactus_rows[]={"......LLL.......","......OOO.......","......OOO.......","..L...OOO....L..","..O...OOO....O..","..OOO.OOO..OOO..","....OOOOOOOO....","......OOO.......","......OOO.......",".....AOOOA......","....AAAAAAA....."};
static const char *crystal_rows[]={".......L.........","......LOL........","......LOO........","....L.LOO.L......","....OOLOO.OO.....","...OOOLOO.OO.....","...OOOLOO.OOL....",".L.OOOLOOOOOO.L..","OOLOOOLOOOOOOOOO.","OOOOOOOOOOOOOOOOO",".AAAAAAAAAAAAAAA."};
static const char *mushroom_rows[]={".....LLLLL.....","...LLOOOOLLL...","..LOOOOOAOOOL..",".LOOAAOOOOOOOL.","LOOOOOOOAAOOOOL","OAAAAAAAAAAAAAO",".....DDDDD.....","......DDD......","......DDD......",".....DDDDD....."};
static const char *gear_rows[]={"......AAA......","...D..AAA..D...","..DDOOOOOOODD..","....OOALOOO....",".AAOOOLOOOOAA..",".AAOOOOOOOOAA..","....OOOOOOO....","..DDOOOOOOODD..","...D..DDD..D...","......DDD......",".....DDDDD....."};
static const char *leaf_rows[]={"......LLL","....LLOO.","...OOOA..","..OOAA...","..DA.....",".DD......"};
static const char *flower_rows[]={"..OO.OO..",".OOOOOOO.",".OOAAOOO.",".OOAAOOO.","..OOOOO..","....D....","....D...."};
static const char *star_rows[]={"....L....","....O....","..OOOOO..","...OOO...",".OOO.OOO.","...D.D..."};
// Helmet is an airy stepped rim, intentionally not a new character head.
static const char *helmet_rows[]={
".........LLLLLLLLLLL.........","......LLL...........LLL......","....LL.................LL....","...L.....................L...","..L.......................L..",".L.........................L.","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L","L...........................L",".L.........................L.","..L.......................L..","...LL...................LL...",".....LL...............LL.....",".......LLLLLLLLLLLLLLL......."};
static const char *rock_rows[]={"....OOO....","..OOOOOOO..",".OOOOOOOOO.","OOOOOOOOOOO","OOOOOOOOOOO",".AAAAAAAAA."};

// Tiny expressive voxel accessories, below the eyes and clear of the skirt.
// A scarf, pin, badge or ribbon is deliberately not a replacement body.
static const char *cloth_green[]={"..OOO......","..AOOO.....","...DOAO....","....LOO....","....OO.....","...DD......"};
static const char *cloth_reef[]={"....DDD....","...OLLOO...","...OLLOO...","...OOAAO...","....DDD...."};
static const char *cloth_space[]={"...DDDDD...","..DOLAODD..","..DOLLAD...","...DDDD...."};
static const char *cloth_dunes[]={"..LLL......","..OOAA.....","...OOAO....","....OOO....","....OA.....","...DD......"};
static const char *cloth_frost[]={"..OOO......","..AOAO.....","...ODAO....","....OAA....","....OAA....","....DDD...."};
static const char *cloth_hollow[]={".....L.....","....LOL....","...LOAOL...","....LOL....",".....D....."};
static const char *cloth_cloud[]={"..OOO......","..AALL.....","...OOLO....","....OOO....","....DD....."};
static const char *cloth_rust[]={"....DDD....","...DOLAD...","..DOLLOAD..","...DAAAD...","....DDD...."};

typedef enum {ART_GHOST,ART_RABBIT,ART_DEER,ART_BIRD,ART_WING,ART_FISH,ART_TURTLE,ART_JELLY,ART_CRAWLER,ART_FOX,ART_BEAR,ART_SNAIL,ART_ROBOT,ART_CAMEL,ART_CANOPY,ART_PINE,ART_CORAL,ART_CACTUS,ART_CRYSTAL,ART_MUSHROOM,ART_GEAR,ART_LEAF,ART_FLOWER,ART_STAR,ART_HELMET,ART_ROCK,ART_CLOTH_GREEN,ART_CLOTH_REEF,ART_CLOTH_SPACE,ART_CLOTH_DUNES,ART_CLOTH_FROST,ART_CLOTH_HOLLOW,ART_CLOTH_CLOUD,ART_CLOTH_RUST,ART_COUNT} ArtKind;
typedef struct {int rows;const char *const *mask;int depth;} ArtSpec;
static const ArtSpec art_specs[ART_COUNT]={
 {ART_ROWS(ghost_rows),12},{ART_ROWS(rabbit_rows),8},{ART_ROWS(deer_rows),7},{ART_ROWS(bird_rows),7},{ART_ROWS(wing_rows),5},{ART_ROWS(fish_rows),6},{ART_ROWS(turtle_rows),9},{ART_ROWS(jelly_rows),8},{ART_ROWS(crawler_rows),8},{ART_ROWS(fox_rows),8},{ART_ROWS(bear_rows),9},{ART_ROWS(snail_rows),8},{ART_ROWS(robot_rows),8},{ART_ROWS(camel_rows),7},{ART_ROWS(canopy_rows),15},{ART_ROWS(pine_rows),14},{ART_ROWS(coral_rows),7},{ART_ROWS(cactus_rows),5},{ART_ROWS(crystal_rows),9},{ART_ROWS(mushroom_rows),11},{ART_ROWS(gear_rows),6},{ART_ROWS(leaf_rows),3},{ART_ROWS(flower_rows),3},{ART_ROWS(star_rows),3},{ART_ROWS(helmet_rows),3},{ART_ROWS(rock_rows),8},
 {ART_ROWS(cloth_green),3},{ART_ROWS(cloth_reef),3},{ART_ROWS(cloth_space),3},{ART_ROWS(cloth_dunes),3},{ART_ROWS(cloth_frost),3},{ART_ROWS(cloth_hollow),3},{ART_ROWS(cloth_cloud),3},{ART_ROWS(cloth_rust),3}
};
enum {MAT_NONE,MAT_BODY,MAT_ACCENT,MAT_DARK,MAT_LIGHT,MAT_WHITE,MAT_PUPIL};
typedef struct {uint8_t pt[4][3],mat;int8_t axis,sign;} ArtQuad;
typedef struct {int w,h,d,n;bool ready;ArtQuad quads[ART_QUADS];} ArtMesh;
typedef struct {Color body,accent,dark,light;} ArtPaint;
static ArtMesh art_meshes[ART_COUNT];
static bool mirror_art=false;
static uint8_t art_material(char ch){switch(ch){case 'O':return MAT_BODY;case 'A':return MAT_ACCENT;case 'D':return MAT_DARK;case 'L':return MAT_LIGHT;case 'W':return MAT_WHITE;case 'P':return MAT_PUPIL;default:return 0;}}
static uint8_t art_pixel(const ArtSpec *a,int x,int z){int r=a->rows-1-z;if(r<0||r>=a->rows||x<0||x>=(int)strlen(a->mask[r]))return 0;return art_material(a->mask[r][x]);}
static int vox_index(int x,int y,int z){return ((z*ART_MAX+y)*ART_MAX+x);}
static uint8_t vox_at(const uint8_t *v,const int dim[3],const int c[3]){for(int i=0;i<3;i++)if(c[i]<0||c[i]>=dim[i])return 0;return v[vox_index(c[0],c[1],c[2])];}
static ArtMesh *build_art(ArtKind kind){
    ArtMesh *m=&art_meshes[kind];if(m->ready)return m;const ArtSpec *a=&art_specs[kind];m->h=a->rows;m->d=a->depth;
    for(int r=0;r<a->rows;r++)m->w=imax(m->w,(int)strlen(a->mask[r]));
    if(kind==ART_CANOPY){m->w=19;m->d=19;m->h=26;}else if(kind==ART_PINE){m->w=17;m->d=17;m->h=27;}else if(kind==ART_ROCK){m->w=13;m->d=11;m->h=8;}else if(kind==ART_CRYSTAL){m->w=15;m->d=13;m->h=18;}else if(kind==ART_MUSHROOM){m->w=15;m->d=15;m->h=16;}
    if(m->w>ART_MAX||m->h>ART_MAX||m->d>ART_MAX)return NULL;
    uint8_t volume[ART_MAX*ART_MAX*ART_MAX]={0};int dims[3]={m->w,m->d,m->h};
    if(kind==ART_CRYSTAL){
        // Three mineral prisms grow in different directions/heights; every
        // cross-section is a faceted 3D octagon, not a row of extruded plates.
        static const int centers[3][4]={{7,6,17,4},{3,8,10,3},{11,3,12,3}};
        for(int z=0;z<m->h;z++)for(int y=0;y<m->d;y++)for(int x=0;x<m->w;x++){
            int mat=0;
            for(int i=0;i<3;i++){float dx=fabsf(x-(float)centers[i][0]-.05f*z*(i==1?-1:1)),dy=fabsf(y-(float)centers[i][1]);int h=centers[i][2];float r=centers[i][3];if(z>=h)continue;if(z>h-6)r*=fmaxf(.17f,(h-z)/6.f);
                if(dx<=r&&dy<=r&&dx+dy*.43f<=r&&dy+dx*.43f<=r){mat=z>h-5?MAT_LIGHT:i==1?MAT_ACCENT:MAT_BODY;}}
            volume[vox_index(x,y,z)]=(uint8_t)mat;
        }
    }else if(kind==ART_MUSHROOM){
        // Round voxel cap and distinct stem, with a designed stippled cap
        // pattern around the whole volume independent of camera angle.
        for(int z=0;z<m->h;z++)for(int y=0;y<m->d;y++)for(int x=0;x<m->w;x++){
            float dx=x-7.f,dy=y-7.f;int mat=0;
            if(z<9&&dx*dx+dy*dy<5.4f)mat=MAT_DARK;
            if(z<2&&dx*dx+dy*dy<10.f)mat=MAT_DARK;
            if(z>=7){float a=(z-8.f)/7.f;float radius=7.1f*sqrtf(fmaxf(0,1-a*a));if(dx*dx+dy*dy<=radius*radius){unsigned patch=hash(x/2,y/2,179);mat=z==7?MAT_ACCENT:patch%7==0?MAT_LIGHT:MAT_BODY;}}
            volume[vox_index(x,y,z)]=(uint8_t)mat;
        }
    }else if(kind==ART_ROCK){
        for(int z=0;z<m->h;z++)for(int y=0;y<m->d;y++)for(int x=0;x<m->w;x++){float dx=x-6.f,dy=y-5.f,dz=z-2.6f;float r=dx*dx/37.f+dy*dy/26.f+dz*dz/23.f;unsigned v=hash(x/2,y/2,z/2+332);if(r<1.f&&!(r>.81f&&v%7==0))volume[vox_index(x,y,z)]=(uint8_t)(z<2?MAT_DARK:v%7==0?MAT_ACCENT:v%5==0?MAT_LIGHT:MAT_BODY);}
    }else if(kind==ART_CANOPY||kind==ART_PINE){
        // True sculpted three-axis tree volumes. Leaf clusters and tiered
        // boughs extend in depth independently of camera; no extruded slabs.
        for(int z=0;z<m->h;z++)for(int y=0;y<m->d;y++)for(int x=0;x<m->w;x++){
            float cx=x-(m->w-1)*.5f,cy=y-(m->d-1)*.5f;int mat=0;
            if(z<9&&fabsf(cx)<1.9f&&fabsf(cy)<1.9f)mat=MAT_DARK;
            if(z<2&&((fabsf(cx)<1.f&&fabsf(cy)<3.8f)||(fabsf(cy)<1.f&&fabsf(cx)<3.8f)))mat=MAT_DARK;
            bool filled=false;
            if(kind==ART_CANOPY){
                // Union of irregular volumes with a deliberate stepped crown.
                float a0=cx*cx/68.f+cy*cy/59.f+(z-15.f)*(z-15.f)/44.f;
                float a1=(cx+3.f)*(cx+3.f)/25.f+(cy+2.f)*(cy+2.f)/25.f+(z-18.f)*(z-18.f)/34.f;
                float a2=(cx-4.f)*(cx-4.f)/23.f+(cy-2.f)*(cy-2.f)/28.f+(z-14.f)*(z-14.f)/29.f;
                float a3=(cx+1.f)*(cx+1.f)/25.f+(cy-3.f)*(cy-3.f)/23.f+(z-20.f)*(z-20.f)/22.f;
                filled=a0<=1.f||a1<=1.f||a2<=1.f||a3<=1.f;
            }else if(z>=5){
                // Three nested conical boughs, polar cross sections are actual
                // octagonal voxel rings. Tips taper rather than square slabs.
                float radius=0.f;
                if(z<=15)radius=fmaxf(radius,8.2f-(z-5)*.64f);
                if(z>=10&&z<=21)radius=fmaxf(radius,6.6f-(z-10)*.51f);
                if(z>=17)radius=fmaxf(radius,4.7f-(z-17)*.49f);
                filled=radius>0&&(fabsf(cx)+fabsf(cy)*.38f<radius)&&(fabsf(cy)+fabsf(cx)*.38f<radius);
            }
            if(filled){
                unsigned patch=hash(x/3,y/3,z/3+181);
                mat=(z>17&&(patch%5==0||z>=23))?MAT_LIGHT:(z<12||patch%7==0)?MAT_ACCENT:MAT_BODY;
            }
            volume[vox_index(x,y,z)]=(uint8_t)mat;
        }
    }else for(int z=0;z<m->h;z++)for(int x=0;x<m->w;x++){
        uint8_t mat=art_pixel(a,x,z);if(!mat)continue;
        int inset=0;if(!art_pixel(a,x-1,z)||!art_pixel(a,x+1,z)||!art_pixel(a,x,z-1)||!art_pixel(a,x,z+1))inset=imin(2,(m->d-1)/2);
        if(kind==ART_HELMET)inset=0;
        // Body edges step in depth; the exact front pixel art remains intact.
        for(int y=inset;y<m->d-inset;y++)volume[vox_index(x,y,z)]=(mat==MAT_WHITE||mat==MAT_PUPIL)?MAT_BODY:mat;
    }
    for(int axis=0;axis<3;axis++)for(int sign=-1;sign<=1;sign+=2)for(int plane=0;plane<dims[axis];plane++){
        int u=(axis+1)%3,v=(axis+2)%3;uint8_t face[ART_MAX][ART_MAX]={0};
        for(int j=0;j<dims[v];j++)for(int i=0;i<dims[u];i++){
            int c[3]={0};c[axis]=plane;c[u]=i;c[v]=j;uint8_t mat=vox_at(volume,dims,c);if(!mat)continue;
            int adj[3]={c[0],c[1],c[2]};adj[axis]+=sign;if(vox_at(volume,dims,adj))continue;
            if(axis==1&&sign==1&&kind!=ART_CANOPY&&kind!=ART_PINE&&kind!=ART_ROCK&&kind!=ART_CRYSTAL&&kind!=ART_MUSHROOM){uint8_t pixel=art_pixel(a,c[0],c[2]);if(pixel==MAT_WHITE||pixel==MAT_PUPIL)mat=pixel;}
            face[j][i]=mat;
        }
        for(int j=0;j<dims[v];j++)for(int i=0;i<dims[u];i++){
            uint8_t mat=face[j][i];if(!mat)continue;int w=1,h=1;while(i+w<dims[u]&&face[j][i+w]==mat)w++;
            while(j+h<dims[v]){bool same=true;for(int x=0;x<w;x++)if(face[j+h][i+x]!=mat){same=false;break;}if(!same)break;h++;}
            for(int y=0;y<h;y++)for(int x=0;x<w;x++)face[j+y][i+x]=0;
            if(m->n>=ART_QUADS){m->n=0;return NULL;}ArtQuad *q=&m->quads[m->n++];q->axis=(int8_t)axis;q->sign=(int8_t)sign;q->mat=mat;
            for(int k=0;k<4;k++){q->pt[k][axis]=(uint8_t)(plane+(sign>0));q->pt[k][u]=(uint8_t)(i+((k==1||k==2)?w:0));q->pt[k][v]=(uint8_t)(j+(k>=2?h:0));}
        }
    }
    m->ready=true;return m;
}
static void art_draw(ArtKind kind,float x,float y,float z,float cell,float depth_cell,float fx,float fy,ArtPaint paint,bool animated,int tick){
    ArtMesh *m=build_art(kind);if(!m)return;
    float lx=mirror_art?-fy:fy,ly=mirror_art?fx:-fx,cam_fx=(view_cos+view_sin)*COS45,cam_fy=(view_cos-view_sin)*COS45;
    const bool blink=animated&&tick>100&&tick%647<10;
    for(int i=0;i<m->n;i++){
        const ArtQuad *q=&m->quads[i];float nx=q->axis==0?lx*q->sign:q->axis==1?fx*q->sign:0,ny=q->axis==0?ly*q->sign:q->axis==1?fy*q->sign:0,nz=q->axis==2?(float)q->sign:0;
        if((nx*cam_fx+ny*cam_fy)*COS_TILT+nz*SIN_TILT<=.0001f)continue;
        Color col=paint.body;switch(q->mat){case MAT_ACCENT:col=paint.accent;break;case MAT_DARK:col=paint.dark;break;case MAT_LIGHT:col=paint.light;break;case MAT_WHITE:col=blink?paint.body:0xfdfbf3;break;case MAT_PUPIL:col=blink?paint.body:0x100e13;break;default:break;}
        float light=.76f+.31f*fmaxf(0,nx*(-.44f)+ny*(-.31f)+nz*.842f);if(q->axis==1&&q->sign==1&&(kind<ART_CANOPY||kind==ART_HELMET||kind>=ART_CLOTH_GREEN))light=1.f;
        if(q->mat==MAT_WHITE||q->mat==MAT_PUPIL)light=1.f;col=scale_color(col,light);
        Vec3 v[4];for(int k=0;k<4;k++){
            float sx=(q->pt[k][0]-m->w*.5f)*cell,sy=(q->pt[k][1]-m->d*.5f)*depth_cell,sz=q->pt[k][2]*cell;
            if(animated&&kind==ART_GHOST&&q->pt[k][2]<4)sz+=sinf(tick*.09f+q->pt[k][0]*.39f)*.38f;
            v[k]=(Vec3){x+lx*sx+fx*sy,y+ly*sx+fy*sy,z+sz};
        }quad3(v[0],v[1],v[2],v[3],col,false);
    }
}
