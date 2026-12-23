// SPDX-License-Identifier: GPL-2.0-only
#include <stdint.h>
#include <limits.h>
#define SQUASHFS_MAGIC 1
#define EINVAL 22
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define assert(x) do { if (!(x)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x); exit(1); } } while (0)
typedef uint32_t u32;
typedef uint64_t u64;
#define loff_t int64_t
typedef unsigned int uid_t;
#define HM_ACTOR_RET int
#define HM_ACTOR_CONTINUE 0
#define container_of(p,t,m) ((t *)((char *)(p)-offsetof(t,m)))
#define likely(x) (x)
#define unlikely(x) (x)
#define READ_ONCE(x) (x)
#define smp_load_acquire(p) (*(p))
#define HYBRIDMOUNT_MAGIC_SIG 0
#define ENODATA 61
#define ENOTDIR 20
#define ENOENT 2
#define O_RDONLY 0
#define O_DIRECTORY 1
#define PTR_ERR(p) ((int)(intptr_t)(p))
#define EOPNOTSUPP 95
#define ECHILD 10
#define LOOKUP_RCU 1
#define HM_FLAG_WHITEOUT 4
#define LINUX_VERSION_CODE 0
#define KERNEL_VERSION(a,b,c) 1
#define ERR_PTR(n) ((void *)(intptr_t)(n))
#define IS_ERR(p) ((uintptr_t)(p)>=(uintptr_t)-4095)
struct inode; struct dentry; struct file; struct dir_context;
struct qstr { const char *name; int len; };
struct inode_operations { struct dentry *(*lookup)(struct inode *,struct dentry *,unsigned int); };
struct file_operations { int (*iterate_shared)(struct file *,struct dir_context *); loff_t (*llseek)(struct file *,loff_t,int); };
struct dentry_operations { int (*d_revalidate)(struct dentry *, unsigned int); };
struct hm_dop { struct dentry_operations ops; const struct dentry_operations *original; };
struct super_block { unsigned long s_magic; };
static struct super_block sb;
struct inode { struct super_block *i_sb; const struct inode_operations *i_op; void *i_private; int read_locks; };
struct dentry { struct qstr d_name; struct inode *d_inode; const struct dentry_operations *d_op; };
struct file { const struct file_operations *f_op; struct inode *inode; void *private_data; unsigned long f_pos; };
struct dir_context { int (*actor)(struct dir_context *,const char *,int,loff_t,u64,unsigned int); unsigned long pos; };
struct hybridmount_dir_node { unsigned long long bloom_mask; int refs; int seq; int rcu; void *children; };
struct path { struct dentry *dentry; void *mnt; };
struct hm_inode_info { struct hybridmount_dir_node *dir_node; int flags; struct path r_path,native_path; bool backing_child; };
struct hm_iop { struct hybridmount_dir_node *dir_node; const struct inode_operations *orig_iop; };
struct hm_fop { struct hybridmount_dir_node *dir_node; const struct file_operations *orig_fop; };
struct hm_rule_info { struct path backing_path,native_path,native_identity; int flags; unsigned long v_ino; struct hybridmount_dir_node *this_dir; struct path r_path; };
struct hybridmount_rule { uint16_t child_len; char *name; uid_t target_uid; int flags; unsigned long v_ino; struct hybridmount_dir_node *this_dir; struct path r_path,native_path; };
struct hybridmount_child_array { int count; };
#define HM_FLAG_VIRTUAL_DIR 2
#define rcu_dereference(p) (p)
#define hm_children_is_single(p) ((uintptr_t)(p)&1)
#define hm_children_single_rule(p) ((struct hybridmount_rule *)((uintptr_t)(p)&~(uintptr_t)1))
#define hm_get_child_name(p) ((p)->name)
static unsigned int read_seqcount_begin(int *p) { return 0; }
static bool read_seqcount_retry(int *p,unsigned int seq) { return false; }
static void path_get(struct path *p) {}
static struct hybridmount_rule *hybridmount_bsearch_child(struct hybridmount_child_array *a,const char *n,size_t l,u32 h,int *i) { return NULL; }
static struct hybridmount_rule *hybridmount_child_for_uid(struct hybridmount_child_array *a,const char *n,size_t l,u32 h,uid_t uid,bool exact,int *i) { return NULL; }

struct hybridmount_proxy_ctx { struct dir_context ctx; struct dir_context *orig_ctx; struct hybridmount_dir_node *dir_node; bool stopped, emitted; uid_t fsuid; };
static const struct inode_operations hm_dir_iops={0}, hm_file_iops={0};
static const struct dentry_operations hm_owned_dops={0};
static const struct dentry_operations hm_dops={0};
static int rcu_depth,fsuid_reads,uid_checks;
static struct hybridmount_dir_node node;
static struct hm_iop proxy_iop;
static struct hm_fop proxy_fop;
static void rcu_read_lock(void) { rcu_depth++; }
static void rcu_read_unlock(void) { assert(rcu_depth); rcu_depth--; }
static struct hm_iop *hm_get_hm_iop(const struct inode_operations *ops) { assert(rcu_depth); return &proxy_iop; }
static struct hm_fop *hm_get_hm_fop(const struct file_operations *ops) { assert(rcu_depth || ops->llseek); return &proxy_fop; }
static int frees;
static bool refcount_inc_not_zero(int *p) { assert(rcu_depth); if(!*p) return false; ++*p; return true; }
static bool refcount_dec_and_test(int *p) { assert(*p); return !--*p; }
static void hm_dir_rcu_free(int *p) { frees++; }
static void call_rcu(int *p,void (*callback)(int *)) { callback(p); }
struct test_uid { unsigned int val; };
static struct test_uid current_fsuid(void) { fsuid_reads++; return (struct test_uid){42}; }
static bool blocked;
static bool hybridmount_is_uid_blocked(unsigned int uid) { uid_checks++; return blocked; }
static u32 full_name_hash(const void *p,const char *name,int len) { return 1; }

static struct dentry *hybridmount_resolve_rule_dentry(struct inode *i,struct dentry *d,struct hybridmount_dir_node *p,u32 hash,unsigned int flags) { assert(p->refs>1 && !rcu_depth); return ERR_PTR(-ENODATA); }
static void hybridmount_hijack_dentry_ops(struct inode *i,struct dentry *d,bool owned) {}
static void d_drop(struct dentry *d) {}
static bool hm_is_virtual_pos(loff_t pos) { return pos >= 100; }
static loff_t i_size_read(struct inode *inode) { return 38; }
static loff_t vfs_setpos(struct file *file, loff_t pos, loff_t max) { return file->f_pos = pos; }
static loff_t native_seek(struct file *file, loff_t pos, int whence) { return -17; }
static unsigned long hm_pack_pos(int n) { return 100; }

static void hybridmount_emit_virtual_children(struct dir_context *ctx,struct hybridmount_dir_node *p,uid_t fsuid) { assert(p->refs>1); }
static int hm_call_iterate(struct file *f,struct dir_context *ctx,const struct file_operations *ops) { return ops->iterate_shared(f,ctx); }
static int hm_d_revalidate(struct dentry *d,unsigned int flags) { assert(false); return 0; }
static const struct dentry_operations *hm_native_dops(struct dentry *dentry);
static int hm_revalidate_backing_child(struct inode *p,const struct qstr *n,const struct hm_inode_info *info) { assert(!rcu_depth); return 1; }
static int bypass_iterate(struct file *file,struct dir_context *ctx) { return 0; }
static const struct file_operations native_ops={.iterate_shared=bypass_iterate};
static struct file native_file={.f_op=&native_ops};
static int native_iterations, native_releases, backing_iterations, backing_error;
static struct inode *file_inode(struct file *file) { return file->inode; }
static const void *current_cred(void) { return &blocked; }
static struct file *dentry_open(const struct path *p,int flags,const void *cred) { assert(p->dentry && cred==current_cred()); return &native_file; }
static int iterate_dir(struct file *file,struct dir_context *ctx) {
    if (!blocked) {
        file->inode->read_locks++;
        ctx->pos=file->f_pos;
        int result=file->f_op->iterate_shared(file,ctx);
        file->f_pos=ctx->pos;
        file->inode->read_locks--;
        return result;
    }
    assert(file==&native_file && file->f_pos==37);
    native_iterations++; ctx->pos=38; return 0;
}
static void fput(struct file *file) { assert(file==&native_file); native_releases++; }
static bool dir_emit_dots(struct file *file,struct dir_context *ctx) { return true; }
#include "production.h"
static struct dentry *native_lookup(struct inode *i,struct dentry *d,unsigned int flags) { assert(node.refs>1 && !rcu_depth); return NULL; }
static int native_iterate(struct file *f,struct dir_context *ctx) {
    assert(node.refs>1 && !rcu_depth);
    for(int i=0;i<8;i++) ctx->actor(ctx,"child",5,1,7,0);
    return 0;
}
static int native_calls;
static int native_revalidate(struct dentry *d,unsigned int flags) { assert(!rcu_depth); native_calls++; return 1; }
static bool actor_full;
static int emit(struct dir_context *ctx,const char *name,int len,loff_t offset,u64 ino,unsigned int type) { return actor_full ? -1 : 0; }
static const struct dentry_operations native_dops={native_revalidate};
static int backing_iterate(struct file *file,struct dir_context *ctx) {
    assert(file->inode->read_locks==1);
    backing_iterations++;
    if (backing_iterations == 2) {
        assert(node.children && file->f_pos == 38 && ctx->pos == 38);
        return 0;
    }
    assert(file->f_pos==37 && ctx->pos==37);
    ctx->actor(ctx,"child",5,37,1,0);
    ctx->pos=38;
    return backing_error;
}
int main(int argc,char **argv) {
    if (!strncmp(argv[1],"proxy-iterate",13)) {
        actor_full = strstr(argv[1],"full") != NULL;
        bool eof = strstr(argv[1],"eof") != NULL;
        bool hidden = strstr(argv[1],"hidden") != NULL;
        struct hybridmount_rule whiteout = {.name="child", .child_len=5, .flags=HM_FLAG_WHITEOUT};
        if (hidden) {
            node.children = (void *)((uintptr_t)&whiteout | 1);
            node.bloom_mask = 2;
        }
        if (eof || actor_full) sb.s_magic = SQUASHFS_MAGIC;
        struct inode backing={.i_sb=&sb};
        struct file_operations ops={.iterate_shared=backing_iterate};
        struct file real={.inode=&backing,.f_op=&ops,.f_pos=999};
        struct hm_inode_info info={.dir_node=&node};
        struct inode proxy={.i_private=&info,.read_locks=1};
        struct file file={.inode=&proxy,.private_data=&real};
        struct dir_context ctx={.pos=37,.actor=emit};
        blocked=false; node.refs=2;
        backing_error=strstr(argv[1],"error") ? -13 : 0;
        int result=hm_dir_iterate_dir(&file,&ctx);
        assert(result==backing_error && backing_iterations==(hidden ? 2 : 1));
        assert(real.f_pos==38 && backing.read_locks==0 && proxy.read_locks==1);
        assert(ctx.pos==((eof || hidden) ? 100UL : 38UL));
        assert(uid_checks == 1);
        puts("PASS: proxy backing iteration holds native inode lock and synchronizes position");
        return 0;
    }
    if (!strcmp(argv[1],"held-iterate")) {
        struct dentry native={0};
        struct hm_inode_info info={.flags=HM_FLAG_VIRTUAL_DIR,.native_path={.dentry=&native}};
        struct inode proxy={.i_private=&info};
        struct file file={.inode=&proxy};
        struct dir_context ctx={.pos=37,.actor=emit};
        blocked=true;
        assert(hm_dir_iterate_dir(&file,&ctx)==0);
        assert(ctx.pos==38 && native_iterations==1 && native_releases==1);
        info.native_path.dentry=NULL;
        assert(hm_dir_iterate_dir(&file,&ctx)==-ENOENT);
        assert(native_iterations==1);
        puts("PASS: held directory uses native VFS iteration and preserves position");
        return 0;
    }
    struct inode_operations orig_iop={native_lookup};
    struct file_operations orig_fop={.iterate_shared=native_iterate,.llseek=native_seek};
    struct inode inode={.i_op=&orig_iop,.i_sb=&sb};
    struct dentry dentry={.d_name={"child",5}};
    struct file file={.f_op=&orig_fop,.inode=&inode}; struct dir_context ctx={.actor=emit};
    node.refs=1; node.bloom_mask=2; proxy_iop=(struct hm_iop){&node,&orig_iop}; proxy_fop=(struct hm_fop){&node,&orig_fop};
    if (!strcmp(argv[1],"dir-seek")) {
        assert(hm_hijacked_dir_llseek(&file, 103, SEEK_SET) == 103);
        assert(hm_hijacked_dir_llseek(&file, 0, SEEK_CUR) == 103);
        assert(hm_hijacked_dir_llseek(&file, 0, SEEK_SET) == -17);
    }
    if (argv[1][0]=='l') assert(hybridmount_hijacked_lookup(&inode,&dentry,0)==NULL);
    if (argv[1][0]=='i') assert(hybridmount_hijacked_iterate_dir(&file,&ctx)==0);
    if (argv[1][0]=='r') {
        blocked = true;
        struct hm_dop wrapper={.ops={hm_d_revalidate},.original=&native_dops};
        dentry.d_op=&wrapper.ops;
        assert(hm_d_revalidate_common(&inode,&dentry.d_name,&dentry,0,false)==1);
        struct inode new_parent={.i_op=&orig_iop};
        assert(hm_d_revalidate_common(&new_parent,&dentry.d_name,&dentry,0,false)==1);
        assert(native_calls == 2);
        dentry.d_op=&hm_dops;
        assert(!hm_native_dops(&dentry));
    }
    assert(node.refs==1 && !rcu_depth && !frees);
    rcu_read_lock(); assert(hm_dir_get(&node)==&node); rcu_read_unlock();
    hm_dir_put(&node); assert(node.refs==1 && !frees);
    hm_dir_put(&node); assert(!node.refs && frees==1);
    rcu_read_lock(); assert(!hm_dir_get(&node)); rcu_read_unlock();
    if(argv[1][0]=='i') assert(fsuid_reads==1);
    printf("PASS: %s entry snapshot and sleeping callback lifetime\n",argv[1]);
}
