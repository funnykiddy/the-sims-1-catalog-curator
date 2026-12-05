#include "renderer.hpp"
#ifdef _WIN32
#include <windows.h>
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    if (argc < 3) {
        fprintf(
            stderr,
            "Usage: SimCatRender INPUT.iff OUTPUT.bmp [size] [direction] [zoom] "
            "[graphic-state]\nUse size 0 for native pixels; direction 1/4/16/64; zoom 1/2/3.\n");
        return 2;
    }
    try {
#ifdef _WIN32
        FILE* f = _wfopen(argv[1], L"rb");
#else
        FILE* f = fopen(argv[1], "rb");
#endif
        sc::Bytes bytes = sc::readFile(f);
        fclose(f);
        int size = 37, direction = 0, zoom = 3, state = 0;
#ifdef _WIN32
        if (argc > 3)
            size = _wtoi(argv[3]);
        if (argc > 4)
            direction = _wtoi(argv[4]);
        if (argc > 5)
            zoom = _wtoi(argv[5]);
        if (argc > 6)
            state = _wtoi(argv[6]);
#else
        if (argc > 3)
            size = atoi(argv[3]);
        if (argc > 4)
            direction = atoi(argv[4]);
        if (argc > 5)
            zoom = atoi(argv[5]);
        if (argc > 6)
            state = atoi(argv[6]);
#endif
        sc::Image image;
        if (argc > 4) {
            sc::Iff iff(bytes);
            image = sc::renderDirection(iff, sc::objectParts(iff, -1, state), direction, zoom);
        } else
            image = sc::render(bytes, -1, state);
#ifdef _WIN32
        f = _wfopen(argv[2], L"wb");
#else
        f = fopen(argv[2], "wb");
#endif
        sc::Bytes result =
            size == 0 ? sc::nativeBitmap(image) : sc::bitmap(image, size, size == 37);
        sc::writeFile(f, result);
        fclose(f);
        printf("Rendered %dx%d object to %dpx BMP.\n", image.w, image.h, size);
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "Preview not generated: %s\n", e.what());
        return 1;
    }
}
