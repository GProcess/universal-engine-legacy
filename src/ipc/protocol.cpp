#include "internal.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <yyjson.h>

namespace universal::ipc {
namespace detail {
using namespace std::chrono_literals;
constexpr unsigned limit = 65536;
constexpr auto request =
    R"({"jsonrpc":"2.0","id":"1","method":"engine.hello","params":{"version":1}})";

Status Session::check() const {
    if (stop.stop_requested())
        return std::unexpected(Error::cancelled);
    if (Clock::now() >= deadline)
        return std::unexpected(Error::timeout);
    return {};
}

int Session::wait_ms() const {
    return static_cast<int>(std::clamp(std::chrono::ceil<std::chrono::milliseconds>(
        deadline - Clock::now()), 0ms, 20ms).count());
}

bool identifier(std::string_view id) {
    return !id.empty() && id.size() <= 32 &&
           id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789") == id.npos;
}

std::string_view field(yyjson_val* object, const char* key) {
    auto* value = yyjson_obj_get(object, key);
    if (!yyjson_is_str(value))
        return {};
    return {yyjson_get_str(value), yyjson_get_len(value)};
}

// Exact cardinalities plus every required field exclude duplicates, including escaped keys.
std::string_view validate(yyjson_val* root, bool server) {
    auto id = field(root, "id");
    if (yyjson_obj_size(root) != (server ? 4u : 3u) || field(root, "jsonrpc") != "2.0" ||
        !identifier(id) || (server ? field(root, "method") != "engine.hello" : id != "1"))
        return {};
    auto* body = yyjson_obj_get(root, server ? "params" : "result");
    auto* version = yyjson_obj_get(body, "version");
    if (yyjson_obj_size(body) != 1 || !yyjson_is_raw(version) ||
        std::string_view(yyjson_get_raw(version), yyjson_get_len(version)) != "1")
        return {};
    return id;
}

Status send_frame(Channel& channel, std::string payload) {
    auto size = static_cast<unsigned>(payload.size());
    std::array<char, 4> header{0, 0, static_cast<char>(size >> 8), static_cast<char>(size)};
    if (!channel.verified())
        return std::unexpected(Error::denied);
    auto result = channel.transfer(header.data(), 4, true);
    if (!result)
        return result;
    return channel.transfer(payload.data(), size, true);
}

Status exchange(Channel& channel, bool server) {
    if (!server) {
        if (auto sent = send_frame(channel, request); !sent)
            return sent;
    }
    unsigned char header[4]{};
    if (auto read = channel.transfer(reinterpret_cast<char*>(header), 4, false); !read)
        return read;
    if (!channel.verified())
        return std::unexpected(Error::denied);
    unsigned size{};
    for (auto byte : header)
        size = size * 256 + byte;
    if (!size || size > limit)
        return std::unexpected(Error::protocol);
    std::string payload(size, '\0');
    if (auto read = channel.transfer(payload.data(), size, false); !read)
        return read;
    if (!channel.verified())
        return std::unexpected(Error::denied);
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(
        yyjson_read(payload.data(), size, YYJSON_READ_NUMBER_AS_RAW), yyjson_doc_free);
    if (!doc || yyjson_doc_get_read_size(doc.get()) != size)
        return std::unexpected(Error::protocol);
    auto id = validate(yyjson_doc_get_root(doc.get()), server);
    if (id.empty())
        return std::unexpected(Error::protocol);
    if (server)
        return send_frame(channel, R"({"jsonrpc":"2.0","id":")" + std::string(id) +
                                       R"(","result":{"version":1}})");
    return {};
}

Status execute(Session session) noexcept {
    try {
        if (!session.repeat)
            session.deadline = std::min(session.deadline, Clock::now() + 5s);
        if (!identifier(session.instance))
            return std::unexpected(Error::unavailable);
        if (auto check = session.check(); !check)
            return check;
        return run(session);
    } catch (...) {
        return std::unexpected(Error::unavailable);
    }
}
} // namespace detail

detail::Status serve(std::string_view instance, Deadline deadline, std::stop_token stop,
                     void (*ready)() noexcept) noexcept {
    return detail::execute({instance, deadline, stop, true, ready});
}

detail::Status serve_until_stopped(std::string_view instance, std::stop_token stop,
                                   void (*ready)() noexcept) noexcept {
    if (!stop.stop_possible())
        return std::unexpected(Error::unavailable);
    return detail::execute({instance, Deadline::max(), stop, true, ready, true});
}

std::expected<unsigned, Error> hello(std::string_view instance, Deadline deadline,
                                     std::stop_token stop) noexcept {
    auto result = detail::execute({instance, deadline, stop, false, nullptr});
    if (!result)
        return std::unexpected(result.error());
    return 1u;
}
} // namespace universal::ipc
