#include <universal/ipc.hpp>

#include <cstdio>
#include <thread>

using namespace std::chrono_literals;
using namespace universal::ipc;

int main(int argc, char** argv) {
    if (argc != 3)
        return 2;
    std::string_view mode = argv[1];
    auto end = std::chrono::steady_clock::now() + (mode == "short" ? 350ms : 5s);
    if (mode == "client") {
        auto result = hello(argv[2], end);
        if (!result)
            return 10 + static_cast<int>(result.error());
        std::printf("%u\n", *result);
        return 0;
    }
    std::stop_source source;
    std::jthread cancel;
    if (mode == "cancel")
        cancel = std::jthread([&] {
            std::this_thread::sleep_for(150ms);
            source.request_stop();
        });
    auto result = serve(argv[2], end, source.get_token(), []() noexcept {
        std::puts("ready");
        std::fflush(stdout);
    });
    return result ? 0 : 10 + static_cast<int>(result.error());
}
