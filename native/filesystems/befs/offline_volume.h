/* SPDX-License-Identifier: GPL-3.0-or-later */
static void set_geometry(Medium *m)
{
    uint8_t *s=m->sb;
    put32(s+32,0x42465331);put32(s+36,0x42494745);put32(s+40,B);
    put32(s+44,12);put64(s+48,m->total);put64(s+56,m->total-m->free);
    put32(s+64,B);put32(s+68,0xdd121031);put32(s+72,1);put32(s+76,15);
    put32(s+80,m->maps);put_run(s+88,m->log,m->loglen);put32(s+112,0x15b6830e);
    put_run(s+116,m->root,1);
}
static int load_pages(Medium *m)
{
    uint8_t *s=m->sb;
    int rc=ifs_fs_host_read_bytes_v2(m->host,512,s,512);if(rc)return rc;
    uint8_t reference[512];copy(reference,s,sizeof(reference));
    if(!s[0]||s[31]||!empty_bytes(s+124,512-124)||u64(s+56,0)>m->total)
        return IFS_FS_UNSUPPORTED;
    for(unsigned i=0;i<31&&s[i];i++)if(s[i]<32||s[i]>126)return IFS_FS_UNSUPPORTED;
    m->free=m->total-(unsigned)u64(s+56,0);
    set_geometry(m);if(!same(reference,s,512))return IFS_FS_UNSUPPORTED;
    uint64_t start=u64(s+96,0),end=u64(s+104,0);
    if(start>=m->loglen||end>=m->loglen)return IFS_FS_CORRUPT;
    unsigned count=m->maps+2;
    if(u32(s+84,0)==DIRTY){
        uint8_t header[B],expected[B];
        rc=read_block_at(m,journal_block(m,(unsigned)start,0),header);if(rc)return rc;
        count=u32(header,0);
        if(count<m->maps+2||count>m->maps+2+FILE_MAX||end!=(start+1+count)%m->loglen)
            return IFS_FS_CORRUPT;
        m->files=count-m->maps-2;run_array(m,expected);
        if(!same(header,expected,B))return IFS_FS_CORRUPT;
        m->pending=1;
    }else if(u32(s+84,0)!=CLEAN||start!=end)return IFS_FS_UNSUPPORTED;
    for(unsigned i=0;i<count;i++){
        unsigned block=m->pending?journal_block(m,(unsigned)start,i+1):journal_target(m,i);
        rc=read_block_at(m,block,journal_page(m,i));if(rc)return rc;
        if(i==m->maps+1){
            unsigned entries=u16(m->pages[LEAF]+1024+24,0);
            if(entries<2||entries>FILE_MAX+2)return IFS_FS_UNSUPPORTED;
            if(m->pending&&entries!=m->files+2)return IFS_FS_CORRUPT;
            m->files=entries-2;count=m->maps+entries;
        }
    }
    return check_pages(m);
}
static Medium *allocate_medium(const IfsFsHostRuntimeV2 *h)
{
    Medium *m=h->allocate(h->context,sizeof(*m));if(m)zero(m,sizeof(*m));return m;
}
static int open_medium(const IfsFsHostRuntimeV2 *h,int replay,Medium **out)
{
    *out=NULL;
    Medium *m=allocate_medium(h);if(!m)return IFS_FS_NO_MEMORY;
    int rc=shape(m,h);
    if(!rc)rc=load_pages(m);
    if(!rc&&m->pending){
        if(!replay)rc=IFS_FS_BUSY;
        else if(replay==2){
            unsigned end=(unsigned)u64(m->sb+104,0);
            rc=(h->capabilities&IFS_FS_HOST_READ_ONLY)?IFS_FS_ACCESS:home(m);
            if(!rc)rc=write_super(m,CLEAN,end,end);
        }
    }
    if(rc)drop(h,m);else *out=m;
    return rc;
}
static int format_impl(const IfsFsHostRuntimeV2 *h,uint32_t variant,const char *label,uint32_t flags)
{
    if(!ifs_fs_host_v2_valid(h))return IFS_FS_INVALID;
    if(h->capabilities&IFS_FS_HOST_READ_ONLY)return IFS_FS_ACCESS;
    if(variant!=1||flags)return IFS_FS_UNSUPPORTED;
    for(unsigned i=0;i<SLOTS;i++)if(slots[i].token)return IFS_FS_BUSY;
    if(!label||!*label)label="Untitled";
    for(unsigned i=0;label[i];i++)if(i>=31||label[i]<32||label[i]>126||label[i]=='/')
        return IFS_FS_INVALID;
    Medium *m=allocate_medium(h);if(!m)return IFS_FS_NO_MEMORY;
    int rc=shape(m,h);if(rc)goto done;
    m->free=m->total-m->root-2;
    for(unsigned i=0;i<m->root+2;i++)assign(m,i,0);
    copy(m->sb,label,namelen(label));set_geometry(m);
    uint64_t stamp=now(m);
    make_inode(m,m->pages[ROOT],NULL,stamp,stamp);
    rc=make_tree(m,m->pages[LEAF]);if(rc)goto done;
    rc=check_pages(m);if(rc)goto done;
    /* Invalidate either possible old signature before creating metadata.
     * A valid clean superblock is the last durable format operation. */
    uint8_t blank[B];zero(blank,B);
    rc=write_checked(m,0,blank);if(rc)goto done;
    rc=barrier(m);if(rc)goto done;
    rc=home(m);if(rc)goto done;
    rc=write_super(m,CLEAN,m->log,m->log);if(rc)goto done;
    Volume v={0};rc=discover(h,&v);dispose(&v);
done:
    drop(h,m);return rc;
}
static int profile(IfsFsFormatProfileV2 *p)
{
    if(!p||p->structure_bytes<sizeof(*p))return IFS_FS_INVALID;
    *p=(IfsFsFormatProfileV2){.structure_bytes=sizeof(*p),
        .flags=IFS_FS_FORMAT_ACCEPTS_LABEL|IFS_FS_FORMAT_REQUIRE_CHECK,
        .format_variant=1,.probe_variant=1,.exact_block_bytes=B,.layout=IFS_FS_LAYOUT_MULTI_EXTENT,
        .minimum_bytes=B*AG,.recommended_bytes=B*AG,.maximum_bytes=UINT64_C(2)<<30};
    return IFS_FS_OK;
}
static const IfsFsFormatProfileOpsV2 format_ops={
    .header={2,sizeof(format_ops),IFS_FS_GROUP_FORMAT_PROFILE,0,IFS_FS_FORMAT_PROFILE_DEFAULT},
    .get_default=profile};
