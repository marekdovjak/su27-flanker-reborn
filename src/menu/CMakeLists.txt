# The start menu without its window (.claude/docs/menu.md): its list and its pages.
reborn_add_library(menu
  DEPENDS core data ui
  SOURCES
    MissionList.h MissionList.cpp
    Words.h
    ControlsPage.h ControlsPage.cpp
    SettingsPages.h SettingsPages.cpp
    DebriefingPage.h DebriefingPage.cpp
    SharePage.h SharePage.cpp
    Encyclopedia.h Encyclopedia.cpp
    EncyclopediaPage.h EncyclopediaPage.cpp
    Menu.h Menu.cpp
)
