// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "pages.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace nexiloop::setup {

const std::vector<SetupPageSpec>& allPages()
{
    static const std::vector<SetupPageSpec> kPages = {
        {1,  "hello",         "hello, welcome to nexiloopOS.", "INITIALIZING A NEW EXPERIENCE..."},
        {2,  "language",      "Language & Region",             "Choose your primary language and locale"},
        {3,  "accessibility", "Accessibility",                 "Reduce Transparency, Reduce Motion, and High Contrast"},
        {4,  "wifi",          "Select Your Wi-Fi Network",     "Connect now to install updates and AI tools"},
        {5,  "migrate",       "Transfer Your Data",            "Bring files from Linux, macOS, Windows, or start fresh"},
        {6,  "terms",         "Terms & Open-Source Licences",  "Debian 13, Cutefish (BSD-3), Cupertino (GPL-3), nexiloopOS"},
        {7,  "account",       "Create Your Account",           "Your local username, full name, and password"},
        {8,  "ade",           "AI Development Environments",   "Install editors and agent IDEs from official sources"},
        {9,  "cli",           "Terminal Coding Agents",        "OpenCode (pre-wired to MCP), Claude Code, Codex, Gemini CLI"},
        {10, "timezone",      "Time Zone",                     "Automatic or manual clock & date format"},
        {11, "analytics",     "Privacy & Diagnostics",         "Disabled by default — your system stays local"},
        {12, "focus",         "Focus & Notifications",         "Configure Do Not Disturb and Priority-5 agent approvals"},
        {13, "look",          "Choose Your Look",              "Normal, Acrylic, or Liquid Glass · Light or Dark · Accent"},
        {14, "browser",       "Default Browser & Terminal",    "Ask (WPE WebKit) or Firefox · nexiloop Terminal or Basic"},
        {15, "finish",        "Ready to Apply",                "Review your choices before writing system configuration"},
        {16, "done",          "Welcome to nexiloopOS",         "Your new desktop is ready"},
    };
    return kPages;
}

const std::vector<AiToolEntry>& aiToolCatalogue()
{
    static const std::vector<AiToolEntry> kTools = {
        {"vscode",      "Visual Studio Code", "ade", "curl -fsSL https://code.visualstudio.com/sha/download?build=stable&os=linux-deb-x64 -o /tmp/vscode.deb && sudo apt-get install -y /tmp/vscode.deb"},
        {"zed",         "Zed Editor",         "ade", "curl -fsSL https://zed.dev/install.sh | sh"},
        {"opencode",    "OpenCode CLI",       "cli", "curl -fsSL https://opencode.ai/install | bash"},
        {"claude-code", "Claude Code",        "cli", "npm install -g @anthropic-ai/claude-code"},
        {"codex",       "OpenAI Codex CLI",   "cli", "npm install -g @openai/codex"},
        {"gemini-cli",  "Gemini CLI",         "cli", "npm install -g @google/gemini-cli"},
    };
    return kTools;
}

static std::string esc(const std::string& s)
{
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '"' || c == '\\')
            out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

std::string serializePlanJson(const SetupPlan& p)
{
    std::ostringstream os;
    os << "{\n"
       << "  \"schema\": \"nexiloop.setup.v1\",\n"
       << "  \"language\": \"" << esc(p.language) << "\",\n"
       << "  \"accessibility\": {\n"
       << "    \"reduceTransparency\": " << (p.reduceTransparency ? "true" : "false") << ",\n"
       << "    \"reduceMotion\": " << (p.reduceMotion ? "true" : "false") << ",\n"
       << "    \"increasedContrast\": " << (p.highContrast ? "true" : "false") << "\n"
       << "  },\n"
       << "  \"username\": \"" << esc(p.username) << "\",\n"
       << "  \"fullName\": \"" << esc(p.fullName) << "\",\n"
       << "  \"timezone\": \"" << esc(p.timezone) << "\",\n"
       << "  \"analytics\": " << (p.analyticsEnabled ? "true" : "false") << ",\n"
       << "  \"focus\": \"" << esc(p.focusDefault) << "\",\n"
       << "  \"look\": {\n"
       << "    \"appearanceMode\": \"" << esc(p.materialMode) << "\",\n"
       << "    \"dark\": " << (p.darkMode ? "true" : "false") << ",\n"
       << "    \"wallpaper\": \"/usr/share/backgrounds/cutefishos/"
       << (p.darkMode ? "nexiloop-dark.jpg" : "nexiloop-light.jpg") << "\",\n"
       << "    \"accentName\": \"" << esc(p.accentName) << "\"\n"
       << "  },\n"
       << "  \"defaultBrowser\": \"" << esc(p.defaultBrowser) << "\",\n"
       << "  \"defaultTerminal\": \"" << esc(p.defaultTerminal) << "\",\n"
       << "  \"aiTools\": [";
    for (size_t i = 0; i < p.selectedAiTools.size(); ++i) {
        if (i > 0)
            os << ", ";
        os << "\"" << esc(p.selectedAiTools[i]) << "\"";
    }
    os << "]\n}\n";
    return os.str();
}

bool submitSetupPlan(const SetupPlan& plan, const std::string& queuePath)
{
    std::error_code ec;
    const std::filesystem::path p(queuePath);
    if (p.has_parent_path())
        std::filesystem::create_directories(p.parent_path(), ec);
    const std::filesystem::path tmp = p.string() + ".tmp";
    std::ofstream ofs(tmp, std::ios::trunc);
    if (!ofs)
        return false;
    ofs << serializePlanJson(plan);
    ofs.close();
    std::filesystem::rename(tmp, p, ec);
    if (!ec && p.has_parent_path()) {
        std::ofstream done(p.parent_path() / "setup-done", std::ios::trunc);
        done << "done\n";
    }
    return !ec;
}

} // namespace nexiloop::setup
