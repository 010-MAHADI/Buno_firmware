import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MIND = ROOT / "firmware_mind"
COMPONENT = MIND / "main" / "buno" / "78__esp-wifi-connect"


class PortalBrandingTests(unittest.TestCase):
    def test_buno_board_overrides_network_branding_without_touching_upstream_board(self) -> None:
        board = (MIND / "main" / "boards" / "buno-mind" / "buno_mind_board.cc").read_text(
            encoding="utf-8"
        )
        self.assertIn("void StartNetwork() override", board)
        self.assertIn('config.ssid_prefix = "Buno";', board)
        self.assertIn("MakeXiaozhiPortalSettings()", board)
        self.assertIn("TryWifiConnect();", board)
        self.assertIn('snprintf(hostname, sizeof(hostname), "%s-%02X%02X"', board)

        # Keep the vendor board file untouched; Buno's override lives in boards/buno-mind/.
        upstream_board = (
            MIND / "main" / "boards" / "common" / "wifi_board.cc"
        ).read_text(encoding="utf-8")
        self.assertNotIn('config.ssid_prefix = "Buno";', upstream_board)

    def test_manifest_uses_persistent_local_component_override(self) -> None:
        manifest = (MIND / "main" / "idf_component.yml").read_text(encoding="utf-8")
        self.assertEqual(manifest.count("78/esp-wifi-connect:"), 1)
        block = re.search(
            r"78/esp-wifi-connect:\s*\n\s+version:\s*~4\.0\.0\s*\n"
            r"\s+override_path:\s*buno/78__esp-wifi-connect",
            manifest,
        )
        self.assertIsNotNone(block)
        self.assertNotIn("managed_components", str(COMPONENT))
        for name in (
            "CMakeLists.txt",
            "idf_component.yml",
            "LICENSE",
            "wifi_configuration_ap.cc",
            "wifi_manager.cc",
            "assets/wifi_configuration.html",
            "assets/wifi_configuration_done.html",
            "assets/wifi_config_group.js",
        ):
            self.assertTrue((COMPONENT / name).is_file(), name)

        license_text = (COMPONENT / "LICENSE").read_text(encoding="utf-8")
        self.assertIn("MIT License", license_text)
        self.assertIn("Copyright (c) 2024 Terrence", license_text)

    def test_portal_html_uses_light_buno_setup_branding(self) -> None:
        html = (COMPONENT / "assets" / "wifi_configuration.html").read_text(
            encoding="utf-8"
        )
        self.assertIn("<title>Buno Setup</title>", html)
        self.assertIn('<h1 class="portal-title">Buno Setup</h1>', html)
        self.assertNotIn('class="logo"', html)
        self.assertNotIn("Network Configuration", html)
        self.assertNotIn("prefers-color-scheme: dark", html)
        self.assertIn("color-scheme: light;", html)
        self.assertIn("--accent: #0f766e;", html)
        self.assertIn("--accent-hover: #115e59;", html)
        self.assertIn("--bg-grad-1: #ffffff;", html)
        self.assertIn("--bg-grad-2: #ffffff;", html)

        titles = re.findall(r"(?m)^\s*title: '([^']*)',$", html)
        self.assertGreaterEqual(len(titles), 30)
        self.assertTrue(all(title == "Buno Setup" for title in titles))

        # AP SSID still follows the original "<prefix>-XXXX" last-two-MAC-bytes scheme.
        ap = (COMPONENT / "wifi_configuration_ap.cc").read_text(encoding="utf-8")
        self.assertIn('"%s-%02X%02X", ssid_prefix_.c_str(), mac[4], mac[5]', ap)

    def test_portal_done_page_and_assets_are_branded(self) -> None:
        done = (COMPONENT / "assets" / "wifi_configuration_done.html").read_text(
            encoding="utf-8"
        )
        self.assertIn("<title>Buno Setup</title>", done)
        self.assertIn("document.title = 'Buno Setup';", done)
        self.assertIn("--success: #0f766e;", done)
        self.assertNotIn("prefers-color-scheme: dark", done)
        for asset in (
            "wifi_configuration.html",
            "wifi_configuration_done.html",
            "wifi_config_group.js",
        ):
            text = (COMPONENT / "assets" / asset).read_text(encoding="utf-8")
            self.assertNotIn("xiaozhi", text.lower(), asset)

    def test_optional_ota_url_field_is_already_wired_end_to_end(self) -> None:
        portal_settings = (
            MIND / "main" / "boards" / "common" / "portal_settings.cc"
        ).read_text(encoding="utf-8")
        self.assertIn("wifi_config::Group OtaGroup()", portal_settings)
        self.assertIn('.id = "ota_url"', portal_settings)
        self.assertIn('nvs_set_str(nvs, "ota_url", url.c_str())', portal_settings)
        self.assertIn("Ota::IsValidUrl(url)", portal_settings)
        self.assertIn("groups.push_back(OtaGroup());", portal_settings)
        self.assertIn("MakeXiaozhiPortalSettings()", portal_settings)

        ota = (MIND / "main" / "ota.cc").read_text(encoding="utf-8")
        self.assertIn('Settings settings("wifi", false);', ota)
        self.assertIn('settings.GetString("ota_url")', ota)
        self.assertIn("CONFIG_OTA_URL", ota)


if __name__ == "__main__":
    unittest.main()
