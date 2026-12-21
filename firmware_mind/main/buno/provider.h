#pragma once

#include <mutex>
#include <string>

#include "provider_logic.h"

namespace buno {

struct ProviderStatus {
    ProviderProfile profile = ProviderProfile::Custom;
    std::string ota_url;
    std::string custom_url;
    std::string official_url;
};

class Provider {
public:
    static Provider& GetInstance();

    // Apply the persisted profile/OTA URL to NVS before the OTA check runs.
    void ApplyOnBoot();

    ProviderStatus GetStatus() const;

    // Persist and apply a profile switch. Returns false with *error on invalid
    // profile/URL. Does not reboot; callers decide when to restart.
    bool SetProfile(ProviderProfile profile, const std::string& custom_url,
                    std::string* error);

    std::string GetStatusJson() const;

    void RegisterMcpTools();

private:
    Provider() = default;

    mutable std::mutex mutex_;
};

}  // namespace buno
