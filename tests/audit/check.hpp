#pragma once
#include "audit/journal.hpp"

#include <cstdio>
#include <cstdlib>
#include <semaphore>
#include <source_location>
#include <string>
#include <thread>
#include <vector>

namespace audit_test {
using namespace universal::audit;
using namespace std::chrono_literals;

inline void check(bool valid, std::source_location where = std::source_location::current()) {
    if (!valid) {
        std::fprintf(stderr, "%s(%u) audit check failed\n", where.file_name(), where.line());
        std::abort();
    }
}

inline constexpr Token instance = [] {
    Token t{};
    t.fill('a');
    return t;
}();
inline constexpr Binding binding{7, 1, 1, Operation::logging, 2, 3, 4};
inline Clock::time_point tick{};
inline std::optional<Id> wall = 1000000;
inline TimeSource time_source{&tick, &wall};

struct Sink final : Store {
    std::size_t used{}, writes{}, fail_at{};
    std::binary_semaphore entered{0}, resume{0};
    bool block{};
    std::array<std::array<char, record_bytes>, 4> saved{};
    std::expected<Inventory, Error> recover(Codec&, const Token&) noexcept override {
        return Inventory{used, 1, 1, {}, 0};
    }
    bool append_and_sync(std::string_view line, Id) noexcept override {
        if (block) {
            entered.release();
            resume.acquire();
        }
        check(!line.empty() && line.back() == '\n');
        if (++writes == fail_at)
            return false;
        if (writes <= saved.size())
            std::copy(line.begin(), line.end(), saved[writes - 1].begin());
        return true;
    }
    std::expected<Inventory, Error> rotate(bool) noexcept override {
        return std::unexpected(Error::saturated);
    }
};
} // namespace audit_test
