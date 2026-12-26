# The mission editor without its window (.claude/docs/mission-editor.md): the document, its commands, the checks.
reborn_add_library(editor
  DEPENDS core data
  SOURCES
    MissionDocument.h MissionDocument.cpp
    Commands.h Commands.cpp
    MissionChecks.h MissionChecks.cpp
)
