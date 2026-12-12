/* nexiloop Agent Desktop: writes the sandbox's seccomp filter (a BPF program, for bwrap --seccomp).
 *
 *   agent-seccomp > agent-seccomp.bpf        (run once at package build time)
 *
 * Everything an ordinary desktop app needs is allowed; what is refused is what an app would only
 * use to get out of, or reach past, the Agent Desktop:
 *   - new namespaces and mounts (unshare, setns, clone/clone3 with namespace flags, mount, umount,
 *     pivot_root, chroot, the new mount API): no nested sandboxes to hide in or remount from;
 *   - kernel keyrings (add_key, keyctl, request_key): no access to the session keyring;
 *   - TIOCSTI / TIOCLINUX: no typing into a terminal from outside it;
 *   - ptrace, process_vm_*, kcmp, perf_event_open, bpf, userfaultfd, io_uring, kexec, modules, swap,
 *     reboot, quotactl, acct, syslog, the clock, open_by_handle_at;
 *   - sockets other than Unix, IPv4, IPv6 and netlink (no raw packet, Bluetooth, VSOCK, CAN...).
 * Syscalls of other architectures (32-bit, x32) are killed, so the filter cannot be sidestepped. */
#include <errno.h>
#include <linux/sched.h>
#include <seccomp.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#ifndef CLONE_NEWTIME
#define CLONE_NEWTIME 0x00000080
#endif
#define NS_FLAGS (CLONE_NEWNS | CLONE_NEWCGROUP | CLONE_NEWUTS | CLONE_NEWIPC | CLONE_NEWUSER | CLONE_NEWPID | \
                  CLONE_NEWNET | CLONE_NEWTIME)

static scmp_filter_ctx ctx;
static void deny(const char *name, int err) {
  int nr = seccomp_syscall_resolve_name(name);
  if (nr == __NR_SCMP_ERROR) return; /* not on this architecture */
  if (seccomp_rule_add(ctx, SCMP_ACT_ERRNO(err), nr, 0) < 0) { fprintf(stderr, "rule %s\n", name); exit(1); }
}

int main(void) {
  ctx = seccomp_init(SCMP_ACT_ALLOW);
  if (!ctx) return 1;
  seccomp_attr_set(ctx, SCMP_FLTATR_CTL_NNP, 1);
  seccomp_attr_set(ctx, SCMP_FLTATR_ACT_BADARCH, SCMP_ACT_KILL_PROCESS);
  static const char *const eperm[] = {
    "unshare", "setns", "mount", "umount", "umount2", "pivot_root", "chroot", "fsopen", "fsconfig", "fsmount",
    "fspick", "move_mount", "open_tree", "mount_setattr", "add_key", "keyctl", "request_key", "ptrace",
    "process_vm_readv", "process_vm_writev", "kcmp", "perf_event_open", "bpf", "userfaultfd", "io_uring_setup",
    "io_uring_enter", "io_uring_register", "kexec_load", "kexec_file_load", "init_module", "finit_module",
    "delete_module", "swapon", "swapoff", "reboot", "quotactl", "quotactl_fd", "acct", "syslog", "settimeofday",
    "clock_settime", "clock_adjtime", "adjtimex", "open_by_handle_at", "name_to_handle_at", "lookup_dcookie",
    "uselib", "vhangup", "iopl", "ioperm", "nfsservctl", "fanotify_init", "pidfd_getfd", "move_pages",
    "mbind", "migrate_pages", "set_mempolicy", "sethostname", "setdomainname", NULL };
  for (int i = 0; eperm[i]; i++) deny(eperm[i], EPERM);
  /* clone3 hides its flags in memory a filter cannot read: ENOSYS makes glibc fall back to clone. */
  deny("clone3", ENOSYS);
  /* Refuse clone when any namespace flag is set. */
  for (unsigned long bit = 1; bit; bit <<= 1)
    if (NS_FLAGS & bit)
      seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EPERM), SCMP_SYS(clone), 1, SCMP_A0(SCMP_CMP_MASKED_EQ, bit, bit));
  seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EPERM), SCMP_SYS(ioctl), 1, SCMP_A1(SCMP_CMP_MASKED_EQ, 0xffffffffu, TIOCSTI));
  seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EPERM), SCMP_SYS(ioctl), 1, SCMP_A1(SCMP_CMP_MASKED_EQ, 0xffffffffu, TIOCLINUX));
  for (int fam = 0; fam < AF_MAX; fam++)
    if (fam != AF_UNIX && fam != AF_INET && fam != AF_INET6 && fam != AF_NETLINK)
      seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EAFNOSUPPORT), SCMP_SYS(socket), 1, SCMP_A0(SCMP_CMP_EQ, fam));
  seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EAFNOSUPPORT), SCMP_SYS(socket), 1, SCMP_A0(SCMP_CMP_GE, AF_MAX));
  if (isatty(1)) { fprintf(stderr, "agent-seccomp: redirect the BPF program to a file\n"); return 2; }
  return seccomp_export_bpf(ctx, 1) < 0 ? 1 : 0;
}
