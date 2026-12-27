#include <assert.h>
#include <math.h>
#include <wchar.h>
#include <string.h>
typedef unsigned char BYTE;
typedef wchar_t WCHAR;
#include "layout.h"
int main(void) {
    BYTE data[100 * 60 * 4];
    WordBox a = {0, 5, 40, 20}, b = {54, 5, 30, 20}, c = {43, 5, 20, 20};
    for (int bg = 0; bg <= 255; bg += 255) {
        memset(data, bg, sizeof data);
        for (int x = 41; x <= 52; x++)
            memset(data + (27 * 100 + x) * 4, 255 - bg, 4);
        prepare_pixels(data, 100, 60);
        assert(separator('m', 'i', a, b, data, 100, 60) == '_');
        assert(separator('e', 'm', a, c, data, 100, 60) == 0);
        assert(separator('>', '=', a, c, data, 100, 60) == 0);
        assert(separator(L'中', L'文', a, c, data, 100, 60) == 0);
        assert(separator('#', '2', a, c, data, 100, 60) == 0);
        assert(separator('1', 'I', a, c, data, 100, 60) == 0);
        memset(data, 255, sizeof data);
        assert(separator('m', 'i', a, b, data, 100, 60) == ' ');
        assert(separator('T', 'i', a, b, data, 100, 60) == ' ');
        assert(separator('>', '=', a, b, data, 100, 60) == ' ');
    }
    memset(data, 210, sizeof data);
    memset(data, 130, 4 * 100);
    prepare_pixels(data, 100, 60);
    assert(data[0] == 0 && data[400] == 255);
    return 0;
}
