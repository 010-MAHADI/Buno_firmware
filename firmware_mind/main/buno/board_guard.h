#pragma once

#include <cstddef>

namespace buno {

/**
 * @brief Read factory base MAC, log role/MAC banner, and enforce board identity guard.
 *
 * When CONFIG_BUNO_ALLOW_ANY_BOARD is disabled and CONFIG_BUNO_EXPECTED_MAC is
 * configured, a mismatch logs "WRONG BOARD" and returns false so the board
 * halts before driving any peripheral GPIOs.
 */
bool CheckBoardGuard(const char* role_name, char* mac_out, size_t mac_out_len);

}  // namespace buno
