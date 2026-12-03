#!/bin/bash
# Darling on nexiloopOS (scenario VM): upstream prebuilt debs (v0.1.20260608, built for Ubuntu noble),
# then a hello world through nexiloop-macapps' Darling backend.
exec > /mnt/share/darling/test.out 2>&1
set -x
uname -a; cat /etc/debian_version
sudo DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::Retries=2 update -q >/dev/null 2>&1; sudo DEBIAN_FRONTEND=noninteractive apt-get install -f -y; echo "apt -f rc=$?"
dpkg -l | grep -E "darling|libc6-i386|xdg-user-dirs|libfuse2t64"
rm -rf ~/.darling
true
true
true
dpkg -l | grep darling
command -v darling; ls -l $(command -v darling)
ls -l /dev/fuse; grep -c . /proc/self/uid_map
timeout 600 darling shell echo "darling shell works"; echo "shell rc=$?"
timeout 300 darling shell sw_vers; echo "sw_vers rc=$?"
rm -rf ~/Hello.app; cp -r /mnt/share/darling/Hello.app ~/Hello.app; chmod +x ~/Hello.app/Contents/MacOS/Hello
head -c 4 ~/Hello.app/Contents/MacOS/Hello | od -An -tx1
mkdir -p ~/.config/nexiloop; printf 'backend=darling\n' > ~/.config/nexiloop/macapps.conf
nexiloop-macapps backends
nexiloop-macapps inspect ~/Hello.app
timeout 300 nexiloop-macapps run ~/Hello.app "argument passed through macapps"; echo "macapps run rc=$?"
rm -f ~/.config/nexiloop/macapps.conf
echo DONE
