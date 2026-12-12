// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_NEXILOOP_NEXILOOP_CONFIG_H_
#define CUTEFISH_SHELL_NEXILOOP_NEXILOOP_CONFIG_H_

#include <map>
#include <string>

namespace cutefish::shell::nexiloop {

// The nexiloop shell options, ~/.config/nexiloop/shell.conf, written by
// nexiloop-settingsd. "Section/Key" -> value; reread when the file changes,
// so a Settings change reaches the next surface that asks.
class Config
{
public:
    static Config &instance();
    static std::string path();

    std::string value(const std::string &key, const std::string &fallback = {});
    double number(const std::string &key, double fallback);
    bool flag(const std::string &key, bool fallback);
    long long revision();

    // Tests and the bridge test point this elsewhere.
    void setPathForTesting(std::string path);

private:
    void reload();

    std::string m_path;
    long long m_mtime = -1;
    std::map<std::string, std::string> m_values;
};

// Sets `key = value` in a Cupertino flat conf file (what Settings writes), keeping the other lines.
bool writeCupertino(const std::string &file, const std::string &key, const std::string &value);

} // namespace cutefish::shell::nexiloop

#endif
