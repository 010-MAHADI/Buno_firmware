#include "provider.h"

#include <cstdio>
#include <cstring>
#include <string>

#include <esp_log.h>

#include "application.h"
#include "mcp_server.h"
#include "settings.h"

#ifndef CONFIG_OTA_URL
#define CONFIG_OTA_URL "http://192.168.1.102:8003/xiaozhi/ota/"
#endif

namespace buno {

namespace {

const char* kTag = "buno_provider";
const char* kProviderNamespace = "buno_provider";
const char* kProfileKey = "profile";
const char* kCustomUrlKey = "custom_url";
const char* kWifiNamespace = "wifi";
const char* kOtaUrlKey = "ota_url";

void ClearCachedServerConfig() {
    // Cached server-assigned protocol settings must not leak across profiles.
    Settings websocket("websocket", true);
    websocket.EraseAll();
    Settings mqtt("mqtt", true);
    mqtt.EraseAll();
}

std::string DefaultCustomUrl() {
    std::string url = CONFIG_OTA_URL;
    if (!IsValidProviderOtaUrl(url.c_str()) || IsOfficialProviderUrl(url.c_str())) {
        // Custom profile is the main server; never silently fall back to official.
        url = "http://192.168.1.102:8003/xiaozhi/ota/";
    }
    return url;
}

std::string ReadCustomUrl() {
    Settings settings(kProviderNamespace, false);
    std::string url = settings.GetString(kCustomUrlKey);
    if (!IsValidProviderOtaUrl(url.c_str()) || IsOfficialProviderUrl(url.c_str())) {
        return DefaultCustomUrl();
    }
    return url;
}

std::string ReadSavedProfileText() {
    Settings settings(kProviderNamespace, false);
    return settings.GetString(kProfileKey);
}

std::string ReadSavedOtaUrl() {
    Settings settings(kWifiNamespace, false);
    return settings.GetString(kOtaUrlKey);
}

ProviderStatus BuildStatusLocked() {
    ProviderStatus status;
    const std::string saved_profile = ReadSavedProfileText();
    const std::string saved_url = ReadSavedOtaUrl();
    const std::string custom_url = ReadCustomUrl();
    status.custom_url = custom_url;
    status.official_url = kProviderOfficialOtaUrl;
    status.profile = ResolveEffectiveProviderProfile(saved_profile.c_str(), saved_url.c_str());
    status.ota_url = IsValidProviderOtaUrl(saved_url.c_str())
                         ? saved_url
                         : (status.profile == ProviderProfile::Official
                                ? std::string(kProviderOfficialOtaUrl)
                                : custom_url);
    return status;
}

void SaveAndApplyLocked(ProviderProfile profile, const std::string& custom_url,
                        bool force_clear_cached = false) {
    const std::string old_url = ReadSavedOtaUrl();
    const std::string new_url = profile == ProviderProfile::Official
                                    ? std::string(kProviderOfficialOtaUrl)
                                    : custom_url;
    const bool url_changed =
        force_clear_cached || ProviderOtaUrlChanged(old_url.c_str(), new_url.c_str());

    Settings provider_settings(kProviderNamespace, true);
    provider_settings.SetString(kProfileKey, ProviderProfileName(profile));
    if (profile == ProviderProfile::Custom) {
        provider_settings.SetString(kCustomUrlKey, custom_url);
    }

    Settings wifi(kWifiNamespace, true);
    wifi.SetString(kOtaUrlKey, new_url);

    if (url_changed) {
        ClearCachedServerConfig();
    }

    ESP_LOGI(kTag, "provider=%s ota_url=%s%s", ProviderProfileName(profile),
             new_url.c_str(), url_changed ? " (cleared cached server config)" : "");
}

}  // namespace

Provider& Provider::GetInstance() {
    static Provider instance;
    return instance;
}

void Provider::ApplyOnBoot() {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::string saved_profile = ReadSavedProfileText();
    const std::string saved_url = ReadSavedOtaUrl();
    const std::string custom_url = ReadCustomUrl();
    const ProviderProfile profile =
        ResolveEffectiveProviderProfile(saved_profile.c_str(), saved_url.c_str());

    // Respect an explicit portal-edited custom URL when the saved URL differs
    // from the stored custom URL; otherwise resolve from profile + custom URL.
    std::string target_url;
    if (IsValidProviderOtaUrl(saved_url.c_str()) &&
        !IsOfficialProviderUrl(saved_url.c_str()) &&
        saved_url != custom_url) {
        target_url = saved_url;
    } else if (profile == ProviderProfile::Official) {
        target_url = kProviderOfficialOtaUrl;
    } else {
        target_url = custom_url;
    }

    const std::string profile_text = ProviderProfileName(profile);
    if (saved_profile == profile_text && saved_url == target_url &&
        (profile != ProviderProfile::Custom || ReadCustomUrl() == target_url)) {
        return;
    }

    const std::string effective_custom =
        profile == ProviderProfile::Custom ? target_url : custom_url;
    SaveAndApplyLocked(profile, effective_custom, saved_profile != profile_text);
}

ProviderStatus Provider::GetStatus() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return BuildStatusLocked();
}

bool Provider::SetProfile(ProviderProfile profile, const std::string& custom_url,
                          std::string* error) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::string resolved_custom =
        profile == ProviderProfile::Custom
            ? (custom_url.empty() ? ReadCustomUrl() : custom_url)
            : ReadCustomUrl();
    if (profile == ProviderProfile::Custom) {
        if (!IsValidProviderOtaUrl(resolved_custom.c_str())) {
            if (error != nullptr) {
                *error = "custom_url must be an absolute HTTP(S) URL (max 255 ASCII chars)";
            }
            return false;
        }
        if (IsOfficialProviderUrl(resolved_custom.c_str())) {
            if (error != nullptr) {
                *error = "custom_url must not point to the official xiaozhi.me server";
            }
            return false;
        }
    }
    SaveAndApplyLocked(profile, resolved_custom);
    return true;
}

std::string Provider::GetStatusJson() const {
    const ProviderStatus status = GetStatus();
    char buf[768];
    std::snprintf(buf, sizeof(buf),
                  "{\"profile\":\"%s\",\"ota_url\":\"%s\",\"custom_url\":\"%s\","
                  "\"official_url\":\"%s\"}",
                  ProviderProfileName(status.profile), status.ota_url.c_str(),
                  status.custom_url.c_str(), status.official_url.c_str());
    return std::string(buf);
}

void Provider::RegisterMcpTools() {
    auto& mcp = McpServer::GetInstance();

    mcp.AddTool(
        "self.buno.get_provider",
        "Get the active Buno AI provider profile (custom main server or official "
        "xiaozhi.me backup) and the OTA URL used at boot.",
        PropertyList(),
        [this](const PropertyList&) -> ToolResult { return GetStatusJson(); });

    mcp.AddTool(
        "self.buno.set_provider",
        "Switch Buno's AI provider at runtime and persist it to NVS. profile: "
        "\"custom\" (main xiaozhi-esp32-server, Bangla+English, custom voice) or "
        "\"official\" (xiaozhi.me backup, English-only). Optional custom_url overrides "
        "the main server OTA URL; reboot=1 (default) restarts the device to reconnect.",
        PropertyList({
            Property("profile", kPropertyTypeString),
            Property("custom_url", kPropertyTypeString, std::string()),
            Property("reboot", kPropertyTypeInteger, 1, 0, 1),
        }),
        [this](const PropertyList& props) -> ToolResult {
            const std::string profile_text = props["profile"].value<std::string>();
            ProviderProfile profile;
            if (!ParseProviderProfile(profile_text.c_str(), &profile)) {
                return std::unexpected("profile must be \"custom\" or \"official\"");
            }
            const std::string custom_url = props["custom_url"].value<std::string>();
            std::string error;
            if (!SetProfile(profile, custom_url, &error)) {
                return std::unexpected(error);
            }
            const bool reboot = props["reboot"].value<int>() != 0;
            if (reboot) {
                Application::GetInstance().Schedule(
                    []() { Application::GetInstance().Reboot(); });
            }
            return GetStatusJson();
        });
}

}  // namespace buno
