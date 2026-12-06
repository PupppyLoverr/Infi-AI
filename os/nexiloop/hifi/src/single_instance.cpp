// nexiloop Ask: single instance (see single_instance.h).

#include "single_instance.h"

#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace hifi {

namespace {
std::string escape(const std::string& s)
{
    std::string out;
    for (char c : s) {
        if (c == '\\')
            out += "\\\\";
        else if (c == '\n')
            out += "\\n";
        else if (c == '\t')
            out += "\\t";
        else
            out += c;
    }
    return out;
}

std::string unescape(const std::string& s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            const char n = s[++i];
            out += n == 'n' ? '\n' : n == 't' ? '\t' : n;
        } else {
            out += s[i];
        }
    }
    return out;
}

bool makeAddress(const std::string& path, sockaddr_un* addr)
{
    if (path.empty() || path.size() >= sizeof addr->sun_path)
        return false;
    std::memset(addr, 0, sizeof *addr);
    addr->sun_family = AF_UNIX;
    std::memcpy(addr->sun_path, path.c_str(), path.size());
    return true;
}
} // namespace

std::string encodeHandoff(const Handoff& h)
{
    std::string out = "nexiloop-ask 1\n";
    if (!h.token.empty())
        out += "token\t" + escape(h.token) + "\n";
    for (const std::string& a : h.addresses)
        out += "open\t" + escape(a) + "\n";
    if (!h.question.empty())
        out += "ask\t" + escape(h.question) + "\n";
    if (h.newWindowOnly)
        out += "new\t\n";
    return out;
}

Handoff decodeHandoff(const std::string& text)
{
    Handoff h;
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line) || line != "nexiloop-ask 1")
        return h;
    while (std::getline(in, line)) {
        const size_t tab = line.find('\t');
        if (tab == std::string::npos)
            continue;
        const std::string key = line.substr(0, tab), value = unescape(line.substr(tab + 1));
        if (key == "token")
            h.token = value;
        else if (key == "open" && !value.empty())
            h.addresses.push_back(value);
        else if (key == "ask")
            h.question = value;
        else if (key == "new")
            h.newWindowOnly = true;
    }
    return h;
}

std::string socketPath()
{
    const char* run = getenv("XDG_RUNTIME_DIR");
    if (!run || !*run)
        return {};
    const char* display = getenv("WAYLAND_DISPLAY");
    // One Ask per display: the Agent Desktop's would be another.
    return std::string(run) + "/nexiloop-ask-" + (display && *display ? display : "wayland-0") + ".sock";
}

bool sendToRunning(const Handoff& handoff, const std::string& path)
{
    sockaddr_un addr;
    if (!makeAddress(path, &addr))
        return false;
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return false;
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
        ::close(fd);
        return false;
    }
    const std::string text = encodeHandoff(handoff);
    size_t sent = 0;
    while (sent < text.size()) {
        const ssize_t n = ::write(fd, text.data() + sent, text.size() - sent);
        if (n <= 0) {
            ::close(fd);
            return false;
        }
        sent += size_t(n);
    }
    ::shutdown(fd, SHUT_WR);
    // The running Ask answers "ok" once it has taken the handoff, so a hung one is not trusted.
    pollfd p {fd, POLLIN, 0};
    char reply[8] = {};
    const bool ok = ::poll(&p, 1, 3000) == 1 && ::read(fd, reply, sizeof reply - 1) >= 2 && std::strncmp(reply, "ok", 2) == 0;
    ::close(fd);
    return ok;
}

int listenForHandoffs(const std::string& path)
{
    sockaddr_un addr;
    if (!makeAddress(path, &addr))
        return -1;
    ::unlink(path.c_str());  // a stale socket: sendToRunning() found no one behind it
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0)
        return -1;
    const mode_t old = ::umask(077);
    const bool bound = ::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0;
    ::umask(old);
    if (!bound || ::listen(fd, 8) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

bool acceptHandoff(int listenFd, Handoff* out)
{
    const int fd = ::accept4(listenFd, nullptr, nullptr, SOCK_CLOEXEC);
    if (fd < 0)
        return false;
    // Only this user's processes may hand over: the socket is 0600 and the peer is checked.
    ucred cred {};
    socklen_t len = sizeof cred;
    if (::getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &cred, &len) != 0 || cred.uid != ::getuid()) {
        ::close(fd);
        return false;
    }
    std::string text;
    char buffer[4096];
    for (;;) {
        pollfd p {fd, POLLIN, 0};
        if (::poll(&p, 1, 1000) != 1)
            break;
        const ssize_t n = ::read(fd, buffer, sizeof buffer);
        if (n <= 0)
            break;
        text.append(buffer, size_t(n));
        if (text.size() > 1 << 20)
            break;
    }
    *out = decodeHandoff(text);
    const bool valid = text.rfind("nexiloop-ask 1\n", 0) == 0;
    if (valid)
        (void)!::write(fd, "ok", 2);
    ::close(fd);
    return valid;
}

} // namespace hifi
