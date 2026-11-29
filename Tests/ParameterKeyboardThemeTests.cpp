// TEST37: keyboard selection, block navigation and silent boundaries.
#include "../Source/ParameterKeyboardTheme.h"
#include <iostream>

int main()
{
    using namespace lr608::parameterKeyboard;
    int failures = 0;
    const auto check = [&] (bool ok) { if (! ok) ++failures; };
    for (int i = 0; i < blockSize; ++i)
    {
        check (keyOffset (keys[i]) == i);
        if (keys[i] >= 'A' && keys[i] <= 'Z') check (keyOffset (keys[i] + 'a' - 'A') == i);
        check (keyTarget (0, i, 60) == i);
        check (keyTarget (36, i, 60) == (i < 24 ? 36 + i : -1));
    }
    check (keyOffset (' ') == -1 && keyOffset (0x10000) == -1);
    check (keyTarget (-1, 0, 60) == -1);
    check (keyTarget (0, 0, 0) == -1);
    check (keyTarget (0, -1, 60) == -1);
    check (keyTarget (0, 36, 60) == -1);
    check (blockTarget (0, -1, 60) == -1);
    check (blockTarget (35, 1, 60) == 36);
    check (blockTarget (59, -1, 60) == 0);
    check (blockTarget (36, 1, 60) == -1);
    check (blockTarget (0, 1, 36) == -1);
    check (blockTarget (0, 1, 37) == 36);
    check (blockTarget (0, 1, 0) == -1);
    check (blockTarget (0, 0, 60) == -1);
    if (failures != 0) std::cerr << failures << " Keyboard theme test failures\n";
    else std::cout << "OK: 36 keys, partial blocks, silent boundaries\n";
    return failures != 0;
}
