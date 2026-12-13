#include "foreground.hpp"

#include <cstdint>
#include <exception>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#endif

namespace universal::cli {
namespace {
#ifdef _WIN32
// Process lifetime prevents closing the event under an arriving console callback.
HANDLE event{};
BOOL WINAPI notify(DWORD type) {
    if (type != CTRL_C_EVENT && type != CTRL_BREAK_EVENT)
        return FALSE;
    return SetEvent(event);
}

bool wait() noexcept {
    return WaitForSingleObject(event, INFINITE) == WAIT_OBJECT_0;
}
#else
volatile std::sig_atomic_t event = -1;

void notify(int) noexcept {
    const int saved = errno;
    const std::uint64_t one = 1;
    while (::write(event, &one, sizeof(one)) < 0 && errno == EINTR) {
    }
    errno = saved;
}

bool wait() noexcept {
    pollfd input{event, POLLIN, 0};
    int result;
    do {
        result = ::poll(&input, 1, -1);
    } while (result < 0 && errno == EINTR);
    return result == 1 && (input.revents & POLLIN);
}
#endif
} // namespace

bool install_controls() noexcept {
#ifdef _WIN32
    if (event)
        return false;
    event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    return event && SetConsoleCtrlHandler(nullptr, FALSE) && SetConsoleCtrlHandler(notify, TRUE);
#else
    if (event != -1)
        return false;
    event = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    struct sigaction action {};
    action.sa_handler = notify;
    action.sa_flags = SA_RESTART;
    sigset_t mask;
    return event >= 0 && sigemptyset(&action.sa_mask) == 0 &&
           sigaction(SIGINT, &action, nullptr) == 0 && sigaction(SIGTERM, &action, nullptr) == 0 &&
           sigemptyset(&mask) == 0 && sigaddset(&mask, SIGINT) == 0 &&
           sigaddset(&mask, SIGTERM) == 0 && pthread_sigmask(SIG_UNBLOCK, &mask, nullptr) == 0;
#endif
}

void wake_receiver() noexcept {
#ifdef _WIN32
    if (!SetEvent(event))
        std::terminate();
#else
    notify(0);
#endif
}

bool receive_stop(Runtime& runtime) noexcept {
    const bool received = wait();
    (void)runtime.request_stop();
    return received;
}
} // namespace universal::cli
