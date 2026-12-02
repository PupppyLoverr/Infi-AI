#include "agent.h"

#include <cstdlib>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

namespace ask {

std::string AgentCommand::display() const
{
    std::string out = program;
    for (const std::string& a : arguments)
        out += " " + a;
    return out;
}

std::vector<std::string> splitCommand(const std::string& text)
{
    std::vector<std::string> words;
    std::string word;
    bool inWord = false;
    char quote = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == quote)
                quote = 0;
            else if (c == '\\' && quote == '"' && i + 1 < text.size())
                word += text[++i];
            else
                word += c;
        } else if (c == '\'' || c == '"') {
            quote = c;
            inWord = true;
        } else if (c == '\\' && i + 1 < text.size()) {
            word += text[++i];
            inWord = true;
        } else if (c == ' ' || c == '\t') {
            if (inWord)
                words.push_back(word);
            word.clear();
            inWord = false;
        } else {
            word += c;
            inWord = true;
        }
    }
    if (inWord)
        words.push_back(word);
    return words;
}

static std::string trimmed(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    const size_t b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

static bool onPath(const std::string& name)
{
    const char* path = getenv("PATH");
    std::string dirs = path ? path : "/usr/local/bin:/usr/bin:/bin";
    size_t start = 0;
    while (start <= dirs.size()) {
        size_t end = dirs.find(':', start);
        if (end == std::string::npos)
            end = dirs.size();
        const std::string file = dirs.substr(start, end - start) + "/" + name;
        if (access(file.c_str(), X_OK) == 0)
            return true;
        start = end + 1;
    }
    return false;
}

AgentCommand configuredAgent()
{
    const char* config = getenv("XDG_CONFIG_HOME");
    const char* home = getenv("HOME");
    const std::string path = (config && *config ? std::string(config) : std::string(home ? home : "") + "/.config") +
                             "/nexiloop/ask.conf";
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos || trimmed(line.substr(0, eq)) != "agent")
            continue;
        std::vector<std::string> words = splitCommand(trimmed(line.substr(eq + 1)));
        if (words.empty())
            break;
        AgentCommand c {words.front(), {words.begin() + 1, words.end()}};
        return c;
    }
    const std::vector<std::vector<std::string>> known = {
        {"claude", "-p"}, {"codex", "exec", "-"}, {"opencode", "run"}, {"llm"}};
    for (const auto& k : known) {
        if (onPath(k.front()))
            return {k.front(), {k.begin() + 1, k.end()}};
    }
    return {};
}

std::string agentPrompt(const std::string& question, const std::string& title, const std::string& url,
                        const std::string& pageText, size_t maxChars)
{
    std::string text = pageText;
    if (text.size() > maxChars) {
        size_t cut = maxChars;
        while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80)
            --cut;  // not inside a UTF-8 sequence
        text = text.substr(0, cut) + "\n[…page text cut…]";
    }
    std::string out;
    out += "You are the assistant in nexiloop's Ask browser. Answer the user's question about the page "
           "they are looking at, briefly, in plain text. If the page does not say, say so.\n\n";
    out += "Page title: " + title + "\n";
    out += "Page address: " + url + "\n";
    out += "Page text:\n" + text + "\n\n";
    out += "Question: " + question + "\n";
    return out;
}

} // namespace ask
