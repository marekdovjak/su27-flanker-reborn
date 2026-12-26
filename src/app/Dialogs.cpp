#include "app/Dialogs.h"

#include "app/Files.h"
#include "app/NetScreen.h"

#include <string_view>

namespace reborn::app
{

namespace
{
constexpr const char* kTitle = "Su-27 Flanker Reborn " REBORN_VERSION;

void log(const std::string& text)
{
    platform::log(text.c_str());
}

platform::DialogAnswer answered(const std::string& title, platform::DialogAnswer answer, const std::string& chosen)
{
    log(title + ": " +
        (answer == platform::DialogAnswer::Chosen ? chosen
         : answer == platform::DialogAnswer::Cancelled
             ? std::string("cancelled")
             : std::string("the dialog cannot be shown (") + platform::lastError() + ")"));
    return answer;
}
} // namespace

bool Dialogs::readAnswers(const std::string& path)
{
    std::vector<uint8_t> bytes;
    std::string error;
    if (!readWholeFile(path, bytes, error))
    {
        log(error);
        return false;
    }
    standIn_ = true;
    std::string line;
    for (const uint8_t byte : bytes)
    {
        const char c = static_cast<char>(byte);
        if (c == '\n')
        {
            answers_.push_back(line);
            line.clear();
        }
        else if (c != '\r')
        {
            line += c;
        }
    }
    if (!line.empty())
    {
        answers_.push_back(line);
    }
    return true;
}

platform::DialogAnswer Dialogs::nextAnswer(std::string_view word, std::string& value)
{
    if (next_ >= answers_.size())
    {
        return platform::DialogAnswer::Cancelled;
    }
    const std::string_view line = answers_[next_++];
    if (line.starts_with(word))
    {
        value = line.substr(word.size());
        return platform::DialogAnswer::Chosen;
    }
    if (line != "cancel" && !(word == "yes" && line == "no"))
    {
        log("--dialog-answers: \"" + std::string(line) + "\" does not answer this dialog");
    }
    return platform::DialogAnswer::Cancelled;
}

platform::DialogAnswer Dialogs::askFolder(const std::string& title, const std::string& first, std::string& chosen)
{
    if (standIn_)
    {
        return answered(title, nextAnswer("folder ", chosen), chosen);
    }
    const platform::DialogPath given = platform::askFolder(title.c_str(), "Use this folder", first.c_str());
    chosen = given.path;
    return answered(title, given.answer, chosen);
}

platform::DialogAnswer Dialogs::askFile(const std::string& title, const std::string& folder,
                                        std::span<const platform::FileFilter> filters, std::string& chosen)
{
    if (standIn_)
    {
        return answered(title, nextAnswer("file ", chosen), chosen);
    }
    const platform::DialogPath given = platform::askFile(title.c_str(), folder.c_str(), filters);
    chosen = given.path;
    return answered(title, given.answer, chosen);
}

bool Dialogs::askQuestion(const std::string& text, const char* yes, const char* no)
{
    std::string rest;
    const bool agreed = standIn_ ? nextAnswer("yes", rest) == platform::DialogAnswer::Chosen
                                 : platform::askQuestion(kTitle, text.c_str(), yes, no);
    log(std::string("Asked: ") + (agreed ? yes : no));
    return agreed;
}

NetChoice Dialogs::askGame(const Options& options, std::string& address)
{
    NetChoice choice = NetChoice::Alone;
    address.clear();
    if (standIn_)
    {
        const std::string_view line = next_ < answers_.size() ? std::string_view(answers_[next_]) : std::string_view();
        constexpr std::string_view kJoin = "join ";
        if (next_ >= answers_.size())
        {
            choice = NetChoice::Quit;
        }
        else if (line == "host")
        {
            choice = NetChoice::Host;
        }
        else if (line.starts_with(kJoin))
        {
            choice = NetChoice::Join;
            address = line.substr(kJoin.size());
        }
        next_ += choice == NetChoice::Host || choice == NetChoice::Join || line == "alone" ? 1 : 0;
    }
    else if (!showNetScreen(options, choice, address))
    {
        choice = NetChoice::Alone;
    }
    log("The start's screen: " + (choice == NetChoice::Alone  ? std::string("fly alone")
                                  : choice == NetChoice::Host ? std::string("host a game")
                                  : choice == NetChoice::Join ? "join " + address
                                                              : std::string("quit")));
    return choice;
}

void Dialogs::showMessage(platform::MessageKind kind, const std::string& text)
{
    if (standIn_)
    {
        log("Shown: " + text);
        return;
    }
    if (!platform::showMessage(kind, kTitle, text.c_str()))
    {
        log(std::string("A message cannot be shown: ") + platform::lastError());
    }
}

} // namespace reborn::app
