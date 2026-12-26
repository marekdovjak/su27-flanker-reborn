# The mission editor without its window (.claude/docs/mission-editor.md): the document, its commands, the checks, the
# map's camera and the page.
reborn_add_library(editor
  DEPENDS core data ui
  SOURCES
    MissionDocument.h MissionDocument.cpp
    Commands.h Commands.cpp
    MissionChecks.h MissionChecks.cpp
    FlightRules.h FlightRules.cpp
    MissionRules.h MissionRules.cpp
    MapCamera.h MapCamera.cpp
    EditorPage.h EditorPage.cpp EditorPanels.cpp EditorParts.h
)
