/* SPDX-License-Identifier: GPL-3.0-or-later */
static int read_block_at(const Medium *m,unsigned b,void *p)
{return ifs_fs_host_read_bytes_v2(m->host,(uint64_t)b*B,p,B);}
static int write_checked(const Medium *m,unsigned b,const void *p)
{
    if(cancelled_update(m))return IFS_FS_BUSY;
    uint8_t check[B];uint64_t off=(uint64_t)b*B;
    int rc=ifs_fs_host_write_bytes_v2(m->host,off,p,B);
    if(!rc)rc=read_block_at(m,b,check);
    return rc?rc:same(check,p,B)?IFS_FS_OK:IFS_FS_IO_ERROR;
}
static int barrier(Medium *m)
{return m->host->flush(m->host->context)?IFS_FS_IO_ERROR:IFS_FS_OK;}
static int write_super(Medium *m,unsigned state,unsigned start,unsigned end)
{
    uint8_t check[512];uint8_t *s=m->sb;
    put64(s+56,m->total-m->free);put32(s+84,state);
    put64(s+96,start);put64(s+104,end);
    int rc=ifs_fs_host_write_bytes_v2(m->host,512,s,512);
    if(!rc)rc=ifs_fs_host_read_bytes_v2(m->host,512,check,512);
    if(!rc&&!same(check,s,512))rc=IFS_FS_IO_ERROR;
    return rc?rc:barrier(m);
}
static int check_map(Medium *m)
{
    uint8_t check[B];
    unsigned used=m->root+2+m->files;
    for(unsigned group=0;group<m->maps;group++){
        zero(check,B);
        if(!group)for(unsigned b=0;b<m->root+2+m->files;b++)
            check[b/8]|=(uint8_t)(1u<<(b%8));
        for(unsigned i=0;i<m->files;i++){
            Regular *f=m->file+i;
            for(unsigned j=0;j<f->number;j++){
                Span x=f->runs[j];if(x.key/AG!=group)continue;
                unsigned lo=x.key%AG,hi=lo+x.n;
                if(!x.n||hi>AG||!contains_run(m,x.key,x.n))return IFS_FS_CORRUPT;
                while(lo<hi&&lo%8){
                    unsigned mask=1u<<(lo%8);
                    if(check[lo/8]&mask)return IFS_FS_CORRUPT;
                    check[lo/8]|=(uint8_t)mask;lo++;
                }
                if(hi-lo>=8){
                    unsigned n=(hi-lo)/8;
                    if(!empty_bytes(check+lo/8,n))return IFS_FS_CORRUPT;
                    for(unsigned k=0;k<n;k++)check[lo/8+k]=255;
                    lo+=n*8;
                }
                while(lo<hi){
                    unsigned mask=1u<<(lo%8);
                    if(check[lo/8]&mask)return IFS_FS_CORRUPT;
                    check[lo/8]|=(uint8_t)mask;lo++;
                }
                used+=x.n;
            }
        }
        if(!same(check,m->pages[group],B))return IFS_FS_CORRUPT;
    }
    return used==m->total-m->free?IFS_FS_OK:IFS_FS_CORRUPT;
}
/* Accept the small direct-run profile only after an independent decode
 * and canonical re-encoding. Preserve arbitrary other layouts for reads. */
static int check_pages(Medium *m)
{
    uint8_t ref[B],*p=m->pages[ROOT];
    make_inode(m,ref,NULL,u64(p+28,0),u64(p+36,0));
    if(!same(p,ref,B))return IFS_FS_UNSUPPORTED;
    for(unsigned i=0;i<m->files;i++){
        p=m->pages[FILES+i];
        unsigned n=u16(p+238,0);if(!n||n>MAX_NAME)return IFS_FS_CORRUPT;
        char path[258]="/";copy(path+1,p+244,n);path[1+n]=0;
        unsigned length=0;
        if(safe_name(path,&length)||n!=length)return IFS_FS_CORRUPT;
        Regular *f=m->file+i;
        zero(f,sizeof(*f));f->node=m->root+2+i;copy(f->name,path+1,n);
        f->size=u64(p+208,0);
        if(f->size>(uint64_t)m->total*B)return IFS_FS_CORRUPT;
        unsigned count=0;
        for(unsigned j=0;j<RUN_MAX;j++){
            const uint8_t *a=p+72+8*j;unsigned group=u32(a,0),offset=u16(a+4,0),len=u16(a+6,0);
            if(!len)break;
            if(group>=m->maps||offset>=AG||len>AG-offset)return IFS_FS_CORRUPT;
            f->runs[f->number++]=(Span){group*AG+offset,len};count+=len;
        }
        if(count!=block_count(f->size))return IFS_FS_CORRUPT;
        make_inode(m,ref,f,u64(p+28,0),u64(p+36,0));
        if(!same(p,ref,B))return IFS_FS_UNSUPPORTED;
    }
    if(make_tree(m,ref)||!same(ref,m->pages[LEAF],B))return IFS_FS_CORRUPT;
    return check_map(m);
}
static unsigned journal_target(const Medium *m,unsigned i)
{return i<m->maps?1+i:m->root+(i-m->maps);}
static uint8_t *journal_page(Medium *m,unsigned i)
{return m->pages[i<m->maps?i:ROOT+i-m->maps];}
static unsigned journal_block(const Medium *m,unsigned at,unsigned offset)
{return m->log+(at+offset)%m->loglen;}
static int home(Medium *m)
{
    const unsigned count=m->maps+2+m->files;
    for(unsigned i=0;i<count;i++){
        int rc=write_checked(m,journal_target(m,i),journal_page(m,i));if(rc)return rc;
    }
    return barrier(m);
}
static void run_array(Medium *m,uint8_t *header)
{
    unsigned count=m->maps+2+m->files;
    zero(header,B);put32(header,count);put32(header+4,LOG_MAX);
    for(unsigned i=0;i<count;i++)put_run(header+8+8*i,journal_target(m,i),1);
}
/* The log is the native run_array followed by full blocks in run order.
 * Unpublished payload and journal writes never modify the committed tree. */
static int commit_befs(Medium *m)
{
    int rc=check_pages(m);if(rc)return rc;
    unsigned start=(unsigned)u64(m->sb+104,0),count=m->maps+2+m->files;
    unsigned end=(start+1+count)%m->loglen;
    uint8_t header[B];run_array(m,header);
    rc=write_checked(m,journal_block(m,start,0),header);if(rc)return rc;
    for(unsigned i=0;i<count;i++){
        rc=write_checked(m,journal_block(m,start,i+1),journal_page(m,i));if(rc)return rc;
    }
    rc=barrier(m);if(rc)return rc;
    rc=write_super(m,DIRTY,start,end);if(rc)return rc;
    rc=home(m);if(rc)return rc;
    return write_super(m,CLEAN,end,end);
}
