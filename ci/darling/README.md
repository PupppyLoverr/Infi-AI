# Darling check

Darling upstream prebuilt debs v0.1.20260608 (`debs_20260608.zip`, built for Ubuntu noble), installed on
Debian 13 in the scenario VM: darling-core, darling-system, darling-cli, darling-cli-gui-common and
darling-cli-python2-common, plus their Debian dependencies (libc6-i386, xdg-user-dirs, libfuse2t64)
through `apt-get install -f`. No kernel module is needed (darlingserver runs in user space).

`build-hello.sh` makes Hello.app from `hello.c`; `vm-test.sh` runs `darling shell`, `sw_vers` and then
`nexiloop-macapps run Hello.app` with `backend=darling` in `~/.config/nexiloop/macapps.conf`.
Darling is not on the image: these five packages are 270 MB installed and Reef is the default Mac layer.
