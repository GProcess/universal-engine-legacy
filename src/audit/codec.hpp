#pragma once

#include "event.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace universal::audit {

inline constexpr std::size_t record_bytes = 4096;
inline constexpr std::size_t codec_bytes = 256 * 1024;

// One workspace per serialized writer. Returned views expire at the next encode.
class Codec {
  public:
    static constexpr std::size_t pool_bytes = 128 * 1024;
    explicit Codec(std::size_t capacity = pool_bytes) noexcept;
    Codec(const Codec&) = delete;
    Codec& operator=(const Codec&) = delete;

    [[nodiscard]] std::string_view encode(Event event) noexcept;
    [[nodiscard]] std::optional<Event> decode(std::string_view line) noexcept;
    [[nodiscard]] bool valid_shape(std::string_view line) noexcept;

  private:
    alignas(std::max_align_t) std::array<std::byte, pool_bytes> pool_;
    std::array<char, record_bytes> output_;
    std::size_t capacity_;
    bool read(std::string_view line, Event* event) noexcept;
};

// Include the recovery line buffer. The remaining allowance covers stack and alignment.
static_assert(sizeof(Codec) + record_bytes + 64 * 1024 <= codec_bytes);
} // namespace universal::audit
