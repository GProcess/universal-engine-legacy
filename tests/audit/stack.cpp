#include "check.hpp"

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <pthread.h>
#endif

namespace {
using namespace audit_test;
constexpr std::size_t stack_bytes = 64 * 1024;
struct Workspace {
    Codec codec;
    std::array<char, record_bytes> input{};
};
static_assert(sizeof(Workspace) + stack_bytes <= codec_bytes);

void exercise(Workspace& w) {
    auto line = w.codec.encode(
        {instance, instance, UINT64_MAX, 0, 0, Intent{1, 2, 3, 4, Operation::logging, UINT64_MAX}});
    check(!line.empty());
    w.input.fill(' ');
    std::copy(line.begin(), line.end(), w.input.end() - static_cast<std::ptrdiff_t>(line.size()));
    const std::string_view input(w.input.data(), w.input.size());
    check(w.codec.decode(input).has_value());
    w.input.fill('[');
    w.input.back() = '\n';
    check(!w.codec.decode(input));
    // Exercise maximal accepted object nesting on the constrained stack.
    check(w.codec.valid_shape("{\"a\":{\"b\":{\"c\":{\"d\":{\"e\":{\"f\":{\"g\":{}}}}}}}}\n"));
}

#ifdef _WIN32
DWORD WINAPI run(void* state) {
    ULONG_PTR low{}, high{};
    GetCurrentThreadStackLimits(&low, &high);
    check(high - low == stack_bytes);
    exercise(*static_cast<Workspace*>(state));
    return 0;
}
#else
void* run(void* state) {
    exercise(*static_cast<Workspace*>(state));
    return nullptr;
}
#endif
} // namespace

int main() {
    Workspace workspace;
#ifdef _WIN32
    HANDLE thread = CreateThread(nullptr, stack_bytes, run, &workspace,
                                 STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    check(thread && WaitForSingleObject(thread, 10000) == WAIT_OBJECT_0);
    DWORD code{};
    check(GetExitCodeThread(thread, &code) && code == 0);
    CloseHandle(thread);
#else
    pthread_attr_t attr;
    pthread_t thread;
    check(pthread_attr_init(&attr) == 0);
    check(pthread_attr_setstacksize(&attr, stack_bytes) == 0);
    check(pthread_create(&thread, &attr, run, &workspace) == 0);
    check(pthread_attr_destroy(&attr) == 0 && pthread_join(thread, nullptr) == 0);
#endif
    std::printf("workspace %zu stack %zu combined %zu\n", sizeof workspace, stack_bytes,
                sizeof workspace + stack_bytes);
}
