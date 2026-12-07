# nx-perf — memory, boot and speed (nexiloopOS)
- 11:14 SGT: started. Worktree wt (branch nx-perf). Own overlay vm/overlay.qcow2 with a root test runner (nxperf-runner.service, VM only). Waiting for a free VM slot (A/B/C all held).
- 11:31 SGT: perf config layer written (0610-nexiloop-perf hook, journald/zram/sysctl/udev/timer drop-ins) and toolkit on-demand GPU+fonts for windowless daemons (polkit agent, cutefish-services); toolkit builds. Baseline measurement queued for when a VM slot frees.
