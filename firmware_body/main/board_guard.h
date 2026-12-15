#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Read factory base MAC, print role/MAC identity banner, and verify board guard.
 *
 * If CONFIG_BUNO_EXPECTED_MAC is set and CONFIG_BUNO_ALLOW_ANY_BOARD is disabled,
 * a mismatch logs "WRONG BOARD" and returns false so the caller halts before
 * driving any peripheral GPIOs.
 */
bool buno_board_guard_check(const char *role_name, char *mac_out, size_t mac_out_len);

#ifdef __cplusplus
}
#endif
