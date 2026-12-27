// Pixel coordinates refer to the exact BGRA image submitted to Windows OCR.
typedef struct {
    float x, y, w, h;
} WordBox;
static int luminance(const BYTE *p) { return (p[0] * 29 + p[1] * 150 + p[2] * 77 + 128) >> 8; }
static int bounded(int n, int low, int high) { return n < low ? low : n > high ? high : n; }

// Keep greyscale antialiasing. Light text on dark screens is inverted before recognition.
static void prepare_pixels(BYTE *p, int width, int height) {
    int histogram[256] = {0}, total = width * height;
    for (int i = 0; i < total; i++)
        histogram[luminance(p + 4 * i)]++;
    int mid = 0, sum = 0;
    while (mid < 255 && (sum += histogram[mid]) <= total / 2)
        mid++;
    // Stretch low-contrast text toward the full range without magnifying tiny variations.
    int lo = 0, hi = 255, tail = total / 200;
    while (lo < 255 && (tail -= histogram[lo]) >= 0)
        lo++;
    tail = total / 200;
    while (hi > 0 && (tail -= histogram[hi]) >= 0)
        hi--;
    for (int i = 0; i < total; i++, p += 4) {
        int v = luminance(p);
        if (hi - lo >= 42 && hi - lo < 170)
            v = bounded((v - lo) * 255 / (hi - lo), 0, 255);
        if (mid < 128)
            v = 255 - v;
        v = bounded((v - 128) * 5 / 4 + 128, 0, 255);
        p[0] = p[1] = p[2] = (BYTE)v;
        p[3] = 255;
    }
}
static int han(WCHAR a) { return (a >= 0x3400 && a <= 0x9fff) || (a >= 0xf900 && a <= 0xfaff); }
static int ident(WCHAR a) {
    return (a >= 'a' && a <= 'z') || (a >= 'A' && a <= 'Z') || (a >= '0' && a <= '9');
}
// Only infer an underscore when the image contains a thin, low horizontal stroke in the gap.
static int underline_gap(const BYTE *pixels, int width, int height, WordBox a, WordBox b) {
    int h = (int)fmaxf(a.h, b.h), left = (int)ceilf(a.x + a.w), right = (int)floorf(b.x);
    int baseline = (int)fminf(a.y + a.h, b.y + b.h);
    int gap = right - left;
    if (h < 8 || gap < h * .32f || gap > h * 1.65f || left < 0 || right > width)
        return 0;
    int d = bounded(h / 5, 2, 12);
    for (int y = baseline - h / 10; y <= baseline + h / 3; y++) {
        if (y < d || y + d >= height)
            continue;
        int run = 0;
        for (int x = left; x < right; x++) {
            const BYTE *p = pixels + 4 * (y * width + x);
            if (p[0] < 135 && p[-4 * width * d] > p[0] + 55 && p[4 * width * d] > p[0] + 55)
                run++;
            else
                run = 0;
            if (run * 10 >= gap * 7)
                return 1;
        }
    }
    return 0;
}
static WCHAR separator(WCHAR a, WCHAR b, WordBox prev, WordBox next, const BYTE *pixels, int width,
                       int height) {
    float gap = next.x - prev.x - prev.w, em = fmaxf(prev.h, next.h);
    if (em < 1 || gap < -em * .4f)
        return ' ';
    if (han(a) && han(b) && gap < em * .55f)
        return 0;
    if (ident(a) && ident(b) && underline_gap(pixels, width, height, prev, next))
        return '_';
    if (gap < em * .28f && ((ident(a) && ident(b)) || a == '_' || b == '_' || a == '#' || a == '@' ||
                            ((a == '>' || a == '<' || a == '!' || a == '=') && b == '=')))
        return 0;
    return ' ';
}
