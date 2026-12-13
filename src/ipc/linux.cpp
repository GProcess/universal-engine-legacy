#include "internal.hpp"
#include "../native_profile.hpp"

#include <cerrno>
#include <cstring>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>

namespace universal::ipc::detail {
namespace {
struct Descriptor {
    int fd{-1};
    ~Descriptor() {
        if (fd >= 0)
            close(fd);
    }
};

struct Endpoint {
    std::string directory;
    std::string path;
    bool created{};
    bool bound{};

    ~Endpoint() {
        if (bound)
            unlink(path.c_str());
        if (created)
            rmdir(directory.c_str());
    }
};

Status wait_for(int fd, short events, const Session& session) {
    pollfd entry{fd, events, 0};
    while (true) {
        if (auto check = session.check(); !check)
            return check;
        int n = poll(&entry, 1, session.wait_ms());
        if (n > 0)
            return session.check();
        if (n < 0 && errno != EINTR)
            return std::unexpected(Error::transport);
    }
}

struct Socket final : Channel {
    const Session& session;
    int fd;

    Socket(const Session& s, int descriptor) : session(s), fd(descriptor) {}

    bool verified() override {
        ucred peer{};
        socklen_t length = sizeof(peer);
        if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &length) ||
            length != sizeof(peer) || peer.uid != getuid() || peer.gid != getgid() ||
            peer.pid <= 0)
            return false;
        // Pin the socket's actual peer across procfs inspection. Never reopen by PID alone.
        Descriptor pin;
        length = sizeof(pin.fd);
        if (getsockopt(fd, SOL_SOCKET, SO_PEERPIDFD, &pin.fd, &length) ||
            length != sizeof(pin.fd) || pin.fd < 0 ||
            !native_profile::ordinary(peer.uid, peer.pid))
            return false;
        pollfd alive{pin.fd, POLLIN, 0};
        return poll(&alive, 1, 0) == 0;
    }

    Status transfer(char* data, unsigned size, bool writing) override {
        while (size) {
            if (auto wait = wait_for(fd, writing ? POLLOUT : POLLIN, session); !wait)
                return wait;
            auto n = writing ? send(fd, data, size, MSG_NOSIGNAL) : recv(fd, data, size, 0);
            if (n < 0 && (errno == EINTR || errno == EAGAIN))
                continue;
            if (n <= 0)
                return std::unexpected(Error::transport);
            data += n;
            size -= static_cast<unsigned>(n);
        }
        return session.check();
    }
};

Status connected(int fd, const Session& session) {
    Socket channel(session, fd);
    if (!channel.verified())
        return std::unexpected(Error::denied);
    auto result = exchange(channel, session.server);
    if (!result || !session.server)
        return result;
    // Keep peer evidence live until the client has consumed the response.
    if (auto wait = wait_for(fd, POLLIN, session); !wait)
        return wait;
    char extra{};
    if (recv(fd, &extra, 1, 0) != 0)
        return std::unexpected(Error::protocol);
    return {};
}
} // namespace

Status run(const Session& session) {
    auto uid = getuid();
    if (!native_profile::ordinary(uid))
        return std::unexpected(Error::denied);
    auto dir = "/tmp/ue-" + std::to_string(uid) + "-" + std::string(session.instance);
    Endpoint endpoint{dir, dir + "/ipc"};
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    struct stat info {};
    if (endpoint.path.size() >= sizeof(address.sun_path) || lstat("/tmp", &info) ||
        !S_ISDIR(info.st_mode) || info.st_uid || !(info.st_mode & S_ISVTX))
        return std::unexpected(Error::denied);
    std::memcpy(address.sun_path, endpoint.path.c_str(), endpoint.path.size() + 1);
    if (session.server) {
        if (mkdir(dir.c_str(), 0700))
            return std::unexpected(Error::unavailable);
        endpoint.created = true;
    }
    if (lstat(dir.c_str(), &info) || !S_ISDIR(info.st_mode) ||
        info.st_uid != uid || (info.st_mode & 07777) != 0700)
        return std::unexpected(Error::denied);

    Descriptor local{socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0)};
    if (local.fd < 0)
        return std::unexpected(Error::unavailable);
    auto* addr = reinterpret_cast<sockaddr*>(&address);
    if (session.server) {
        if (bind(local.fd, addr, sizeof(address)))
            return std::unexpected(Error::unavailable);
        endpoint.bound = true;
        if (listen(local.fd, 1))
            return std::unexpected(Error::unavailable);
        if (session.ready)
            session.ready();
        for (;;) {
            if (auto wait = wait_for(local.fd, POLLIN, session); !wait)
                return wait;
            Descriptor accepted{accept4(local.fd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC)};
            if (accepted.fd < 0)
                return std::unexpected(Error::transport);
            if (!session.repeat)
                return connected(accepted.fd, session);
            Session peer = session;
            peer.deadline = Clock::now() + std::chrono::seconds(5);
            (void)connected(accepted.fd, peer);
        }
    } else {
        if (lstat(endpoint.path.c_str(), &info) || !S_ISSOCK(info.st_mode) || info.st_uid != uid)
            return std::unexpected(Error::denied);
        if (connect(local.fd, addr, sizeof(address)))
            return std::unexpected(Error::unavailable);
    }
    return connected(local.fd, session);
}
} // namespace universal::ipc::detail
