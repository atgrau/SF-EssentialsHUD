// CommonLibSF's src/SFSE/API.cpp, compiled from here because spdlog brings in
// windows.h, whose MAX_PATH and ERROR macros break it
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/msvc_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/spdlog.h>
#undef MAX_PATH
#undef ERROR
#include "SFSE/API.cpp"
