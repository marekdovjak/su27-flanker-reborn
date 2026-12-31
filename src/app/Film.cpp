#include "app/Film.h"

#include <cstring>
#include <sstream>

namespace reborn::app
{

bool pictureOffWindow(const render::gl::Functions& gl, int32_t width, int32_t height,
                      const std::function<void(int32_t depthBits, int32_t stencilBits)>& draw,
                      std::vector<uint8_t>& rgba, int32_t samples)
{
    namespace layer = render::gl;
    layer::Target target;

    if (!layer::makeTarget(gl, target, width, height, samples, true))
    {
        return false;
    }

    gl.bindFramebuffer(layer::kFramebuffer, target.framebuffer);
    gl.clearColor(0.0f, 0.0f, 0.0f, 1.0f);
    gl.clear(layer::kColorBufferBit);
    draw(target.depthBits, target.stencilBits);
    layer::resolveTarget(gl, target);
    rgba.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    gl.pixelStorei(layer::kPackAlignment, 4);
    gl.readPixels(0, 0, width, height, layer::kRgba, layer::kUnsignedByte, rgba.data());
    gl.bindFramebuffer(layer::kFramebuffer, gl.windowFramebuffer);
    layer::deleteTarget(gl, target);

    return true;
}

bool Film::open(const std::string& words, std::string& why)
{
    std::istringstream rest(words);
    char slash = 0;

    if (!(rest >> width_ >> height_ >> scale_ >> hz_ >> slash >> every_ >> std::ws) || slash != '/' || width_ <= 0 ||
        height_ <= 0 || scale_ <= 0.0f || hz_ == 0 || every_ == 0)
    {
        why = "film takes <width> <height> <scale> <hz>/<every> <file>";
        return false;
    }

    std::getline(rest, path_);

    if (!file_.open(path_.c_str()))
    {
        why = path_ + ": " + platform::lastError();
        return false;
    }

    const std::string head = "reborn-video 1 " + std::to_string(width_) + " " + std::to_string(height_) + " " +
                             std::to_string(hz_) + "/" + std::to_string(every_) + "\n";

    if (!file_.write(head.data(), head.size()))
    {
        why = path_ + ": " + platform::lastError();
        return false;
    }

    startUs_ = platform::microseconds();
    us_ = startUs_;
    ticks_ = 0;
    pictures_ = 0;
    open_ = true;
    platform::holdClock(us_);

    return true;
}

bool Film::picture(const std::vector<uint8_t>& rgba)
{
    const size_t row = static_cast<size_t>(width_) * 4;

    rows_.resize(rgba.size());

    for (size_t y = 0; y < static_cast<size_t>(height_); ++y)
    {
        std::memcpy(rows_.data() + y * row, rgba.data() + (static_cast<size_t>(height_) - 1 - y) * row, row);
    }

    if (!file_.write(rows_.data(), rows_.size()))
    {
        platform::log(("Cannot write " + path_ + ": " + platform::lastError()).c_str());
        return false;
    }

    ++pictures_;

    return true;
}

void Film::tick()
{
    ++ticks_;
    us_ = startUs_ + ticks_ * 1000000u / hz_;
    platform::holdClock(us_);
}

bool Film::close()
{
    if (!open_)
    {
        return true;
    }

    open_ = false;
    platform::holdClock(0);

    const bool written = file_.close();

    platform::log(("The film: " + std::to_string(pictures_) + " pictures of " + std::to_string(width_) + " x " +
                   std::to_string(height_) + " into " + path_ + (written ? "" : ": not whole"))
                      .c_str());

    return written;
}

} // namespace reborn::app
