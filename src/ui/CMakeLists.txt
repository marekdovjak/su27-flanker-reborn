# The menu's and the editor's elements (.claude/docs/ui.md): the letters, what a page draws, the elements. No GL.
reborn_add_library(ui
  DEPENDS core
  SOURCES
    Font.h Font.cpp
    Canvas.h Canvas.cpp
    GlyphAtlas.h GlyphAtlas.cpp
    TextArea.h TextArea.cpp
    Ui.h Ui.cpp
)
