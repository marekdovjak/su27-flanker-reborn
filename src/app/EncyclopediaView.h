// What the encyclopedia's page needs of the application (.claude/docs/encyclopedia.md "The picture"): the models, the
// names and the texts read of the player's files on a thread of its own, the model of the page drawn between its two
// layers, two fingers on it. Nothing is read before the page is opened.
#pragma once

#include "menu/EncyclopediaPage.h"
#include "platform/Platform.h"
#include "render/gl/Gl.h"
#include "ui/Ui.h"

#include <cstdint>
#include <memory>
#include <string>

namespace reborn::menu
{
class Menu;
}

namespace reborn::app
{

class EncyclopediaView
{
public:
    EncyclopediaView();
    ~EncyclopediaView();
    EncyclopediaView(const EncyclopediaView&) = delete;
    EncyclopediaView& operator=(const EncyclopediaView&) = delete;

    // While its page is shown: begins to read the game's folder, then gives the menu what was read; true when it did.
    bool refresh(const std::string& gameFolder, menu::Menu& menu);
    // The menu has it.
    bool ready() const;
    // All of it given back (the context current); the page reads it again.
    void stop(menu::Menu& menu);
    // What it has in GL given back; the next picture makes it again.
    void dropGl();

    // The page's model into the bound framebuffer.
    void draw(const render::gl::Functions& gl, const ui::Ui& ui, const menu::ModelShown& model, int32_t width,
              int32_t height, int32_t stencilBits);

    // Two fingers on the model bring it nearer and turn it: true when the event was theirs. `cancel`: what the first of
    // them had begun as the pointer is taken back.
    bool event(const platform::Event& event, const ui::Ui& ui, menu::Menu& menu, bool& cancel);

private:
    struct Book;
    struct Parts;
    std::unique_ptr<Parts> parts_;
};

} // namespace reborn::app
