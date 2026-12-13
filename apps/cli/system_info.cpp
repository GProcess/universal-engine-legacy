#include "system_info.hpp"

#include <ostream>
#include <string_view>

namespace universal::cli {
namespace {

// Keep each field on one line even on terminals with a different character encoding.
void write_text(std::ostream& out, std::string_view value) {
    constexpr char hex[] = "0123456789ABCDEF";
    for (unsigned char byte : value) {
        if (byte >= 0x20 && byte <= 0x7e && byte != '\\') {
            out.put(static_cast<char>(byte));
        } else {
            out << "\\x" << hex[byte >> 4] << hex[byte & 15];
        }
    }
    out << '\n';
}

void write_optional(std::ostream& out, const std::optional<std::string>& value) {
    if (value) {
        write_text(out, *value);
    } else {
        out << "not reported\n";
    }
}

} // namespace

int print_system_info(const Result<SystemInfo>& info, std::ostream& out, std::ostream& err) {
    if (!info) {
        err << "Local system information failed (" << error_code_name(info.error().code())
            << ").\n";
        return 1;
    }
    if (const auto& os = info->os()) {
        out << "Operating system: ";
        write_text(out, os->name);
        out << "OS version: ";
        write_optional(out, os->version);
        out << "Native architecture: ";
        write_text(out, os->native_architecture);
    } else {
        out << "Operating system: unavailable\n";
    }
    if (const auto& cpu = info->cpu()) {
        out << "CPU model: ";
        write_optional(out, cpu->model);
        out << "Online logical processors: " << cpu->online_logical_processors << '\n';
        out << "Physical cores: ";
        if (cpu->physical_cores) {
            out << *cpu->physical_cores << '\n';
        } else {
            out << "not reported\n";
        }
    } else {
        out << "CPU: unavailable\n";
    }
    if (const auto& memory = info->memory()) {
        out << "Total physical memory: " << memory->total_bytes << " bytes\n";
        out << "Available physical memory: " << memory->available_bytes << " bytes";
        out << (memory->availability_method == MemoryAvailabilityMethod::immediately_reusable
                    ? " (immediately reusable)\n"
                    : " (estimated without swapping)\n");
    } else {
        out << "Physical memory: unavailable\n";
    }
    if (const auto& uptime = info->uptime()) {
        out << "Uptime: " << uptime->count() << " ms\n";
    } else {
        out << "Uptime: unavailable\n";
    }
    out << "Hostname: ";
    if (const auto& hostname = info->hostname()) {
        write_text(out, *hostname);
    } else {
        out << "unavailable\n";
    }
    out << (info->complete() ? "Status: complete\n" : "Status: partial\n");
    if (!out.flush()) {
        err << "Could not write system information.\n";
        return 1;
    }
    return info->complete() ? 0 : 3;
}

} // namespace universal::cli
