#include "control.h"

#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

#include "config.h"

namespace hifi {
namespace {
bool makeAddress(const std::string& path, sockaddr_un* addr)
{
    if (path.empty() || path.size() >= sizeof addr->sun_path)
        return false;
    std::memset(addr, 0, sizeof *addr);
    addr->sun_family = AF_UNIX;
    std::memcpy(addr->sun_path, path.c_str(), path.size());
    return true;
}

bool writeAll(int fd, const std::string& data)
{
    size_t done = 0;
    while (done < data.size()) {
        const ssize_t n = ::send(fd, data.data() + done, data.size() - done, MSG_NOSIGNAL);
        if (n < 0 && (errno == EINTR))
            continue;
        if (n < 0 && errno == EAGAIN) {
            pollfd p {fd, POLLOUT, 0};
            if (poll(&p, 1, 2000) <= 0)
                return false;
            continue;
        }
        if (n <= 0)
            return false;
        done += size_t(n);
    }
    return true;
}
} // namespace

std::string controlSocketPath()
{
    return runtimeDir() + "/hifi-control.sock";
}

int listenControl(const std::string& path)
{
    sockaddr_un addr {};
    if (!makeAddress(path, &addr))
        return -1;
    // A socket left by a Hi-Fi that crashed answers no one: it is replaced.
    const int probe = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (probe >= 0) {
        const bool alive = ::connect(probe, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0;
        ::close(probe);
        if (alive)
            return -1;
    }
    ::unlink(path.c_str());
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0)
        return -1;
    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 || ::listen(fd, 16) != 0) {
        ::close(fd);
        return -1;
    }
    ::chmod(path.c_str(), 0600);
    return fd;
}

int acceptControl(int listenFd)
{
    return ::accept4(listenFd, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
}

bool readControlLine(int fd, std::string* buffer, std::string* line, bool* closed)
{
    char chunk[4096];
    for (;;) {
        const ssize_t n = ::recv(fd, chunk, sizeof chunk, 0);
        if (n > 0) {
            buffer->append(chunk, size_t(n));
            if (buffer->size() > (4u << 20)) {  // no request is this long
                *closed = true;
                return false;
            }
            continue;
        }
        if (n == 0)
            *closed = true;
        else if (errno == EINTR)
            continue;
        else if (errno != EAGAIN && errno != EWOULDBLOCK)
            *closed = true;
        break;
    }
    const size_t nl = buffer->find('\n');
    if (nl == std::string::npos)
        return false;
    *line = buffer->substr(0, nl);
    buffer->erase(0, nl + 1);
    return true;
}

void replyControl(int fd, const std::string& json)
{
    writeAll(fd, json + "\n");
}

std::string controlRequest(const std::string& json, int timeoutMs, const std::string& path)
{
    sockaddr_un addr {};
    if (!makeAddress(path, &addr))
        return {};
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return {};
    std::string reply;
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0 && writeAll(fd, json + "\n")) {
        char chunk[8192];
        for (;;) {
            pollfd p {fd, POLLIN, 0};
            if (poll(&p, 1, timeoutMs) <= 0)
                break;
            const ssize_t n = ::recv(fd, chunk, sizeof chunk, 0);
            if (n <= 0)
                break;
            reply.append(chunk, size_t(n));
            if (reply.find('\n') != std::string::npos)
                break;
        }
    }
    ::close(fd);
    const size_t nl = reply.find('\n');
    return nl == std::string::npos ? std::string() : reply.substr(0, nl);
}

} // namespace hifi
