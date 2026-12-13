#include "internal.hpp"
#include "../native_profile.hpp"

#include <aclapi.h>
#include <sddl.h>
#include <exception>
#include <memory>

namespace universal::ipc::detail {
namespace {
using native_profile::Token;
using native_profile::ordinary;
using Allocation = std::unique_ptr<void, decltype(&LocalFree)>;
using Handle = std::unique_ptr<void, decltype(&CloseHandle)>;

struct User {
    alignas(TOKEN_USER) unsigned char storage[256]{};

    PSID query(const Token& token) {
        DWORD used{};
        if (!GetTokenInformation(token.handle, TokenUser, storage, sizeof(storage), &used))
            return nullptr;
        auto sid = reinterpret_cast<TOKEN_USER*>(storage)->User.Sid;
        return IsValidSid(sid) ? sid : nullptr;
    }
};

bool owned(HANDLE pipe, PSID expected) {
    PSECURITY_DESCRIPTOR descriptor{};
    PSID owner{};
    PACL acl{};
    if (GetSecurityInfo(pipe, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION |
                        DACL_SECURITY_INFORMATION, &owner, nullptr, &acl, nullptr,
                        &descriptor) != ERROR_SUCCESS)
        return false;
    Allocation release(descriptor, LocalFree);
    void* entry{};
    if (!owner || !EqualSid(owner, expected) || !acl || acl->AceCount != 1 ||
        !GetAce(acl, 0, &entry))
        return false;
    auto* ace = static_cast<ACCESS_ALLOWED_ACE*>(entry);
    return ace->Header.AceType == ACCESS_ALLOWED_ACE_TYPE &&
           EqualSid(&ace->SidStart, expected);
}

struct Pipe final : Channel {
    const Session& session;
    HANDLE pipe;
    PSID owner;
    FILETIME before_open{};
    DWORD failure{};
    Handle process{nullptr, CloseHandle};

    Pipe(const Session& s, HANDLE handle, PSID user) : session(s), pipe(handle), owner(user) {}

    bool verified() override {
        User user;
        Token token;
        if (!session.server) {
            ULONG pid{};
            if (!GetNamedPipeServerProcessId(pipe, &pid) || !pid)
                return false;
            if (!process)
                process.reset(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE,
                                          FALSE, pid));
            FILETIME created{}, exited{}, kernel{}, elapsed{};
            if (!process || !GetProcessTimes(process.get(), &created, &exited, &kernel, &elapsed) ||
                CompareFileTime(&created, &before_open) > 0 || GetProcessId(process.get()) != pid ||
                !OpenProcessToken(process.get(), TOKEN_QUERY, &token.handle) ||
                !ordinary(token) || !owned(pipe, owner) ||
                WaitForSingleObject(process.get(), 0) != WAIT_TIMEOUT)
                return false;
        } else {
            // Inspect the security context of the last read, never execute under it.
            if (!ImpersonateNamedPipeClient(pipe))
                return false;
            bool opened = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token.handle);
            if (!RevertToSelf())
                std::terminate();
            SECURITY_IMPERSONATION_LEVEL level{};
            if (!opened || !token.query(TokenImpersonationLevel, level) ||
                level < SecurityIdentification || !ordinary(token, TokenImpersonation))
                return false;
        }
        auto sid = user.query(token);
        return sid && EqualSid(sid, owner);
    }

    Status complete(OVERLAPPED& op, DWORD& count) {
        while (true) {
            auto check = session.check();
            auto wait = check ? WaitForSingleObject(op.hEvent, session.wait_ms()) : WAIT_FAILED;
            if (wait == WAIT_TIMEOUT)
                continue;
            if (wait != WAIT_OBJECT_0) {
                CancelIoEx(pipe, &op);
                // The kernel still owns the buffer until completion, even after cancellation.
                GetOverlappedResult(pipe, &op, &count, TRUE);
                if (!check)
                    return check;
                return std::unexpected(Error::transport);
            }
            if (!GetOverlappedResult(pipe, &op, &count, FALSE)) {
                failure = GetLastError();
                return std::unexpected(Error::transport);
            }
            return session.check();
        }
    }

    Status connect() {
        Handle event(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
        if (!event)
            return std::unexpected(Error::unavailable);
        OVERLAPPED op{};
        op.hEvent = event.get();
        if (ConnectNamedPipe(pipe, &op))
            return session.check();
        failure = GetLastError();
        if (failure == ERROR_PIPE_CONNECTED)
            return session.check();
        if (failure != ERROR_IO_PENDING)
            return std::unexpected(Error::transport);
        DWORD count{};
        return complete(op, count);
    }

    Status transfer(char* data, unsigned size, bool writing) override {
        Handle event(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
        if (!event)
            return std::unexpected(Error::unavailable);
        while (size) {
            if (auto check = session.check(); !check)
                return check;
            OVERLAPPED op{};
            op.hEvent = event.get();
            DWORD count{};
            auto ok = writing ? WriteFile(pipe, data, size, &count, &op)
                              : ReadFile(pipe, data, size, &count, &op);
            if (!ok) {
                failure = GetLastError();
                if (failure != ERROR_IO_PENDING)
                    return std::unexpected(Error::transport);
                if (auto result = complete(op, count); !result)
                    return result;
            }
            if (!count || count > size)
                return std::unexpected(Error::transport);
            data += count;
            size -= count;
        }
        return session.check();
    }
};

Status connected(Pipe& channel) {
    auto result = exchange(channel, channel.session.server);
    if (!result || !channel.session.server)
        return result;
    // Wait for client closure without a blocking FlushFileBuffers.
    char extra{};
    auto end = channel.transfer(&extra, 1, false);
    if (end)
        return std::unexpected(Error::protocol);
    if (end.error() == Error::transport && channel.failure == ERROR_BROKEN_PIPE)
        return {};
    return end;
}
} // namespace

Status run(const Session& session) {
    Token thread, process;
    User user;
    if (OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &thread.handle) ||
        GetLastError() != ERROR_NO_TOKEN ||
        !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &process.handle) || !ordinary(process))
        return std::unexpected(Error::denied);
    auto sid = user.query(process);
    LPWSTR text{};
    if (!sid || !ConvertSidToStringSidW(sid, &text))
        return std::unexpected(Error::denied);
    Allocation release(text, LocalFree);
    std::wstring name = LR"(\\.\pipe\ue-)";
    name += text;
    name += L'-';
    name.append(session.instance.begin(), session.instance.end());
    FILETIME before_open{};
    GetSystemTimePreciseAsFileTime(&before_open);
    HANDLE raw{};
    if (session.server) {
        std::wstring acl = L"O:" + std::wstring(text) + L"D:P(A;;GA;;;" + text + L")";
        PSECURITY_DESCRIPTOR security{};
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
                acl.c_str(), SDDL_REVISION_1, &security, nullptr))
            return std::unexpected(Error::denied);
        Allocation descriptor(security, LocalFree);
        SECURITY_ATTRIBUTES attributes{sizeof(attributes), security, FALSE};
        raw = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED |
                               FILE_FLAG_FIRST_PIPE_INSTANCE, PIPE_REJECT_REMOTE_CLIENTS,
                               1, 4096, 4096, 0, &attributes);
    } else {
        raw = CreateFileW(name.c_str(), FILE_READ_DATA | FILE_WRITE_DATA | READ_CONTROL |
                          SYNCHRONIZE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED |
                          SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
    }
    if (raw == INVALID_HANDLE_VALUE)
        return std::unexpected(Error::unavailable);
    Handle handle(raw, CloseHandle);
    Pipe channel(session, raw, sid);
    channel.before_open = before_open;
    if (session.server) {
        if (session.ready)
            session.ready();
        for (;;) {
            if (auto check = session.check(); !check)
                return check;
            auto connection = channel.connect();
            if (!session.repeat)
                return connection ? connected(channel) : connection;
            if (connection) {
                Session peer = session;
                peer.deadline = Clock::now() + std::chrono::seconds(5);
                Pipe client(peer, raw, sid);
                (void)connected(client);
            } else if (channel.failure != ERROR_NO_DATA && channel.failure != ERROR_BROKEN_PIPE) {
                return connection;
            }
            if (!DisconnectNamedPipe(raw))
                return std::unexpected(Error::transport);
        }
    }
    return connected(channel);
}
} // namespace universal::ipc::detail
