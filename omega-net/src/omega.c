/*
 * omega.c: starts the IPv4 code of the Linux kernel from a module, for TheA1200.
 * Its kernel (3.10.65) has the network core but was built without CONFIG_INET.
 * Copyright (C) 2026 OmegaWare. Licence: GPL version 2, as the kernel itself.
 */
#include <linux/slab.h>
#include <linux/vmalloc.h>
#include <linux/log2.h>
#include <linux/mm.h>
#include <net/sock.h>
#include <net/inet_timewait_sock.h>
#include <net/tcp_states.h>
#include <net/tcp_memcontrol.h>
#include <net/request_sock.h>
#include <net/neighbour.h>
#include <net/dst.h>
#include <linux/kallsyms.h>
#include <linux/memcontrol.h>
#include <linux/sysctl.h>
#include <linux/uid_stat.h>
#include <linux/res_counter.h>

int omega_start_sysfs_ipv4_init(void);
int omega_start_ipv4_offload_init(void);
int omega_start_inet_init(void);
int omega_start_cubictcp_register(void);
int omega_start_tcp_congestion_default(void);
int omega_start_tcp_fastopen_init(void);
int omega_start_sysctl_ipv4_init(void);

/* Functions of the network core that the kernel has but does not export. Looked up by name once, before anything else is done */
#define NAMES(X) X(socket_seq_show) X(reqsk_queue_alloc) X(__reqsk_queue_destroy) X(reqsk_queue_destroy) X(reqsk_fastopen_remove) X(skb_splice_bits) X(skb_shift) X(pneigh_delete) X(proc_do_large_bitmap)
#define X(n) static typeof(&n) p_##n;
NAMES(X)
#undef X
void socket_seq_show(struct seq_file *seq) { p_socket_seq_show(seq); }
int reqsk_queue_alloc(struct request_sock_queue *q, unsigned int n) { return p_reqsk_queue_alloc(q, n); }
void __reqsk_queue_destroy(struct request_sock_queue *q) { p___reqsk_queue_destroy(q); }
void reqsk_queue_destroy(struct request_sock_queue *q) { p_reqsk_queue_destroy(q); }
void reqsk_fastopen_remove(struct sock *sk, struct request_sock *req, bool reset) { p_reqsk_fastopen_remove(sk, req, reset); }
int skb_splice_bits(struct sk_buff *skb, unsigned int o, struct pipe_inode_info *pipe, unsigned int len, unsigned int flags) { return p_skb_splice_bits(skb, o, pipe, len, flags); }
int skb_shift(struct sk_buff *tgt, struct sk_buff *skb, int len) { return p_skb_shift(tgt, skb, len); }
int pneigh_delete(struct neigh_table *t, struct net *net, const void *key, struct net_device *dev) { return p_pneigh_delete(t, net, key, dev); }
int proc_do_large_bitmap(struct ctl_table *t, int write, void __user *b, size_t *len, loff_t *pos) { return p_proc_do_large_bitmap(t, write, b, len, pos); }

const u32 dst_default_metrics[RTAX_MAX + 1] = { [RTAX_MAX] = 0xdeadbeef };	/* only our own pointers are compared with it */
__u32 sysctl_wmem_default = 212992;	/* replaced by that of the kernel at the start */

/* No counting per group of programs and per user: that part was left out of the kernel together with CONFIG_INET */
void sock_update_memcg(struct sock *sk) { }
void sock_release_memcg(struct sock *sk) { }
int tcp_init_cgroup(struct mem_cgroup *memcg, struct cgroup_subsys *ss) { return 0; }
void tcp_destroy_cgroup(struct mem_cgroup *memcg) { }
struct cg_proto *tcp_proto_cgroup(struct mem_cgroup *memcg) { return NULL; }
u64 res_counter_read_u64(struct res_counter *counter, int member) { return 0; }
struct mem_cgroup *mem_cgroup_from_task(struct task_struct *p) { return NULL; }
void tcp_prot_mem(struct mem_cgroup *memcg, long val, int idx) { }
int uid_stat_tcp_snd(uid_t uid, int size) { return 0; }
int uid_stat_tcp_rcv(uid_t uid, int size) { return 0; }

static int __init omega_names(void)
{
	__u32 *w = (__u32 *)kallsyms_lookup_name("sysctl_wmem_default");

	if (w)
		sysctl_wmem_default = *w;
#define X(n) p_##n = (typeof(&n))kallsyms_lookup_name(#n); if (!p_##n) { pr_err("OMEGA: this kernel has no " #n "\n"); return -ENOENT; }
	NAMES(X)
#undef X
	return 0;
}

/* alloc_large_system_hash() of the kernel is gone after the start of the machine. Same sizes, taken with vmalloc when there is no large piece free */
void *omega_hash(const char *name, unsigned long size, unsigned long n, int scale, unsigned int *shift, unsigned int *mask, unsigned long low, unsigned long high)
{
	void *table;
	unsigned int log;

	if (!n)
		n = totalram_pages >> (scale - PAGE_SHIFT);
	n = roundup_pow_of_two(max(n, PAGE_SIZE / size));
	n = max(n, low);
	if (high)
		n = min(n, high);
	log = ilog2(n);
	n = 1UL << log;
	table = kzalloc(n * size, GFP_KERNEL | __GFP_NOWARN);
	if (!table)
		table = vzalloc(n * size);
	if (!table)
		panic("OMEGA: no memory for %s\n", name);
	if (shift)
		*shift = log;
	if (mask)
		*mask = n - 1;
	return table;
}

#undef sock_edemux
void omega_sock_edemux(struct sk_buff *skb)
{
	struct sock *sk = skb->sk;

	if (sk->sk_state == TCP_TIME_WAIT)
		inet_twsk_put(inet_twsk(sk));
	else
		sock_put(sk);
}

/* the order in which the kernel would have done it */
static int __init omega_init(void)
{
	int e = omega_names();

	if (e)
		return e;
	/* from here on the kernel knows our functions, so this module has to stay, whatever happens */
	omega_start_ipv4_offload_init();
	e = omega_start_inet_init();
	if (e) {
		pr_err("OMEGA: IPv4 does not start: %d\n", e);
		return 0;
	}
	omega_start_sysfs_ipv4_init();
	omega_start_sysctl_ipv4_init();
	omega_start_cubictcp_register();
	omega_start_tcp_fastopen_init();
	omega_start_tcp_congestion_default();
	pr_info("OMEGA: IPv4 is there\n");
	return 0;
}

#undef module_init
#define module_init(fn) int init_module(void) __attribute__((alias(#fn)))
module_init(omega_init);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("IPv4 of Linux 3.10.65 as a module, for TheA1200");
