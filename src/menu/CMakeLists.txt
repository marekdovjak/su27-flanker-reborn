# The start menu without its window (.claude/docs/menu.md): its list and its pages.
reborn_add_library(menu
  DEPENDS core data ui
  SOURCES
    MissionList.h MissionList.cpp
    Words.h
    SettingsPages.h SettingsPages.cpp
    Menu.h Menu.cpp
)
