#include "system_info.hpp"

#include <chrono>
#include <iostream>
#include <sstream>
#include <string_view>

namespace {

using namespace universal;
using namespace std::chrono_literals;

struct Fixture final : SystemProvider {
    Result<OsInfo> os = OsInfo{"linux", "Example", "x86-64", "42"};
    Result<CpuInfo> cpu = CpuInfo{8, "Example CPU", 4};
    Result<MemoryInfo> memory =
        MemoryInfo{8589934592, 0, MemoryAvailabilityMethod::immediately_reusable};
    Result<std::chrono::milliseconds> uptime = 0ms;
    Result<std::string> hostname = "host";

    Result<OsInfo> read_os() override {
        return os;
    }
    Result<CpuInfo> read_cpu() override {
        return cpu;
    }
    Result<MemoryInfo> read_memory() override {
        return memory;
    }
    Result<std::chrono::milliseconds> read_uptime() override {
        return uptime;
    }
    Result<std::string> read_hostname() override {
        return hostname;
    }
};

bool matches(Fixture& fixture, int code, std::string_view output, std::string_view error = {}) {
    std::ostringstream out;
    std::ostringstream err;
    const int result = cli::print_system_info(fixture.read_info(), out, err);
    if (result != code || out.str() != output || err.str() != error) {
        std::cerr << "Unexpected CLI output or exit code for fixture expecting " << code << '\n';
        return false;
    }
    return true;
}

} // namespace

int main() {
    Fixture fixture;
    constexpr auto measurements = "Total physical memory: 8589934592 bytes\n"
                                  "Available physical memory: 0 bytes (immediately reusable)\n"
                                  "Uptime: 0 ms\nHostname: host\nStatus: complete\n";
    if (!matches(fixture, 0,
                 std::string{
                     "Operating system: Example\nOS version: 42\nNative architecture: x86-64\n"
                     "CPU model: Example CPU\nOnline logical processors: 8\nPhysical cores: 4\n"} +
                     measurements)) {
        return 1;
    }

    fixture.os->version.reset();
    fixture.cpu->model.reset();
    fixture.cpu->physical_cores.reset();
    if (!matches(fixture, 0,
                 std::string{"Operating system: Example\nOS version: not reported\n"
                             "Native architecture: x86-64\nCPU model: not reported\n"
                             "Online logical processors: 8\nPhysical cores: not reported\n"} +
                     measurements)) {
        return 1;
    }

    Error denied{ErrorCode::permission_denied, NativeError{NativeErrorDomain::win32, 12345}};
    if (!denied.try_set_message("private") || !denied.try_set_operation("internal")) {
        return 1;
    }
    const auto failure = std::unexpected(denied);
    fixture.os = failure;
    fixture.cpu = failure;
    fixture.memory = failure;
    fixture.uptime = failure;
    fixture.hostname = "host\x1b[2J\r\n\x7f\xc2\x9b\xe2\x80\xae\\";
    if (!matches(fixture, 3,
                 "Operating system: unavailable\nCPU: unavailable\nPhysical memory: unavailable\n"
                 "Uptime: unavailable\nHostname: host\\x1B[2J\\x0D\\x0A\\x7F\\xC2\\x9B"
                 "\\xE2\\x80\\xAE\\x5C\nStatus: partial\n")) {
        return 1;
    }
    fixture.hostname = failure;
    fixture.uptime = 12ms;
    if (!matches(fixture, 3,
                 "Operating system: unavailable\nCPU: unavailable\nPhysical memory: unavailable\n"
                 "Uptime: 12 ms\nHostname: unavailable\nStatus: partial\n")) {
        return 1;
    }
    fixture.uptime = failure;
    return matches(fixture, 1, "", "Local system information failed (permission_denied).\n") ? 0
                                                                                             : 1;
}
