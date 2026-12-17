#pragma once

#include <cstdint>

namespace buno {

// Intensity scale used by Buno expressions: 1 = low, 2 = mid, 3 = high.
struct ExpressionMapping {
    uint8_t base = 0;        // buno_expr_base_t
    uint8_t intensity = 2;   // 1..3
    uint8_t modifier = 0;    // buno_expr_modifier_t (NONE on mapping)
};

/**
 * @brief Map a XiaoZhi server emotion name to a Buno base expression.
 *
 * Pure C++ (no ESP-IDF dependencies) so it is host-testable.
 * Returns false and leaves *out untouched for an unknown emotion name.
 */
bool MapXiaoZhiEmotion(const char* emotion, ExpressionMapping* out);

}  // namespace buno
