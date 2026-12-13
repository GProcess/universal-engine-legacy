#pragma once

#include "journal.hpp"

#include <sys/stat.h>

namespace universal::audit {

// The trusted host supplies an open private directory, never a client pathname.
class LinuxStore final : public Store {
  public:
    explicit LinuxStore(int directory) noexcept;
    LinuxStore(const LinuxStore&) = delete;
    LinuxStore& operator=(const LinuxStore&) = delete;
    ~LinuxStore() override;
    std::expected<Inventory, Error> recover(Codec&, const Token&) noexcept override;
    bool append_and_sync(std::string_view line, Id utc) noexcept override;
    std::expected<Inventory, Error> rotate(bool retire) noexcept override;

  private:
    struct Segment {
        Id id{};
        struct stat info{};
        std::optional<Id> oldest{};
    };
    int directory_;
    int active_ = -1;
    std::array<Segment, segment_count> segments_{};
    std::size_t count_{};
    bool ready_{};
    Id latest_{};
    Inventory inventory() const noexcept;
    struct stat root_{};
    bool stable_directory() const noexcept;
    std::expected<void, Error> create(Id id) noexcept;
    bool unchanged(const Segment&) const noexcept;
};
} // namespace universal::audit
