#ifndef TEST_MODULE_PATH_H
#define TEST_MODULE_PATH_H
#ifdef _WIN32
#  define MODULE_EXT ".dll"
#elif defined(__APPLE__)
#  define MODULE_EXT ".dylib"
#else
#  define MODULE_EXT ".so"
#endif
#endif
