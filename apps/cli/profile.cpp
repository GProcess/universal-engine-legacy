#include "security_internal.hpp"
#include "native_profile.hpp"

namespace universal::security {
using namespace native_profile;

std::optional<Evidence> Process::inspect() {
#ifdef _WIN32
    Token thread, process;
    if (OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &thread.handle) ||
        GetLastError() != ERROR_NO_TOKEN ||
        !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &process.handle) || !ordinary(process))
        return {};
    alignas(TOKEN_USER) unsigned char user[256]{};
    DWORD used{};
    if (!GetTokenInformation(process.handle, TokenUser, user, sizeof(user), &used))
        return {};
    auto sid = reinterpret_cast<TOKEN_USER*>(user)->User.Sid;
    if (!IsValidSid(sid) || IsWellKnownSid(sid, WinLocalSystemSid) ||
        IsWellKnownSid(sid, WinLocalServiceSid) || IsWellKnownSid(sid, WinNetworkServiceSid))
        return {};
    auto principal = Principal::windows({}, {static_cast<const std::uint8_t*>(sid),
                                             GetLengthSid(sid)});
#else
    const auto uid = getuid();
    if (!ordinary(uid))
        return {};
    auto principal = Principal::linux_uid({}, uid);
#endif
    if (!principal)
        return {};
    return Evidence{*principal, {Source::process, Fact::established, Fact::established,
                                 Fact::established, Fact::not_applicable, Restrictions::preserved}};
}
} // namespace universal::security
