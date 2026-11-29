// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <string_view>

namespace lr608::parameterKeyboard
{
inline constexpr std::string_view keys = "1234567890QWERTYUIOPASDFGHJKLZXCVBNM";
inline constexpr int blockSize = 36;
static_assert (keys.size() == blockSize);

inline int keyOffset (int code) noexcept
{
    if (code >= 'a' && code <= 'z') code -= 'a' - 'A';
    if (! ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9'))) return -1;
    const auto offset = keys.find (static_cast<char> (code));
    return offset == std::string_view::npos ? -1 : static_cast<int> (offset);
}

inline int keyTarget (int current, int offset, int count) noexcept
{
    if (current < 0 || current >= count || offset < 0 || offset >= blockSize) return -1;
    const int target = current / blockSize * blockSize + offset;
    return target < count ? target : -1;
}

inline int blockTarget (int current, int direction, int count) noexcept
{
    if (current < 0 || current >= count || (direction != -1 && direction != 1)) return -1;
    const int target = (current / blockSize + direction) * blockSize;
    return target >= 0 && target < count ? target : -1;
}
}
