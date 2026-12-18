// The program's command line (.claude/docs/app.md "The command line").
#pragma once

#include <cstdint>
#include <string>

namespace reborn::app
{

struct Options
{
    std::string gameFolder; // --game <folder>; empty: none given
    int64_t frames = -1;    // --frames <n>: ends after n pictures; -1: runs until the window is closed
    bool help = false;      // --help, -h
};

// The options of argv; false with the reason in error when the command line is wrong.
bool parseCommandLine(int argc, char** argv, Options& options, std::string& error);

// What --help prints.
const char* usage();

} // namespace reborn::app
