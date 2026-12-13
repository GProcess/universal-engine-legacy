#pragma once

#include <string>
#include <string_view>
#ifdef _WIN32
#include <windows.h>
#else
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace universal::native_profile {
#ifdef _WIN32
struct Token {
    HANDLE handle{};
    ~Token() {
        if (handle)
            CloseHandle(handle);
    }

    template <class T> bool query(TOKEN_INFORMATION_CLASS type, T& result) const {
        DWORD used{};
        return GetTokenInformation(handle, type, &result, sizeof(result), &used) &&
               (used == sizeof(result) || (type == TokenHasRestrictions && used == 1));
    }
};

inline bool ordinary(const Token& token, TOKEN_TYPE required = TokenPrimary) {
    TOKEN_TYPE type{};
    TOKEN_ELEVATION elevation{};
    TOKEN_ELEVATION_TYPE kind{};
    DWORD restricted{}, container{}, ui{};
    if (!token.query(TokenType, type) || type != required ||
        !token.query(TokenElevation, elevation) || elevation.TokenIsElevated ||
        !token.query(TokenElevationType, kind) ||
        (kind != TokenElevationTypeDefault && kind != TokenElevationTypeLimited) ||
        !token.query(TokenHasRestrictions, restricted) ||
        !token.query(TokenIsAppContainer, container) || container ||
        !token.query(TokenUIAccess, ui) || ui || IsTokenRestricted(token.handle))
        return false;

    DWORD used{};
    alignas(TOKEN_MANDATORY_LABEL) unsigned char label[256]{};
    if (!GetTokenInformation(token.handle, TokenIntegrityLevel, label, sizeof(label), &used) ||
        !IsWellKnownSid(reinterpret_cast<TOKEN_MANDATORY_LABEL*>(label)->Label.Sid,
                        WinMediumLabelSid))
        return false;

    alignas(TOKEN_GROUPS) unsigned char groups[65536]{};
    if (!GetTokenInformation(token.handle, TokenGroups, groups, sizeof(groups), &used))
        return false;
    bool deny_only_admin = false;
    const auto& list = *reinterpret_cast<TOKEN_GROUPS*>(groups);
    for (DWORD i = 0; i < list.GroupCount; ++i) {
        const auto& group = list.Groups[i];
        if (!IsValidSid(group.Sid))
            return false;
        if (IsWellKnownSid(group.Sid, WinBuiltinAdministratorsSid)) {
            if (group.Attributes & SE_GROUP_ENABLED)
                return false;
            deny_only_admin = (group.Attributes & SE_GROUP_USE_FOR_DENY_ONLY) != 0;
        }
    }
    // A limited UAC token can carry filtering history without restricting SIDs.
    if (restricted && (kind != TokenElevationTypeLimited || !deny_only_admin))
        return false;
    if (!GetTokenInformation(token.handle, TokenRestrictedSids, groups, sizeof(groups), &used) ||
        reinterpret_cast<TOKEN_GROUPS*>(groups)->GroupCount != 0)
        return false;
    alignas(TOKEN_PRIVILEGES) unsigned char privileges[4096]{};
    if (!GetTokenInformation(token.handle, TokenPrivileges, privileges, sizeof(privileges), &used))
        return false;
    const auto& rights = *reinterpret_cast<TOKEN_PRIVILEGES*>(privileges);
    for (DWORD i = 0; i < rights.PrivilegeCount; ++i) {
        const auto id = rights.Privileges[i].Luid;
        bool ordinary = false;
        for (auto name : {L"SeChangeNotifyPrivilege", L"SeShutdownPrivilege",
                          L"SeUndockPrivilege", L"SeIncreaseWorkingSetPrivilege",
                          L"SeTimeZonePrivilege"}) {
            LUID expected{};
            if (!LookupPrivilegeValueW(nullptr, name, &expected))
                return false;
            if (expected.LowPart == id.LowPart && expected.HighPart == id.HighPart)
                ordinary = true;
        }
        if (!ordinary)
            return false;
    }
    return true;
}
#else
inline bool ordinary(uid_t uid, pid_t pid = getpid()) {
    auto base = pid == getpid() ? std::string("/proc/self") : "/proc/" + std::to_string(pid);
    struct stat ns {};
    if (!uid || !getgid() || stat((base + "/ns/user").c_str(), &ns) ||
        ns.st_ino != 4026531837ULL)
        return false;
    auto* file = std::fopen((base + "/status").c_str(), "re");
    if (!file)
        return false;
    unsigned seen{};
    char line[4096];
    while (std::fgets(line, sizeof(line), file)) {
        const std::string_view text(line);
        if (!text.ends_with('\n'))
            break;
        unsigned bit = 1;
        for (std::string_view key : {"Uid:", "Gid:", "CapEff:", "CapPrm:", "CapInh:",
                                     "CapAmb:", "NoNewPrivs:", "Seccomp:", "NSpid:"}) {
            if (text.starts_with(key)) {
                auto value = text.substr(key.size());
                unsigned a{}, b{}, c{}, d{};
                char extra{};
                if (bit <= 2) {
                    if (std::sscanf(value.data(), "%u%u%u%u %c", &a, &b, &c, &d, &extra) != 4 ||
                        a != (bit == 1 ? uid : getgid()) || a != b || b != c || c != d)
                        goto done;
                } else if (key == "NSpid:") {
                    if (std::sscanf(value.data(), "%u %c", &a, &extra) != 1 ||
                        a != static_cast<unsigned>(pid))
                        goto done;
                } else if (value.find('0') == value.npos ||
                           value.find_first_not_of(" 0\t\n") != value.npos) {
                    goto done;
                }
                if (seen & bit)
                    goto done;
                seen |= bit;
            }
            bit <<= 1;
        }
    }
done:
    const bool valid = seen == 511 && std::feof(file) && !std::ferror(file);
    std::fclose(file);
    return valid;
}
#endif
} // namespace universal::native_profile
