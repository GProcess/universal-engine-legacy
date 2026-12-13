#include <universal/version.hpp>

#include "system_info.hpp"
#ifdef UNIVERSAL_FOREGROUND
#include "foreground.hpp"
#endif

#ifdef UNIVERSAL_HAS_SYSTEM_NATIVE
#include <universal/native_system_provider.hpp>
#endif

#ifdef UNIVERSAL_IPC
#include <universal/ipc.hpp>
#endif

#include <iostream>
#include <string_view>

namespace {

universal::Result<universal::SystemInfo> read_local_info() {
#ifdef UNIVERSAL_HAS_SYSTEM_NATIVE
    auto provider = universal::make_native_system_provider();
    if (!provider) {
        return std::unexpected(provider.error());
    }
    return (*provider)->read_info();
#else
    return std::unexpected(universal::Error{universal::ErrorCode::unsupported});
#endif
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc == 1 || (argc == 2 && std::string_view{argv[1]} == "--help")) {
        std::cout << "Usage: universal [--help | --version | local system info | daemon run --experimental ... | client hello --instance ID]\n";
        return 0;
    }
    if (argc == 2 && std::string_view{argv[1]} == "--version") {
        std::cout << "Universal Engine " << universal::version() << '\n';
        return 0;
    }
    if (argc == 5 && std::string_view(argv[1]) == "client" &&
        std::string_view(argv[2]) == "hello" && std::string_view(argv[3]) == "--instance") {
#ifdef UNIVERSAL_IPC
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        auto result = universal::ipc::hello(argv[4], deadline);
        if (result) {
            std::cout << *result << '\n';
            return 0;
        }
        std::cerr << "Local hello failed. Check the instance and process profile.\n";
#else
        std::cerr << "Local IPC unavailable in this build.\n";
#endif
        return 1;
    }
    if (argc >= 3 && std::string_view(argv[1]) == "daemon" &&
        std::string_view(argv[2]) == "run") {
#ifdef UNIVERSAL_FOREGROUND
        return universal::cli::daemon(argc, argv);
#else
        std::cerr << "Foreground host unavailable in this build.\n";
        return 1;
#endif
    }
    if (argc == 4 && std::string_view{argv[1]} == "local" &&
        std::string_view{argv[2]} == "system" && std::string_view{argv[3]} == "info") {
        try {
            return universal::cli::print_system_info(read_local_info(), std::cout, std::cerr);
        } catch (...) {
            std::cerr << "Local system information failed.\n";
            return 1;
        }
    }
    std::cerr << "Invalid arguments. Use --help.\n";
    return 2;
}
