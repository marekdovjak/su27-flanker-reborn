#include "app/FlightPictures.h"

#include "app/Files.h"
#include "app/Flight.h"

namespace reborn::app
{

FlightPictures::FlightPictures(std::string folder, std::string writer, std::string flightFile, sim::GameFiles& files,
                               sim::FlightHost& host)
    : folder_(std::move(folder)), writer_(std::move(writer)), flightFile_(std::move(flightFile)), pictures_(files, host)
{
    pictures_.setProperties(writer_, flightFile_);
}

bool FlightPictures::setSteps(const std::string& manifestText, std::string& error)
{
    if (!pictures_.setSteps(manifestText, *this))
    {
        error = std::string(pictures_.error());
        return false;
    }

    return true;
}

bool FlightPictures::write(std::string_view name, std::span<const uint8_t> bytes)
{
    std::string error;

    return writeWholeFile(pathIn(folder_, name), bytes, error);
}

bool FlightPictures::writeShownFrame(const sim::World& world, const std::string& path, std::string& error)
{
    MemorySink sink;

    if (!pictures_.writeShownFrame(world, sink))
    {
        error = path + ": " + std::string(pictures_.error());
        return false;
    }

    return writeWholeFile(path, sink.bytes(), error);
}

bool FlightPictures::latestFrame(const sim::World& world, std::vector<uint8_t>& bytes, std::string& error)
{
    MemorySink sink;
    std::string_view why;

    if (!pictures_.writeLatestFrame(world, sink, why))
    {
        error = std::string(why);
        return false;
    }

    bytes = sink.bytes();

    return true;
}

bool FlightPictures::finish(std::string& error)
{
    if (!pictures_.finish())
    {
        error = std::string(pictures_.error());
        return false;
    }

    return true;
}

} // namespace reborn::app
