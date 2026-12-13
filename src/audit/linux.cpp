#include "linux.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <span>
#include <sys/file.h>
#include <sys/vfs.h>
#include <unistd.h>

namespace universal::audit {
namespace {
struct File {
    int fd;
    explicit File(int value) : fd(value) {
    }
    File(const File&) = delete;
    ~File() {
        if (fd >= 0) {
            ::close(fd);
        }
    }
};

bool private_mode(const struct stat& info, bool directory) {
    return info.st_uid == geteuid() && (info.st_mode & 07777) == (directory ? 0700 : 0600) &&
           (directory ? S_ISDIR(info.st_mode) : S_ISREG(info.st_mode) && info.st_nlink == 1);
}

bool ext4(int fd) {
    // ext2 and ext3 share the magic. Also match the kernel mount ID and type.
    struct statfs fs{};
    struct statx info{};
    if (fstatfs(fd, &fs) || fs.f_type != 0xef53 ||
        statx(fd, "", AT_EMPTY_PATH, STATX_MNT_ID, &info) || !(info.stx_mask & STATX_MNT_ID)) {
        return false;
    }
    auto* mounts = std::fopen("/proc/self/mountinfo", "re");
    if (!mounts) {
        return false;
    }
    char line[4096];
    bool found = false;
    for (unsigned i = 0; i < 1024 && std::fgets(line, sizeof line, mounts); ++i) {
        if (!std::strchr(line, '\n')) {
            break;
        }
        Id id{};
        auto parsed = std::from_chars(line, line + std::strlen(line), id);
        if (parsed.ec == std::errc{} && *parsed.ptr == ' ' && id == info.stx_mnt_id) {
            found = std::strstr(line, " - ext4 ") != nullptr;
            break;
        }
    }
    std::fclose(mounts);
    return found;
}

auto filename(Id id) {
    std::array<char, 27> name{};
    auto end = std::to_chars(name.data(), name.data() + 20, id).ptr;
    std::memcpy(end, ".jsonl", 7);
    return name;
}

// No proof or business result is reconstructed. All phases of a live attempt
// must stay in the same segment, since rotation cannot pass a pin.
struct Recovery {
    struct Pending {
        Id attempt{};
        bool committed{};
    };
    Token instance, run{};
    Id sequence{}, last_attempt{}, latest{}, mono{}, removed{};
    std::array<Pending, 64> pending{};
    bool unresolved() const {
        return std::ranges::any_of(pending, [](auto p) { return p.attempt != 0; });
    }
    std::expected<void, Error> accept(const Event& e) {
        if (e.instance != instance || e.utc_us < latest)
            return std::unexpected(Error::corrupt);
        if (e.run != run) {
            if (unresolved())
                return std::unexpected(Error::unresolved);
            sequence = mono = last_attempt = 0;
            run = e.run;
        }
        if (e.seq <= sequence || e.mono_us < mono)
            return std::unexpected(Error::corrupt);
        sequence = e.seq;
        latest = e.utc_us;
        mono = e.mono_us;
        if (auto* receipt = std::get_if<RetentionApplied>(&e.payload)) {
            if (removed && (removed == UINT64_MAX || receipt->first != removed + 1))
                return std::unexpected(Error::corrupt);
            removed = receipt->last;
        }
        if (auto* intent = std::get_if<Intent>(&e.payload)) {
            auto slot = std::ranges::find(pending, 0, &Pending::attempt);
            if (slot == pending.end() || intent->attempt <= last_attempt)
                return std::unexpected(Error::corrupt);
            slot->attempt = last_attempt = intent->attempt;
        }
        const auto* commit = std::get_if<Committed>(&e.payload);
        const auto* complete = std::get_if<Completed>(&e.payload);
        const auto* abort = std::get_if<Aborted>(&e.payload);
        if (commit || complete || abort) {
            auto id = commit ? commit->attempt : complete ? complete->attempt : abort->attempt;
            auto slot = std::ranges::find(pending, id, &Pending::attempt);
            if (slot == pending.end() || slot->committed != (complete != nullptr))
                return std::unexpected(Error::corrupt);
            if (commit)
                slot->committed = true;
            else
                *slot = {};
        }
        return {};
    }
};

std::expected<void, Error> scan(int fd, off_t size, bool last, Codec& codec, Recovery& history,
                                std::optional<Id>& oldest) {
    std::array<char, record_bytes> line;
    std::size_t used{};
    while (size > 0) {
        const auto limit = std::min(line.size() - used, static_cast<std::size_t>(size));
        const auto got = read(fd, line.data() + used, limit);
        if (got <= 0) {
            return std::unexpected(Error::io);
        }
        size -= got;
        used += static_cast<std::size_t>(got);
        std::string_view rest(line.data(), used);
        while (rest.contains('\n')) {
            const auto length = rest.find('\n') + 1;
            auto event = codec.decode(rest.substr(0, length));
            if (!event) {
                return std::unexpected(Error::corrupt);
            }
            if (auto result = history.accept(*event); !result)
                return result;
            if (!oldest)
                oldest = event->utc_us;
            rest.remove_prefix(length);
        }
        used = rest.size();
        if (used == line.size()) {
            return std::unexpected(Error::corrupt);
        }
        std::memmove(line.data(), rest.data(), used);
    }
    if (used) {
        // Only a strict prefix of our canonical envelope opener is certainly incomplete.
        constexpr std::string_view opener = "{\"v\":1,";
        auto tail = std::string_view(line.data(), used);
        return std::unexpected(last && opener.starts_with(tail) ? Error::incomplete
                                                                : Error::corrupt);
    }
    return {};
}
} // namespace

LinuxStore::LinuxStore(int directory) noexcept
    : directory_(directory < 0
                     ? -1
                     : openat(directory, ".", O_DIRECTORY | O_CLOEXEC | O_RDONLY | O_NOFOLLOW)) {
}

LinuxStore::~LinuxStore() {
    if (active_ >= 0) {
        ::close(active_);
    }
    if (directory_ >= 0) {
        ::close(directory_);
    }
}

bool LinuxStore::stable_directory() const noexcept {
    struct stat current{};
    return fstat(directory_, &current) == 0 && private_mode(current, true) &&
           current.st_ctim.tv_sec == root_.st_ctim.tv_sec &&
           current.st_ctim.tv_nsec == root_.st_ctim.tv_nsec;
}

bool LinuxStore::unchanged(const Segment& segment) const noexcept {
    struct stat current{};
    const auto& prior = segment.info;
    return fstatat(directory_, filename(segment.id).data(), &current, AT_SYMLINK_NOFOLLOW) == 0 &&
           private_mode(current, false) && current.st_dev == prior.st_dev &&
           current.st_ino == prior.st_ino && current.st_size == prior.st_size &&
           current.st_ctim.tv_sec == prior.st_ctim.tv_sec &&
           current.st_ctim.tv_nsec == prior.st_ctim.tv_nsec;
}

Inventory LinuxStore::inventory() const noexcept {
    Inventory result{static_cast<std::size_t>(segments_[count_ - 1].info.st_size),
                     count_,
                     segments_[0].id,
                     {},
                     latest_};
    for (std::size_t i = 0; i < count_; ++i)
        if (segments_[i].oldest) {
            result.oldest = segments_[i].oldest;
            break;
        }
    return result;
}

std::expected<Inventory, Error> LinuxStore::recover(Codec& codec, const Token& instance) noexcept {
    Recovery history{instance};
    if (directory_ < 0 || fstat(directory_, &root_) || !private_mode(root_, true) ||
        !ext4(directory_) || flock(directory_, LOCK_EX | LOCK_NB)) {
        return std::unexpected(Error::unavailable);
    }
    // Keep the exclusive directory lock throughout a recovery probe.
    if (active_ >= 0) {
        ::close(active_);
        active_ = -1;
    }
    ready_ = false;
    count_ = 0;
    segments_ = {};
    File copy(openat(directory_, ".", O_DIRECTORY | O_RDONLY | O_CLOEXEC));
    auto* entries = fdopendir(copy.fd);
    if (!entries) {
        return std::unexpected(Error::io);
    }
    copy.fd = -1;
    bool valid = false;
    for (std::size_t i = 0; i < segment_count + 3; ++i) {
        errno = 0;
        auto* entry = readdir(entries);
        if (!entry) {
            valid = errno == 0;
            break;
        }
        std::string_view name(entry->d_name);
        if (name == "." || name == "..") {
            continue;
        }
        Id id{};
        auto parsed = std::from_chars(name.data(), name.data() + name.size(), id);
        if (count_ == segment_count || parsed.ec != std::errc{} || !id ||
            name != filename(id).data()) {
            break;
        }
        segments_[count_++].id = id;
    }
    closedir(entries);
    if (!valid || !stable_directory()) {
        return std::unexpected(Error::corrupt);
    }
    if (!count_) {
        auto result = create(1);
        if (!result) {
            return std::unexpected(result.error());
        }
    } else {
        std::ranges::sort(std::span(segments_).first(count_), {}, &Segment::id);
        for (std::size_t i = 0; i < count_; ++i) {
            auto& segment = segments_[i];
            const bool last = i + 1 == count_;
            if (i && segment.id != segments_[i - 1].id + 1) {
                return std::unexpected(Error::corrupt);
            }
            // Inspect without opening devices or FIFOs for I/O. Reopen this pinned inode
            // through procfs, then recheck its directory entry before accepting it.
            File path(
                openat(directory_, filename(segment.id).data(), O_PATH | O_NOFOLLOW | O_CLOEXEC));
            auto& info = segment.info;
            if (path.fd < 0 || fstat(path.fd, &info) || !private_mode(info, false) ||
                info.st_dev != root_.st_dev || info.st_size < 0 ||
                static_cast<std::size_t>(info.st_size) > segment_bytes) {
                return std::unexpected(Error::unavailable);
            }
            char pinned[32];
            std::snprintf(pinned, sizeof pinned, "/proc/self/fd/%d", path.fd);
            File file(open(pinned, O_NONBLOCK | O_CLOEXEC | O_RDWR | O_APPEND));
            struct stat opened{};
            if (file.fd < 0 || fstat(file.fd, &opened) || opened.st_ino != info.st_ino ||
                opened.st_dev != info.st_dev || flock(file.fd, LOCK_EX | LOCK_NB)) {
                return std::unexpected(Error::unavailable);
            }
            auto result = scan(file.fd, info.st_size, last, codec, history, segment.oldest);
            if (!result) {
                return std::unexpected(result.error());
            }
            if (history.unresolved())
                return std::unexpected(Error::unresolved);
            if (!unchanged(segment) || fsync(file.fd)) {
                return std::unexpected(Error::io);
            }
            if (last) {
                active_ = file.fd;
                file.fd = -1;
            }
        }
        if (fsync(directory_) || !stable_directory()) {
            return std::unexpected(Error::io);
        }
    }
    if (history.removed != segments_[0].id - 1)
        return std::unexpected(Error::interrupted);
    latest_ = history.latest;
    ready_ = true;
    return inventory();
}

std::expected<void, Error> LinuxStore::create(Id id) noexcept {
    File file(openat(directory_, filename(id).data(),
                     O_RDWR | O_APPEND | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600));
    Segment next{id, {}};
    if (file.fd < 0 || fstat(file.fd, &next.info) || !private_mode(next.info, false) ||
        flock(file.fd, LOCK_EX | LOCK_NB) || fsync(file.fd) || fsync(directory_) ||
        !unchanged(next) || fstat(directory_, &root_) || !private_mode(root_, true)) {
        return std::unexpected(Error::io);
    }
    if (active_ >= 0) {
        ::close(active_);
    }
    active_ = file.fd;
    file.fd = -1;
    segments_[count_++] = next;
    return {};
}

bool LinuxStore::append_and_sync(std::string_view line, Id utc) noexcept {
    if (!ready_ || line.empty() || line.size() > record_bytes || line.back() != '\n') {
        return false;
    }
    ready_ = false;
    auto& active = segments_[count_ - 1];
    const auto size = static_cast<std::size_t>(active.info.st_size) + line.size();
    if (size > segment_bytes || !stable_directory() || !unchanged(active)) {
        return false;
    }
    while (!line.empty()) {
        auto n = ::write(active_, line.data(), line.size());
        if (n <= 0) {
            return false;
        }
        line.remove_prefix(static_cast<std::size_t>(n));
    }
    ready_ = fsync(active_) == 0 && !fstat(active_, &active.info) &&
             static_cast<std::size_t>(active.info.st_size) == size && unchanged(active) &&
             stable_directory();
    if (ready_) {
        if (!active.oldest)
            active.oldest = utc;
        latest_ = utc;
    }
    return ready_;
}

std::expected<Inventory, Error> LinuxStore::rotate(bool retire) noexcept {
    if (!ready_ || !stable_directory() || !unchanged(segments_[count_ - 1])) {
        return std::unexpected(Error::unavailable);
    }
    const Id last = segments_[count_ - 1].id;
    if (!retire || count_ == 1) {
        if (last == UINT64_MAX || count_ == segment_count)
            return std::unexpected(Error::saturated);
        if (auto result = create(last + 1); !result) {
            ready_ = false;
            return std::unexpected(result.error());
        }
    }
    if (retire) {
        ready_ = false;
        const auto& oldest = segments_[0];
        if (!unchanged(oldest) || unlinkat(directory_, filename(oldest.id).data(), 0) ||
            fsync(directory_) || fstat(directory_, &root_) || !private_mode(root_, true))
            return std::unexpected(Error::io);
        std::move(segments_.begin() + 1, segments_.begin() + count_, segments_.begin());
        --count_;
        ready_ = true;
    }
    return inventory();
}
} // namespace universal::audit
