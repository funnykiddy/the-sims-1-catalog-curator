/* SPDX-License-Identifier: MPL-2.0
 * Test utility: write to a separate output copy; never edit input in place.
 */
#include "iff_writer.hpp"
#ifdef _WIN32
#include <windows.h>
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    if (argc != 3) {
        fprintf(stderr, "Usage: iff_write_cli INPUT.iff OUTPUT.iff\n");
        return 2;
    }
    try {
#ifdef _WIN32
        sc::require(wcscmp(argv[1], argv[2]) != 0, "A separate output path is required");
        FILE* f = _wfopen(argv[1], L"rb");
#else
        sc::require(strcmp(argv[1], argv[2]) != 0, "A separate output path is required");
        FILE* f = fopen(argv[1], "rb");
#endif
        auto b = sc::readFile(f);
        fclose(f);
        auto result = scwrite::embedThumbnail(b);
#ifdef _WIN32
        f = _wfopen(argv[2], L"wbx");
#else
        f = fopen(argv[2], "wbx");
#endif
        sc::writeFile(f, result.file);
        fclose(f);
        printf("Saved %u catalog resources, %zu bytes\n", result.catalogCount, result.file.size());
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "Not saved: %s\n", e.what());
        return 1;
    }
}
