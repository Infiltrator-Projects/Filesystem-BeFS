/* SPDX-License-Identifier: GPL-3.0-or-later
 * Native BeFS, little endian, 4 KiB blocks, no attribute indices.
 * The direct-run writer admits only a completely accounted single-leaf
 * root. The existing reader continues to handle other BeFS layouts. */
enum { B=4096, AG=32768, MAX_MAPS=16, FILE_MAX=32, RUN_MAX=12, ROOT=MAX_MAPS,
       LEAF=ROOT+1, FILES=LEAF+1, LOG_MAX=127, CLEAN=0x434c454e, DIRTY=0x44495254 };
typedef struct {unsigned key,n;} Span;
typedef struct {unsigned node,number;uint64_t size;Span runs[RUN_MAX];char name[256];} Regular;
typedef struct {
    const IfsFsHostRuntimeV2 *host;
    unsigned total,free,maps,log,loglen,root,base,files,pending;
    uint8_t sb[512];
    Regular file[FILE_MAX];
    uint8_t pages[FILES+FILE_MAX][B];
} Medium;
static void put16(uint8_t*p,uint32_t x){p[0]=(uint8_t)x;p[1]=(uint8_t)(x>>8);}
static void put32(uint8_t*p,uint32_t x){put16(p,x);put16(p+2,x>>16);}
static void put64(uint8_t*p,uint64_t x){put32(p,(uint32_t)x);put32(p+4,(uint32_t)(x>>32));}
static void put_run(uint8_t*p,unsigned block,unsigned len)
{put32(p,block/AG);put16(p+4,block%AG);put16(p+6,len);}
static int empty_bytes(const uint8_t *p,unsigned n){while(n--)if(*p++)return 0;return 1;}
static void drop(const IfsFsHostRuntimeV2 *h,void *p){if(p)h->release(h->context,p);}
static int cancelled_update(const Medium *m)
{return m->host->cancelled&&m->host->cancelled(m->host->context);}
static unsigned block_count(uint64_t n){return (unsigned)((n+B-1)/B);}
static int shape(Medium *m,const IfsFsHostRuntimeV2 *h)
{
    if(h->logical_sector_bytes>B||h->volume_bytes%(B*AG)||h->volume_bytes<B*AG||
       h->volume_bytes>(UINT64_C(2)<<30))return IFS_FS_UNSUPPORTED;
    m->host=h;m->total=(unsigned)(h->volume_bytes/B);m->maps=m->total/AG;
    m->log=1+m->maps;m->loglen=h->volume_bytes>(1ull<<30)?4096:2048;
    m->root=m->log+m->loglen;m->base=m->root+2+FILE_MAX;
    return IFS_FS_OK;
}
static int contains_run(const Medium *m,unsigned start,unsigned n)
{return start>=m->base&&start<=m->total&&n<=m->total-start;}
static unsigned available(const Medium *m,unsigned b)
{return !(m->pages[b/AG][(b%AG)/8]&(1u<<(b%8)));}
static int all_free(const Medium *m,unsigned b,unsigned n)
{
    if(!contains_run(m,b,n))return 0;
    for(unsigned i=0;i<n;i++)if(!available(m,b+i))return 0;
    return 1;
}
static void assign(Medium *m,unsigned b,int clear)
{
    uint8_t *p=m->pages[b/AG]+(b%AG)/8,mask=(uint8_t)(1u<<(b%8));
    if(clear)*p&=(uint8_t)~mask;else *p|=mask;
}
static uint64_t now(const Medium *m)
{
    if(!m->host->realtime_ns)return 0;
    uint64_t ns=m->host->realtime_ns(m->host->context);
    return ((ns/1000000000u)<<16)|(((ns%1000000000u)>>14)&0xfff0u);
}
static unsigned namelen(const char *s){unsigned n=0;while(s[n])n++;return n;}
static int safe_name(const char *path,unsigned *len)
{
    if(!path||*path!='/'||!path[1])return IFS_FS_INVALID;
    unsigned n=0;
    while(path[n+1]){
        uint8_t c=(uint8_t)path[++n];
        if(n>MAX_NAME||c<32||c>126||c=='/'||c==92)return IFS_FS_UNSUPPORTED;
    }
    if((n==1&&path[1]=='.')||(n==2&&same(path+1,"..",2)))return IFS_FS_INVALID;
    *len=n;return IFS_FS_OK;
}
static int lookup_regular(const Medium *m,const char *name)
{
    unsigned n=namelen(name);
    for(unsigned i=0;i<m->files;i++)
        if(namelen(m->file[i].name)==n&&same(m->file[i].name,name,n))return (int)i;
    return -1;
}
static void make_inode(const Medium *m,uint8_t *p,const Regular *f,uint64_t born,uint64_t modified)
{
    zero(p,B);put32(p,0x3bbe0ad9u);put_run(p+4,f?f->node:m->root,1);
    put32(p+20,f?0100644:0040755);put32(p+24,1);
    put64(p+28,born);put64(p+36,modified);put_run(p+44,m->root,1);
    put32(p+64,B);put64(p+216,modified);
    if(!f){
        put_run(p+72,m->root+1,1);put64(p+168,B);put64(p+208,2048);return;
    }
    for(unsigned i=0;i<f->number;i++)put_run(p+72+8*i,f->runs[i].key,f->runs[i].n);
    put64(p+168,(uint64_t)block_count(f->size)*B);put64(p+208,f->size);
    /* CSTR name small-data attribute. The name tag is one byte, followed
     * by three bytes of alignment before the attribute value. */
    unsigned n=namelen(f->name);
    put32(p+232,0x43535452);put16(p+236,1);put16(p+238,n);p[240]=0x13;
    copy(p+244,f->name,n);
}
static int make_tree(const Medium *m,uint8_t *page)
{
    Key keys[FILE_MAX+2]={{(const uint8_t*)".",1},{(const uint8_t*)"..",2}};
    unsigned ids[FILE_MAX+2]={m->root,m->root},count=2,total=3;
    for(unsigned i=0;i<m->files;i++){
        Key k={(const uint8_t*)m->file[i].name,namelen(m->file[i].name)};
        unsigned j=count;
        while(j&&compare(keys[j-1],k)>0){keys[j]=keys[j-1];ids[j]=ids[j-1];j--;}
        if(j&&!compare(keys[j-1],k))return IFS_FS_CORRUPT;
        keys[j]=k;ids[j]=m->file[i].node;total+=k.n;count++;
    }
    unsigned lens=(28+total+7)&~7u;
    if(lens+10*count>1024)return IFS_FS_NO_SPACE;
    zero(page,B);put32(page,0x69f6c2e8);put32(page+4,1024);put32(page+8,1);
    put64(page+16,1024);put64(page+24,INVALID);put64(page+32,2048);
    uint8_t *p=page+1024;put64(p,INVALID);put64(p+8,INVALID);put64(p+16,INVALID);
    put16(p+24,count);put16(p+26,total);
    unsigned used=0;
    for(unsigned i=0;i<count;i++){
        copy(p+28+used,keys[i].p,keys[i].n);used+=keys[i].n;
        put16(p+lens+2*i,used);put64(p+lens+2*count+8*i,ids[i]);
    }
    return IFS_FS_OK;
}
