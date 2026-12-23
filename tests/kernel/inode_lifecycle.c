// SPDX-License-Identifier: GPL-3.0-only
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#undef assert
#define assert(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

typedef uint32_t u32;
typedef uint16_t u16;
typedef unsigned int uid_t;
#ifndef __always_inline
#define __always_inline inline
#endif
#define HM_FLAG_IS_DIR 1
#define HM_FLAG_VIRTUAL_DIR 2
#define HM_FLAG_WHITEOUT 4
#define HM_FLAG_OPAQUE 8
#define GFP_KERNEL 0
#define GFP_NOFS 0
#define LOOKUP_FOLLOW 0
#define IDMAP_ARG void *idmap,
#define IDMAP_CALL idmap,
#define IDMAP_PATH(path) (path).mnt->idmap,
#define EACCES 13
#define EPERM 1
#define LOOKUP_RENAME_TARGET 8
#define ENOENT 2
#define ECHILD 10
#define ELOOP 40
#define MAY_NOT_BLOCK 128
#define MAY_EXEC 1
#define MAY_WRITE 2
#define EAGAIN 11
#define EOPNOTSUPP 95
#define LINUX_VERSION_CODE 0
#define KERNEL_VERSION(a,b,c) 1
#ifndef ENODATA
#define ENODATA 61
#endif
#ifndef ENOMEM
#define ENOMEM 12
#endif
#ifndef ENOTDIR
#define ENOTDIR 20
#endif
#define ENODEV 19
#define EINVAL 22
#define O_RDONLY 0
#define O_CLOEXEC 1
#define O_LARGEFILE 2
#define O_CREAT 4
#define O_EXCL 8
#define O_NOCTTY 16
#define SEEK_DATA 3
#define SEEK_HOLE 4
#define EXT4_SUPER_MAGIC 0xef53
#define F2FS_SUPER_MAGIC 0xf2f52010
#define MNT_NODEV 4
#define SB_I_NODEV 8
#define loff_t int64_t
#define umode_t unsigned int
#define HYBRIDMOUNT_MAGIC_SIG 0
#define likely(x) (x)
#define unlikely(x) (x)
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define smp_load_acquire(p) (*(p))
#define smp_store_release(p, v) (*(p) = (v))
#define rcu_access_pointer(p) (p)
#define rcu_dereference(p) (p)
#define ERR_PTR(n) ((void *)(intptr_t)(n))
#define IS_ERR(p) ((uintptr_t)(p) >= (uintptr_t)-4095)
#define PTR_ERR(p) ((int)(intptr_t)(p))
#define hm_get_vpath(r) ((r)->paths)
#define hm_get_rpath(r) ((r)->paths + (r)->v_len + 1)
#define hm_dir_tag(d) test_dir_tag(d)
#define hm_dir_set_owner(d, r) test_dir_set_owner(d, r)
#define INIT_LIST_HEAD(p) ((void)(p))
#define list_add(a, b) ((void)(a), (void)(b))
#define list_for_each_entry(r, h, member) for ((r) = NULL; (r); (r) = NULL)
#define QSTR_INIT(n, l) { (const unsigned char *)(n), (l) }

struct inode;
struct super_operations { void (*evict_inode)(struct inode *); };
struct super_block { const struct super_operations *s_op; unsigned long s_magic; int s_iflags; loff_t s_maxbytes; };
struct vfsmount { unsigned int mnt_flags; struct super_block *mnt_sb; void *idmap; };
struct address_space { int unused; };
struct inode {
    void *i_private;
    const void *i_op, *i_fop;
    struct super_block *i_sb;
    struct address_space i_data, *i_mapping;
    bool dying;
    int permission;
    unsigned long i_ino;
    unsigned int i_mode;
    bool locked;
    loff_t size;
};
struct qstr { const unsigned char *name; size_t len; };
struct dentry { struct inode *inode; struct qstr d_name; struct super_block *d_sb; };
struct path { struct dentry *dentry; struct vfsmount *mnt; };
struct list_head { int unused; };
typedef int atomic_t;
static void atomic_inc(atomic_t *n) { ++*n; }
static void atomic_dec(atomic_t *n) { --*n; }
static int atomic_read(atomic_t *n) { return *n; }
struct hybridmount_dir_node { struct inode *v_inode; uintptr_t tag; int rcu; atomic_t inode_users; int refs; unsigned long long bloom_mask; };
struct file { int refs, f_flags; const void *f_cred; void *private_data; struct inode *inode; loff_t f_pos; };
static void fput(struct file *file) { --file->refs; }
static struct file *get_file(struct file *file) { ++file->refs; return file; }
static struct inode *file_inode(struct file *file) { return file->inode; }
static void i_size_write(struct inode *inode, loff_t size) { inode->size = size; }
static loff_t i_size_read(struct inode *inode) { return inode->size; }
static struct file backing_opens[8];
static int backing_open_count;
static struct file *dentry_open(const struct path *path, int flags, const void *cred) {
    assert(backing_open_count < 8);
    struct file *entry = &backing_opens[backing_open_count++];
    *entry = (struct file){.refs=1,.f_flags=flags,.f_cred=cred,.inode=path->dentry->inode};
    return entry;
}
static loff_t vfs_setpos(struct file *file, loff_t offset, loff_t maxbytes) {
    if (offset < 0 || offset > maxbytes) return -EINVAL;
    return file->f_pos = offset;
}
static loff_t generic_file_llseek_size(struct file *file, loff_t offset, int whence, loff_t maxbytes, loff_t end) {
    if (whence == SEEK_CUR) offset += file->f_pos;
    if (whence == SEEK_END) offset += end;
    return vfs_setpos(file, offset, maxbytes);
}
static loff_t vfs_llseek(struct file *file, loff_t offset, int whence) {
    if (whence == SEEK_HOLE) offset = file->inode->size;
    return vfs_setpos(file, offset, file->inode->i_sb->s_maxbytes);
}
struct hm_inode_info { struct path r_path, native_path; struct file *read_file; struct hybridmount_dir_node *dir_node; u16 flags; int rcu; bool backing_child; };
struct hm_rule_info { struct path r_path, backing_path, native_path, native_identity; struct hybridmount_dir_node *this_dir; u16 flags; unsigned long v_ino; };
struct hybridmount_rule {
    struct path parent_path, r_path, native_path;
    struct hybridmount_dir_node *this_dir;
    u16 v_len, flags;
    u32 v_hash;
    unsigned int target_uid;
    unsigned long v_ino;
    struct list_head list_node, topology_node;
    char paths[128];
};
struct hm_iop { struct hybridmount_dir_node *dir_node; };
struct hm_fop { struct hybridmount_dir_node *dir_node; };
struct hm_sop { const struct super_operations *orig_sop; };
struct hm_uid_array { int count; unsigned int uids[3]; };
static struct hm_uid_array *hybridmount_uids;

static const int hm_file_iops, hm_dir_iops, native_iops;
static struct hm_rule_info fixture;
static struct inode winner;
static int allocations, path_refs, early_publications, exchange_mode;
static int dropped, spliced, evicted, restored, hook_calls, topology_allocations;
static int rcu_entries;
static bool fail_hooks, fail_child;
static struct hybridmount_dir_node *hooked_node;
static int freed_nodes;
static int rule_reads;
static bool delete_after_lookup, fail_allocation;
static struct dentry parent_dentry;
static struct hybridmount_dir_node *injected_parent;
static struct hm_sop super_hook;
static struct inode *retiring_inode;
static void *observed_info, *deferred_info;
static bool info_freed;
static inline void hm_destroy_virtual_inode(struct inode *inode);

static void test_dir_set_owner(struct hybridmount_dir_node *node, struct hybridmount_rule *owner) {
    if (exchange_mode == 5) {
        exchange_mode = 0;
        hm_destroy_virtual_inode(retiring_inode);
    }
    node->tag = (uintptr_t)owner | 1;
}
#define smp_mb() ((void)0)
#define smp_mb__after_atomic() ((void)0)
#define xchg(p, v) ({ __typeof__(*(p)) previous = *(p); *(p) = (v); previous; })
#define kfree_rcu(p, member) do { deferred_info = (p); } while (0)
static void hm_detach_dir_node(struct hybridmount_dir_node *node) {}

static uintptr_t test_dir_tag(struct hybridmount_dir_node *node) {
    if (exchange_mode == 3 && !node->v_inode) {
        node->v_inode = &winner;
        node->tag = 1;
        exchange_mode = 0;
    }
    return node->tag;
}
static void hm_dir_rcu_free(int *p) { freed_nodes++; }
static struct hybridmount_dir_node *hm_dir_get(struct hybridmount_dir_node *p) { if(p) { if(!p->refs) p->refs=1; p->refs++; } return p; }
static void hm_dir_put(struct hybridmount_dir_node *p) { if(p && (!p->refs || !--p->refs)) hm_dir_rcu_free(&p->rcu); }
static void path_get(struct path *p) { if (p->dentry) path_refs++; }
static void path_put(struct path *p) {
    if (observed_info && p->dentry) assert(!retiring_inode->i_private);
    if (p->dentry) path_refs--;
}
static void kfree(void *p) { if (p == observed_info) info_freed = true; free(p); }
static void *kmalloc(size_t size, int flags) { return calloc(1, size); }
static void rcu_read_lock(void) { rcu_entries++; }
static void rcu_read_unlock(void) {}
struct test_uid { unsigned int val; };
static unsigned int test_fsuid;
static struct test_uid current_fsuid(void) { return (struct test_uid){test_fsuid}; }
static bool __hybridmount_get_rule_info(struct hybridmount_dir_node *node,
    const unsigned char *name, size_t len, u32 hash, struct hm_rule_info *info, bool get_path, uid_t fsuid) {
    if (++rule_reads == 2 && delete_after_lookup) return false;
    *info = fixture;
    info->backing_path = fixture.r_path;
    info->native_identity = fixture.native_path;
    if (get_path) path_get(&info->native_path);
    else info->native_path = (struct path){0};
    if (get_path) path_get(&info->r_path);
    else info->r_path = (struct path){0};
    return true;
}
static struct inode *new_inode(struct super_block *sb) {
    if (fail_allocation) return NULL;
    struct inode *inode = calloc(1, sizeof(*inode));
    allocations++;
    inode->i_sb = sb;
    inode->i_mapping = &inode->i_data;
    return inode;
}
static void hybridmount_init_prealloc_inode(struct inode *inode,
    struct hm_inode_info *info, struct hm_rule_info *rule) {
    info->dir_node = rule->this_dir;
    info->read_file = NULL;
    if (info->dir_node) atomic_inc(&info->dir_node->inode_users);
    info->flags = rule->flags;
    info->r_path = rule->r_path;
    info->native_path = rule->native_path;
    inode->i_private = info;
    inode->i_op = &hm_dir_iops;
}
static struct inode *igrab(struct inode *inode) {
    assert(!IS_ERR(inode));
    return inode->dying ? NULL : inode;
}
static struct inode *test_cmpxchg(struct inode **slot, struct inode *expected, struct inode *value) {
    if ((exchange_mode == 2 || exchange_mode == 4) && expected == NULL && value && !IS_ERR(value)) {
        *slot = exchange_mode == 4 ? (struct inode *)-1L : &winner;
        exchange_mode = 0;
    }
    struct inode *previous = *slot;
    if (previous == expected) {
        *slot = value;
        if (value && !IS_ERR(value) && (!value->i_private || value->i_op != &hm_dir_iops))
            early_publications++;
    }
    return previous;
}
static struct file *file_cmpxchg(struct file **slot, struct file *expected, struct file *value) {
    struct file *previous = *slot;
    if (previous == expected) *slot = value;
    return previous;
}
#define cmpxchg(p, old, value) _Generic((p), struct file **: file_cmpxchg, default: test_cmpxchg)(p, old, value)
static void iput(struct inode *inode);
static struct dentry *protected_dentry;
static struct inode *spliced_inode;
static void hybridmount_hijack_dentry_ops(struct inode *inode, struct dentry *dentry, bool injected) {
    if (injected) protected_dentry = dentry;
}
static struct dentry *d_splice_alias(struct inode *inode, struct dentry *dentry) {
    assert(inode && inode->i_private);
    assert(protected_dentry == dentry);
    spliced_inode = inode;
    spliced++;
    return NULL;
}
static struct hm_sop *hm_get_hm_sop(const struct super_operations *ops) { return &super_hook; }
static __attribute__((unused)) void hm_destroy_hijacked_inode(struct inode *inode, bool restore) {
    restored = restore;
    if (fail_child && hooked_node) { free(hooked_node); hooked_node = NULL; }
    if (restore) inode->i_op = &native_iops;
}
static void truncate_inode_pages_final(struct address_space *mapping) {}
static void clear_inode(struct inode *inode) { evicted++; }
static struct inode *d_backing_inode(struct dentry *dentry) { return dentry->inode; }
static struct inode *d_inode(struct dentry *dentry) { return dentry->inode; }
static bool d_is_positive(struct dentry *dentry) { return dentry->inode != NULL; }
static bool hm_backing_noexec(const struct hm_inode_info *info) { return false; }
static int inode_permission(void *idmap, struct inode *inode, int mask) {
    assert(idmap == inode && mask == 4);
    return inode->permission;
}
static int generic_permission(void *idmap, struct inode *inode, int mask) {
    assert(idmap == inode && mask == 4);
    return inode->permission;
}
static struct hm_iop *hm_get_hm_iop(const void *ops) { return NULL; }
static struct hm_fop *hm_get_hm_fop(const void *ops) { return NULL; }
static int kern_path(const char *name, int flags, struct path *path) {
    *path = (struct path){ &parent_dentry, NULL };
    path_get(path);
    return 0;
}
static struct hybridmount_rule *parent_variants;
static __attribute__((unused)) struct hybridmount_rule *hm_tree_search_path(int len, const char *path) { return parent_variants; }
static __attribute__((unused)) struct hybridmount_rule *hm_tree_search_exact(int len,const char *path,unsigned int uid) {
    return parent_variants && parent_variants->target_uid==uid ? parent_variants : NULL;
}
static struct hybridmount_dir_node *__hybridmount_alloc_dir_node(void) {
    topology_allocations++;
    return calloc(1, sizeof(struct hybridmount_dir_node));
}
static int __hybridmount_inject_child_locked(struct hybridmount_dir_node *node,
    struct hybridmount_rule *rule, const char *name, size_t len) {
    if (fail_child) { assert(hook_calls); return -ENOMEM; }
    injected_parent = node;
    return 0;
}
static int hybridmount_hijack_dir_ops(struct hybridmount_dir_node *node, struct inode *inode) { hook_calls++; if(!fail_hooks) hooked_node = node; return fail_hooks ? -ENOMEM : 0; }

static struct dentry *hm_hash_and_lookup(struct dentry *parent, struct qstr *name) { return NULL; }
static void d_drop(struct dentry *dentry) {}
static void dput(struct dentry *dentry) {}
static bool d_is_negative(struct dentry *dentry) { return !d_inode(dentry); }
static void *mntget(void *mount) { return mount; }
static struct dentry *expected_backing_parent, *backing_result;
static bool inode_trylock(struct inode *inode) {
    if (inode->locked) return false;
    inode->locked = true;
    return true;
}
static void inode_unlock(struct inode *inode) { inode->locked = false; }
static struct dentry *lookup_one_len(const unsigned char *name, struct dentry *parent, int len) {
    assert(parent == expected_backing_parent && len == 5 && parent->inode->locked);
    return backing_result;
}
static u32 full_name_hash(const void *salt, const void *name, size_t len) { return 1; }
static int hm_tree_insert(struct hybridmount_rule *rule) { return 0; }
static void hm_rollback_generated_topology_locked(struct hybridmount_rule *rule,
    struct list_head *generated, struct list_head *victims) { assert(fail_hooks || fail_child); }

#include "production.h"

static void iput(struct inode *inode) {
    if (!inode) return;
    if (inode == &winner) return;
    dropped++;
    if (inode->i_private) hybridmount_hijacked_evict_inode(inode);
    free(inode);
}
static void native_evict(struct inode *inode) {
    assert(restored && inode->i_op == &native_iops);
    evicted++;
}
static void reset(void) {
    allocations = path_refs = early_publications = dropped = spliced = evicted = restored = 0;
    hook_calls = topology_allocations = exchange_mode = 0;
    rcu_entries = 0;
    freed_nodes = 0;
    rule_reads = 0;
    delete_after_lookup = fail_allocation = false;
    hybridmount_uids = NULL;
    memset(&fixture, 0, sizeof(fixture));
    memset(&winner, 0, sizeof(winner));
    super_hook.orig_sop = NULL;
    observed_info = deferred_info = NULL;
    info_freed = false;
}
static void lookup_case(const char *mode) {
    reset();
    struct hybridmount_dir_node node = {0};
    struct super_block sb = {0};
    struct inode dir = {.i_sb = &sb};
    struct dentry source = {0}, target = {.d_name = QSTR_INIT("child", 5)};
    fixture.this_dir = &node;
    fixture.r_path.dentry = &source;
    if (!strcmp(mode, "whiteout")) fixture.flags = HM_FLAG_WHITEOUT;
    if (!strcmp(mode, "opaque")) {
        fixture.flags = HM_FLAG_VIRTUAL_DIR | HM_FLAG_OPAQUE;
        fixture.r_path.dentry = NULL;
    }
    delete_after_lookup = !strcmp(mode, "deleted");
    fail_allocation = !strcmp(mode, "allocation");
    struct hm_inode_info winner_info = {.dir_node = &node, .r_path = fixture.r_path};
    winner.i_private = &winner_info;
    winner.i_op = &hm_dir_iops;
    if (!strcmp(mode, "cached-old-flags")) {
        fixture.flags = HM_FLAG_IS_DIR | HM_FLAG_VIRTUAL_DIR;
        fixture.r_path.dentry = NULL;
        winner_info.flags = HM_FLAG_IS_DIR | HM_FLAG_VIRTUAL_DIR | HM_FLAG_OPAQUE;
        node.v_inode = &winner;
    }
    struct dentry old_backing = {0};
    if (!strcmp(mode, "cached-old-path")) {
        fixture.flags = HM_FLAG_IS_DIR;
        winner_info.flags = fixture.flags;
        winner_info.r_path.dentry = &old_backing;
        node.v_inode = &winner;
    }
    if (!strcmp(mode, "existing") || !strcmp(mode, "dying")) node.v_inode = &winner;
    if (!strcmp(mode, "dying") || !strcmp(mode, "race-dying")) winner.dying = true;
    if (!strcmp(mode, "race") || !strcmp(mode, "race-dying")) exchange_mode = 2;
    if (!strcmp(mode, "retired")) exchange_mode = 4;
    if (node.v_inode || exchange_mode == 2) node.inode_users = 1;
    struct dentry *result = hybridmount_resolve_rule_dentry(&dir, &target, &node, 0,
        !strcmp(mode, "rename-target") ? LOOKUP_RENAME_TARGET : 0);
    assert(!early_publications);
    if (!strcmp(mode, "rename-target")) {
        assert(result == ERR_PTR(-EPERM) && !spliced && !allocations && !path_refs);
    } else if (fail_allocation) {
        assert(result == ERR_PTR(-ENOMEM) && !spliced && path_refs == 0);
    } else if (!strcmp(mode, "dying") || !strcmp(mode, "race-dying") ||
        !strcmp(mode, "retired") || delete_after_lookup) {
        assert(result == ERR_PTR(-ENODATA) && !spliced && path_refs == 0);
    } else if (!strcmp(mode, "whiteout")) {
        assert(result == NULL && !spliced && !allocations && path_refs == 0);
    } else {
        assert(result == NULL && spliced == 1);
    }
    if (!strcmp(mode, "existing")) assert(allocations == 0);
    if (!strcmp(mode, "race")) assert(node.v_inode == &winner && dropped == 1 && path_refs == 0);
    if (!strcmp(mode, "new") || !strcmp(mode, "opaque") || !strcmp(mode, "cached-old-path")) {
        assert(node.v_inode && node.v_inode != &winner);
        assert(path_refs == (!strcmp(mode, "opaque") ? 0 : 1));
        iput(node.v_inode);
        assert(path_refs == 0 && node.v_inode == NULL);
    }
    if (!strcmp(mode, "cached-old-flags")) {
        assert(node.v_inode && node.v_inode != &winner && node.inode_users == 2);
        node.tag = 1;
        iput(node.v_inode);
        assert(!freed_nodes && node.inode_users == 1 && !node.v_inode);
        hm_destroy_virtual_inode(&winner);
        assert(freed_nodes == 1 && node.inode_users == 0);
    }
    printf("PASS: inode lookup %s\n", mode);
}
int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "new";
    if (!strcmp(mode, "file-cache")) {
        int first_cred, other_cred;
        struct super_block sb = {.s_magic=EXT4_SUPER_MAGIC,.s_maxbytes=1000};
        struct inode backing = {.i_sb=&sb,.i_mode=S_IFREG,.size=30};
        struct dentry dentry = {.inode=&backing,.d_sb=&sb};
        struct hm_inode_info *info = calloc(1, sizeof(*info));
        struct inode proxy = {.i_private=info};
        struct file first = {.f_cred=&first_cred,.inode=&proxy};
        struct file second = first, other = first;
        other.f_cred = &other_cred;
        info->r_path.dentry = &dentry;
        path_refs = 1;
        assert(!hm_open(&proxy, &first) && !hm_open(&proxy, &second));
        assert(backing_open_count == 1 && info->read_file->refs == 3);
        assert(!hm_open(&proxy, &other) && backing_open_count == 2);
        assert(other.private_data != first.private_data);
        assert(hm_llseek(&first, 4, SEEK_SET) == 4);
        assert(proxy.size == 30);
        backing.size = 42;
        assert(hm_llseek(&second, -22, SEEK_END) == 20 && proxy.size == 42);
        backing.size = 31;
        assert(hm_llseek(&first, 0, SEEK_HOLE) == 31 && proxy.size == 31);
        backing.size = 50;
        assert(hm_llseek(&other, 0, SEEK_HOLE) == 50 && proxy.size == 50);
        assert(second.f_pos == 20 && info->read_file->f_pos == 0);
        assert(backing_open_count == 3 && backing_opens[2].refs == 0);
        hm_release(&proxy, &first);
        hm_release(&proxy, &second);
        hm_release(&proxy, &other);
        assert(info->read_file->refs == 1 && backing_opens[1].refs == 0);
        hm_destroy_virtual_inode(&proxy);
        assert(backing_opens[0].refs == 0 && path_refs == 0);
        puts("PASS: backing cache respects credentials, offsets and references");
    } else if (!strcmp(mode, "native-opaque-child")) {
        struct hybridmount_dir_node node = {0};
        struct inode stock_dir = {.i_op=&native_iops, .i_mode=S_IFDIR};
        struct inode stock_child = {.i_op=&native_iops, .i_mode=S_IFDIR};
        struct dentry parent = {.inode=&stock_dir}, child = {.inode=&stock_child};
        struct vfsmount mount = {0};
        struct hybridmount_rule existing = {.flags=HM_FLAG_IS_DIR|HM_FLAG_VIRTUAL_DIR, .this_dir=&node, .native_path={&parent, &mount}};
        struct hybridmount_rule rule = {.flags=HM_FLAG_IS_DIR|HM_FLAG_VIRTUAL_DIR, .v_len=13};
        memcpy(rule.paths, "/parent/child", 14);
        parent_variants=&existing;
        expected_backing_parent=&parent;
        backing_result=&child;
        struct list_head generated={0}, victims={0};
        assert(hybridmount_generate_virtual_topology(&rule,&generated,&victims)==0);
        assert(rule.native_path.dentry==&child);
        path_put(&rule.native_path);
        assert(path_refs==0);
        puts("PASS: opaque child captures native directory through published parent");
    } else if (!strcmp(mode, "blocked-held-native-dir") || !strcmp(mode, "blocked-held-synthetic-dir") || !strcmp(mode, "unblocked-opaque-dir")) {
        struct hm_uid_array blocked = {.count = 1, .uids = {42}};
        struct super_block sb = {0};
        struct vfsmount mount = {.mnt_sb = &sb};
        struct inode native_dir = {.i_op = &native_iops, .i_sb = &sb};
        struct inode native_child = {.i_op = &native_iops, .i_sb = &sb, .i_ino = 72};
        struct dentry parent = {.inode = &native_dir}, child = {.inode = &native_child};
        struct hm_inode_info info = {.flags = HM_FLAG_IS_DIR | HM_FLAG_VIRTUAL_DIR};
        struct inode held = {.i_op = &hm_dir_iops, .i_private = &info, .i_sb = &sb};
        struct dentry target = {.d_name = QSTR_INIT("child", 5)};
        bool native = !strcmp(mode, "blocked-held-native-dir");
        test_fsuid = !strcmp(mode, "unblocked-opaque-dir") ? 0 : 42;
        hybridmount_uids = &blocked;
        if (strcmp(mode, "blocked-held-synthetic-dir"))
            info.native_path = (struct path){.dentry = &parent, .mnt = &mount};
        expected_backing_parent = &parent;
        backing_result = &child;
        assert(hm_dir_lookup(&held, &target, 0) == NULL);
        if (native) {
            assert(spliced_inode && ((struct hm_inode_info *)spliced_inode->i_private)->r_path.dentry == &child);
            iput(spliced_inode);
        } else assert(!spliced_inode && !target.inode);
        printf("PASS: %s\n", mode);
    } else if (!strcmp(mode, "permissions")) {
        struct inode real = {0};
        struct dentry backing = {.inode = &real};
        struct vfsmount mount = {.idmap = &real};
        struct hm_inode_info info = {.r_path = {.dentry = &backing, .mnt = &mount}};
        struct inode proxy = {.i_private = &info};
        assert(hm_permission(&proxy, &proxy, 4 | MAY_NOT_BLOCK) == -ECHILD);
        assert(hm_permission(&proxy, &proxy, 4) == 0);
        real.permission = -EACCES;
        assert(hm_permission(&proxy, &proxy, 4) == -EACCES);
        info.r_path.dentry = NULL;
        assert(hm_permission(&proxy, &proxy, 4) == -EACCES);
        info.flags = HM_FLAG_VIRTUAL_DIR;
        assert(hm_permission(&proxy, &proxy, 4) == 0);
        proxy.i_mode = S_IFDIR | 0777;
        assert(hm_permission(&proxy, &proxy, MAY_WRITE) == -EACCES);
        puts("PASS: proxy checks current backing permissions and its mount idmap");
    } else if (!strcmp(mode, "backing-lookup")) {
        struct super_block destination = {0}, source = {0};
        struct vfsmount mount = {.mnt_sb = &source};
        struct inode real_dir = {.i_op = &native_iops, .i_sb = &source};
        struct inode real = {.i_op = &native_iops, .i_sb = &source, .i_ino = 71};
        struct dentry parent = {.d_sb = &source, .inode = &real_dir};
        struct dentry child = {.d_sb = &source, .inode = &real};
        struct hm_inode_info info = {.r_path = {.dentry = &parent, .mnt = &mount}};
        struct inode proxy = {.i_private = &info, .i_sb = &destination};
        struct dentry target = {.d_sb = &destination, .d_name = QSTR_INIT("child", 5)};
        expected_backing_parent = &parent;
        backing_result = &child;
        real_dir.locked = true;
        assert(hm_dir_lookup(&proxy, &target, 0) == ERR_PTR(-EAGAIN));
        real_dir.locked = false;
        assert(hm_dir_lookup(&proxy, &target, LOOKUP_RENAME_TARGET) == ERR_PTR(-EPERM));
        assert(hm_dir_lookup(&proxy, &target, 0) == NULL);
        assert(!real_dir.locked);
        struct hm_inode_info *child_info = spliced_inode->i_private;
        assert(spliced_inode->i_sb == &destination);
        assert(child_info->backing_child && child_info->r_path.dentry == &child);
        assert(child_info->r_path.mnt == &mount);
        iput(spliced_inode);
        real.i_op = &hm_dir_iops;
        assert(hm_dir_lookup(&proxy, &target, 0) == ERR_PTR(-ELOOP));
        child.inode = NULL;
        target.inode = NULL;
        assert(hm_dir_lookup(&proxy, &target, 0) == NULL && !target.inode);
        puts("PASS: backing lookup publishes a destination proxy and rejects nested proxies");
    } else if (!strcmp(mode, "cached-uid-directory")) {
        struct hybridmount_dir_node first={0},second={0};
        struct hm_inode_info info={.flags=HM_FLAG_IS_DIR|HM_FLAG_VIRTUAL_DIR,.dir_node=&first};
        struct hm_rule_info rule={.flags=HM_FLAG_IS_DIR|HM_FLAG_VIRTUAL_DIR,.this_dir=&second};
        assert(!hm_cached_inode_matches(&info,&rule));
        rule.this_dir=&first;
        assert(hm_cached_inode_matches(&info,&rule));
        puts("PASS: cached virtual directory is scoped to its rule topology");
    } else if (!strcmp(mode, "info-rcu")) {
        reset();
        struct inode inode = {0};
        struct dentry backing = {0};
        struct file cached = {.refs = 1};
        struct hm_inode_info *reader = calloc(1, sizeof(*reader));
        reader->r_path.dentry = &backing;
        reader->read_file = &cached;
        inode.i_private = reader;
        retiring_inode = &inode;
        observed_info = reader;
        path_refs = 1;
        hm_destroy_virtual_inode(&inode);
        assert(!inode.i_private && !path_refs && !info_freed && cached.refs == 0);
        assert(deferred_info == reader);
        hm_destroy_virtual_inode(&inode);
        assert(deferred_info == reader && cached.refs == 0);
        free(deferred_info);
        puts("PASS: info unpublished before release and retired after RCU readers");
    } else if (!strcmp(mode, "evict")) {
        reset();
        struct super_block sb = {0};
        struct inode inode = {.i_sb = &sb};
        struct address_space borrowed = {0};
        inode.i_op = &hm_file_iops;
        inode.i_mapping = &borrowed;
        inode.i_private = calloc(1, sizeof(struct hm_inode_info));
        hybridmount_hijacked_evict_inode(&inode);
        assert(!inode.i_private && inode.i_mapping == &inode.i_data && evicted == 1);
        struct super_operations native = {.evict_inode = native_evict};
        super_hook.orig_sop = &native;
        inode.i_op = &native_iops;
        hybridmount_hijacked_evict_inode(&inode);
        assert(evicted == 2);
        puts("PASS: cleanup before native eviction and borrowed mapping release");
    } else if (!strcmp(mode, "retired-republish") || !strcmp(mode, "orphan")) {
        reset();
        struct hybridmount_dir_node node = {0};
        struct inode inode = {0};
        struct hm_inode_info *info = calloc(1, sizeof(*info));
        info->dir_node = &node;
        inode.i_private = info;
        node.v_inode = &inode;
        node.inode_users = 1;
        bool orphan = !strcmp(mode, "orphan");
        if (orphan) node.tag = 1;
        else exchange_mode = 3;
        hm_destroy_virtual_inode(&inode);
        if (orphan) {
            assert(freed_nodes == 1 && node.v_inode == (struct inode *)-1L);
            puts("PASS: orphan topology is retired once and rejects new creators");
        } else {
            assert(!freed_nodes && node.v_inode == &winner);
            puts("PASS: old eviction cannot retire a newly published inode's topology");
        }
    } else if (!strcmp(mode, "retire-eviction")) {
        reset();
        struct hybridmount_dir_node node = {0};
        struct inode inode = {0};
        struct hm_inode_info *info = calloc(1, sizeof(*info));
        struct hybridmount_rule *rule = calloc(1, sizeof(*rule));
        info->dir_node = &node;
        inode.i_private = info;
        node.v_inode = &inode;
        node.inode_users = 1;
        node.tag = (uintptr_t)rule | 1;
        rule->this_dir = &node;
        rule->flags = HM_FLAG_VIRTUAL_DIR;
        retiring_inode = &inode;
        exchange_mode = 5;
        hm_free_rule(rule);
        assert(freed_nodes == 1 && node.v_inode == (struct inode *)-1L && !inode.i_private);
        puts("PASS: retirement racing with eviction does not leak orphan topology");
    } else if (!strcmp(mode, "parent-uid")) {
        reset();
        struct hybridmount_dir_node scoped_node={0},native_node={0};
        struct hm_inode_info info={.dir_node=&native_node};
        struct inode inode={.i_op=&hm_dir_iops,.i_private=&info};
        parent_dentry.inode=&inode;
        struct hybridmount_rule scoped_parent={.target_uid=42,.flags=HM_FLAG_IS_DIR,.this_dir=&scoped_node};
        parent_variants=&scoped_parent;
        struct hybridmount_rule child={.v_len=13,.target_uid=43};
        memcpy(child.paths,"/parent/child",sizeof("/parent/child"));
        struct list_head generated={0},victims={0};
        assert(hybridmount_generate_virtual_topology(&child,&generated,&victims)==0);
        assert(injected_parent==&native_node);
        puts("PASS: a child does not attach to another UID's directory variant");
    } else if (!strcmp(mode, "child-allocation") || !strcmp(mode, "hook-failure") || !strcmp(mode, "topology") || !strcmp(mode, "real-parent")) {
        reset();
        struct hybridmount_dir_node node = {0};
        struct hm_inode_info info = {.dir_node = &node};
        struct inode inode = {.i_op = &hm_dir_iops, .i_private = &info};
        bool real = !strcmp(mode, "real-parent") || !strcmp(mode, "hook-failure") || !strcmp(mode, "child-allocation");
        fail_child = !strcmp(mode, "child-allocation");
        fail_hooks = !strcmp(mode, "hook-failure");
        if (real) inode.i_op = &native_iops;
        parent_dentry.inode = &inode;
        struct hybridmount_rule rule = {.v_len = 13};
        memcpy(rule.paths, "/parent/child", sizeof("/parent/child"));
        struct list_head generated = {0}, victims = {0};
        int result = hybridmount_generate_virtual_topology(&rule, &generated, &victims);
        if (fail_hooks || fail_child) {
            if (fail_child) assert(restored && !hooked_node);
            assert(result == -ENOMEM && !injected_parent && !path_refs && !rule.parent_path.dentry);
            puts("PASS: hook failure aborts before child publication");
            return 0;
        }
        assert(result == 0);
        if (real) {
            assert(hook_calls == 1 && topology_allocations == 1);
            assert(path_refs == 1 && rule.parent_path.dentry == &parent_dentry);
            path_put(&rule.parent_path);
            free(injected_parent);
            puts("PASS: real parent retains its path reference");
        } else {
            assert(!hook_calls && !topology_allocations && injected_parent == &node);
            assert(path_refs == 0 && !rule.parent_path.dentry);
            puts("PASS: existing virtual topology is reused without recursive hooks");
        }
    } else if (!strcmp(mode, "uids")) {
        reset();
        assert(!hybridmount_is_uid_blocked(3) && rcu_entries == 0);
        struct hm_uid_array uids = {.count = 3, .uids = {1, 3, 7}};
        hybridmount_uids = &uids;
        assert(hybridmount_is_uid_blocked(3));
        assert(!hybridmount_is_uid_blocked(2));
        assert(rcu_entries == 2);
        puts("PASS: empty UID table avoids RCU and populated table still isolates");
    } else {
        lookup_case(mode);
    }
    return 0;
}
