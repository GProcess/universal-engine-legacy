#include "allocation_probe.hpp"

#include <cstdlib>
#include <new>

// Keep replacements separate from measured call sites. Inlining sized delete into
// container cleanup can make GCC diagnose free against the public operator new.
void* operator new(std::size_t size) {
    using namespace allocation_probe;
    ++allocations;
    bytes += size;
    if (fail_size && size >= fail_size) {
        fail_size = 0;
        throw std::bad_alloc{};
    }
    if (auto* memory = std::malloc(size ? size : 1))
        return memory;
    throw std::bad_alloc{};
}
void operator delete(void* memory) noexcept {
    std::free(memory);
}
void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}
