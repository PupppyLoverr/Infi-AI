// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <string>
#include <vector>

namespace nexiloop::setup {

struct SetupPageSpec {
    int index;
    const char* id;
    const char* title;
    const char* subtitle;
};

struct AiToolEntry {
    const char* id;
    const char* name;
    const char* category; // "ade" | "cli"
    const char* officialInstallCmd;
};

struct SetupPlan {
    std::string language = "en_AU.UTF-8";
    bool reduceTransparency = false;
    bool reduceMotion = false;
    bool highContrast = false;
    std::string wifiSsid;
    std::string username = "nexiloop";
    std::string fullName = "nexiloop User";
    std::string timezone = "Australia/Melbourne";
    bool analyticsEnabled = false;
    std::string focusDefault = "off";
    std::string materialMode = "glass";
    std::string accentName = "blue";
    bool darkMode = true;
    std::string defaultBrowser = "nexiloop-ask";
    std::string defaultTerminal = "solyra-term";
    std::vector<std::string> selectedAiTools = {"opencode"};
};

// All 16 Setup Assistant pages matching §6.1 (34a-34c parity gate).
const std::vector<SetupPageSpec>& allPages();

// Official-source AI Dev Environments (Page 8) & Terminal Agents (Page 9).
const std::vector<AiToolEntry>& aiToolCatalogue();

// Serialize SetupPlan JSON for the existing privileged `solyra-setup-apply` root helper.
std::string serializePlanJson(const SetupPlan& plan);

// Write plan file and clear /etc/nexiloop-first-boot marker via solyra-setup-apply queue.
bool submitSetupPlan(const SetupPlan& plan, const std::string& queuePath);

} // namespace nexiloop::setup
