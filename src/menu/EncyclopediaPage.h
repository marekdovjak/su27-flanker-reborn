// The encyclopedia's page (.claude/docs/encyclopedia.md "The page"): the objects in groups, the one chosen turned by
// the person, what the game's TECH.DAT says of it. The model itself is the application's to draw: the page says which,
// where and from where it is seen. Built of ui's elements. Portable.
#pragma once

#include "core/Types.h"
#include "menu/Encyclopedia.h"
#include "ui/Ui.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace reborn::menu
{

// The model on the page built last.
struct ModelShown
{
    uint16_t kind = 0;    // 0: none
    ui::Box fit;          // it is in the middle of this, in points
    ui::Box cut;          // and never outside this
    float heading = 0.0f; // degrees: 0 from before its nose, 90 from its right
    float pitch = 0.0f;   // from above
    float nearer = 1.0f;
    size_t under = 0; // the canvas's first shape that lies over it
};

class EncyclopediaPage
{
public:
    // The page's frame, the menu's.
    struct Frame
    {
        float edge = 0.0f;
        float headTop = 0.0f;
        float headHigh = 0.0f;
        float panelTop = 0.0f;
        bool phone = false;
        bool touch = false;
        bool entered = false;     // built the first time since it was opened
        std::string_view back;    // the words of the button away from it
        std::string_view problem; // why the models are not seen; empty: they are
    };

    // This kind is the one chosen when the page is built next.
    void open(size_t kind)
    {
        wanted_ = kind;
    }

    // True when the person goes away from it. `book` null: it is being read.
    bool build(ui::Ui& ui, const Encyclopedia* book, const Frame& frame);

    const ModelShown& model() const
    {
        return model_;
    }

    // The page built last was opened at a kind it knows nothing of.
    bool missed() const
    {
        return missed_;
    }

    // Turned as by dragging so many points, brought so many times nearer.
    void turn(float across, float down, float times);

private:
    static constexpr size_t kNone = static_cast<size_t>(-1);
    void choose(ui::Ui& ui, size_t entry);
    void holdGroup(const Encyclopedia& book); // group_ is one that the book has
    void find(const Encyclopedia& book);      // rows_ by the group or the search
    void groups(ui::Ui& ui, const Encyclopedia& book, const ui::Box& box);
    void list(ui::Ui& ui, const Encyclopedia& book, const ui::Box& panel, const Frame& frame);
    void object(ui::Ui& ui, const Encyclopedia& book, const ui::Box& box, const ui::Box& cut, const Frame& frame);
    void text(ui::Ui& ui, const Encyclopedia& book, const ui::Box& panel, const Frame& frame) const;
    void resetLook();

    size_t wanted_ = kNone;
    bool sorted_ = false;   // rows_ are the group's or the search's
    bool alone_ = false;    // on a phone: the object's own page over the list
    bool straight_ = false; // it was opened there, not from the list
    bool missed_ = false;
    EncyclopediaGroup group_ = EncyclopediaGroup::Aircraft;
    size_t entry_ = kNone;
    size_t version_ = 0;
    std::array<char, 40> search_{};
    size_t searchLength_ = 0;
    std::array<uint16_t, data::kObjectKinds> rows_{};
    size_t rowCount_ = 0;
    ModelShown model_;
    float heading_ = 0.0f;
    float pitch_ = 0.0f;
    float nearer_ = 1.0f;
};

} // namespace reborn::menu
