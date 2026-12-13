#include "internal.hpp"

#include <cstring>

namespace {
using namespace universal::ipc;
using namespace universal::ipc::detail;

struct Fixture final : Channel {
    std::string input;
    std::string output;
    bool trusted{true};

    explicit Fixture(std::string payload)
        : input(std::string(3, '\0') + static_cast<char>(payload.size()) + payload) {}

    bool verified() override { return trusted; }

    Status transfer(char* data, unsigned size, bool writing) override {
        if (writing) {
            output.append(data, size);
        } else {
            if (size > input.size())
                return std::unexpected(Error::transport);
            std::memcpy(data, input.data(), size);
            input.erase(0, size);
        }
        return {};
    }
};
} // namespace

int main() {
    Fixture valid(R"({"result":{"version":1},"jsonrpc":"2.0","id":"1"})");
    if (!exchange(valid, false) || !valid.input.empty() || valid.output.empty())
        return 1;
    for (auto payload : {
             R"({"jsonrpc":"2.0","id":"2","result":{"version":1}})",
             R"({"jsonrpc":"2.0","id":"1","result":{"version":2}})",
             R"({"jsonrpc":"2.0","id":"1","result":{"version":1,"extra":true}})",
             R"({"jsonrpc":"2.0","id":"1","error":{}})", "[]", "null"}) {
        Fixture invalid(payload);
        if (exchange(invalid, false) != std::unexpected(Error::protocol))
            return 2;
    }
    Fixture denied("");
    denied.trusted = false;
    if (exchange(denied, false) != std::unexpected(Error::denied) || !denied.output.empty())
        return 3;
    Fixture notification(R"({"jsonrpc":"2.0","method":"engine.hello","params":{"version":1}})");
    if (exchange(notification, true) != std::unexpected(Error::protocol) ||
        !notification.output.empty())
        return 4;
}
