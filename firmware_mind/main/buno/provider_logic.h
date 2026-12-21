#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace buno {

// M5 AI provider profiles:
//   CUSTOM   = main/default, own xiaozhi-esp32-server (Gemini/GPT, Bangla+English,
//              custom voice). OTA URL comes from CONFIG_OTA_URL / NVS custom URL.
//   OFFICIAL = backup, xiaozhi.me (English-only). Uses the upstream official OTA URL.
enum class ProviderProfile : uint8_t {
    Custom = 0,
    Official = 1,
};

inline constexpr const char* kProviderNameCustom = "custom";
inline constexpr const char* kProviderNameOfficial = "official";
inline constexpr const char* kProviderOfficialOtaUrl =
    "https://api.tenclass.net/xiaozhi/ota/";
inline constexpr std::size_t kProviderOtaUrlMaxLen = 255;

inline const char* ProviderProfileName(ProviderProfile profile) {
    return profile == ProviderProfile::Official ? kProviderNameOfficial : kProviderNameCustom;
}

inline bool ParseProviderProfile(const char* text, ProviderProfile* out) {
    if (text == nullptr || out == nullptr) {
        return false;
    }
    if (std::strcmp(text, kProviderNameCustom) == 0) {
        *out = ProviderProfile::Custom;
        return true;
    }
    if (std::strcmp(text, kProviderNameOfficial) == 0) {
        *out = ProviderProfile::Official;
        return true;
    }
    return false;
}

namespace detail {

inline char AsciiLower(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

inline bool EqualsIgnoreCase(const char* text, std::size_t len, const char* expected) {
    const std::size_t expected_len = std::strlen(expected);
    if (len != expected_len) {
        return false;
    }
    for (std::size_t i = 0; i < len; ++i) {
        if (AsciiLower(text[i]) != AsciiLower(expected[i])) {
            return false;
        }
    }
    return true;
}

inline bool StartsWithIgnoreCase(const char* text, const char* prefix) {
    const std::size_t prefix_len = std::strlen(prefix);
    if (std::strlen(text) < prefix_len) {
        return false;
    }
    return EqualsIgnoreCase(text, prefix_len, prefix);
}

inline std::size_t HostLength(const char* url, std::size_t scheme_len) {
    const std::size_t len = std::strlen(url);
    std::size_t end = scheme_len;
    while (end < len && url[end] != '/' && url[end] != ':' && url[end] != '?') {
        ++end;
    }
    return end > scheme_len ? end - scheme_len : 0;
}

}  // namespace detail

// Strict ASCII HTTP(S) URL validation matching the config portal/OTA URL limits
// and keeping the value safe to embed in status JSON.
inline bool IsValidProviderOtaUrl(const char* url) {
    if (url == nullptr) {
        return false;
    }
    const std::size_t len = std::strlen(url);
    if (len == 0 || len > kProviderOtaUrlMaxLen) {
        return false;
    }
    std::size_t scheme_len = 0;
    if (detail::StartsWithIgnoreCase(url, "http://")) {
        scheme_len = 7;
    } else if (detail::StartsWithIgnoreCase(url, "https://")) {
        scheme_len = 8;
    } else {
        return false;
    }
    if (len <= scheme_len || url[scheme_len] == '/') {
        return false;
    }
    for (std::size_t i = 0; i < len; ++i) {
        const auto c = static_cast<unsigned char>(url[i]);
        if (c <= ' ' || c >= 0x7f || c == '\\' || c == '"') {
            return false;
        }
    }
    return detail::HostLength(url, scheme_len) > 0;
}

inline bool IsOfficialProviderUrl(const char* url) {
    if (url == nullptr) {
        return false;
    }
    std::size_t scheme_len = 0;
    if (detail::StartsWithIgnoreCase(url, "https://")) {
        scheme_len = 8;
    } else if (detail::StartsWithIgnoreCase(url, "http://")) {
        scheme_len = 7;
    } else {
        return false;
    }
    const std::size_t host_len = detail::HostLength(url, scheme_len);
    return host_len > 0 &&
           detail::EqualsIgnoreCase(url + scheme_len, host_len, "api.tenclass.net");
}

inline ProviderProfile ProviderProfileFromOtaUrl(const char* url) {
    return IsOfficialProviderUrl(url) ? ProviderProfile::Official : ProviderProfile::Custom;
}

// Explicit valid OTA URL wins (the XiaoZhi portal can edit it); otherwise fall
// back to the saved profile label, defaulting to CUSTOM.
inline ProviderProfile ResolveEffectiveProviderProfile(const char* saved_profile_text,
                                                       const char* saved_ota_url) {
    if (IsValidProviderOtaUrl(saved_ota_url)) {
        return ProviderProfileFromOtaUrl(saved_ota_url);
    }
    ProviderProfile profile = ProviderProfile::Custom;
    if (saved_profile_text != nullptr) {
        ParseProviderProfile(saved_profile_text, &profile);
    }
    return profile;
}

inline bool ProviderOtaUrlChanged(const char* old_url, const char* new_url) {
    if (new_url == nullptr || old_url == nullptr || old_url[0] == '\0') {
        return false;
    }
    return std::strcmp(old_url, new_url) != 0;
}

}  // namespace buno
