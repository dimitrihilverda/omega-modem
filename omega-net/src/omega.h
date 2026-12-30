/* omega.h: put in front of every file of net/ipv4, so that the unchanged kernel source can be loaded as one module.
 * The kernel of TheA1200 was built without CONFIG_INET. Only functions depend on that setting, no structure does. */
#ifndef OMEGA_H
#define OMEGA_H
#include <linux/module.h>
#include <linux/init.h>
#include <linux/bootmem.h>
#include <linux/swap.h>
#include <net/sock.h>
#include <trace/events/udp.h>
#define trace_udp_fail_queue_rcv_skb(rc, sk) do { } while (0)	/* a measuring point, not exported */

/* the kernel starts these by itself, a module has to do it: see omega.c for the order */
#undef subsys_initcall
#undef fs_initcall
#undef late_initcall
#undef __initcall
#undef module_init
#undef module_exit
#define OMEGA_START(fn) int __init omega_start_##fn(void) { return fn(); }
#define subsys_initcall(fn) OMEGA_START(fn)
#define fs_initcall(fn) OMEGA_START(fn)
#define late_initcall(fn) OMEGA_START(fn)
#define module_init(fn) OMEGA_START(fn)
#define __initcall(fn) OMEGA_START(fn)
#define module_exit(fn) static inline void *omega_no_exit(void) { return fn; }	/* this module stays loaded */

/* not exported by the kernel, own versions in omega.c */
void *omega_hash(const char *name, unsigned long size, unsigned long n, int scale, unsigned int *shift, unsigned int *mask, unsigned long low, unsigned long high);
#define alloc_large_system_hash(name, size, n, scale, flags, shift, mask, low, high) omega_hash(name, size, n, scale, shift, mask, low, high)

/* the one in the kernel does not know sockets in TIME_WAIT, because it was built without CONFIG_INET */
void omega_sock_edemux(struct sk_buff *skb);
#define sock_edemux omega_sock_edemux
#endif
