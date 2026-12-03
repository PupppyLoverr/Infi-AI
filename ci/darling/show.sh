#!/bin/bash
echo '$ dpkg -l | grep darling-c'; dpkg -l | grep -E 'darling-(core|cli) ' | cut -c1-90
echo '$ nexiloop-macapps inspect ~/Hello.app  (backend from ~/.config/nexiloop/macapps.conf: darling)'
nexiloop-macapps inspect ~/Hello.app | grep -A3 outcome
echo '$ nexiloop-macapps run ~/Hello.app "Hello.app via the Darling backend"'
nexiloop-macapps run ~/Hello.app "Hello.app via the Darling backend"; echo "exit $?"
exec bash
