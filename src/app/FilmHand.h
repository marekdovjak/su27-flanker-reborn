// The hand of a filmed script (.claude/docs/menu.md "A script filmed"): the mouse's pointer that goes from place to
// place as a person's does, its presses, the keys and the letters it types, as the window's own events at their times;
// and what of it is seen: the pointer, a ring where it pressed, the key pressed.
#pragma once

#include "platform/Platform.h"
#include "render/ui/UiPainter.h"
#include "ui/Canvas.h"

#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace reborn::app
{

class FilmHand
{
public:
    // The picture's size and the pixels of a point; the pointer begins right of the middle.
    void start(float width, float height, float scale);

    bool on() const
    {
        return on_;
    }

    void stop();

    // Something is still to be done.
    bool busy() const
    {
        return !acts_.empty();
    }

    // What it does next, one after another. Places in pixels; 0 ms: as long as such a way takes.
    void go(float x, float y, uint32_t ms = 0);
    void press();
    void release();
    void rest(uint32_t ms);
    void wheel(float notches, uint32_t ms);
    void click(float x, float y);
    void drag(float x, float y, float toX, float toY, uint32_t ms = 0);
    void event(const platform::Event& event);
    void type(std::string_view text);
    // Shown from then on, a second and a half.
    void label(std::string_view text);

    // A heading and a line ("heading | line") on a light band, seen from now on for a few seconds.
    void note(std::string_view text)
    {
        note_ = text;
        noteUs_ = nowUs_;
    }

    void shown(bool pointer)
    {
        shown_ = pointer;
    }

    // The clock comes to `us`: the events of the time since the last call.
    void step(uint64_t us, std::deque<platform::Event>& events);
    void draw(render::ui::UiPainter& painter, int32_t width, int32_t height);

    // When it was heard: the seconds since the start, 'd' a button down, 'u' up, 'k' a key.
    struct Heard
    {
        double seconds = 0.0;
        char what = 'd';
    };

    const std::vector<Heard>& heard() const
    {
        return heard_;
    }

private:
    struct Act
    {
        enum class What : uint8_t
        {
            Go,
            Down,
            Up,
            Rest,
            Wheel,
            Event,
            Label,
        };
        What what = What::Rest;
        uint64_t us = 0; // how long it takes
        float x = 0.0f;
        float y = 0.0f;
        float notches = 0.0f;
        platform::Event event;
        std::string text;
    };

    void begin(Act& act);
    void moved(float x, float y, std::deque<platform::Event>& events);

    bool on_ = false;
    bool shown_ = true;
    float width_ = 0.0f;
    float height_ = 0.0f;
    float scale_ = 1.0f;
    float x_ = 0.0f;
    float y_ = 0.0f;
    bool down_ = false;
    std::deque<Act> acts_;
    bool begun_ = false;
    uint64_t startUs_ = 0;
    uint64_t nowUs_ = 0;
    uint64_t actUs_ = 0; // when the first act began
    float fromX_ = 0.0f;
    float fromY_ = 0.0f;
    float bend_ = 0.0f; // the way's bow aside, in pixels
    int turned_ = 0;    // the wheel's whole notches given of the act
    float ringX_ = 0.0f;
    float ringY_ = 0.0f;
    uint64_t ringUs_ = 0;
    std::string label_;
    uint64_t labelUs_ = 0;
    std::string note_;
    uint64_t noteUs_ = 0;
    std::vector<Heard> heard_;
    std::vector<ui::Shape> shapes_;
};

// The times of what was heard, a line each "<seconds> <what>", for who puts the sound to it.
bool writeHeard(const std::string& path, const FilmHand& hand, std::string& error);

} // namespace reborn::app
