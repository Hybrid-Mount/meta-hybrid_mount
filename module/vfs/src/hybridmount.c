// SPDX-License-Identifier: GPL-2.0-only
//
// Hybrid Mount VFS path redirection subsystem, forked from NoMount
// (https://github.com/maxsteeel/nomount). Upstream copyright is retained; see
// PROVENANCE and LICENSE in this directory.

#include <linux/init.h>
#include <linux/fs.h>
#include <linux/file.h>
#include <linux/namei.h>
#include <linux/cred.h>
#include <linux/xattr.h>
#include <linux/module.h>
#include <linux/magic.h>
#include <linux/mount.h>
#include <linux/preempt.h>
#include "hybridmount.h"

/*** Helpers ***/

static __always_inline bool hybridmount_is_uid_blocked(uid_t target_uid)
{
    struct hm_uid_array *arr;
    bool blocked = false;
    if (likely(!rcu_access_pointer(hybridmount_uids))) return false;
    rcu_read_lock();
    if ((arr = rcu_dereference(hybridmount_uids))) {
        int lo = 0, hi = arr->count;
        while (lo < hi) {
            int mid = lo + (hi - lo) / 2;
            uid_t value = READ_ONCE(arr->uids[mid]);
            if (value == target_uid) { blocked = true; break; }
            if (value < target_uid) lo = mid + 1; else hi = mid;
        }
    }
    rcu_read_unlock();
    return blocked;
}


static __always_inline struct hybridmount_rule *hybridmount_bsearch_child(struct hybridmount_child_array *arr, const char *name, size_t len, u32 hash, int *index)
{
    int l = 0, n = arr->count;
    u32 *hashes = arr->hashes;
    struct hybridmount_rule **rules = hm_get_child_rules(arr);

    while (n > 0) {
        int step = n >> 1, m = l + step, less = (hashes[m] < hash), mask = -less;
        l += (step + 1) & mask;
        n = step + ((n - (step << 1) - 1) & mask);
    }
    if (index) *index = l;
    while (l < arr->count && hashes[l] == hash) {
        struct hybridmount_rule *rule = READ_ONCE(rules[l]);
        if (likely(rule && rule->child_len == len) && !memcmp(hm_get_child_name(rule), name, len)) {
            if (index) *index = l;
            return rule;
        }
        l++;
    }
    return NULL;
}

/* Each name may have a global fallback and one rule per UID. The directory
 * array owns all variants independently of the writer-only ART UID chain. */
static struct hybridmount_rule *hybridmount_child_for_uid(struct hybridmount_child_array *arr,
        const char *name, size_t len, u32 hash, uid_t uid, bool exact, int *index)
{
    struct hybridmount_rule *fallback = NULL;
    struct hybridmount_rule **rules = hm_get_child_rules(arr);
    int pos;

    if (!hybridmount_bsearch_child(arr, name, len, hash, &pos)) return NULL;
    for (; pos < READ_ONCE(arr->count) && READ_ONCE(arr->hashes[pos]) == hash; pos++) {
        struct hybridmount_rule *rule = READ_ONCE(rules[pos]);
        if (!rule || rule->child_len != len || memcmp(hm_get_child_name(rule), name, len)) continue;
        if (rule->target_uid == uid) {
            if (index) *index = pos;
            return rule;
        }
        if (!exact && !rule->target_uid) fallback = rule;
    }
    return fallback;
}

static bool __hybridmount_get_rule_info(struct hybridmount_dir_node *dir_node, const char *name, size_t len, u32 hash, struct hm_rule_info *rule_info, bool get_path, uid_t fsuid)
{
    void *children;
    struct hybridmount_rule *rule, *found_rule;
    unsigned int seq;

    do {
        found_rule = NULL;
        seq = read_seqcount_begin(&dir_node->seq);
        if (likely((children = rcu_dereference(dir_node->children)))) {
            if (hm_children_is_single(children)) {
                rule = hm_children_single_rule(children);
                if (rule->child_len != len || memcmp(hm_get_child_name(rule), name, len)) rule = NULL;
            } else {
                rule = hybridmount_child_for_uid(children, name, len, hash, fsuid, false, NULL);
            }
            if (rule && (!rule->target_uid || rule->target_uid == fsuid))
                found_rule = rule;
        }
    } while (read_seqcount_retry(&dir_node->seq, seq));

    if (!found_rule) return false;

    if (likely(rule_info)) {
        rule_info->backing_path = (found_rule->flags & HM_FLAG_VIRTUAL_DIR) ?
            (struct path){0} : found_rule->r_path;
        rule_info->native_identity = found_rule->native_path;
        rule_info->native_path = get_path ? found_rule->native_path : (struct path){0};
        if (rule_info->native_path.dentry) path_get(&rule_info->native_path);
        rule_info->flags = found_rule->flags;
        rule_info->v_ino = found_rule->v_ino;
        rule_info->this_dir = found_rule->this_dir;
        if (found_rule->flags & HM_FLAG_VIRTUAL_DIR) {
            rule_info->r_path = (struct path){ .dentry = NULL, .mnt = NULL };
        } else {
            rule_info->r_path = (get_path && found_rule->r_path.dentry) ? found_rule->r_path : (struct path){ .dentry = NULL, .mnt = NULL };
            if (rule_info->r_path.dentry) path_get(&rule_info->r_path);
        }
    }

    return true;
}

static bool hybridmount_get_rule_info_uid(struct hybridmount_dir_node *dir_node, const char *name, size_t len, u32 hash, struct hm_rule_info *rule_info, bool get_path, uid_t fsuid)
{
    bool found;
    if (unlikely(!dir_node)) return false;
    rcu_read_lock();
    found = __hybridmount_get_rule_info(dir_node, name, len, hash, rule_info, get_path, fsuid);
    rcu_read_unlock();
    return found;
}

static bool hybridmount_get_rule_info(struct hybridmount_dir_node *dir_node, const char *name, size_t len, u32 hash, struct hm_rule_info *rule_info, bool get_path)
{
    return hybridmount_get_rule_info_uid(dir_node, name, len, hash, rule_info, get_path, current_fsuid().val);
}

static void hm_dir_rcu_free(struct rcu_head *head)
{
    struct hybridmount_dir_node *dir = container_of(head, struct hybridmount_dir_node, rcu);
    void *children = rcu_dereference_raw(dir->children);
    if (!hm_children_is_single(children)) kfree(children);
    kfree(dir);
}

/* Acquire while RCU protects the published pointer. Retirement drops the
 * topology reference; readers can then finish without holding RCU over sleep. */
static struct hybridmount_dir_node *hm_dir_get(struct hybridmount_dir_node *dir)
{
    return dir && refcount_inc_not_zero(&dir->refs) ? dir : NULL;
}

static void hm_dir_put(struct hybridmount_dir_node *dir)
{
    if (dir && refcount_dec_and_test(&dir->refs))
        call_rcu(&dir->rcu, hm_dir_rcu_free);
}

static inline void hm_destroy_virtual_inode(struct inode *inode)
{
    struct hm_inode_info *info = xchg(&inode->i_private, NULL);
    if (!info) return;
    /* The proxy borrows the backing inode's mapping; eviction must only touch
     * this inode's own pages, and the backing path can now be released. */
    inode->i_mapping = &inode->i_data;
    if (info->read_file) fput(info->read_file);
    if (info->r_path.dentry) path_put(&info->r_path);
    if (info->native_path.dentry) path_put(&info->native_path);

    if (info->dir_node) {
        rcu_read_lock();
        cmpxchg(&info->dir_node->v_inode, inode, NULL);
        atomic_dec(&info->dir_node->inode_users);
        /* Pair the ref drop with retirement's orphan publication. Neither side
         * may miss the other's store and leave the final node without a freer. */
        smp_mb__after_atomic();
        /* Retiring the empty slot prevents a new creator from publishing
         * after this decision. Another inode may already have reused it. */
        if (hm_dir_tag(info->dir_node) == 1UL &&
            !atomic_read(&info->dir_node->inode_users) &&
            cmpxchg(&info->dir_node->v_inode, NULL, (struct inode *)-1L) == NULL)
            hm_dir_put(info->dir_node);
        rcu_read_unlock();
    }

    /* Revalidation may have sampled i_private in an RCU walk. Unpublish before
     * releasing resources and leave the info allocation alive for that reader. */
    kfree_rcu(info, rcu);
}

static inline void hm_destroy_hijacked_inode(struct inode *inode, bool restore)
{
    struct hm_iop *hm_iop;
    struct hm_fop *hm_fop;
    struct hybridmount_dir_node *dir_node = NULL;

    /* Both eviction and superblock restoration can reach this inode. The ops
     * pointer transition grants release ownership; RCU protects losing readers. */
    rcu_read_lock();
    hm_iop = hm_get_hm_iop(smp_load_acquire(&inode->i_op));
    hm_fop = hm_get_hm_fop(smp_load_acquire(&inode->i_fop));

    if (hm_iop && cmpxchg(&inode->i_op, &hm_iop->fake_iop,
                          hm_iop->orig_iop) == &hm_iop->fake_iop) {
        dir_node = READ_ONCE(hm_iop->dir_node);
        if (dir_node) cmpxchg(&dir_node->iop, hm_iop, NULL);
        kfree_rcu(hm_iop, rcu);
    }
    if (hm_fop && cmpxchg(&inode->i_fop, &hm_fop->fake_fop,
                          hm_fop->orig_fop) == &hm_fop->fake_fop) {
        dir_node = READ_ONCE(hm_fop->dir_node);
        if (dir_node) cmpxchg(&dir_node->fop, hm_fop, NULL);
        /* Open files retain f_op independently of the inode. The owner pins
         * this module; keep this copy and its original owner until module exit. */
        WRITE_ONCE(hm_fop->dir_node, NULL);
    }
    if (dir_node && !hm_dir_is_virtual(dir_node)) {
        smp_mb();
        if (!rcu_access_pointer(dir_node->iop) && !rcu_access_pointer(dir_node->fop) &&
             !rcu_access_pointer(dir_node->children) &&
             cmpxchg(&dir_node->v_inode, NULL, (struct inode *)-1L) == NULL)
                hm_dir_put(dir_node);
    }
    rcu_read_unlock();
}

struct hybridmount_proxy_ctx {
    struct dir_context ctx;
    struct dir_context *orig_ctx;
    struct hybridmount_dir_node *dir_node;
    bool stopped;
    bool emitted;
    uid_t fsuid;
};

static HM_ACTOR_RET hybridmount_actor_proxy(struct dir_context *ctx, const char *name, int namelen,
                                        loff_t offset, u64 ino, unsigned int d_type)
{
    struct hybridmount_proxy_ctx *proxy = container_of(ctx, struct hybridmount_proxy_ctx, ctx);
    HM_ACTOR_RET ret;

    if (proxy->dir_node && namelen > 0 &&
        !(name[0] == '.' && (namelen == 1 || (namelen == 2 && name[1] == '.')))) {
        u32 hash = full_name_hash((const void *)(unsigned long)HYBRIDMOUNT_MAGIC_SIG, name, namelen);
        if ((READ_ONCE(proxy->dir_node->bloom_mask) & (1ULL << (hash & 63))) &&
            hybridmount_get_rule_info_uid(proxy->dir_node, name, namelen, hash, NULL, false, proxy->fsuid)) {
            proxy->ctx.pos = offset;
            return HM_ACTOR_CONTINUE;
        }
    }

    proxy->orig_ctx->pos = proxy->ctx.pos;
    ret = proxy->orig_ctx->actor(proxy->orig_ctx, name, namelen, offset, ino, d_type);
    proxy->ctx.pos = proxy->orig_ctx->pos;
    proxy->stopped = ret != HM_ACTOR_CONTINUE;
    proxy->emitted = true;

    return ret;
}

static inline void hybridmount_emit_virtual_children(struct dir_context *ctx, struct hybridmount_dir_node *dir_node, uid_t fsuid)
{
	struct hybridmount_child_array *array;
	void *children;
	u32 id;
	int srcu_idx;

	if (!dir_node) return;
	if (!hm_is_virtual_pos(ctx->pos)) ctx->pos = hm_pack_pos(0);
	srcu_idx = srcu_read_lock(&hybridmount_srcu);
	children = srcu_dereference(dir_node->children, &hybridmount_srcu);
	if (children) {
		struct hybridmount_rule *single = hm_children_is_single(children) ? hm_children_single_rule(children) : NULL;
		struct hybridmount_rule **rules;
		array = single ? NULL : children;
		rules = array ? hm_get_child_rules(array) : &single;
		for (id = hm_unpack_pos(ctx->pos); id < (u32)(array ? READ_ONCE(array->count) : 1); id++) {
			struct hybridmount_rule *rule;
			ctx->pos = hm_pack_pos(id);
			if ((rule = READ_ONCE(rules[id])) && (rule->target_uid == 0 || rule->target_uid == fsuid)) {
				/* A UID-specific whiteout must also suppress the global entry. */
				if (array && hybridmount_child_for_uid(array, hm_get_child_name(rule), rule->child_len,
						READ_ONCE(array->hashes[id]), fsuid, false, NULL) != rule) {
					ctx->pos = hm_pack_pos(id + 1);
					continue;
				}
				if (!(rule->flags & HM_FLAG_WHITEOUT) && !dir_emit(ctx, hm_get_child_name(rule), rule->child_len, rule->v_ino,
						(rule->flags & HM_FLAG_IS_DIR) ? DT_DIR : rule->d_type)) break;
			}
			ctx->pos = hm_pack_pos(id + 1);
		}
	}
	srcu_read_unlock(&hybridmount_srcu, srcu_idx);
}

static void hybridmount_init_prealloc_inode(struct inode *inode, struct hm_inode_info *info, struct hm_rule_info *rule_info)
{
    struct inode *r_inode = NULL;
    info->flags = rule_info->flags;
    info->read_file = NULL;
    info->backing_child = false;
    info->native_path = rule_info->native_path;
    info->dir_node = rule_info->this_dir;
    if (info->dir_node) atomic_inc(&info->dir_node->inode_users);
    if (rule_info->flags & HM_FLAG_VIRTUAL_DIR) {
        info->r_path = (struct path){ .dentry = NULL, .mnt = NULL };
    } else {
        info->r_path = rule_info->r_path.dentry ? rule_info->r_path : (struct path){ .dentry = NULL, .mnt = NULL };
        r_inode = info->r_path.dentry ? d_backing_inode(info->r_path.dentry) : NULL;
    }

    inode->i_ino = rule_info->v_ino;
    inode->i_private = info;
    /* Exec must never grant credentials from a cached proxy inode. */
    inode->i_mode   = r_inode ? r_inode->i_mode & ~(S_ISUID | S_ISGID) : (S_IFDIR | 0755);
    inode->i_size   = r_inode ? i_size_read(r_inode) : 4096;
    inode->i_blocks = r_inode ? r_inode->i_blocks  : 8;
    inode->i_uid    = r_inode ? r_inode->i_uid     : GLOBAL_ROOT_UID;
    inode->i_gid    = r_inode ? r_inode->i_gid     : GLOBAL_ROOT_GID;
    inode->i_op     = (r_inode && !S_ISDIR(r_inode->i_mode)) ? &hm_file_iops : &hm_dir_iops;

    if (r_inode && !S_ISDIR(r_inode->i_mode))
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 16, 0)
        inode->i_fop = (r_inode->i_fop && r_inode->i_fop->mmap_prepare) ? &hm_file_fops_mmap_prepare : &hm_file_fops;
#else
        inode->i_fop = &hm_file_fops;
#endif
    else
        inode->i_fop = &hm_dir_fops;

    if (r_inode) hm_sync_inode_times(inode, r_inode), inode->i_mapping = r_inode->i_mapping;
    inode->i_flags |= S_PRIVATE | S_NOATIME | S_NOCMTIME | S_NOSEC;
    if (!S_ISLNK(inode->i_mode)) inode->i_opflags |= IOP_NOFOLLOW;
}

static bool hm_cached_inode_matches(struct hm_inode_info *info, const struct hm_rule_info *rule)
{
    return info && info->flags == rule->flags &&
           info->dir_node == rule->this_dir &&
           info->native_path.dentry == rule->native_identity.dentry &&
           info->native_path.mnt == rule->native_identity.mnt &&
           info->r_path.dentry == rule->backing_path.dentry &&
           info->r_path.mnt == rule->backing_path.mnt;
}

static struct dentry *hybridmount_resolve_rule_dentry(struct inode *dir, struct dentry *dentry,
                                                       struct hybridmount_dir_node *dir_node, u32 hash,
                                                       unsigned int flags)
{
    struct hm_inode_info *prealloc_info = NULL;
    struct inode *splice_inode = NULL, *prealloc_inode = NULL;
    struct dentry *res = ERR_PTR(-ENODATA);
    struct hm_rule_info rule_info = {0};
    struct hybridmount_dir_node *target_node = NULL;
    uid_t fsuid = current_fsuid().val;

    rcu_read_lock();
    if (!dir_node || !__hybridmount_get_rule_info(dir_node, dentry->d_name.name, dentry->d_name.len, hash, &rule_info, false, fsuid))
        goto unlock_out;
    if (unlikely(hybridmount_is_uid_blocked(fsuid)))
        goto unlock_out;
    if (rule_info.flags & HM_FLAG_WHITEOUT)
        goto resolve_rule;
    if (flags & LOOKUP_RENAME_TARGET) {
        res = ERR_PTR(-EPERM);
        goto unlock_out;
    }
    if (rule_info.this_dir && (splice_inode = smp_load_acquire(&rule_info.this_dir->v_inode))) {
        struct hm_inode_info *cached;
        if (splice_inode == (struct inode *)-1L || !(splice_inode = igrab(splice_inode)))
            goto unlock_out;
        cached = READ_ONCE(splice_inode->i_private);
        if (!hm_cached_inode_matches(cached, &rule_info)) {
            rcu_read_unlock();
            iput(splice_inode);
            splice_inode = NULL;
            goto allocate_inode;
        }
        rcu_read_unlock();
        goto do_splice;
    }
    rcu_read_unlock();

allocate_inode:
    if (likely((prealloc_inode = new_inode(dir->i_sb)))) {
        if (unlikely(!(prealloc_info = kmalloc(sizeof(*prealloc_info), GFP_KERNEL)))) {
            iput(prealloc_inode);
            prealloc_inode = NULL;
        }
    }

    rcu_read_lock();
    if (unlikely(!__hybridmount_get_rule_info(dir_node, dentry->d_name.name, dentry->d_name.len, hash, &rule_info, true, fsuid)))
        goto unlock_out;

resolve_rule:
    if (unlikely(hybridmount_is_uid_blocked(fsuid)))
        goto unlock_out;

    if (rule_info.flags & HM_FLAG_WHITEOUT) {
        hybridmount_hijack_dentry_ops(dir, dentry, true);
        d_drop(dentry); res = NULL;
        goto unlock_out;
    }

    if (unlikely(!prealloc_inode)) {
        res = ERR_PTR(-ENOMEM);
        goto unlock_out;
    }
    if (likely((rule_info.flags & HM_FLAG_VIRTUAL_DIR) || rule_info.r_path.dentry)) {
        if (rule_info.this_dir && !(target_node = hm_dir_get(rule_info.this_dir)))
            goto unlock_out;
        /* Publish only a fully initialized inode. A competing creator owns
         * its spare inode and path, but must not clear the winner's dir node. */
        hybridmount_init_prealloc_inode(prealloc_inode, prealloc_info, &rule_info);
        rule_info.r_path.dentry = NULL;
        rule_info.native_path.dentry = NULL;
        if (rule_info.this_dir) {
            struct hm_inode_info *cached;
            struct inode *previous = NULL;
            /* A creator which sampled the old rule can publish after parent
             * conversion. Replace mismatching cache generations without losing
             * their node pin: open directory handles may retain those inodes. */
            for (;;) {
                splice_inode = cmpxchg(&rule_info.this_dir->v_inode, previous, prealloc_inode);
                if (splice_inode == previous) break;
                if (splice_inode == (struct inode *)-1L || !(splice_inode = igrab(splice_inode))) {
                    prealloc_info = NULL;
                    goto unlock_out;
                }
                cached = READ_ONCE(splice_inode->i_private);
                if (hm_cached_inode_matches(cached, &rule_info)) {
                    prealloc_info = NULL;
                    rcu_read_unlock();
                    goto do_splice;
                }
                rcu_read_unlock();
                iput(splice_inode);
                rcu_read_lock();
                /* Re-read the slot before comparing; the previous inode may
                 * have been evicted and must not be used as a live pointer. */
                previous = smp_load_acquire(&rule_info.this_dir->v_inode);
                if (previous == (struct inode *)-1L) {
                    prealloc_info = NULL;
                    goto unlock_out;
                }
            }
        }
        splice_inode = prealloc_inode;
        prealloc_inode = NULL; prealloc_info = NULL;

        rcu_read_unlock();
do_splice:
        /* Parallel lookup can use the alias as soon as splice publishes it. */
        hybridmount_hijack_dentry_ops(dir, dentry, true);
        res = d_splice_alias(splice_inode, dentry);
            
        goto cleanup_out;
    }

unlock_out:
    rcu_read_unlock();
cleanup_out:
    hm_dir_put(target_node);
    if (rule_info.r_path.dentry) 
        path_put(&rule_info.r_path);
    if (rule_info.native_path.dentry)
        path_put(&rule_info.native_path);

    if (prealloc_inode) {
        kfree(prealloc_info);
        iput(prealloc_inode);
    }    
    return res;
}

/*** i_op / s_op / f_op Hijacking Hooks ***/

static struct dentry *hybridmount_hijacked_lookup(struct inode *dir, struct dentry *dentry, unsigned int flags)
{
    struct hm_iop *hm_iop;
    struct hybridmount_dir_node *dir_node;
    const struct inode_operations *orig_iop;
    struct dentry *res = ERR_PTR(-EOPNOTSUPP);
    u32 hash = 0;
    bool is_blocked = false;

    rcu_read_lock();
    hm_iop = hm_get_hm_iop(smp_load_acquire(&dir->i_op));
    orig_iop = hm_iop ? hm_iop->orig_iop : NULL;
    dir_node = hm_dir_get(hm_iop ? READ_ONCE(hm_iop->dir_node) : NULL);
    rcu_read_unlock();
    if (!dir_node) goto do_real_lookup;
    hash = full_name_hash((const void *)(unsigned long)HYBRIDMOUNT_MAGIC_SIG, dentry->d_name.name, dentry->d_name.len);
    if (!(READ_ONCE(dir_node->bloom_mask) & (1ULL << (hash & 63)))) goto do_real_lookup;
    if ((is_blocked = hybridmount_is_uid_blocked(current_fsuid().val))) goto do_real_lookup;
    res = hybridmount_resolve_rule_dentry(dir, dentry, dir_node, hash, flags);
    if (res != ERR_PTR(-ENODATA)) goto out;

do_real_lookup:
    if (orig_iop && orig_iop->lookup) {
        res = orig_iop->lookup(dir, dentry, flags);
        if (dir_node && !is_blocked) {
            if (!hash) hash = full_name_hash((const void *)(unsigned long)HYBRIDMOUNT_MAGIC_SIG, dentry->d_name.name, dentry->d_name.len);
            if (hybridmount_get_rule_info(dir_node, dentry->d_name.name, dentry->d_name.len, hash, NULL, false)) {
                struct dentry *target = res ? res : dentry;
                if (!IS_ERR(target)) d_drop(target);
            }
        }
        if (!IS_ERR(res ? res : dentry)) hybridmount_hijack_dentry_ops(dir, res ? res : dentry, false);
    } else {
        res = ERR_PTR(-EOPNOTSUPP);
    }
out:
    hm_dir_put(dir_node);
    return res;
}

/* EROFS and SquashFS use byte offsets. Other filesystems may use opaque
 * cookies, so wait for a pass with no progress before switching streams. */
static bool hm_native_dir_eof(struct file *file, loff_t before, loff_t after)
{
    struct inode *inode = file_inode(file);
    unsigned long magic = inode->i_sb->s_magic;

    if (after == before) return true;
    if (magic == SQUASHFS_MAGIC
#if defined(EROFS_SUPER_MAGIC_V1) && BITS_PER_LONG == 64
        || magic == EROFS_SUPER_MAGIC_V1
#endif
    ) return after >= i_size_read(inode);
    return false;
}

/* A pass containing only filtered entries must not look like EOF to getdents.
 * A proxy needs iterate_dir's backing inode lock, a hooked file already holds it. */
static int hm_iterate_filtered(struct file *file, struct dir_context *ctx,
                               const struct file_operations *orig_fop,
                               struct hybridmount_dir_node *node, uid_t fsuid)
{
    struct hybridmount_proxy_ctx proxy = {
        .ctx.actor = hybridmount_actor_proxy, .ctx.pos = ctx->pos,
        .orig_ctx = ctx, .dir_node = node, .fsuid = fsuid,
    };
    for (;;) {
        loff_t before = ctx->pos;
        int res;
        if (orig_fop) {
            res = hm_call_iterate(file, &proxy.ctx, orig_fop);
        } else {
            file->f_pos = before;
            res = iterate_dir(file, &proxy.ctx);
        }
        ctx->pos = proxy.ctx.pos;
        if (res < 0 || proxy.stopped) return res;
        if (hm_native_dir_eof(file, before, ctx->pos)) {
            ctx->pos = hm_pack_pos(0);
            hybridmount_emit_virtual_children(ctx, node, fsuid);
            return res;
        }
        if (proxy.emitted) return res;
    }
}

static loff_t hm_hijacked_dir_llseek(struct file *file, loff_t offset, int whence)
{
    const struct hm_fop *ops = hm_get_hm_fop(file->f_op);

    if (whence == SEEK_CUR && !offset && hm_is_virtual_pos(file->f_pos))
        return file->f_pos;
    if (whence == SEEK_SET && hm_is_virtual_pos(offset))
        return vfs_setpos(file, offset, LLONG_MAX);
    return ops && ops->orig_fop->llseek ? ops->orig_fop->llseek(file, offset, whence) : -EINVAL;
}

static int hybridmount_hijacked_iterate_dir(struct file *file, struct dir_context *ctx)
{
    struct hm_fop *hm_fop;
    struct hybridmount_dir_node *dir_node;
    const struct file_operations *orig_fop;
    uid_t fsuid = current_fsuid().val;
    bool is_blocked = hybridmount_is_uid_blocked(fsuid);
    int res = 0;

    rcu_read_lock();
    hm_fop = hm_get_hm_fop(smp_load_acquire(&file->f_op));
    orig_fop = hm_fop ? hm_fop->orig_fop : NULL;
    dir_node = hm_dir_get(hm_fop ? READ_ONCE(hm_fop->dir_node) : NULL);
    rcu_read_unlock();
    if (!orig_fop || !dir_node) goto do_real_iterate;
    if (hm_is_virtual_pos(ctx->pos)) {
        if (!is_blocked) hybridmount_emit_virtual_children(ctx, dir_node, fsuid);
        goto out;
    }
    if (is_blocked || !READ_ONCE(dir_node->bloom_mask)) goto do_real_iterate;
    res = hm_iterate_filtered(file, ctx, orig_fop, dir_node, fsuid);
    goto out;

do_real_iterate:
    res = orig_fop ? hm_call_iterate(file, ctx, orig_fop) : -ENOTDIR;
out:
    hm_dir_put(dir_node);
    return res;
}

static int hybridmount_hijacked_drop_inode(struct inode *inode)
{
    struct hm_sop *hm_sop;
    if (inode->i_op == &hm_file_iops || inode->i_op == &hm_dir_iops) goto generic_fn;

    hm_sop = hm_get_hm_sop(smp_load_acquire(&inode->i_sb->s_op));
    if (hm_sop && hm_sop->orig_sop && hm_sop->orig_sop->drop_inode)
        return hm_sop->orig_sop->drop_inode(inode);

generic_fn:
    return !inode->i_nlink || inode_unhashed(inode);
}

static void hybridmount_hijacked_evict_inode(struct inode *inode)
{
    struct hm_sop *hm_sop = hm_get_hm_sop(smp_load_acquire(&inode->i_sb->s_op));
    if (inode->i_op == &hm_file_iops || inode->i_op == &hm_dir_iops) {
        hm_destroy_virtual_inode(inode);
        goto generic_fn;
    }

    hm_destroy_hijacked_inode(inode, true);
    if (hm_sop && hm_sop->orig_sop && hm_sop->orig_sop->evict_inode) {
        hm_sop->orig_sop->evict_inode(inode);
    } else {
generic_fn:
        truncate_inode_pages_final(&inode->i_data);
        clear_inode(inode);
    }
}

/*** file / inode / superblock operations ***/

static bool hm_backing_noexec(const struct hm_inode_info *info)
{
    return info && info->r_path.mnt &&
           ((info->r_path.mnt->mnt_flags & MNT_NOEXEC) ||
            (info->r_path.mnt->mnt_sb->s_iflags & SB_I_NOEXEC));
}

static int hm_permission(IDMAP_ARG struct inode *inode, int mask)
{
    struct hm_inode_info *info;

    /* An RCU walk does not pin the backing path across proxy eviction. */
    if (mask & MAY_NOT_BLOCK) return -ECHILD;
    info = READ_ONCE(inode->i_private);
    if (unlikely(!info)) return -EACCES;
    /* Native rename may dispatch through the other parent. A fabricated
     * directory must never be used as a writable native parent. */
    if ((mask & MAY_WRITE) && S_ISDIR(inode->i_mode)) return -EACCES;
    if (S_ISDIR(inode->i_mode) && hybridmount_is_uid_blocked(current_fsuid().val)) {
        if (!info->native_path.dentry) return -ENOENT;
        return inode_permission(IDMAP_PATH(info->native_path) d_inode(info->native_path.dentry), mask);
    }
    if (info->flags & HM_FLAG_VIRTUAL_DIR)
        return generic_permission(IDMAP_CALL inode, mask);
    if (unlikely(!info->r_path.dentry)) return -EACCES;
    if ((mask & MAY_EXEC) && S_ISREG(inode->i_mode) && hm_backing_noexec(info))
        return -EACCES;

    return inode_permission(IDMAP_PATH(info->r_path) d_inode(info->r_path.dentry), mask);
}

static void hm_sync_inode_size(struct inode *proxy, struct inode *backing)
{
    loff_t size = i_size_read(backing);

    if (i_size_read(proxy) == size) return;
#if BITS_PER_LONG == 32 && defined(CONFIG_SMP)
    /* Serialize writers to the 32-bit i_size seqcount. */
    spin_lock(&proxy->i_lock);
    size = i_size_read(backing);
    i_size_write(proxy, size);
    spin_unlock(&proxy->i_lock);
#else
    i_size_write(proxy, size);
#endif
}

static int hm_open(struct inode *inode, struct file *file)
{
    struct hm_inode_info *info = inode->i_private;
    struct file *real_file;
    bool cacheable;
    umode_t mode;

    if (unlikely(!info)) return -ENODEV;
    if (unlikely(info->flags & HM_FLAG_VIRTUAL_DIR)) {
        file->private_data = NULL;
        return 0;
    }
    if (unlikely(!info->r_path.dentry)) return -ENODEV;

    mode = d_inode(info->r_path.dentry)->i_mode;
    if ((S_ISCHR(mode) || S_ISBLK(mode)) &&
        ((info->r_path.mnt->mnt_flags & MNT_NODEV) ||
         (info->r_path.mnt->mnt_sb->s_iflags & SB_I_NODEV)))
        return -EACCES;

    cacheable = S_ISREG(mode) &&
        (file->f_flags & ~(O_LARGEFILE | O_CLOEXEC)) == O_RDONLY &&
        (info->r_path.dentry->d_sb->s_magic == EXT4_SUPER_MAGIC ||
         info->r_path.dentry->d_sb->s_magic == F2FS_SUPER_MAGIC);
    real_file = cacheable ? smp_load_acquire(&info->read_file) : NULL;
    if (real_file && real_file->f_cred == file->f_cred) {
        hm_sync_inode_size(inode, file_inode(real_file));
        file->private_data = get_file(real_file);
        return 0;
    }

    real_file = dentry_open(&info->r_path, (file->f_flags & ~(O_CREAT | O_EXCL | O_NOCTTY)), file->f_cred);
    if (IS_ERR(real_file)) return PTR_ERR(real_file);

    if (S_ISREG(mode)) hm_sync_inode_size(inode, file_inode(real_file));
    if (cacheable && !READ_ONCE(info->read_file)) {
        get_file(real_file);
        if (cmpxchg(&info->read_file, NULL, real_file)) fput(real_file);
    }
    file->private_data = real_file;
    return 0;
}

static int hm_release(struct inode *inode, struct file *file)
{
    struct file *real_file = file->private_data;
    if (real_file) fput(real_file), file->private_data = NULL;
    return 0;
}

static loff_t hm_llseek(struct file *file, loff_t offset, int whence)
{
    struct hm_inode_info *info = file_inode(file)->i_private;
    struct file *real_file = file->private_data;
    struct inode *backing;
    loff_t res;
    if (!real_file) return -EINVAL;
    backing = file_inode(real_file);

    if (real_file == READ_ONCE(info->read_file)) {
        loff_t maxbytes = file_inode(real_file)->i_sb->s_maxbytes;

        /* Each proxy file has its own offset. Shared backing files must never
         * copy their f_pos into or out of another proxy's stream. */
        if (whence == SEEK_SET || whence == SEEK_CUR || whence == SEEK_END)
            res = generic_file_llseek_size(file, offset, whence, maxbytes, i_size_read(backing));
        else {
            if (whence != SEEK_DATA && whence != SEEK_HOLE) return -EINVAL;
            /* The backing llseek may update f_pos and f_version. */
            real_file = dentry_open(&info->r_path, O_RDONLY | O_LARGEFILE, file->f_cred);
            if (IS_ERR(real_file)) return PTR_ERR(real_file);
            res = vfs_llseek(real_file, offset, whence);
            fput(real_file);
            if (res >= 0) res = vfs_setpos(file, res, maxbytes);
        }
    } else {
        real_file->f_pos = file->f_pos;
        res = vfs_llseek(real_file, offset, whence);
        if (res >= 0) file->f_pos = real_file->f_pos;
    }
    if (res >= 0 && (whence == SEEK_END || whence == SEEK_DATA || whence == SEEK_HOLE))
        hm_sync_inode_size(file_inode(file), backing);
    return res;
}

static ssize_t hm_read_iter(struct kiocb *iocb, struct iov_iter *to)
{
    struct file *file = iocb->ki_filp;
    struct file *real_file = file->private_data;
    ssize_t ret;
    if (!real_file || !real_file->f_op->read_iter) return -EINVAL;

    /* A queued direct request can outlive the temporary ki_filp swap. */
    if (unlikely(!is_sync_kiocb(iocb) && (iocb->ki_flags & IOCB_DIRECT))) return -EOPNOTSUPP;
    iocb->ki_filp = real_file;
    ret = real_file->f_op->read_iter(iocb, to);
    iocb->ki_filp = file;

    return ret;
}

static ssize_t hm_write_iter(struct kiocb *iocb, struct iov_iter *from)
{
    struct file *file = iocb->ki_filp;
    struct file *real_file = file->private_data;
    ssize_t ret;
    if (!real_file || !real_file->f_op->write_iter) return -EINVAL;

    /* A queued direct request can outlive the temporary ki_filp swap. */
    if (unlikely(!is_sync_kiocb(iocb) && (iocb->ki_flags & IOCB_DIRECT))) return -EOPNOTSUPP;
    iocb->ki_filp = real_file;
    ret = real_file->f_op->write_iter(iocb, from);
    iocb->ki_filp = file;
    if (ret > 0) hm_sync_inode_size(file_inode(file), file_inode(real_file));

    return ret;
}

static int hm_mmap(struct file *file, struct vm_area_struct *vma)
{
    if (hm_backing_noexec(file_inode(file)->i_private)) {
        if (vma->vm_flags & VM_EXEC) return -EPERM;
#if defined(HM_HAVE_VM_FLAGS_CLEAR) || LINUX_VERSION_CODE >= KERNEL_VERSION(6, 3, 0)
        vm_flags_clear(vma, VM_MAYEXEC);
#else
        vma->vm_flags &= ~VM_MAYEXEC;
#endif
    }
    int ret = generic_file_mmap(file, vma);
    return ret ? ret : (file_inode(file)->i_flags &= ~S_PRIVATE, 0);
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 16, 0)
static int hm_mmap_prepare(struct vm_area_desc *desc)
{
    if (hm_backing_noexec(file_inode(desc->file)->i_private)) {
        if (desc->vm_flags & VM_EXEC) return -EPERM;
        desc->vm_flags &= ~VM_MAYEXEC;
    }
    int ret = generic_file_mmap_prepare(desc);
    return ret ? ret : (file_inode(desc->file)->i_flags &= ~S_PRIVATE, 0);
}
#endif

static long hm_unlocked_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    struct file *real_file = file->private_data;
    if (!real_file || !real_file->f_op->unlocked_ioctl) return -ENOTTY;
    return real_file->f_op->unlocked_ioctl(real_file, cmd, arg);
}

#ifdef CONFIG_COMPAT
static long hm_compat_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    struct file *real_file = file->private_data;
    if (!real_file || !real_file->f_op->compat_ioctl) return -ENOTTY;
    return real_file->f_op->compat_ioctl(real_file, cmd, arg);
}
#endif

static ssize_t hm_splice_read(struct file *in, loff_t *ppos, struct pipe_inode_info *pipe,
                              size_t len, unsigned int flags)
{
    struct file *real_file = in->private_data;
    if (!real_file || !real_file->f_op->splice_read) return -EINVAL;
    return real_file->f_op->splice_read(real_file, ppos, pipe, len, flags);
}

static ssize_t hm_splice_write(struct pipe_inode_info *pipe, struct file *out,
                               loff_t *ppos, size_t len, unsigned int flags)
{
    struct file *real_file = out->private_data;
    if (!real_file || !real_file->f_op->splice_write) return -EINVAL;
    return real_file->f_op->splice_write(pipe, real_file, ppos, len, flags);
}

static int hm_fsync(struct file *file, loff_t start, loff_t end, int datasync)
{
    struct file *real_file = file->private_data;
    if (!real_file || !real_file->f_op->fsync) return -EINVAL;
    return real_file->f_op->fsync(real_file, start, end, datasync);
}

static ssize_t hm_listxattr(struct dentry *dentry, char *buffer, size_t size)
{
    struct hm_inode_info *info = d_backing_inode(dentry)->i_private;
    struct inode *r_inode;

    if (unlikely(!info)) return -EIO;
    if (info->flags & HM_FLAG_VIRTUAL_DIR) return 0;
    if (!info->r_path.dentry) return -EOPNOTSUPP;

    r_inode = d_backing_inode(info->r_path.dentry);
    if (!r_inode || !r_inode->i_op || !r_inode->i_op->listxattr) return 0;
    return r_inode->i_op->listxattr(info->r_path.dentry, buffer, size);
}

#if LINUX_VERSION_CODE < KERNEL_VERSION(4, 11, 0)
static int hm_getattr(struct vfsmount *mnt, struct dentry *dentry, struct kstat *stat)
#else
static int hm_getattr(IDMAP_ARG const struct path *path, struct kstat *stat, u32 request_mask, unsigned int query_flags)
#endif
{
#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 11, 0)
    struct dentry *dentry = path->dentry;
#endif
    struct inode *v_inode = d_backing_inode(dentry);
    struct hm_inode_info *info = v_inode->i_private;
    int res = 0;

    if (unlikely(!info)) return -EIO;
    if (unlikely(info->flags & HM_FLAG_VIRTUAL_DIR))
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 3, 0)
        generic_fillattr(IDMAP_CALL request_mask, v_inode, stat);
#else
        generic_fillattr(IDMAP_CALL v_inode, stat);
#endif
    else
#if LINUX_VERSION_CODE < KERNEL_VERSION(4, 11, 0)
        res = vfs_getattr_nosec(&info->r_path, stat);
#else
        res = vfs_getattr_nosec(&info->r_path, stat, request_mask, query_flags);
#endif

    if (likely(res == 0)) {
        stat->ino = v_inode->i_ino;
        stat->dev = v_inode->i_sb->s_dev;
        stat->mode &= ~(S_ISUID | S_ISGID);
    }
    
    return res;
}

static int hm_setattr(IDMAP_ARG struct dentry *dentry, struct iattr *attr)
{
    struct inode *v_inode = d_inode(dentry);
    struct hm_inode_info *info = v_inode->i_private;
    struct inode *r_inode;
    int err;

    if (unlikely(!info)) return -EIO;
    if (info->flags & HM_FLAG_VIRTUAL_DIR) return 0;

    r_inode = d_backing_inode(info->r_path.dentry);
    inode_lock(r_inode);
    err = notify_change(IDMAP_PATH(info->r_path) info->r_path.dentry, attr, NULL);
    inode_unlock(r_inode);

    if (likely(!err)) {
        if (attr->ia_valid & ATTR_SIZE) hm_sync_inode_size(v_inode, r_inode);
        if (attr->ia_valid & ATTR_MODE) v_inode->i_mode = r_inode->i_mode & ~(S_ISUID | S_ISGID);
        if (attr->ia_valid & ATTR_UID)  v_inode->i_uid = r_inode->i_uid;
        if (attr->ia_valid & ATTR_GID)  v_inode->i_gid = r_inode->i_gid;
        hm_sync_inode_times(v_inode, r_inode);
    }
    return err;
}

static const char *hm_get_link(struct dentry *dentry, struct inode *inode, struct delayed_call *done)
{
    struct hm_inode_info *info;

    if (!dentry) return ERR_PTR(-ECHILD);
    info = inode->i_private;
    if (!info || !info->r_path.dentry) return ERR_PTR(-EINVAL);
#ifdef MNT_NOSYMFOLLOW
    if (info->r_path.mnt->mnt_flags & MNT_NOSYMFOLLOW)
        return ERR_PTR(-ELOOP);
#endif
    return vfs_get_link(info->r_path.dentry, done);
}

static int hm_dir_iterate_dir(struct file *file, struct dir_context *ctx)
{
    struct hm_inode_info *info = file_inode(file)->i_private;
    struct hybridmount_dir_node *dir_node = info ? info->dir_node : NULL;
    struct file *real_file = file->private_data;
    uid_t fsuid = current_fsuid().val;
    int res = 0;
    /* An already-open proxy directory may outlive a UID isolation change.
     * Its module file is not a native fallback. Open the pinned native target
     * with current credentials, and never emit injected children on this path. */
    if (hybridmount_is_uid_blocked(fsuid)) {
        struct file *native;
        if (!info || !info->native_path.dentry) return -ENOENT;
        native = dentry_open(&info->native_path, O_RDONLY | O_DIRECTORY, current_cred());
        if (IS_ERR(native)) return PTR_ERR(native);
        native->f_pos = hm_is_virtual_pos(ctx->pos) ? 0 : ctx->pos;
        res = iterate_dir(native, ctx);
        fput(native);
        return res;
    }
    if (unlikely(hm_is_virtual_pos(ctx->pos))) goto emit_virtual;

    if (real_file) return hm_iterate_filtered(real_file, ctx, NULL, dir_node, fsuid);
    if (info && (info->flags & HM_FLAG_VIRTUAL_DIR)) {
        if (ctx->pos < 2 && !dir_emit_dots(file, ctx)) return 0;
        ctx->pos = hm_pack_pos(0);
    } else {
        return -ENOTDIR;
    }

emit_virtual:
    hybridmount_emit_virtual_children(ctx, dir_node, fsuid);
    return res;
}

static struct dentry *hm_lookup_backing_child(const struct path *parent, const struct qstr *name)
{
    struct inode *dir;
    struct dentry *child;

    if (!parent->dentry) return ERR_PTR(-EOPNOTSUPP);
    dir = d_inode(parent->dentry);
    if (dir->i_op == &hm_dir_iops)
        return ERR_PTR(-EOPNOTSUPP);

    /* Rename can hold both the proxy and the native parent locked before
     * looking up a child. Never wait on the native directory from here. */
    if (!inode_trylock(dir)) return ERR_PTR(-EAGAIN);
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 16, 0)
    struct qstr component = *name;
    child = lookup_one(IDMAP_PATH(*parent) &component, parent->dentry);
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(5, 15, 0)
    child = lookup_one(IDMAP_PATH(*parent) name->name, parent->dentry, name->len);
#else
    child = lookup_one_len(name->name, parent->dentry, name->len);
#endif
    inode_unlock(dir);
    return child;
}

static struct dentry *hm_dir_lookup(struct inode *dir, struct dentry *dentry, unsigned int flags)
{
    struct hm_inode_info *info = dir->i_private; 
    struct hm_rule_info child = {};
    struct hm_inode_info *child_info;
    struct dentry *backing;
    struct inode *inode;
    struct dentry *res;
    bool blocked = hybridmount_is_uid_blocked(current_fsuid().val);
    const struct path *parent = blocked ? &info->native_path : &info->r_path;

    if (!blocked && info->dir_node) {
        u32 v_hash = full_name_hash((const void *)(unsigned long)HYBRIDMOUNT_MAGIC_SIG, dentry->d_name.name, dentry->d_name.len);
        if (READ_ONCE(info->dir_node->bloom_mask) & (1ULL << (v_hash & 63)) &&
            (res = hybridmount_resolve_rule_dentry(dir, dentry, info->dir_node, v_hash, flags)) != ERR_PTR(-ENODATA))
                return res;
    }

    if ((blocked && !parent->dentry) || (!blocked && (info->flags & HM_FLAG_VIRTUAL_DIR)))
        goto negative_dentry;

    /* Look up a real child of the backing directory. Native lookup must
     * never see a dentry allocated by the destination filesystem. */
    backing = hm_lookup_backing_child(parent, &dentry->d_name);
    if (IS_ERR(backing)) return backing;
    if (d_is_negative(backing)) {
        dput(backing);
        goto negative_dentry;
    }
    if (flags & LOOKUP_RENAME_TARGET) {
        dput(backing);
        return ERR_PTR(-EPERM);
    }
    if (d_inode(backing)->i_op == &hm_file_iops || d_inode(backing)->i_op == &hm_dir_iops) {
        dput(backing);
        return ERR_PTR(-ELOOP);
    }

    inode = new_inode(dir->i_sb);
    if (!inode) {
        dput(backing);
        return ERR_PTR(-ENOMEM);
    }
    child_info = kmalloc(sizeof(*child_info), GFP_NOFS);
    if (!child_info) {
        iput(inode);
        dput(backing);
        return ERR_PTR(-ENOMEM);
    }
    child.r_path.dentry = backing;
    child.r_path.mnt = mntget(parent->mnt);
    if (blocked) {
        child.native_path = child.r_path;
        path_get(&child.native_path);
    } else if (info->native_path.dentry) {
        struct dentry *native = hm_lookup_backing_child(&info->native_path, &dentry->d_name);
        if (IS_ERR(native)) {
            path_put(&child.r_path);
            kfree(child_info);
            iput(inode);
            return native;
        }
        if (d_is_positive(native) && d_inode(native)->i_op != &hm_dir_iops &&
            d_inode(native)->i_op != &hm_file_iops) {
            child.native_path.dentry = native;
            child.native_path.mnt = mntget(info->native_path.mnt);
        } else dput(native);
    }
    child.v_ino = d_inode(backing)->i_ino;
    hybridmount_init_prealloc_inode(inode, child_info, &child);
    child_info->backing_child = true;
    hybridmount_hijack_dentry_ops(dir, dentry, true);
    return d_splice_alias(inode, dentry);

negative_dentry:
    hybridmount_hijack_dentry_ops(dir, dentry, true);
    d_drop(dentry);
    return NULL;
}

struct hm_xattr_proxy {
    struct xattr_handler fake;
    const struct xattr_handler *orig;
};

static int hm_xattr_get(const struct xattr_handler *handler, struct dentry *dentry, struct inode *inode, const char *name, void *buffer, size_t size FLAGS_ARG)
{
    struct hm_xattr_proxy *proxy = container_of(handler, struct hm_xattr_proxy, fake);
    if (inode->i_op == &hm_file_iops || inode->i_op == &hm_dir_iops) {
        struct hm_inode_info *info = inode->i_private;
        const char *full_name = xattr_full_name(handler, name);
        if (unlikely(!info || !info->r_path.dentry)) return -ENODATA;
        if (!strcmp(full_name, XATTR_NAME_CAPS)) return -ENODATA;
        return __vfs_getxattr(info->r_path.dentry, d_inode(info->r_path.dentry), full_name, buffer, size FLAGS_VAL);
    }

    return proxy->orig->get(proxy->orig, dentry, inode, name, buffer, size FLAGS_VAL);
}

#ifdef HM_HAVE_XATTR__GET
static int hm_xattr__get(const struct xattr_handler *handler, struct dentry *dentry,
                        struct inode *inode, const char *name, void *buffer, size_t size)
{
    struct hm_xattr_proxy *proxy = container_of(handler, struct hm_xattr_proxy, fake);
    if (inode->i_op == &hm_file_iops || inode->i_op == &hm_dir_iops) {
        struct hm_inode_info *info = READ_ONCE(inode->i_private);
        const char *full_name = xattr_full_name(handler, name);
        if (unlikely(!info || !info->r_path.dentry)) return -ENODATA;
        if (!strcmp(full_name, XATTR_NAME_CAPS)) return -ENODATA;
        return __vfs_getxattr(info->r_path.dentry, d_inode(info->r_path.dentry),
                              full_name, buffer, size);
    }
    if (proxy->orig->__get)
        return proxy->orig->__get(proxy->orig, dentry, inode, name, buffer, size);
    return proxy->orig->get(proxy->orig, dentry, inode, name, buffer, size);
}
#endif

static int hm_xattr_set(const struct xattr_handler *handler, IDMAP_ARG struct dentry *dentry, struct inode *inode, const char *name, const void *buffer, size_t size, int flags)
{
    struct hm_xattr_proxy *proxy = container_of(handler, struct hm_xattr_proxy, fake);
    if (inode->i_op == &hm_file_iops || inode->i_op == &hm_dir_iops) {
        struct hm_inode_info *info = inode->i_private;
        const char *full_name;
        if (unlikely(!info || !info->r_path.dentry)) return -ENODATA;
        if (sb_rdonly(d_backing_inode(info->r_path.dentry)->i_sb)) return -EROFS;
        full_name = xattr_full_name(handler, name);
        if (buffer)
            return vfs_setxattr(IDMAP_PATH(info->r_path) info->r_path.dentry, full_name, buffer, size, flags);
        return vfs_removexattr(IDMAP_PATH(info->r_path) info->r_path.dentry, full_name);
    }
    return proxy->orig->set(proxy->orig, IDMAP_CALL dentry, inode, name, buffer, size, flags);
}

/*
 * Dentry operations for dentries hybridmount created itself.  Such a dentry
 * lives on the superblock of the filesystem whose operations were hijacked
 * (the vendor overlayfs on /product/media here), but it never went through
 * that filesystem's ->lookup(), so the filesystem's private dentry data
 * (overlayfs' d_fsdata) was never initialized for it.  It must therefore never
 * expose that filesystem's callbacks, nor the DCACHE_OP_* flags which make the
 * VFS call them: ovl_dentry_revalidate()/ovl_dentry_weak_revalidate() read
 * dentry->d_fsdata, and d_real() reaches ovl_d_real() the same way.
 *
 * Ownership is also recorded here, in the table pointer itself: a negative
 * injected dentry (a whiteout or an entry under a synthetic directory) has no
 * inode to identify it, so the pointer is the only marker it can carry.
 */
static const struct dentry_operations hm_owned_dops;

/*
 * Same callbacks, but for dentries hybridmount did not create: they came out
 * of a real ->lookup() on a filesystem which installs no dentry_operations at
 * all, so no foreign callback can be inherited.  This table must stay distinct
 * from hm_owned_dops because such a dentry has to keep following the "not
 * injected" paths of hm_d_revalidate_common().
 */
static const struct dentry_operations hm_dops;
static const struct dentry_operations *hm_native_dops(struct dentry *dentry);

static int hm_revalidate_backing_child(struct inode *parent, const struct qstr *name,
                                       const struct hm_inode_info *info)
{
    const struct hm_inode_info *parent_info = parent->i_private;
    struct dentry *backing;
    bool valid;
    const struct path *path;

    if (!parent_info) return 0;
    path = hybridmount_is_uid_blocked(current_fsuid().val) ?
        &parent_info->native_path : &parent_info->r_path;
    if (!path->dentry || path->mnt != info->r_path.mnt)
        return 0;
    backing = hm_lookup_backing_child(path, name);
    if (IS_ERR(backing)) return PTR_ERR(backing);
    valid = backing == info->r_path.dentry && d_is_positive(backing);
    dput(backing);
    return valid;
}

static int hm_d_revalidate_common(struct inode *parent_inode, const struct qstr *name,
                                  struct dentry *dentry, unsigned int flags, bool weak)
{
    struct hybridmount_dir_node *parent_dir = NULL;
    const struct dentry_operations *orig_dops;
    struct hm_rule_info rule_info;
    struct inode *inode;
    struct hm_iop *iop = NULL;
    bool owned, has_rule = false;
    int result = 1;

    if (unlikely(!parent_inode)) return 1;

    rcu_read_lock();
    if (parent_inode->i_op == &hm_dir_iops) {
        struct hm_inode_info *info = READ_ONCE(parent_inode->i_private);
        if (!info) { result = 0; goto out; }
        parent_dir = info->dir_node;
    } else {
        iop = hm_get_hm_iop(smp_load_acquire(&parent_inode->i_op));
        parent_dir = iop ? iop->dir_node : NULL;
    }

    inode = READ_ONCE(dentry->d_inode);
    /*
     * "Owned" means hybridmount produced this dentry itself.  The d_op pointer
     * is checked as well because a negative dentry (a whiteout or an entry
     * under a synthetic directory) has no inode to identify it, and such a
     * dentry must never be handed to the hijacked filesystem's callbacks: they
     * were never initialized for it.
     */
    owned = READ_ONCE(dentry->d_op) == &hm_owned_dops ||
            (inode && (inode->i_op == &hm_file_iops || inode->i_op == &hm_dir_iops));

    if (parent_dir) {
        u32 hash = full_name_hash((const void *)(unsigned long)HYBRIDMOUNT_MAGIC_SIG, name->name, name->len);
        has_rule = hybridmount_get_rule_info(parent_dir, name->name, name->len, hash, &rule_info, false);
    }

    if (hybridmount_is_uid_blocked(current_fsuid().val)) {
        if (owned) {
            if (parent_inode->i_op == &hm_dir_iops && inode &&
                (inode->i_op == &hm_file_iops || inode->i_op == &hm_dir_iops)) {
                const struct hm_inode_info *info = READ_ONCE(inode->i_private);
                if (info && info->backing_child && info->native_path.dentry == info->r_path.dentry &&
                    info->native_path.mnt == info->r_path.mnt) {
                    rcu_read_unlock();
                    if (flags & LOOKUP_RCU) return -ECHILD;
                    return hm_revalidate_backing_child(parent_inode, name, info);
                }
            }
            goto drop_it;
        }
        goto orig_dops;
    }

    if (has_rule) {
        if (rule_info.flags & HM_FLAG_WHITEOUT) { result = !inode; goto out; }
        /* A retained cache generation may predate directory/opaque conversion.
         * Only our own inode operations make i_private an hm_inode_info. */
        if (inode && (inode->i_op == &hm_file_iops || inode->i_op == &hm_dir_iops)) {
            struct hm_inode_info *info = READ_ONCE(inode->i_private);
            if (hm_cached_inode_matches(info, &rule_info)) goto out;
        }
        goto drop_it;
    }

    if (owned && parent_inode->i_op == &hm_dir_iops && inode &&
        (inode->i_op == &hm_dir_iops || inode->i_op == &hm_file_iops)) {
        const struct hm_inode_info *info = READ_ONCE(inode->i_private);

        if (info && info->backing_child) {
            rcu_read_unlock();
            if (flags & LOOKUP_RCU) return -ECHILD;
            return hm_revalidate_backing_child(parent_inode, name, info);
        }
    }

    if (owned)
        goto drop_it;

orig_dops:
    /* Only dentries which went through the filesystem's real ->lookup() may be
     * handed to its callbacks; ours have no valid private data for it. */
    if (unlikely(owned)) goto out;
    /* Our weak callback is installed only on owned dentries or dentries whose
     * filesystem supplied no operations.  In particular, a rename can move the
     * latter under a parent with orig_dops; those are not this dentry's ops,
     * and a weak check must not invoke that parent's strong revalidation. */
    if (weak) goto out;
    if ((orig_dops = hm_native_dops(dentry)) && orig_dops->d_revalidate) {
        rcu_read_unlock();
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 14, 0)
        return orig_dops->d_revalidate(parent_inode, name, dentry, flags);
#else
        return orig_dops->d_revalidate(dentry, flags);
#endif
    }
    goto out;

drop_it:
    result = (flags & LOOKUP_RCU) ? -ECHILD : 0;
    if (!(flags & LOOKUP_RCU)) d_drop(dentry);
out:
    rcu_read_unlock();
    return result;
}

static int hm_d_revalidate_ref(struct dentry *dentry, unsigned int flags, bool weak)
{
    struct name_snapshot name;
    struct dentry *parent;
    unsigned int seq;
    int ret;

    /* Ref-walk pins the dentry, not a former parent after a concurrent rename.
     * Pin the parent and the name together: the helpers each take d_lock, and
     * d_seq makes us retry if a rename separated their snapshots.  No dentry
     * lock may remain held when common validation drops a dentry or calls the
     * filesystem, whose revalidation is allowed to sleep. */
    for (;;) {
        seq = read_seqcount_begin(&dentry->d_seq);
        parent = dget_parent(dentry);
        take_dentry_name_snapshot(&name, dentry);
        if (!read_seqcount_retry(&dentry->d_seq, seq))
            break;
        release_dentry_name_snapshot(&name);
        dput(parent);
        cond_resched();
    }

#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 2, 0)
    struct qstr component = QSTR_INIT(name.name, strlen(name.name));
    ret = hm_d_revalidate_common(d_inode(parent), &component, dentry, flags, weak);
#else
    ret = hm_d_revalidate_common(d_inode(parent), &name.name, dentry, flags, weak);
#endif
    release_dentry_name_snapshot(&name);
    dput(parent);
    return ret;
}

static int hm_d_weak_revalidate(struct dentry *dentry, unsigned int flags)
{
    return hm_d_revalidate_ref(dentry, flags, true);
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 14, 0)
static int hm_d_revalidate(struct inode *parent_inode, const struct qstr *name, struct dentry *dentry, unsigned int flags)
{
    return hm_d_revalidate_common(parent_inode, name, dentry, flags, false);
}
#else
static int hm_d_revalidate(struct dentry *dentry, unsigned int flags)
{
    if (!(flags & LOOKUP_RCU))
        return hm_d_revalidate_ref(dentry, flags, false);
    return hm_d_revalidate_common(d_inode(READ_ONCE(dentry->d_parent)),
                                  &dentry->d_name, dentry, flags, false);
}
#endif

struct hm_dop {
    struct dentry_operations ops;
    const struct dentry_operations *original;
    struct list_head list;
};

static LIST_HEAD(hm_native_dop_list);
static DEFINE_SPINLOCK(hm_native_dop_lock);

static const struct dentry_operations *hm_native_dops(struct dentry *dentry)
{
    const struct dentry_operations *ops = READ_ONCE(dentry->d_op);

    if (!ops || ops == &hm_dops || ops == &hm_owned_dops ||
        ops->d_revalidate != hm_d_revalidate)
        return NULL;
    return container_of(ops, struct hm_dop, ops)->original;
}

static const struct dentry_operations *hm_wrap_native_dops(const struct dentry_operations *original)
{
    struct hm_dop *wrapper;

    /* A renamed dentry can outlive its original parent. The hooked
     * superblock and this module pin both operation tables. */
    spin_lock(&hm_native_dop_lock);
    list_for_each_entry(wrapper, &hm_native_dop_list, list) {
        if (wrapper->original == original)
            goto out;
    }
    wrapper = kmalloc(sizeof(*wrapper), GFP_ATOMIC);
    if (wrapper) {
        wrapper->original = original;
        wrapper->ops = *original;
        wrapper->ops.d_revalidate = hm_d_revalidate;
        list_add_tail(&wrapper->list, &hm_native_dop_list);
    }
out:
    spin_unlock(&hm_native_dop_lock);
    return wrapper ? &wrapper->ops : NULL;
}

static void hm_owned_release(struct dentry *dentry)
{
#ifdef HM_HAVE_SB_PRIVATE_D_OP
    const struct dentry_operations *ops = dentry->d_sb->__s_d_op;
#else
    const struct dentry_operations *ops = dentry->d_sb->s_d_op;
#endif

    /* d_alloc may have initialized native dentry state before our lookup. */
    if (ops && ops->d_init && ops->d_release)
        ops->d_release(dentry);
}

static const struct dentry_operations hm_owned_dops = {
    .d_revalidate = hm_d_revalidate,
    .d_weak_revalidate = hm_d_weak_revalidate,
    .d_release = hm_owned_release,
};

static const struct dentry_operations hm_dops = {
    .d_revalidate = hm_d_revalidate,
    .d_weak_revalidate = hm_d_weak_revalidate,
};

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 16, 0)
static const struct file_operations hm_file_fops_mmap_prepare = {
    .owner = THIS_MODULE,
    .llseek = hm_llseek,
    .open = hm_open,
    .release = hm_release,
    .read_iter = hm_read_iter,
    .write_iter = hm_write_iter,
    .mmap_prepare = hm_mmap_prepare,
    .unlocked_ioctl = hm_unlocked_ioctl,
#ifdef CONFIG_COMPAT
    .compat_ioctl = hm_compat_ioctl,
#endif
    .splice_read = hm_splice_read,
    .splice_write = hm_splice_write,
    .fsync = hm_fsync,
};
#endif

static const struct file_operations hm_file_fops = {
    .owner = THIS_MODULE,
    .llseek = hm_llseek,
    .open = hm_open,
    .release = hm_release,
    .read_iter = hm_read_iter,
    .write_iter = hm_write_iter,
    .mmap = hm_mmap,
    .unlocked_ioctl = hm_unlocked_ioctl,
#ifdef CONFIG_COMPAT
    .compat_ioctl = hm_compat_ioctl,
#endif
    .splice_read = hm_splice_read,
    .splice_write = hm_splice_write,
    .fsync = hm_fsync,
};

static const struct inode_operations hm_file_iops = {
    .permission = hm_permission,
    .getattr = hm_getattr,
    .setattr = hm_setattr,
    .listxattr = hm_listxattr,
    .get_link = hm_get_link,
};

static const struct file_operations hm_dir_fops = {
    .owner = THIS_MODULE,
    .open = hm_open,
    .release = hm_release,
    .llseek = default_llseek,
    .read = generic_read_dir,
    .iterate_shared = hm_dir_iterate_dir,
#ifdef HM_HAVE_ITERATE
    .iterate = hm_dir_iterate_dir,
#endif
};

static const struct inode_operations hm_dir_iops = {
    .permission = hm_permission,
    .lookup = hm_dir_lookup,
    .getattr = hm_getattr,
    .setattr = hm_setattr,
    .listxattr = hm_listxattr,
};

/* --- Hijacking Management --- */

static int hm_encode_fh(struct inode *inode, u32 *fh, int *max_len, struct inode *parent)
{
    const struct inode_operations *iop = READ_ONCE(inode->i_op);
    struct hm_sop *hm_sop;
    int (*encode_fh)(struct inode *, u32 *, int *, struct inode *) = NULL;

    /* Fabricated inodes have no filesystem-private backing state. Inotify
     * fdinfo also reaches this callback, even without an NFS export mount. */
    if (iop == &hm_dir_iops || iop == &hm_file_iops)
        return FILEID_INVALID;
    if (parent) {
        iop = READ_ONCE(parent->i_op);
        if (iop == &hm_dir_iops || iop == &hm_file_iops)
            return FILEID_INVALID;
    }

    rcu_read_lock();
    hm_sop = hm_get_hm_sop(smp_load_acquire(&inode->i_sb->s_op));
    if (hm_sop && hm_sop->orig_eop)
        encode_fh = hm_sop->orig_eop->encode_fh;
    rcu_read_unlock();

    /* The original table belongs to the live filesystem, unlike hm_sop.
     * Its encoder may sleep, so invoke it outside the RCU read section. */
    return encode_fh ? encode_fh(inode, fh, max_len, parent) : FILEID_INVALID;
}

static inline int hybridmount_hijack_superblock(struct super_block *sb)
{
    struct hm_sop *hm_sop;
    int count = 0;

    if (unlikely(!sb || !sb->s_op)) return -EOPNOTSUPP;
    if (hm_get_hm_sop(smp_load_acquire(&sb->s_op))) return 0;
    if (!(hm_sop = kmalloc(sizeof(*hm_sop), GFP_KERNEL))) return -ENOMEM;

    hm_sop->fake_sop = *(sb->s_op);
    hm_sop->orig_sop = sb->s_op;
    hm_sop->orig_eop = READ_ONCE(sb->s_export_op);
    if (hm_sop->orig_eop && hm_sop->orig_eop->encode_fh) {
        hm_sop->fake_eop = *hm_sop->orig_eop;
        hm_sop->fake_eop.encode_fh = hm_encode_fh;
    }
    hm_sop->orig_xattr = hm_sop->fake_xattr = NULL;
    hm_sop->sb = sb;
    hm_sop->fake_sop.drop_inode = hybridmount_hijacked_drop_inode;
    hm_sop->fake_sop.evict_inode = hybridmount_hijacked_evict_inode;

    if (sb->s_xattr) {
        const struct xattr_handler **new_array;
        struct hm_xattr_proxy *proxies;

        while (sb->s_xattr[count]) count++;
        if (!(new_array = kmalloc((count + 1) * sizeof(void *) + (count * sizeof(*proxies)), GFP_KERNEL))) {
            kfree(hm_sop);
            return -ENOMEM;
        }
        proxies = (void *)(new_array + count + 1);
        new_array[count] = NULL;
        for (int i = 0; i < count; i++) {
            proxies[i].orig = sb->s_xattr[i];
            proxies[i].fake = *sb->s_xattr[i];
            if (proxies[i].fake.get) proxies[i].fake.get = hm_xattr_get;
#ifdef HM_HAVE_XATTR__GET
            if (proxies[i].fake.__get) proxies[i].fake.__get = hm_xattr__get;
#endif
            if (proxies[i].fake.set) proxies[i].fake.set = hm_xattr_set;
            new_array[i] = &proxies[i].fake;
        }
        hm_sop->orig_xattr = (const struct xattr_handler **)sb->s_xattr;
        hm_sop->fake_xattr = new_array;
    }

    /* Dentries and VFS callers can retain operation tables after the last
     * rule is removed. Keep their callbacks resident until reboot. */
    if (!try_module_get(THIS_MODULE)) {
        kfree(hm_sop->fake_xattr);
        kfree(hm_sop);
        return -ENODEV;
    }

    /* The caller's parent path pins an active mount here. Keep an independent
     * active reference until every installed operation table has been restored. */
    atomic_inc(&sb->s_active);
    list_add_tail_rcu(&hm_sop->list, &hybridmount_sb_list);
    smp_store_release(&sb->s_op, &hm_sop->fake_sop);
    if (hm_sop->fake_xattr)
        smp_store_release((const struct xattr_handler ***)&sb->s_xattr, hm_sop->fake_xattr);
    if (hm_sop->orig_eop && hm_sop->orig_eop->encode_fh)
        smp_store_release(&sb->s_export_op, &hm_sop->fake_eop);
    hm_debug("Superblock successfully hijacked for dev: 0x%x\n", sb->s_dev);
    return 0;
}

static bool hm_is_virtual_dentry(struct dentry *dentry)
{
    struct inode *inode = d_inode(dentry);
    return inode && (inode->i_op == &hm_file_iops || inode->i_op == &hm_dir_iops);
}

static int hm_hijacked_link(struct dentry *old, struct inode *dir, struct dentry *new)
{
    const struct inode_operations *ops;
    const struct hm_iop *hook;

    if (hm_is_virtual_dentry(old)) return -EPERM;
    rcu_read_lock();
    ops = smp_load_acquire(&dir->i_op);
    hook = hm_get_hm_iop(ops);
    if (hook) ops = hook->orig_iop;
    rcu_read_unlock();
    return ops && ops->link ? ops->link(old, dir, new) : -EPERM;
}

static int hm_hijacked_unlink(struct inode *dir, struct dentry *dentry)
{
    struct hm_iop *hook;
    int (*unlink)(struct inode *, struct dentry *);

    if (hm_is_virtual_dentry(dentry)) return -EPERM;
    rcu_read_lock();
    hook = hm_get_hm_iop(smp_load_acquire(&dir->i_op));
    unlink = hook ? hook->orig_iop->unlink : NULL;
    rcu_read_unlock();
    return unlink ? unlink(dir, dentry) : -EPERM;
}

static int hm_hijacked_rmdir(struct inode *dir, struct dentry *dentry)
{
    struct hm_iop *hook;
    int (*rmdir)(struct inode *, struct dentry *);

    if (hm_is_virtual_dentry(dentry)) return -EPERM;
    rcu_read_lock();
    hook = hm_get_hm_iop(smp_load_acquire(&dir->i_op));
    rmdir = hook ? hook->orig_iop->rmdir : NULL;
    rcu_read_unlock();
    return rmdir ? rmdir(dir, dentry) : -EPERM;
}

static int hm_hijacked_rename(IDMAP_ARG struct inode *old_dir, struct dentry *old_dentry,
                             struct inode *new_dir, struct dentry *new_dentry, unsigned int flags)
{
    struct hm_iop *hook;
    int (*rename)(IDMAP_ARG struct inode *, struct dentry *, struct inode *, struct dentry *, unsigned int);

    if (hm_is_virtual_dentry(old_dentry) || hm_is_virtual_dentry(new_dentry)) return -EPERM;
    rcu_read_lock();
    hook = hm_get_hm_iop(smp_load_acquire(&old_dir->i_op));
    rename = hook ? hook->orig_iop->rename : NULL;
    rcu_read_unlock();
    return rename ? rename(IDMAP_CALL old_dir, old_dentry, new_dir, new_dentry, flags) : -EPERM;
}

static inline int hybridmount_hijack_dir_ops(struct hybridmount_dir_node *dir_node, struct inode *inode)
{
    struct hm_iop *hm_iop = hm_get_hm_iop(smp_load_acquire(&inode->i_op));
    struct hm_fop *hm_fop = hm_get_hm_fop(smp_load_acquire(&inode->i_fop));
    int err;

    if (hm_iop || hm_fop)
        return hm_iop && hm_fop && hm_iop->dir_node == dir_node &&
               hm_fop->dir_node == dir_node ? hybridmount_hijack_superblock(inode->i_sb) : -EOPNOTSUPP;
    if (!inode->i_op || !inode->i_op->lookup || !inode->i_fop ||
        !(inode->i_fop->iterate_shared
#ifdef HM_HAVE_ITERATE
          || inode->i_fop->iterate
#endif
        )) return -EOPNOTSUPP;
    hm_iop = kmalloc(sizeof(*hm_iop), GFP_KERNEL);
    if (!hm_iop) return -ENOMEM;
    hm_fop = kmalloc(sizeof(*hm_fop), GFP_KERNEL);
    if (!hm_fop) { kfree(hm_iop); return -ENOMEM; }

    hm_iop->fake_iop = *inode->i_op;
    hm_iop->orig_iop = inode->i_op;
    hm_iop->dir_node = dir_node;
    hm_iop->fake_iop.lookup = hybridmount_hijacked_lookup;
    if (hm_iop->fake_iop.link) hm_iop->fake_iop.link = hm_hijacked_link;
    if (hm_iop->fake_iop.unlink) hm_iop->fake_iop.unlink = hm_hijacked_unlink;
    if (hm_iop->fake_iop.rmdir) hm_iop->fake_iop.rmdir = hm_hijacked_rmdir;
    if (hm_iop->fake_iop.rename) hm_iop->fake_iop.rename = hm_hijacked_rename;
    hm_fop->fake_fop = *inode->i_fop;
    hm_fop->orig_fop = inode->i_fop;
    hm_fop->dir_node = dir_node;
    if (!try_module_get(hm_fop->orig_fop->owner)) {
        kfree(hm_iop); kfree(hm_fop);
        return -ENODEV;
    }
    hm_fop->fake_fop.owner = THIS_MODULE;
    if (hm_fop->orig_fop->llseek) hm_fop->fake_fop.llseek = hm_hijacked_dir_llseek;
    if (hm_fop->fake_fop.iterate_shared)
        hm_fop->fake_fop.iterate_shared = hybridmount_hijacked_iterate_dir;
#ifdef HM_HAVE_ITERATE
    if (hm_fop->fake_fop.iterate)
        hm_fop->fake_fop.iterate = hybridmount_hijacked_iterate_dir;
#endif
    if ((err = hybridmount_hijack_superblock(inode->i_sb))) {
        module_put(hm_fop->orig_fop->owner);
        kfree(hm_iop); kfree(hm_fop);
        return err;
    }
    list_add_tail(&hm_fop->list, &hybridmount_fop_list);
    /* Complete every allocation before either operation table is visible. */
    rcu_assign_pointer(dir_node->iop, hm_iop);
    rcu_assign_pointer(dir_node->fop, hm_fop);
    smp_store_release(&inode->i_op, &hm_iop->fake_iop);
    smp_store_release(&inode->i_fop, &hm_fop->fake_fop);
    return 0;
}

static void hybridmount_hijack_dentry_ops(struct inode *dir, struct dentry *dentry, bool injected)
{
    const struct dentry_operations *orig, *wrapped;
    bool drop = false;

    if (!dentry || !dir) return;
    spin_lock(&dentry->d_lock);
    orig = dentry->d_op;
    if (orig == &hm_owned_dops || orig == &hm_dops || hm_native_dops(dentry))
        goto out;

    if (injected) {
        /*
         * This dentry is ours.  The filesystem it was injected into never ran
         * its ->lookup() for it, so its private dentry data (overlayfs'
         * d_fsdata) is not valid and none of its callbacks may stay reachable.
         * Clear every DCACHE_OP_* flag this table cannot serve, and keep the
         * revalidation flags in sync with the callbacks it does provide.
         */
        dentry->d_op = &hm_owned_dops;
        dentry->d_flags &= ~(DCACHE_OP_HASH | DCACHE_OP_COMPARE | DCACHE_OP_DELETE |
                             DCACHE_OP_PRUNE | DCACHE_OP_REAL);
        dentry->d_flags |= (DCACHE_OP_REVALIDATE | DCACHE_OP_WEAK_REVALIDATE | DCACHE_DONTCACHE);
    } else if (orig) {
        wrapped = hm_wrap_native_dops(orig);
        if (wrapped) {
            WRITE_ONCE(dentry->d_op, wrapped);
            smp_wmb();
            dentry->d_flags |= DCACHE_OP_REVALIDATE;
        } else {
            drop = true;
        }
    } else {
        /*
         * Adopted from a real ->lookup() on a filesystem which installs no
         * dentry_operations, so there is nothing of its own to preserve.
         */
        dentry->d_op = &hm_dops;
        dentry->d_flags &= ~(DCACHE_OP_HASH | DCACHE_OP_COMPARE | DCACHE_OP_DELETE |
                             DCACHE_OP_PRUNE | DCACHE_OP_REAL);
        dentry->d_flags |= (DCACHE_OP_REVALIDATE | DCACHE_OP_WEAK_REVALIDATE);
    }
out:
    spin_unlock(&dentry->d_lock);
    if (drop)
        d_drop(dentry);
}

/* Restore all published pointers before retiring their shared proxy storage.
 * The permanent module pin above still protects sleeping VFS callbacks during
 * normal operation; an RCU grace period alone cannot drain those callers. */
static void hm_free_retired_sop(struct rcu_head *head)
{
    struct hm_sop *sop = container_of(head, struct hm_sop, rcu);

    kfree(sop->fake_xattr);
    kfree(sop);
}

static void hybridmount_restore_superblocks(void)
{
    struct hm_sop *hm_sop, *tmp;
    struct inode *inode;
    list_for_each_entry_safe(hm_sop, tmp, &hybridmount_sb_list, list) {
        if (hm_sop->sb) {
            shrink_dcache_sb(hm_sop->sb);
            spin_lock(&hm_sop->sb->s_inode_list_lock);
            list_for_each_entry(inode, &hm_sop->sb->s_inodes, i_sb_list) {
                if (!inode->i_op && !inode->i_fop) continue;
                hm_destroy_hijacked_inode(inode, true);
            }
            spin_unlock(&hm_sop->sb->s_inode_list_lock);
            if (hm_sop->orig_eop && hm_sop->orig_eop->encode_fh)
                smp_store_release(&hm_sop->sb->s_export_op, hm_sop->orig_eop);
            smp_store_release(&hm_sop->sb->s_op, hm_sop->orig_sop);
            if (hm_sop->fake_xattr) {
                smp_store_release((const struct xattr_handler ***)&hm_sop->sb->s_xattr, hm_sop->orig_xattr);
            }
            hm_debug("Successfully cured superblock for dev: 0x%x\n", hm_sop->sb->s_dev);
            deactivate_super(hm_sop->sb);
        }
        list_del_rcu(&hm_sop->list);
        call_rcu(&hm_sop->rcu, hm_free_retired_sop);
    }
}

/*** Module Management ***/

static struct hybridmount_dir_node *__hybridmount_alloc_dir_node(void)
{
    struct hybridmount_dir_node *dir_node = kzalloc(sizeof(*dir_node), GFP_KERNEL);
    if (unlikely(!dir_node)) return NULL;
    seqcount_init(&dir_node->seq);
    refcount_set(&dir_node->refs, 1);
    return dir_node;
}

static int __hybridmount_inject_child_locked(struct hybridmount_dir_node *dir_node, struct hybridmount_rule *rule, const char *name, size_t name_len)
{
    struct hybridmount_child_array *new_arr, *old_arr;
    struct hybridmount_rule **new_rules, **old_rules, *single;
    void *children;
    int old_count, capacity, new_cap, pos = 0;
    u32 target_hash, single_hash, *old_hashes;

    if (unlikely(!dir_node)) return -EINVAL;

    rule->child_len = name_len;
    rule->parent_dir = dir_node;
    target_hash = full_name_hash((const void *)(unsigned long)HYBRIDMOUNT_MAGIC_SIG, name, name_len);
    children = rcu_dereference_protected(dir_node->children, lockdep_is_held(&hybridmount_rwsem));
    single = hm_children_is_single(children) ? hm_children_single_rule(children) : NULL;
    old_arr = single ? NULL : children;
    if (!children || (single && single->target_uid == rule->target_uid &&
        single->child_len == name_len && !memcmp(hm_get_child_name(single), name, name_len))) {
        preempt_disable();
        write_seqcount_begin(&dir_node->seq);
        rcu_assign_pointer(dir_node->children, hm_children_from_single(rule));
        dir_node->bloom_mask |= (1ULL << (target_hash & 63));
        write_seqcount_end(&dir_node->seq);
        preempt_enable();
        return 0;
    }
    if (old_arr && hybridmount_child_for_uid(old_arr, name, name_len, target_hash,
                                           rule->target_uid, true, &pos)) {
        preempt_disable();
        write_seqcount_begin(&dir_node->seq);
        WRITE_ONCE(hm_get_child_rules(old_arr)[pos], rule);
        write_seqcount_end(&dir_node->seq);
        preempt_enable();
        return 0;
    }
    if (old_arr) hybridmount_bsearch_child(old_arr, name, name_len, target_hash, &pos);
    old_count = old_arr ? old_arr->count : 1;
    capacity = old_arr ? old_arr->capacity : 0;
    old_rules = old_arr ? hm_get_child_rules(old_arr) : &single;
    if (single) {
        single_hash = full_name_hash((const void *)(unsigned long)HYBRIDMOUNT_MAGIC_SIG, hm_get_child_name(single), single->child_len);
        pos = single_hash < target_hash;
    }
    old_hashes = old_arr ? old_arr->hashes : &single_hash;

    if (old_count < capacity) {
        preempt_disable();
        write_seqcount_begin(&dir_node->seq);
        if (pos < old_count) {
            for (int i = old_count; i > pos; i--) {
                WRITE_ONCE(old_arr->hashes[i], READ_ONCE(old_arr->hashes[i - 1]));
                WRITE_ONCE(old_rules[i], READ_ONCE(old_rules[i - 1]));
            }
        }
        WRITE_ONCE(old_arr->hashes[pos], target_hash);
        WRITE_ONCE(old_rules[pos], rule);
        old_arr->count++;
        dir_node->bloom_mask |= (1ULL << (target_hash & 63));
        write_seqcount_end(&dir_node->seq);
        preempt_enable();
        return 0;
    }

    new_cap = capacity == 0 ? 4 : capacity * 2;
    if (!(new_arr = kmalloc(sizeof(*new_arr) + (new_cap * sizeof(u32)) + (new_cap * sizeof(*new_rules)), GFP_KERNEL))) {
        rule->parent_dir = NULL;
        return -ENOMEM;
    }
    new_arr->capacity = new_cap;
    new_arr->count = old_count + 1;
    new_rules = hm_get_child_rules(new_arr);
    memcpy(new_arr->hashes, old_hashes, pos * sizeof(u32));
    memcpy(new_rules, old_rules, pos * sizeof(*new_rules));
    memcpy(&new_arr->hashes[pos + 1], &old_hashes[pos], (old_count - pos) * sizeof(u32));
    memcpy(&new_rules[pos + 1], &old_rules[pos], (old_count - pos) * sizeof(*new_rules));
    new_arr->hashes[pos] = target_hash;
    new_rules[pos] = rule;

    preempt_disable();
    write_seqcount_begin(&dir_node->seq);
    rcu_assign_pointer(dir_node->children, new_arr);
    dir_node->bloom_mask |= (1ULL << (target_hash & 63));
    write_seqcount_end(&dir_node->seq);
    preempt_enable();

    if (old_arr) {
        synchronize_srcu(&hybridmount_srcu);
        kfree_rcu(old_arr, rcu);
    }
    return 0;
}

static struct hybridmount_dir_node *__hybridmount_delete_child_locked(struct hybridmount_rule *rule)
{
    struct hybridmount_dir_node *dir_node = rule->parent_dir;
    struct hybridmount_dir_node *parent = dir_node && hm_dir_is_virtual(dir_node) ? dir_node : NULL;
    struct hybridmount_child_array *old_arr;
    struct hybridmount_rule **rules, *single;
    void *children;
    int old_count, target_idx = -1;
    u64 mask = 0;

    if (unlikely(!dir_node || !(children = rcu_dereference_protected(dir_node->children, lockdep_is_held(&hybridmount_rwsem))))) return parent;
    single = hm_children_is_single(children) ? hm_children_single_rule(children) : NULL;
    old_arr = single ? NULL : children;
    rules = old_arr ? hm_get_child_rules(old_arr) : &single;
    old_count = old_arr ? old_arr->count : 1;

    for (int i = 0; i < old_count; i++) {
        if (READ_ONCE(rules[i]) == rule) {
            target_idx = i;
            break;
        }
    }
    if (target_idx == -1) return parent;

    rcu_read_lock();
    preempt_disable();
    write_seqcount_begin(&dir_node->seq);
    if (old_count <= 2) {
        if (old_count == 2) {
            int remaining_idx = 1 - target_idx;
            rcu_assign_pointer(dir_node->children, hm_children_from_single(rules[remaining_idx]));
            dir_node->bloom_mask = 1ULL << (old_arr->hashes[remaining_idx] & 63);
        } else {
            rcu_assign_pointer(dir_node->children, NULL);
            dir_node->bloom_mask = 0;
        }
        write_seqcount_end(&dir_node->seq);
        preempt_enable();
        if (old_count == 1 && !parent) {
            smp_mb();
            if (!rcu_access_pointer(dir_node->iop) && !rcu_access_pointer(dir_node->fop) &&
                cmpxchg(&dir_node->v_inode, NULL, (struct inode *)-1L) == NULL)
                hm_dir_put(dir_node);
        }
        rcu_read_unlock();
        synchronize_srcu(&hybridmount_srcu);
        if (old_arr) kfree_rcu(old_arr, rcu);
        return parent;
    }

    if (target_idx < old_count - 1) {
        for (int i = target_idx; i < old_count - 1; i++) {
            WRITE_ONCE(old_arr->hashes[i], READ_ONCE(old_arr->hashes[i + 1]));
            WRITE_ONCE(rules[i], READ_ONCE(rules[i + 1]));
        }
    }

    WRITE_ONCE(old_arr->hashes[old_count - 1], 0);
    WRITE_ONCE(rules[old_count - 1], NULL);
    old_arr->count--;

    for (int i = 0; i < old_arr->count; i++) mask |= (1ULL << (old_arr->hashes[i] & 63));
    dir_node->bloom_mask = mask;
    write_seqcount_end(&dir_node->seq);
    preempt_enable();
    rcu_read_unlock();
    return parent;
}

static void hm_detach_rule_locked(struct hybridmount_rule *rule, struct list_head *victims, bool prune);

static void hm_rollback_generated_topology_locked(struct hybridmount_rule *target_rule,
                                                   struct list_head *generated_rules,
                                                   struct list_head *victims)
{
    struct hybridmount_rule *rule;

    if (list_empty(&target_rule->list_node)) {
        if (target_rule->parent_dir)
            __hybridmount_delete_child_locked(target_rule);
        list_add_tail(&target_rule->list_node, victims);
    } else {
        hm_detach_rule_locked(target_rule, victims, false);
    }

    while (!list_empty(generated_rules)) {
        rule = list_last_entry(generated_rules, struct hybridmount_rule, topology_node);
        list_del_init(&rule->topology_node);
        if (list_empty(&rule->list_node)) {
            if (rule->parent_dir)
                __hybridmount_delete_child_locked(rule);
            list_add_tail(&rule->list_node, victims);
        } else {
            hm_detach_rule_locked(rule, victims, false);
        }
    }
}

/* Capture before publication: opaque lookup cannot discover these native
 * descendants through kern_path. Each rule/inode retains an independent pin. */
static int hm_capture_native_descendants(struct hybridmount_rule *target,
                                         struct list_head *generated,
                                         const struct path *anchor, int parent_len)
{
    struct path parent = *anchor;
    const char *path = hm_get_vpath(target);
    int start = parent_len == 1 ? 1 : parent_len + 1;
    int end, err = 0;
    if (!parent.dentry) return 0;
    path_get(&parent);
    while (start < target->v_len) {
        struct dentry *child;
        struct hybridmount_rule *rule;
        struct qstr name;
        for (end = start; end < target->v_len && path[end] != '/'; end++) {}
        name = (struct qstr)QSTR_INIT(path + start, end - start);
        child = hm_lookup_backing_child(&parent, &name);
        if (IS_ERR(child)) { err = PTR_ERR(child); break; }
        if (!d_is_positive(child) || !S_ISDIR(d_inode(child)->i_mode)) {
            dput(child);
            break;
        }
        if (d_inode(child)->i_op == &hm_dir_iops) {
            dput(child);
            err = -ELOOP;
            break;
        }
        dput(parent.dentry);
        parent.dentry = child;
        if (end == target->v_len && !target->native_path.dentry) {
            target->native_path = parent;
            path_get(&target->native_path);
        }
        list_for_each_entry(rule, generated, topology_node) {
            if (rule->v_len == end && !rule->native_path.dentry) {
                rule->native_path = parent;
                path_get(&rule->native_path);
            }
        }
        start = end + 1;
    }
    path_put(&parent);
    return err;
}

static int hybridmount_generate_virtual_topology(struct hybridmount_rule *target_rule,
                                                 struct list_head *generated_rules,
                                                 struct list_head *victims)
{
    struct hybridmount_rule *current_rule = target_rule, *ex;
    char *v_path = hm_get_vpath(target_rule);
    int p_len = target_rule->v_len;
    struct hybridmount_dir_node *dir_node;
    struct hybridmount_rule *irule;
    struct path p_path;
    int i, p, err = 0;

    while (p_len > 1) {
        for (i = p_len - 1; i >= 0; i--)
            if (v_path[i] == '/') break; 

        int parent_len = (i == 0) ? 1 : i;
        const char *child_name = v_path + i + 1;
        size_t child_len = p_len - i - 1;

        ex = hm_tree_search_exact(parent_len, v_path, target_rule->target_uid);
        if (!ex && target_rule->target_uid)
            ex = hm_tree_search_exact(parent_len, v_path, 0);
        if (ex) {
            if (!(ex->flags & HM_FLAG_IS_DIR)) { err = -ENOTDIR; break; }
            if (unlikely(!(dir_node = ex->this_dir))) { err = -ENOMEM; break; }
            err = hm_capture_native_descendants(target_rule, generated_rules, &ex->native_path, parent_len);
            if (err) break;
            err = __hybridmount_inject_child_locked(dir_node, current_rule, child_name, child_len);
            break;
        }

        char orig_vpath = v_path[i];
        if (i > 0) v_path[i] = '\0';
        if ((p = kern_path((parent_len == 1) ? "/" : v_path, LOOKUP_FOLLOW, &p_path)), (v_path[i] = orig_vpath), (p == 0)) {
            struct inode *v_inode = d_backing_inode(p_path.dentry);
            struct hybridmount_dir_node *old_node = NULL;
            bool is_virtual = v_inode->i_op == &hm_dir_iops || v_inode->i_op == &hm_file_iops;

            if (is_virtual) {
                struct hm_inode_info *info = v_inode->i_private;
                old_node = info ? info->dir_node : NULL;
                /* A virtual parent without its topology cannot own a new hook. */
                if (!old_node) {
                    err = -ENOTDIR;
                    path_put(&p_path);
                    break;
                }
                err = hm_capture_native_descendants(target_rule, generated_rules, &info->native_path, parent_len);
                if (err) { path_put(&p_path); break; }
            } else {
                struct hm_iop *iop = hm_get_hm_iop(smp_load_acquire(&v_inode->i_op));
                struct hm_fop *fop = hm_get_hm_fop(smp_load_acquire(&v_inode->i_fop));
                old_node = (iop && iop->dir_node) ? iop->dir_node : (fop ? fop->dir_node : NULL);
            }

            if (unlikely(!(dir_node = old_node ?: __hybridmount_alloc_dir_node()))) {
                err = -ENOMEM;
            } else if (!is_virtual && (err = hybridmount_hijack_dir_ops(dir_node, v_inode))) {
                if (!old_node) kfree(dir_node);
            } else if ((err = __hybridmount_inject_child_locked(dir_node, current_rule, child_name, child_len))) {
                if (!old_node) {
                    if (is_virtual) kfree(dir_node);
                    else hm_destroy_hijacked_inode(v_inode, true);
                }
            } else {
                /* The hooks belong to this inode, not its persistent inode number.
                 * Pin its path until the attached rule is retired, including when
                 * current_rule is a generated ancestor of the requested rule. */
                if (!is_virtual) {
                    current_rule->parent_path = p_path;
                    path_get(&current_rule->parent_path);
                }
                struct dentry *dentry = hm_hash_and_lookup(p_path.dentry, &(struct qstr)QSTR_INIT(child_name, child_len));
                if (dentry) { d_drop(dentry); dput(dentry); }
            }
            path_put(&p_path);
            break;
        }

        if (p != -ENOENT) { err = p; break; }
        if (!(irule = kmalloc(sizeof(struct hybridmount_rule) + parent_len + 2, GFP_KERNEL))) { err = -ENOMEM; break; }
        memset(irule, 0, sizeof(*irule));
        INIT_LIST_HEAD(&irule->list_node);
        INIT_LIST_HEAD(&irule->topology_node);
        irule->v_len = parent_len;
        irule->target_uid = target_rule->target_uid;
        irule->v_hash = full_name_hash((const void *)(unsigned long)HYBRIDMOUNT_MAGIC_SIG, v_path, parent_len);
        irule->flags = HM_FLAG_IS_DIR | HM_FLAG_VIRTUAL_DIR;
        irule->v_ino = (unsigned long)irule->v_hash;
        memcpy(hm_get_vpath(irule), v_path, parent_len);
        hm_get_vpath(irule)[parent_len] = '\0';
        hm_get_rpath(irule)[0] = '\0';

        if (unlikely(!(dir_node = __hybridmount_alloc_dir_node()))) {
            kfree(irule); err = -ENOMEM;
            break;
        }

        if ((err = __hybridmount_inject_child_locked(dir_node, current_rule, child_name, child_len)) != 0) {
            kfree(dir_node); kfree(irule);
            break;
        }
        hm_dir_set_owner(dir_node, irule);
        irule->this_dir = dir_node;
        list_add(&irule->topology_node, generated_rules);
        current_rule = irule;
        p_len = i;
    }

    if (!err) {
        list_for_each_entry(irule, generated_rules, topology_node) {
            err = hm_tree_insert(irule);
            if (err)
                break;
        }
    }

    if (err)
        hm_rollback_generated_topology_locked(target_rule, generated_rules, victims);

    return err;
}

static void hm_detach_dir_node(struct hybridmount_dir_node *dir_node)
{
    struct hm_iop *iop;
    struct hm_fop *fop;
    if (!dir_node || hm_dir_is_virtual(dir_node)) return;

    rcu_read_lock();
    if ((iop = rcu_dereference(dir_node->iop))) WRITE_ONCE(iop->dir_node, NULL);
    if ((fop = rcu_dereference(dir_node->fop))) WRITE_ONCE(fop->dir_node, NULL);
    rcu_read_unlock();
}

static void hybridmount_prune_empty_virtual_dirs(struct hybridmount_dir_node *dir_node, struct list_head *victims)
{
    struct hybridmount_rule *owner;

    while (dir_node) {
        if (rcu_access_pointer(dir_node->children))
            break;

        if (!(owner = hm_dir_owner(dir_node)) || !(owner->flags & HM_FLAG_VIRTUAL_DIR))
            break;

        list_move(&owner->list_node, victims);
        hm_art_remove_leaf(&hybridmount_art_root, owner);
        dir_node = __hybridmount_delete_child_locked(owner);
        hm_debug("Pruned empty virtual directory: %s\n", hm_get_vpath(owner));
    }
}

/*** Rule Operations ***/

static struct hybridmount_rule *hm_alloc_rule(const char *v_path, const char *r_path, u16 v_len, u16 r_len, u32 flags, unsigned int target_uid)
{
    struct hybridmount_rule *rule;
    bool is_whiteout = (flags & HM_FLAG_WHITEOUT);
    bool is_opaque = (flags & HM_FLAG_OPAQUE);
    struct path v_path_struct;
    int err;

    if (!v_path || (!r_path && !is_whiteout && !is_opaque)) return ERR_PTR(-EINVAL);
    while (v_len > 1 && v_path[v_len - 1] == '/') { v_len--; }
    if (v_len <= 1 || v_path[0] != '/') return ERR_PTR(-EINVAL);
    for (u16 start = 1; start < v_len;) {
        u16 end = start;
        while (end < v_len && v_path[end] != '/') {
            if (!v_path[end]) return ERR_PTR(-EINVAL);
            end++;
        }
        if (end == start || (v_path[start] == '.' &&
            (end == start + 1 || (end == start + 2 && v_path[start + 1] == '.'))))
            return ERR_PTR(-EINVAL);
        start = end + 1;
    }
    if (!is_whiteout && !is_opaque) { while (r_len > 1 && r_path[r_len - 1] == '/') { r_len--; } }

    /* Whiteout and opaque rules carry no real path. */
    if (is_whiteout || is_opaque) r_len = 0;
    if (!(rule = kmalloc((sizeof(struct hybridmount_rule) + v_len + r_len + 2), GFP_KERNEL))) return ERR_PTR(-ENOMEM);

    memset(rule, 0, sizeof(*rule));
    INIT_LIST_HEAD(&rule->list_node);
    INIT_LIST_HEAD(&rule->topology_node);
    rule->v_hash = full_name_hash((const void *)(unsigned long)HYBRIDMOUNT_MAGIC_SIG, v_path, v_len);
    rule->flags = flags;
    /* An opaque directory replaces its whole subtree: it stays visible, hides every real
     * child and shows only the injected ones. That is virtual-dir behaviour without a
     * real path. */
    if (is_opaque) rule->flags |= HM_FLAG_IS_DIR | HM_FLAG_VIRTUAL_DIR;
    rule->v_len = v_len;
    rule->r_len = r_len;
    rule->target_uid = target_uid;
    memcpy(hm_get_vpath(rule), v_path, v_len);
    hm_get_vpath(rule)[v_len] = '\0';
    if (!is_whiteout && r_len) memcpy(hm_get_rpath(rule), r_path, r_len);
    hm_get_rpath(rule)[r_len] = '\0';

    if (!is_whiteout && !is_opaque) {
        struct inode *real_inode;

        /* Fail loudly instead of inserting a rule that can never match: without a real
         * path neither branch of resolve applies, so lookup always falls back to the
         * real file while userspace records the injection as successful. */
        err = kern_path(hm_get_rpath(rule), LOOKUP_FOLLOW, &rule->r_path);
        if (err) {
            kfree(rule);
            return ERR_PTR(err);
        }
        real_inode = d_backing_inode(rule->r_path.dentry);
        /* A backing path may resolve through a symlink to one of our proxies. */
        if (!real_inode || real_inode->i_op == &hm_dir_iops ||
            real_inode->i_op == &hm_file_iops) {
            path_put(&rule->r_path);
            kfree(rule);
            return ERR_PTR(real_inode ? -EINVAL : -ENOENT);
        }
        if (S_ISDIR(real_inode->i_mode)) rule->flags |= HM_FLAG_IS_DIR;
        /* Linux dirent types occupy the upper mode nibble. */
        rule->d_type = (real_inode->i_mode & S_IFMT) >> 12;
    }

    err = kern_path(hm_get_vpath(rule), LOOKUP_FOLLOW, &v_path_struct);
    if (!err) {
        struct dentry *target_dentry = v_path_struct.dentry;
        struct inode *target_inode = d_backing_inode(target_dentry);
        rule->v_ino = target_inode ? target_inode->i_ino : (unsigned long)rule->v_hash;
        if ((rule->flags & HM_FLAG_IS_DIR) && target_inode && S_ISDIR(target_inode->i_mode)) {
            if (target_inode->i_op == &hm_dir_iops) {
                const struct hm_inode_info *info = target_inode->i_private;
                if (info) rule->native_path = info->native_path;
            } else {
                rule->native_path = v_path_struct;
            }
            if (rule->native_path.dentry) path_get(&rule->native_path);
        }
        d_drop(target_dentry);
        path_put(&v_path_struct);
    } else {
        if (err != -ENOENT) {
            if (rule->r_path.dentry) path_put(&rule->r_path);
            kfree(rule);
            return ERR_PTR(err);
        }
        rule->v_ino = (unsigned long)rule->v_hash;
    }

    if (rule->flags & HM_FLAG_IS_DIR) {
        /* An opaque rule needs this_dir: without it the injected children are
         * unreachable while ADD_RULE still reports success. */
        rule->this_dir = __hybridmount_alloc_dir_node();
        if (unlikely(!rule->this_dir)) {
            /* VIRTUAL_DIR (opaque) rules carry no real path, as in hm_free_rule. */
            if (!(rule->flags & HM_FLAG_VIRTUAL_DIR) && rule->r_path.dentry) path_put(&rule->r_path);
            if (rule->native_path.dentry) path_put(&rule->native_path);
            kfree(rule);
            return ERR_PTR(-ENOMEM);
        }
        hm_dir_set_owner(rule->this_dir, rule);
    }

    return rule;
}

static void hm_free_rule(struct hybridmount_rule *rule)
{
    if (rule->this_dir) {
        /* Publish orphan ownership before testing the inode slot. Eviction can
         * then retire it if the inode is still present; RCU keeps the node alive
         * while both paths compete for the same NULL -> retired transition. */
        rcu_read_lock();
        hm_dir_set_owner(rule->this_dir, NULL);
        smp_mb();
        if (!atomic_read(&rule->this_dir->inode_users) &&
            cmpxchg(&rule->this_dir->v_inode, NULL, (struct inode *)-1L) == NULL) {
            hm_detach_dir_node(rule->this_dir);
            hm_dir_put(rule->this_dir);
        }
        rcu_read_unlock();
    }
    if (!(rule->flags & HM_FLAG_VIRTUAL_DIR) && rule->r_path.dentry)
        path_put(&rule->r_path);
    if (rule->native_path.dentry)
        path_put(&rule->native_path);
    /* Callers have drained rule readers before freeing retired rules. Generated
     * virtual rules can also pin a real parent, independently of r_path. */
    if (rule->parent_path.dentry)
        path_put(&rule->parent_path);
    kfree(rule);
}

static void hm_detach_rule_locked(struct hybridmount_rule *rule, struct list_head *victims, bool prune)
{
    list_move(&rule->list_node, victims);
    hm_art_remove_leaf(&hybridmount_art_root, rule);
    if (rule->parent_dir) {
        struct hybridmount_dir_node *parent = __hybridmount_delete_child_locked(rule);
        if (prune) hybridmount_prune_empty_virtual_dirs(parent, victims);
    }
}

static int __hybridmount_add_rule(const char *v_path, const char *r_path, u16 v_len, u16 r_len, u32 flags,
                              unsigned int target_uid, struct list_head *r_victims)
{
    struct hybridmount_rule *rule, *existing;
    int err = 0;
    LIST_HEAD(generated_rules);

    if (IS_ERR((rule = hm_alloc_rule(v_path, r_path, v_len, r_len, flags, target_uid))))
        return PTR_ERR(rule);

    down_write(&hybridmount_rwsem);
    if ((existing = hm_tree_search_exact(rule->v_len, hm_get_vpath(rule), target_uid))) {
        if (existing->this_dir && (rule->flags & HM_FLAG_IS_DIR)) {
            if (rule->this_dir) hm_dir_put(rule->this_dir);
            rule->this_dir = existing->this_dir;
            hm_dir_set_owner(rule->this_dir, rule);
            existing->this_dir = NULL;
        }
        hm_detach_rule_locked(existing, r_victims, false);
        hm_info("Shadowing existing rule for: %s\n", hm_get_vpath(rule));
    }

    if ((err = hybridmount_generate_virtual_topology(rule, &generated_rules, r_victims)) != 0) {
        up_write(&hybridmount_rwsem);
        return err;
    }

    if ((err = hm_tree_insert(rule)) != 0) {
        hm_rollback_generated_topology_locked(rule, &generated_rules, r_victims);
        up_write(&hybridmount_rwsem);
        return err;
    }
    while (!list_empty(&generated_rules)) {
        struct hybridmount_rule *generated = list_first_entry(
            &generated_rules, struct hybridmount_rule, topology_node);
        list_del_init(&generated->topology_node);
    }
    up_write(&hybridmount_rwsem);

    (flags & HM_FLAG_WHITEOUT) ? hm_info("Successfully added whiteout rule: %s\n", hm_get_vpath(rule))
    : hm_info("Successfully added injection rule: %s -> %s\n", hm_get_vpath(rule), hm_get_rpath(rule));
        
    return 0;
}

static int hm_preserve_virtual_parent(struct hybridmount_rule *rule, struct list_head *victims)
{
    struct hybridmount_rule *parent;
    struct path cached;
    int err;

    if (rule->flags == (HM_FLAG_IS_DIR | HM_FLAG_VIRTUAL_DIR)) return 0;
    /* Publish a new immutable rule, rather than editing flags/r_path while RCU
     * and SRCU readers use the old rule. Keep the old backing reference until
     * its usual retirement drain. Inserting the identical ART key needs no
     * new tree nodes; replacing its existing parent entry needs no new array. */
    parent = kmalloc(sizeof(*parent) + rule->v_len + 2, GFP_KERNEL);
    if (!parent) return -ENOMEM;
    *parent = *rule;
    INIT_LIST_HEAD(&parent->list_node);
    INIT_LIST_HEAD(&parent->topology_node);
    parent->r_path = (struct path){0};
    parent->r_len = 0;
    parent->flags = HM_FLAG_IS_DIR | HM_FLAG_VIRTUAL_DIR;
    parent->next_uid = NULL;
    memcpy(hm_get_vpath(parent), hm_get_vpath(rule), rule->v_len + 1);
    hm_get_rpath(parent)[0] = '\0';
    if (parent->parent_path.dentry) path_get(&parent->parent_path);
    if (parent->native_path.dentry) path_get(&parent->native_path);

    err = hm_tree_insert(parent);
    if (!err && parent->parent_dir)
        err = __hybridmount_inject_child_locked(parent->parent_dir, parent,
                                               hm_get_child_name(parent), parent->child_len);
    if (err) {
        hm_art_remove_leaf(&hybridmount_art_root, parent);
        list_del_init(&parent->list_node);
        if (parent->parent_path.dentry) path_put(&parent->parent_path);
        if (parent->native_path.dentry) path_put(&parent->native_path);
        kfree(parent);
        return err;
    }
    hm_dir_set_owner(parent->this_dir, parent);
    WRITE_ONCE(parent->this_dir->v_inode, NULL);
    rule->this_dir = NULL;
    /* The parent entry now points at the replacement; do not delete it. */
    list_move(&rule->list_node, victims);
    hm_art_remove_leaf(&hybridmount_art_root, rule);
    if (!kern_path(hm_get_vpath(parent), LOOKUP_FOLLOW, &cached)) {
        d_drop(cached.dentry);
        path_put(&cached);
    }
    return 0;
}

static int __hybridmount_del_rule(const char *v_path, u16 v_len, unsigned int target_uid, struct list_head *r_victims)
{
    while (v_len > 1 && v_path[v_len - 1] == '/') v_len--;
    struct hybridmount_rule *rule = hm_tree_search_exact(v_len, v_path, target_uid);
    if (!rule) return 0;
    if (rule->this_dir && rcu_access_pointer(rule->this_dir->children))
        return hm_preserve_virtual_parent(rule, r_victims);
    hm_detach_rule_locked(rule, r_victims, true);
    return 0;
}

static void __hybridmount_clear_all(int clear_flags)
{
    struct hybridmount_rule *rule, *n;
    LIST_HEAD(r_victims);

    if (clear_flags & HM_CLEAR_UIDS) {
        struct hm_uid_array *old;
        if ((old = rcu_dereference_protected(hybridmount_uids, lockdep_is_held(&hybridmount_rwsem)))) {
            RCU_INIT_POINTER(hybridmount_uids, NULL);
            kfree_rcu(old, rcu);
        }
    }
    if (clear_flags & HM_CLEAR_RULES) {
        void *old_art_root = hybridmount_art_root;
        struct rcu_head *retired = NULL, *head;

        hybridmount_art_root = NULL;
        list_splice_init(&hybridmount_rules_list, &r_victims);
        rcu_read_lock();
        list_for_each_entry(rule, &r_victims, list_node) {
            struct hybridmount_dir_node *dir = rule->parent_dir;
            void *children;

            if (!dir || !(children = rcu_dereference_protected(dir->children, lockdep_is_held(&hybridmount_rwsem))))
                continue;

            preempt_disable();
            write_seqcount_begin(&dir->seq);
            rcu_assign_pointer(dir->children, NULL);
            dir->bloom_mask = 0;
            write_seqcount_end(&dir->seq);
            preempt_enable();

            if (!hm_children_is_single(children)) {
                struct hybridmount_child_array *arr = children;
                arr->rcu.next = retired;
                retired = &arr->rcu;
            }
            if (!hm_dir_is_virtual(dir)) {
                smp_mb();
                if (!rcu_access_pointer(dir->iop) && !rcu_access_pointer(dir->fop) &&
                    cmpxchg(&dir->v_inode, NULL, (struct inode *)-1L) == NULL) {
                    hm_dir_put(dir);
                }
            }
        }
        rcu_read_unlock();

        synchronize_rcu(); synchronize_srcu(&hybridmount_srcu);
        while ((head = retired)) {
            retired = head->next;
            kfree(head);
        }
        hm_art_free_tree(old_art_root);
        list_for_each_entry_safe(rule, n, &r_victims, list_node) hm_free_rule(rule);
    }

    if (clear_flags & HM_CLEAR_EXIT) hybridmount_restore_superblocks();
}

/*** Payload Communication API ***/

static int hm_process_payload(unsigned long user_addr)
{
    struct hm_payload *payload;
    struct page *page;
    unsigned long pg_off = offset_in_page(user_addr);
    char *buf_ptr, *buf_end;

    if (pg_off + sizeof(*payload) > PAGE_SIZE || get_user_pages_fast(user_addr, 1, FOLL_WRITE, &page) != 1) {
        /* Either the payload straddles a page boundary or it could not be pinned; the
         * offset separates the two, since a correctly aligned page always pins. */
        hm_err("payload page pin failed: addr=0x%lx, offset=%lu\n", user_addr, pg_off);
        return -EFAULT;
    }

    if ((payload = (void *)((char *)kmap(page) + pg_off))->magic != HYBRIDMOUNT_MAGIC_SIG) {
        /* The only symptom is -EFAULT, which a caller cannot tell apart from "no module
         * loaded". Log both magic values so a mismatched userspace build is obvious. */
        hm_err("payload magic mismatch: got 0x%llx, expected 0x%llx\n",
               (unsigned long long)payload->magic,
               (unsigned long long)HYBRIDMOUNT_MAGIC_SIG);
        kunmap(page);
        put_page(page);
        return -EFAULT;
    }

    payload->status = 0;
    /* ADD_RULE and DEL_RULE resume from the userspace cursor in arg1, so each validates it
     * before use: past data_size, (size_t)(buf_end - buf_ptr) wraps and the loop walks off
     * the payload. GET_LIST / GET_UIDS treat arg1 as a rule index, not a byte offset. */
    buf_ptr = payload->buffer;
    buf_end = payload->buffer + (payload->data_size > sizeof(payload->buffer) ? sizeof(payload->buffer) : payload->data_size);

    switch (payload->cmd) {
        case HM_CMD_GET_VERSION:
            memcpy(payload->buffer, HYBRIDMOUNT_VERSION, (payload->data_size = strlen(HYBRIDMOUNT_VERSION)));
            break;

        case HM_CMD_ADD_RULE: {
            LIST_HEAD(r_victims);
            int first_err = 0;
            u32 err_offset = 0;
            if (payload->data_size > sizeof(payload->buffer) || payload->arg1 > payload->data_size) {
                payload->status = -EINVAL;
                break;
            }
            buf_ptr += payload->arg1;
            while ((size_t)(buf_end - buf_ptr) >= sizeof(struct hm_rule_hdr)) {
                struct hm_rule_hdr *h = (void *)buf_ptr;
                u32 record_offset = (u32)(buf_ptr - payload->buffer);
                int err;
                buf_ptr += sizeof(*h);
                /* A truncated record must not pass silently: breaking here leaves status 0
                 * with the cursor mid-batch, contradicting the first-error contract. */
                if ((h->v_len + h->r_len) > (size_t)(buf_end - buf_ptr) || unlikely(h->v_len >= PATH_MAX || h->r_len >= PATH_MAX)) {
                    if (!first_err) { first_err = -EINVAL; err_offset = record_offset; }
                    break;
                }
                err = __hybridmount_add_rule(buf_ptr, buf_ptr + h->v_len, h->v_len, h->r_len, h->flags, h->uid, &r_victims);
                if (err && !first_err) { first_err = err; err_offset = record_offset; }
                buf_ptr += (size_t)(h->v_len + h->r_len);
            }
            if (!first_err && buf_ptr != buf_end) {
                first_err = -EINVAL;
                err_offset = (u32)(buf_ptr - payload->buffer);
            }
            /* Report the first failure and where it happened; a later success must not
             * mask it. On success arg1 stays the consumed cursor. */
            if (first_err) {
                /* Userspace only sees a status and an offset; the reason a rule was
                 * rejected (a real path that does not resolve, ENOMEM) is otherwise
                 * invisible on a device. */
                hm_warn("add_rule batch failed: status=%d, offset=%u, bytes=%u\n",
                        first_err, err_offset, payload->data_size);
                payload->status = first_err; payload->arg1 = err_offset;
            }
            else payload->arg1 = buf_ptr - payload->buffer;

            if (!list_empty(&r_victims)) {
                struct hybridmount_rule *rule, *tmp;
                synchronize_rcu(); synchronize_srcu(&hybridmount_srcu);
                list_for_each_entry_safe(rule, tmp, &r_victims, list_node) hm_free_rule(rule);
            }
            break;
        }

        case HM_CMD_DEL_RULE: {
            LIST_HEAD(r_victims);
            int first_err = 0;
            u32 err_offset = 0;
            if (payload->data_size > sizeof(payload->buffer) || payload->arg1 > payload->data_size) {
                payload->status = -EINVAL;
                break;
            }
            buf_ptr += payload->arg1;
            down_write(&hybridmount_rwsem);
            while ((size_t)(buf_end - buf_ptr) >= sizeof(struct hm_del_hdr)) {
                struct hm_del_hdr *h = (void *)buf_ptr;
                u32 record_offset = (u32)(buf_ptr - payload->buffer);
                buf_ptr += sizeof(*h);
                /* Same as ADD_RULE: a truncated record must not leave status 0, or the
                 * rollback side reads a partial delete as complete. */
                if (h->v_len > (size_t)(buf_end - buf_ptr)) {
                    if (!first_err) { first_err = -EINVAL; err_offset = record_offset; }
                    break;
                }
                int err = __hybridmount_del_rule(buf_ptr, h->v_len, h->uid, &r_victims);
                if (err && !first_err) { first_err = err; err_offset = record_offset; }
                buf_ptr += h->v_len;
            }
            if (!first_err && buf_ptr != buf_end) {
                first_err = -EINVAL;
                err_offset = (u32)(buf_ptr - payload->buffer);
            }
            up_write(&hybridmount_rwsem);
            /* As in ADD_RULE: report the first error and its offset, else the cursor. */
            if (first_err) {
                /* Reached only on a malformed or truncated record: the benign "nothing
                 * matched" result is reported as -ENOENT further down instead. */
                hm_warn("del_rule batch failed: status=%d, offset=%u, bytes=%u\n",
                        first_err, err_offset, payload->data_size);
                payload->status = first_err; payload->arg1 = err_offset;
            }
            else payload->arg1 = buf_ptr - payload->buffer;

            if (!list_empty(&r_victims)) {
                struct hybridmount_rule *rule, *tmp;
                synchronize_rcu(); synchronize_srcu(&hybridmount_srcu);
                list_for_each_entry_safe(rule, tmp, &r_victims, list_node) hm_free_rule(rule);
            } else if (!first_err) payload->status = -ENOENT;
            break;
        }

        case HM_CMD_ADD_UID:
            down_write(&hybridmount_rwsem);
            payload->status = hm_uid_add(payload->target_uid);
            up_write(&hybridmount_rwsem);
            break;

        case HM_CMD_DEL_UID:
            down_write(&hybridmount_rwsem);
            payload->status = hm_uid_del(payload->target_uid);
            up_write(&hybridmount_rwsem);
            break;

        case HM_CMD_CLEAR_ALL:
        case HM_CMD_CLEAR_UIDS:
        case HM_CMD_CLEAR_RULES:
            down_write(&hybridmount_rwsem);
            __hybridmount_clear_all((payload->cmd == HM_CMD_CLEAR_ALL) ? (HM_CLEAR_UIDS | HM_CLEAR_RULES) :
                                (payload->cmd == HM_CMD_CLEAR_UIDS) ? HM_CLEAR_UIDS : HM_CLEAR_RULES);
            up_write(&hybridmount_rwsem);
            break;

        case HM_CMD_GET_LIST: {
            int current_idx = 0;
            buf_ptr = payload->buffer;
            buf_end = payload->buffer + sizeof(payload->buffer);

            down_read(&hybridmount_rwsem);
            struct hybridmount_rule *r;
            list_for_each_entry(r, &hybridmount_rules_list, list_node) {
                if (current_idx++ < payload->arg1) continue;
                if ((sizeof(struct hm_rule_hdr) + r->v_len + r->r_len) > (size_t)(buf_end - buf_ptr)) { current_idx--; break; }

                *(struct hm_rule_hdr *)buf_ptr = (struct hm_rule_hdr){.flags = r->flags, .uid = r->target_uid, .v_len = r->v_len, .r_len = r->r_len};
                buf_ptr += sizeof(struct hm_rule_hdr);
                memcpy(buf_ptr, hm_get_vpath(r), r->v_len); buf_ptr += r->v_len;
                if (r->r_len > 0) { memcpy(buf_ptr, hm_get_rpath(r), r->r_len); buf_ptr += r->r_len; }
            }
            up_read(&hybridmount_rwsem);
            payload->data_size = buf_ptr - payload->buffer;
            payload->arg1 = current_idx;
            break;
        }

        case HM_CMD_GET_UIDS: {
            u32 *out = (u32 *)payload->buffer;
            u32 count = 0, start_idx = payload->arg1;
            struct hm_uid_array *arr;
            rcu_read_lock();
            if ((arr = rcu_dereference(hybridmount_uids)) && READ_ONCE(arr->count) > 0) {
                while (start_idx < (u32)READ_ONCE(arr->count) && count < (sizeof(payload->buffer) / sizeof(*out)))
                    out[count++] = arr->uids[start_idx++];
            }
            rcu_read_unlock();            
            payload->data_size = count * sizeof(*out);
            payload->arg1 = start_idx;
            break;
        }
    }

    kunmap(page);
    set_page_dirty_lock(page);
    put_page(page);
    return 0;
}

static int hm_key_preparse(struct key_preparsed_payload *prep)
{
    unsigned long user_addr = 0;
    if (!capable(CAP_SYS_ADMIN)) return -EPERM;
    if (prep->datalen == 8) user_addr = *(u64 *)prep->data;
    else if (prep->datalen == 4) user_addr = *(u32 *)prep->data;
    else return -EINVAL;
    if (user_addr) hm_process_payload(user_addr);
    return -ECANCELED;
}

static int dummy_key_instantiate(struct key *key, struct key_preparsed_payload *prep) { return -EINVAL; }
static void dummy_key_free_preparse(struct key_preparsed_payload *prep) { }

static struct key_type hm_key_type = {
    .name = "hybridmount",
    .preparse = hm_key_preparse,
    .free_preparse = dummy_key_free_preparse,
    .instantiate = dummy_key_instantiate,
};

static int __init hybridmount_init(void)
{
    int ret = register_key_type(&hm_key_type);
    if (ret) {
        hm_err("Failed to register key type (err: %d)\n", ret);
        return ret;
    }

    hm_info("Loaded successfully\n");
    return 0;
}

static void __exit hybridmount_exit(void)
{
    struct hm_fop *fop, *tmp;

    unregister_key_type(&hm_key_type);
    down_write(&hybridmount_rwsem);
    __hybridmount_clear_all(HM_CLEAR_UIDS | HM_CLEAR_RULES | HM_CLEAR_EXIT);
    up_write(&hybridmount_rwsem);
    rcu_barrier();
    list_for_each_entry_safe(fop, tmp, &hybridmount_fop_list, list) {
        list_del(&fop->list);
        module_put(fop->orig_fop->owner);
        kfree(fop);
    }
    hm_info("Unloaded successfully\n");
}

MODULE_LICENSE("GPL v2");
MODULE_VERSION(HYBRIDMOUNT_VERSION);
MODULE_AUTHOR("maxsteeel");
MODULE_DESCRIPTION("Hybrid Mount VFS Path Redirection Subsystem");

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 13, 0)
MODULE_IMPORT_NS("ANDROID_GKI_VFS_internal_I_am_really_a_filesystem_and_am_NOT_a_driver");
MODULE_IMPORT_NS("VFS_internal_I_am_really_a_filesystem_and_am_NOT_a_driver");
MODULE_IMPORT_NS("ANDROID_GKI_VFS_EXPORT_ONLY");
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(5, 0, 0)
MODULE_IMPORT_NS(VFS_internal_I_am_really_a_filesystem_and_am_NOT_a_driver);
MODULE_IMPORT_NS(ANDROID_GKI_VFS_EXPORT_ONLY);
#endif

fs_initcall(hybridmount_init);
module_exit(hybridmount_exit);
