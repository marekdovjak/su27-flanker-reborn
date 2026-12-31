#include "app/Reports.h"

#include "app/Files.h"
#include "data/Png.h"

#include <span>
#include <utility>

namespace reborn::app
{

namespace
{
bool exists(const std::string& path)
{
    platform::InputFile file;

    return file.open(path.c_str());
}

// A picture's PNG; empty when it cannot be made.
std::vector<uint8_t> png(const std::vector<uint8_t>& rgbTopDown, int32_t width, int32_t height)
{
    std::vector<uint8_t> bytes(data::pngSize(static_cast<uint32_t>(width), static_cast<uint32_t>(height)));
    const size_t length =
        data::writePng(rgbTopDown, static_cast<uint32_t>(width), static_cast<uint32_t>(height), bytes);

    bytes.resize(length);

    return bytes;
}
} // namespace

Reports::~Reports()
{
    for (const std::unique_ptr<Job>& job : jobs_)
    {
        if (job->thread.joinable())
        {
            job->thread.join();
        }
    }
}

std::string Reports::nextBase(const std::string& folder, const std::string& flight, uint32_t step)
{
    if (!platform::makeFolder(folder.c_str()))
    {
        platform::log(("The report's folder cannot be made: " + folder + " (" + platform::lastError() + ")").c_str());
        return {};
    }

    const std::string base = pathIn(folder, flight + "-step" + std::to_string(step));
    std::string name = base;

    for (uint32_t n = 2; exists(name + "-modern.png") || exists(name + "-classic.png") || exists(name + "-frame.bmp");
         ++n)
    {
        name = base + "-" + std::to_string(n);
    }

    return name;
}

void Reports::start(ReportPictures pictures)
{
    auto job = std::make_unique<Job>();

    job->pictures = std::move(pictures);

    Job& running = *job;

    job->thread = std::thread([&running]() { write(running); });
    jobs_.push_back(std::move(job));
}

void Reports::write(Job& job)
{
    const ReportPictures& p = job.pictures;
    std::string error;
    std::string written;
    bool ok = true;

    const auto add = [&](const std::string& path, std::span<const uint8_t> bytes, const std::string& what)
    {
        if (bytes.empty())
        {
            error += (error.empty() ? "" : "; ") + path + ": cannot be made";
            ok = false;
        }
        else if (!writeWholeFile(path, bytes, error))
        {
            ok = false;
        }
        else
        {
            written += (written.empty() ? "" : ", ") + path + " (" + what + ")";
        }
    };

    if (!p.modern.empty())
    {
        // The rows from the top, RGB.
        std::vector<uint8_t> rgb(static_cast<size_t>(p.width) * static_cast<size_t>(p.height) * 3);

        for (int32_t y = 0; y < p.height; ++y)
        {
            const uint8_t* from = &p.modern[static_cast<size_t>(p.height - 1 - y) * static_cast<size_t>(p.width) * 4];
            uint8_t* to = &rgb[static_cast<size_t>(y) * static_cast<size_t>(p.width) * 3];

            for (int32_t x = 0; x < p.width; ++x)
            {
                to[3 * x] = from[4 * x];
                to[3 * x + 1] = from[4 * x + 1];
                to[3 * x + 2] = from[4 * x + 2];
            }
        }

        job.modernPng = png(rgb, p.width, p.height);
        add(p.base + "-modern.png", job.modernPng,
            "the modern picture, " + std::to_string(p.width) + " x " + std::to_string(p.height));
    }

    if (!p.classic.empty())
    {
        std::vector<uint8_t> rgb(p.classic.size() * 3);

        for (size_t i = 0; i < p.classic.size(); ++i)
        {
            const data::Rgb& c = p.palette[p.classic[i]];

            rgb[3 * i] = c.r;
            rgb[3 * i + 1] = c.g;
            rgb[3 * i + 2] = c.b;
        }

        add(p.base + "-classic.png", png(rgb, p.classicWidth, p.classicHeight),
            "classic flat's picture, " + std::to_string(p.classicWidth) + " x " + std::to_string(p.classicHeight));
    }

    if (!p.frame.empty())
    {
        add(p.base + "-frame.bmp", p.frame, "the frame with its inputs");
    }

    job.log = "The report of step " + std::to_string(p.step) + ": wrote " + (written.empty() ? "nothing" : written);

    if (!p.missing.empty())
    {
        job.log += "; not made: " + p.missing;
        ok = false;
    }

    if (!error.empty())
    {
        job.log += "; " + error;
    }

    job.ok = ok;
    job.done.store(true, std::memory_order_release);
}

void Reports::poll(platform::Window* window, bool wait)
{
    for (size_t i = 0; i < jobs_.size();)
    {
        Job& job = *jobs_[i];

        if (!wait && !job.done.load(std::memory_order_acquire))
        {
            ++i;
            continue;
        }

        job.thread.join();
        platform::log(job.log.c_str());
        job.ok ? ++written_ : ++failed_;

        const ReportPictures& p = job.pictures;

        if (!job.modernPng.empty())
        {
            if (window == nullptr)
            {
                platform::log("The modern picture not copied to the clipboard: the window is hidden");
            }
            else if (window->copyPicture(p.modern, p.width, p.height, job.modernPng))
            {
                platform::log("The modern picture copied to the clipboard");
            }
            else
            {
                platform::log(
                    (std::string("The modern picture cannot be copied to the clipboard: ") + platform::lastError())
                        .c_str());
            }
        }

        jobs_.erase(jobs_.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

} // namespace reborn::app
