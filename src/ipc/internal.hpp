#pragma once

#include <universal/ipc.hpp>
#include <string>

namespace universal::ipc::detail {
using Clock = std::chrono::steady_clock;
using Status = std::expected<void, Error>;

struct Session {
    std::string_view instance;
    Deadline deadline;
    std::stop_token stop;
    bool server;
    void (*ready)() noexcept;

    bool repeat{};

    Status check() const;
    int wait_ms() const;
};

// Borrowed for the duration of a synchronous exchange.
struct Channel {
    virtual Status transfer(char* data, unsigned size, bool writing) = 0;
    virtual bool verified() = 0;
protected:
    ~Channel() = default;
};

Status run(const Session& session);
Status exchange(Channel& channel, bool server);
} // namespace universal::ipc::detail
