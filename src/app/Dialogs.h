// The dialogs of the start (.claude/docs/app.md "The start"): the system's through the platform, or a stand-in that
// takes its answers from a file, so that a test goes the whole way without a person.
#pragma once

#include "app/CommandLine.h"
#include "platform/Platform.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reborn::app
{

// How the answers' file wants the next flight.
enum class NetChoice : uint8_t
{
    Alone, // a mission or a track, without the network
    Host,  // a mission hosted
    Join,  // the game at an address
    Quit,
};

class Dialogs
{
public:
    // --dialog-answers' file: a line per dialog in their order ("folder <path>", "file <path>", "yes", "no",
    // "cancel"); past its end every dialog is cancelled. The menu's choice takes a line of its own ("alone", "host",
    // "join <address>"), flies alone at any other and ends the program past the file's end. False with the reason
    // logged.
    bool readAnswers(const std::string& path);

    // Each dialog is logged with its answer.
    platform::DialogAnswer askFolder(const std::string& title, const std::string& first, std::string& chosen);
    platform::DialogAnswer askFile(const std::string& title, const std::string& folder,
                                   std::span<const platform::FileFilter> filters, std::string& chosen);
    bool askQuestion(const std::string& text, const char* yes, const char* no);
    // The answers' line for the menu's choice: flown alone, hosted, joined at `address`, or the end.
    NetChoice askGame(std::string& address);
    // The text is only shown: what it says is logged by its caller.
    void showMessage(platform::MessageKind kind, const std::string& text);

private:
    // The next line of the file: what follows the word when it begins with it; "cancel" and another word cancel.
    platform::DialogAnswer nextAnswer(std::string_view word, std::string& value);

    bool standIn_ = false;
    std::vector<std::string> answers_;
    size_t next_ = 0;
};

} // namespace reborn::app
