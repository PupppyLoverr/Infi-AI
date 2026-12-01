#!/usr/bin/env bash
set -euxo pipefail
for project in cutefish-toolkit cutefish-core cutefish-framework cutefish-compositor cutefish-dm filemanager terminal text-editor calculator clock calendar video-player screenshot system-monitor disk-utility; do
  src="os/cutefish/$project"
  [ -f "$src/CMakeLists.txt" ] || continue
  cmake -S "$src" -B "/tmp/nexiloop-build-$project" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
  cmake --build "/tmp/nexiloop-build-$project" --parallel "$(nproc)"
done
