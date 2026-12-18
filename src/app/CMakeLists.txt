# The executable: ties every library together (architecture.md "The layers").
add_executable(reborn Main.cpp)
target_link_libraries(reborn PRIVATE
  reborn::core reborn::data reborn::sim reborn::scene reborn::audio
  reborn::render_gl reborn::render_classic reborn::render_modern reborn::platform
)
target_compile_definitions(reborn PRIVATE REBORN_VERSION="${PROJECT_VERSION}")
reborn_compile_options(reborn)
